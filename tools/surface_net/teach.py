"""A strong teacher for the small network of the surface converter.

DINOv2 (ViT-L/14, Apache-2.0, Meta; from torch.hub) sees the texture at 448x448; its last blocks and small heads learn
the family, metal and roughness from CC0 scans (measured) and from the reviewed game textures (family), a little from
stock textures whose names are plain. Then it judges every texture we have.
"""
import argparse
import io
import json
import random
import re
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor

import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F
from PIL import Image

from common import DT, GAME, ID, K, SC, crop, degrade, dev, fam_scan, rects

# the class of a stock texture -> its family
RULE = {
    'Concrete': 'concrete', 'Asphalt': 'asphalt', 'Brick': 'brick', 'Rock': 'stone', 'Bark': 'stone',
    'Ground': 'ground', 'Snow': 'ground', 'Plaster': 'plaster', 'CeilingTile': 'plaster', 'Wallpaper': 'paper',
    'Paper': 'paper', 'Sign': 'paper', 'Carpet': 'fabric', 'Fabric': 'fabric', 'Leather': 'leather', 'Wood': 'wood',
    'WoodFloor': 'wood', 'Tile': 'tile', 'Ceramic': 'tile', 'Marble': 'marble', 'Metal': 'metal', 'Chrome': 'metal',
    'PaintedMetal': 'painted', 'Vehicle': 'painted', 'Plastic': 'plastic', 'Rubber': 'plastic', 'Foliage': 'foliage',
    'Skin': 'skin', 'Hair': 'skin',
}


def pictures(path, keep):
    """The pictures of an archive whose index entry passes keep(), and those entries."""
    z = zipfile.ZipFile(path)
    index = json.loads(z.read('index.json'))
    G = [(k, v) for k, v in index.items() if keep(v)]
    stack = np.stack([np.asarray(Image.open(io.BytesIO(z.read(k + '.jpg'))).convert('RGB')) for k, _ in G])
    return torch.from_numpy(stack), [v for _, v in G]


class Scans:
    """The scans, read from the disk as they are asked for: all of them are 5 GB."""

    def __init__(s, folder, names):
        s.folder = folder
        s.n = names
        s.ex = ThreadPoolExecutor(16)

    def __len__(s):
        return len(s.n)

    def __call__(s, ids):
        loaded = s.ex.map(lambda i: np.load('%s/%s.npy' % (s.folder, s.n[i])), ids.tolist())
        return torch.from_numpy(np.stack(list(loaded))).to(dev, non_blocking=True)


def data(scan_dir, scan_list, reviewed, stock):
    """Returns the scans, their families, whether their metal is known and whether held out; then the game
    pictures (reviewed first), their families (-1: none), weights and held-out flags, and the reviewed count.
    """
    with open(scan_list) as fh:
        J = json.load(fh)
    keep = []
    for m in J:
        f = None if m['kind'] == 'model' else fam_scan(re.sub(r'^(acg|ph)_', '', m['name']), m['cat'])
        if f or m['kind'] == 'model':
            keep.append((m, f))
    X = Scans(scan_dir, [m['name'] for m, _ in keep])
    fam = torch.tensor([ID[f] if f else -1 for _, f in keep], device=dev)
    hasM = torch.tensor([bool(m['metal'] or (f not in (None, 'metal', 'painted'))) for m, f in keep], device=dev)
    hold = torch.tensor([sum(map(ord, m['name'])) % 10 == 0 for m, _ in keep], device=dev)

    Y, V = pictures(reviewed, lambda v: min(v['w'], v['h']) >= 64)
    y1 = [ID.get(GAME.get(v['cls']), -1) for v in V]
    w1 = [1. if v['world'] else .6 for v in V]
    te = [v['held'] for v in V]
    S, U = pictures(stock, lambda v: min(v['w'], v['h']) >= 32)
    y2 = [ID.get(RULE.get(v['cls']), -1)
          if v['frm'] in ('Places', 'Substances', 'Folders') or (v['frm'] == 'prop' and v['world']) else -1
          for v in U]
    w2 = [.35 if v['frm'] == 'prop' else .7 for v in U]
    return (X, fam, hasM, hold, torch.cat([Y, S]), torch.tensor(y1 + y2, device=dev),
            torch.tensor(w1 + w2, device=dev), torch.tensor(te + [False] * len(U), device=dev), len(V))


class Teacher(nn.Module):

    def __init__(s, name):
        super().__init__()
        s.name = name
        s.v = torch.hub.load('facebookresearch/dinov2', name)
        d = s.v.embed_dim
        s.q = nn.Sequential(nn.LayerNorm(d * 2), nn.Linear(d * 2, 512), nn.GELU(), nn.Linear(512, K + 3))
        s.c = nn.Sequential(nn.LayerNorm(d * 2), nn.Dropout(.2), nn.Linear(d * 2, K))
        s.register_buffer('mu', torch.tensor([.485, .456, .406])[None, :, None, None])
        s.register_buffer('sd', torch.tensor([.229, .224, .225])[None, :, None, None])

    def forward(s, x):
        x = F.interpolate(x, size=(448, 448), mode='bicubic', align_corners=False).clamp(0, 1)
        o = s.v.forward_features((x - s.mu) / s.sd)
        t = o['x_norm_patchtokens']
        g = o['x_norm_clstoken']
        n = len(x)
        both = torch.cat([t, g[:, None].expand(-1, t.shape[1], -1)], 2)
        p = s.q(both).transpose(1, 2).reshape(n, K + 3, 32, 32)
        return p[:, :K], p[:, K], p[:, K + 1], p[:, K + 2], s.c(torch.cat([g, t.mean(1)], 1))


def main(minutes, out, soft_path, paths, model, N, NG, tuned, seed):
    """N scans and NG game pictures a step; the last `tuned` blocks of the model learn too."""
    X, fam, hasM, hold, Y, yf, wt, te, nrev = data(*paths)
    print('scans', len(X), 'game pictures', len(Y), 'with a label', int((yf >= 0).sum()),
          'held out', int(te.sum()), flush=True)
    net = Teacher(model).to(dev)
    blocks = len(net.v.blocks)
    for p in net.v.parameters():
        p.requires_grad = False
    slow = [p for b in net.v.blocks[blocks - tuned:] for p in b.parameters()] + list(net.v.norm.parameters())
    for p in slow:
        p.requires_grad = True
    opt = torch.optim.AdamW([dict(params=slow, lr=2.5e-5, base=2.5e-5),
                             dict(params=[*net.q.parameters(), *net.c.parameters()], lr=6e-4, base=6e-4)],
                            weight_decay=.05)
    # rare families are drawn more often
    tr = torch.nonzero(~hold)[:, 0]
    cnt = torch.bincount(fam[tr].clamp_min(0), minlength=K).float().clamp_min(8)
    pw = torch.where(fam[tr] >= 0,
                     cnt[fam[tr].clamp_min(0)]**-.6,
                     torch.full((len(tr),), float(cnt.mean()**-.6) * .6, device=dev))
    gt = torch.nonzero(~te & (yf >= 0))[:, 0]
    gc = torch.bincount(yf[gt], minlength=K).float().clamp_min(8)
    gw = gc[yf[gt]]**-.5 * wt[gt]
    torch.manual_seed(seed)
    g = random.Random(seed)
    t0 = time.time()
    it = 0
    last = t0

    def judge(ids):
        r = []
        with torch.no_grad(), torch.autocast('cuda', dtype=DT):
            for i in range(0, len(ids), 48):
                batch = Y[ids[i:i + 48].cpu()].to(dev).float().permute(0, 3, 1, 2) / 255
                r.append([t.float() for t in net(batch)])
        return [torch.cat(t) for t in zip(*r)]

    def test():
        """One line of measurements on the held-out game pictures and scans."""
        net.eval()
        ti = torch.nonzero(te & (yf >= 0))[:, 0]
        f_, m_, r_, v_, c_ = judge(ti)
        P = torch.softmax(c_ + f_.mean((2, 3)), 1)
        p, k = P.max(1)
        ok = k == yf[ti]
        a = 'game right %.3f' % ok.float().mean() + ''.join(
            ' | >%.2f: %.0f%% right %.3f' % (t, 100 * (p > t).float().mean(), ok[p > t].float().mean())
            for t in (.5, .7, .85, .95))
        mt = (k == 0) & (p > .85)
        a += ' | metal claims %d right %.2f' % (int(mt.sum()), float(ok[mt].float().mean()) if mt.any() else 0)
        hi = torch.nonzero(hold)[:, 0]
        E = []
        B = []
        Q = torch.zeros(3, device=dev)
        # the same crops every time, without disturbing training's random numbers
        st = torch.get_rng_state()
        torch.manual_seed(1)
        with torch.no_grad(), torch.autocast('cuda', dtype=DT):
            for i in range(0, len(hi), 16):
                j = hi[i:i + 16]
                rgb, s, ro, me = crop(X(j), torch.arange(len(j), device=dev), g)
                f2, m2, r2, v2, c2 = net(degrade(rgb, s, random.Random(9)))
                t = F.avg_pool2d(ro[:, None], 8)[:, 0]
                E.append((torch.sigmoid(r2.float()) - t).abs().mean((1, 2)))
                B.append((t - .62).abs().mean((1, 2)))
                q = hasM[j]
                A = (torch.sigmoid(m2.float()) > .5)[q]
                b = (F.avg_pool2d(me[:, None], 8)[:, 0] > .5)[q]
                Q += torch.stack([(A & b).sum(), (A & ~b).sum(), (~A & b).sum()]).float()
        torch.set_rng_state(st)
        net.train()
        return a + ' | rough error %.3f (flat %.3f) | metal px precision %.3f recall %.3f' % (
            torch.cat(E).mean(), torch.cat(B).mean(), Q[0] / (Q[0] + Q[1] + 1), Q[0] / (Q[0] + Q[2] + 1))

    net.train()
    while True:
        q = (time.time() - t0) / 60 / minutes
        if q >= 1:
            break
        for pg in opt.param_groups:
            pg['lr'] = pg['base'] * min(1, it / 150) * (.5 + .5 * np.cos(np.pi * q)) + 1e-7
        ids = tr[torch.multinomial(pw, N, True)]
        rgb, s, ro, me = crop(X(ids), torch.arange(N, device=dev), g)
        fa = fam[ids]
        hm = hasM[ids]
        if g.random() < .5:  # sheets of two or three substances
            m = rects(N, g, g.randint(2, 3))
            src = (torch.arange(N, device=dev).view(-1, 1, 1) + m * g.randint(1, 4)) % N
            yy, xx = torch.meshgrid(torch.arange(256, device=dev), torch.arange(256, device=dev), indexing='ij')
            rgb = torch.stack([rgb[:, c][src, yy, xx] for c in range(3)], 1)
            s = torch.stack([s[:, c][src, yy, xx] for c in range(2)], 1)
            ro, me = ro[src, yy, xx], me[src, yy, xx]
            FA = fa[src]
            HM = hm[src]
            mixed = True
        else:
            FA = fa.view(-1, 1, 1).expand(-1, 256, 256)
            HM = hm.view(-1, 1, 1).expand(-1, 256, 256)
            mixed = False
        gi = gt[torch.multinomial(gw, NG, True)]
        y = Y[gi.cpu()].to(dev).float().permute(0, 3, 1, 2) / 255
        y = y.flip(3) if g.random() < .5 else y
        if g.random() < .6:
            a = g.randint(140, 256)
            t, l = g.randint(0, 256 - a), g.randint(0, 256 - a)
            y = y[:, :, t:t + a, l:l + a]
        y = F.interpolate(y, size=(256, 256), mode='bilinear', align_corners=False)
        y = (y.clamp_min(1e-4)**torch.empty(NG, 1, 1, 1, device=dev).uniform_(.75, 1.35)
             * torch.empty(NG, 3, 1, 1, device=dev).uniform_(.88, 1.12)).clamp(0, 1)

        with torch.autocast('cuda', dtype=DT):
            o = net(torch.cat([degrade(rgb, s, g), y]))
        f_, m_, r_, v_, c_ = [t.float() for t in o]

        def pool(t):
            return F.avg_pool2d(t[:, None].float(), 8)[:, 0]

        def near(t):
            return t[:, 4::8, 4::8]

        # the first N of the batch are scans, the rest game pictures
        t = pool(ro)
        mt = pool(me)
        hmp = near(HM).float()
        l = F.cross_entropy(f_[:N], near(FA), ignore_index=-1, label_smoothing=.05) * .6
        l = l + ((F.binary_cross_entropy_with_logits(m_[:N], mt, reduction='none') * hmp).sum()
                 / hmp.sum().clamp_min(1)) * .8
        if not mixed:
            l = l + F.cross_entropy(c_[:N], fa, ignore_index=-1, label_smoothing=.05) * .25
        e = torch.sigmoid(r_[:N]) - t
        v = v_[:N].clamp(-7, 1)
        l = l + ((e * e * torch.exp(-v) + v) * torch.exp(v.detach() * .5)).mean() * .6 + e.abs().mean()
        nm = ((yf[gi] != 0) & (yf[gi] != 1)).float()
        im = (yf[gi] == 0).float()
        family = F.cross_entropy(c_[N:] + f_[N:].mean((2, 3)), yf[gi], reduction='none', label_smoothing=.08)
        l = (l
             + (family * wt[gi]).mean()
             + (F.softplus(m_[N:]).mean((1, 2)) * nm * wt[gi]).mean() * .6
             + (F.softplus(-m_[N:].mean((1, 2))) * im * wt[gi]).mean() * .4)
        opt.zero_grad(set_to_none=True)
        SC.scale(l).backward()
        SC.unscale_(opt)
        nn.utils.clip_grad_norm_([p for p in net.parameters() if p.requires_grad], 1.)
        SC.step(opt)
        SC.update()
        it += 1
        if time.time() - last > 150:
            last = time.time()
            print(it, '%.0f s' % (last - t0), 'loss %.3f' % float(l.detach()), test(), flush=True)

    print('END', it, test(), flush=True)
    net.eval()
    f_, m_, r_, v_, c_ = judge(torch.arange(len(Y), device=dev))
    torch.save(dict(P=torch.softmax(c_ + f_.mean((2, 3)), 1).half().cpu(),
                    f=f_.half().cpu(),
                    m=torch.sigmoid(m_).half().cpu(),
                    r=torch.sigmoid(r_).half().cpu(),
                    v=v_.half().cpu(),
                    y=yf.cpu(),
                    w=wt.cpu(),
                    te=te.cpu(),
                    nrev=nrev),
               soft_path)
    half = {k: v.half() if v.is_floating_point() else v for k, v in net.state_dict().items()}
    torch.save(dict(name=net.name, sd=half), out)
    print('SAVED', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Train the teacher and let it judge the game pictures.')
    parser.add_argument('minutes', type=float)
    parser.add_argument('out', help='the teacher, .pt')
    parser.add_argument('--scans', default='/content/cc0', help='folder of the scans')
    parser.add_argument('--scan-list', default='/content/cc0.json')
    parser.add_argument('--reviewed', default='/content/corpus256.zip', help='archive of reviewed textures')
    parser.add_argument('--stock', default='/content/stock256.zip', help='archive of stock textures')
    parser.add_argument('--soft', default='/content/soft.pt', help="the teacher's judgement, written")
    parser.add_argument('--model', default='dinov2_vitl14', help="dinov2_vitl14, dinov2_vitl14_reg or a smaller one of torch.hub's")
    parser.add_argument('--batch-scans', type=int, default=24)
    parser.add_argument('--batch-pictures', type=int, default=56)
    parser.add_argument('--blocks', type=int, default=8, help='how many of the last blocks learn')
    parser.add_argument('--seed', type=int, default=5)
    args = parser.parse_args()
    main(args.minutes, args.out, args.soft, (args.scans, args.scan_list, args.reviewed, args.stock), args.model,
         args.batch_scans, args.batch_pictures, args.blocks, args.seed)
