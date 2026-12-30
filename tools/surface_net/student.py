"""The small network of the surface converter, taught by CC0 scans (measured) and by teach.py's teacher on game
textures.
"""
import argparse
import math
import random
import time

import torch
import torch.nn as nn
import torch.nn.functional as F

from common import DOM, DT, FAM, K, SC, Net, crop, degrade, dev, feat, rects
from teach import data


def main(minutes, out, w, soft_path, paths, deep, N, NG, rate, seed):
    """w and deep: channels and blocks of the levels; N scans and NG game pictures a step."""
    S, fam, hasM, hold, Y, yf, wt, te, nrev = data(*paths)
    X = torch.empty((len(S), 512, 512, 7), dtype=torch.uint8, device=dev)
    for i in range(0, len(S), 64):
        j = torch.arange(i, min(i + 64, len(S)))
        X[j[0]:j[-1] + 1] = S(j)
    Y = Y.to(dev)
    soft = torch.load(soft_path)
    P = soft['P'].to(dev).float()
    fT, mT, rT, vT = [soft[k].to(dev) for k in 'fmrv']
    print('all on the GPU', round(torch.cuda.memory_allocated() / 2**30, 1), 'GB', flush=True)
    # rare families are drawn more often
    tr = torch.nonzero(~hold)[:, 0]
    cnt = torch.bincount(fam[tr].clamp_min(0), minlength=K).float().clamp_min(8)
    pw = torch.where(fam[tr] >= 0,
                     cnt[fam[tr].clamp_min(0)]**-.6,
                     torch.full((len(tr),), float(cnt.mean()**-.6) * .6, device=dev))
    gt = torch.nonzero(~te)[:, 0]
    top = P[gt].argmax(1)
    gc = torch.bincount(top, minlength=K).float().clamp_min(20)
    gw = gc[top]**-.4
    torch.backends.cudnn.benchmark = True
    net = Net(w, deep).to(dev, memory_format=torch.channels_last)
    ema = {k: v.detach().clone() for k, v in net.state_dict().items()}
    dec = [p for p in net.parameters() if p.ndim > 1]
    nod = [p for p in net.parameters() if p.ndim <= 1]
    opt = torch.optim.AdamW([dict(params=dec, weight_decay=2e-2), dict(params=nod, weight_decay=0)], 3e-3)
    print(sum(p.numel() for p in net.parameters()), 'weights', flush=True)
    torch.manual_seed(seed)
    g = random.Random(seed)
    t0 = time.time()
    it = 0
    last = t0
    yy, xx = torch.meshgrid(torch.arange(256, device=dev), torch.arange(256, device=dev), indexing='ij')

    def test(sd, full=False):
        """Measurements of the weights sd on the held-out pictures; full adds a line per family."""
        old = {k: v.clone() for k, v in net.state_dict().items()}
        net.load_state_dict(sd)
        net.eval()
        a = ''

        def small(o):
            """The outputs at the teacher's size, so that the whole set need not stay on the GPU."""
            return (F.avg_pool2d(o[0].float(), 128)[:, :, 0, 0] + o[4].float(),
                    F.avg_pool2d(torch.sigmoid(o[1].float())[:, None], 4)[:, 0],
                    F.avg_pool2d(torch.sigmoid(o[2].float())[:, None], 4)[:, 0])

        with torch.no_grad(), torch.autocast('cuda', dtype=DT):
            DOM[0] = 1
            ti = torch.nonzero(te & (yf >= 0))[:, 0]
            O = [small(net(feat(Y[ti[i:i + 48]].float().permute(0, 3, 1, 2) / 255))) for i in range(0, len(ti), 48)]
            FC, M, R_ = [torch.cat(q) for q in zip(*O)]
            p, k = torch.softmax(FC, 1).max(1)
            ok = k == yf[ti]
            a += 'game right %.3f' % ok.float().mean() + ''.join(
                ' | >%.2f: %.0f%% right %.3f' % (t, 100 * (p > t).float().mean(), ok[p > t].float().mean())
                for t in (.5, .7, .85, .95))
            mt = (k == 0) & (p > .85)
            a += (' | metal claims %d right %.2f' % (int(mt.sum()), float(ok[mt].float().mean()) if mt.any() else 0)
                  + ' | as teacher %.3f' % (k == P[ti].argmax(1)).float().mean())
            b = mT[ti].float() > .6
            q = M > .6
            a += (' | metal px against teacher P %.2f R %.2f'
                  % (float((q & b).sum() / (q.sum() + 1)), float((q & b).sum() / (b.sum() + 1)))
                  + ' | rough against teacher %.3f' % (R_ - rT[ti].float()).abs().mean())
            DOM[0] = 0
            hi = torch.nonzero(hold)[:, 0]
            E = []
            # the same crops every time, without disturbing training's random numbers
            st = torch.get_rng_state()
            torch.manual_seed(1)
            Q = torch.zeros(3, device=dev)
            for i in range(0, len(hi), 32):
                rgb, s, ro, me = crop(X, hi[i:i + 32], g)
                f2, m2, r2, v2, c2 = [z.float() for z in net(feat(degrade(rgb, s, random.Random(9))))]
                t = F.avg_pool2d(ro[:, None], 2)[:, 0]
                E.append((torch.sigmoid(r2) - t).abs().mean((1, 2)))
                q = hasM[hi[i:i + 32]]
                A = (torch.sigmoid(m2) > .5)[q]
                B = (F.avg_pool2d(me[:, None], 2)[:, 0] > .5)[q]
                Q += torch.stack([(A & B).sum(), (A & ~B).sum(), (~A & B).sum()]).float()
            torch.set_rng_state(st)
            a += ' | scans rough %.3f metal P %.2f R %.2f' % (
                torch.cat(E).mean(), Q[0] / (Q[0] + Q[1] + 1), Q[0] / (Q[0] + Q[2] + 1))
        if full:
            for fam_ in range(K):
                sel = torch.softmax(FC, 1).argmax(1) == fam_
                pp = torch.softmax(FC, 1).max(1).values[sel]
                good = (yf[ti][sel] == fam_).float()
                a += '\n  %-8s claimed %4d' % (FAM[fam_], int(sel.sum())) + ''.join(
                    '  >%.2f %4d right %.2f' % (t, int((pp > t).sum()),
                                                float(good[pp > t].mean()) if (pp > t).any() else 0)
                    for t in (.4, .6, .8, .9))
        net.load_state_dict(old)
        net.train()
        return a

    while True:
        q = (time.time() - t0) / 60 / minutes
        if q >= 1:
            break
        for pg in opt.param_groups:
            pg['lr'] = rate * min(1, it / 300) * (.5 + .5 * math.cos(math.pi * q)) + 1e-5

        # scans: the first half of the batch becomes sheets of several pieces
        ids = tr[torch.multinomial(pw, N, True)]
        rgb, s, ro, me = crop(X, ids, g)
        m = rects(N // 2, g, g.randint(2, 4))
        src = torch.arange(N, device=dev).view(-1, 1, 1).expand(-1, 256, 256).clone()
        src[:N // 2] = (src[:N // 2] + m * g.randint(1, 6)) % N

        def pick(t):
            return t[src, yy, xx]

        rgb = torch.stack([rgb[:, c][src, yy, xx] for c in range(3)], 1)
        s = torch.stack([s[:, c][src, yy, xx] for c in range(2)], 1)
        ro, me = pick(ro), pick(me)
        fa = fam[ids][src][:, ::2, ::2]
        hm = hasM[ids][src][:, ::2, ::2].float()

        # game pictures: cut and mirrored, the teacher's planes with them
        gi = gt[torch.multinomial(gw, NG, True)]
        y = Y[gi].float().permute(0, 3, 1, 2) / 255
        sc = torch.empty(NG, device=dev).uniform_(.55, 1)
        sc = torch.where(torch.rand(NG, device=dev) < .4, torch.ones_like(sc), sc)
        fl = torch.randint(0, 2, (NG,), device=dev) * 2 - 1.
        tx, ty = [(1 - sc) * torch.empty(NG, device=dev).uniform_(-1, 1) for _ in range(2)]
        A = torch.stack([torch.stack([sc * fl, 0 * sc, tx], 1), torch.stack([0 * sc, sc, ty], 1)], 1)
        grid = F.affine_grid(A, (NG, 3, 256, 256), align_corners=False)
        y = F.grid_sample(y, grid, mode='bilinear', padding_mode='border', align_corners=False)
        G3 = F.affine_grid(A, (NG, 1, 32, 32), align_corners=False)

        def at(t):
            planes = t[gi].float() if t.ndim == 4 else t[gi][:, None].float()
            return F.grid_sample(planes, G3, mode='bilinear', padding_mode='border', align_corners=False)

        tf = torch.softmax(at(fT), 1)
        tm, trg, tv = at(mT)[:, 0], at(rT)[:, 0], at(vT)[:, 0]
        y = (y.clamp_min(1e-4)**torch.empty(NG, 1, 1, 1, device=dev).uniform_(.8, 1.3)
             * torch.empty(NG, 3, 1, 1, device=dev).uniform_(.9, 1.1)).clamp(0, 1)
        with torch.autocast('cuda', dtype=DT):
            DOM[0] = 0
            o1 = net(feat(degrade(rgb, s, g)).contiguous(memory_format=torch.channels_last))
            DOM[0] = 1
            o2 = net(feat(y).contiguous(memory_format=torch.channels_last))

        # the scans' loss
        f_, m_, r_, v_, c_ = [t.float() for t in o1]

        def half(t):
            return F.avg_pool2d(t[:, None], 2)[:, 0]

        t, mt = half(ro), half(me)
        metal = F.binary_cross_entropy_with_logits(m_, mt, reduction='none', pos_weight=torch.tensor(3., device=dev))
        l = (F.cross_entropy(f_, fa, ignore_index=-1, label_smoothing=.05) * .4
             + (metal * hm).sum() / hm.sum().clamp_min(1) * .6)
        e = torch.sigmoid(r_) - t
        v = v_.clamp(-7, 1)
        l = l + ((e * e * torch.exp(-v) + v) * torch.exp(v.detach() * .5)).mean() * .5 + e.abs().mean()

        # the game pictures' loss: the teacher's judgement, and the reviewed family where there is one
        f_, m_, r_, v_, c_ = [t.float() for t in o2]

        def q4(t):
            return F.avg_pool2d(t[:, None] if t.ndim == 3 else t, 4)

        lp = F.log_softmax(c_ + f_.mean((2, 3)), 1)
        l = l - (P[gi] * lp).sum(1).mean() * 1.2 - (tf * F.log_softmax(q4(f_), 1)).sum(1).mean() * .5
        metal = F.binary_cross_entropy_with_logits(q4(m_)[:, 0], tm, pos_weight=torch.tensor(1.5, device=dev))
        rough = ((torch.sigmoid(q4(r_)[:, 0]) - trg).abs() * torch.exp(-tv.clamp(-6, 0) * .25)).mean()
        l = l + metal * 1.0 + rough * .6 + (q4(v_)[:, 0] - tv).abs().mean() * .1
        yl = yf[gi]
        k = (yl >= 0).float() * wt[gi]
        l = l + (F.nll_loss(lp, yl.clamp_min(0), reduction='none') * k).mean() * .35

        opt.zero_grad(set_to_none=True)
        SC.scale(l).backward()
        SC.unscale_(opt)
        nn.utils.clip_grad_norm_(net.parameters(), 2.)
        SC.step(opt)
        SC.update()
        with torch.no_grad():
            d = min(.9995, (1 + it) / (10 + it))
            for kk, vv in net.state_dict().items():
                if vv.is_floating_point():
                    ema[kk].lerp_(vv, 1 - d)
                else:
                    ema[kk].copy_(vv)
        it += 1
        if time.time() - last > 200:
            last = time.time()
            print(it, '%.0f s' % (last - t0), 'loss %.3f' % float(l.detach()), test(ema), flush=True)
            torch.save(dict(w=w, deep=deep, sd=ema, fam=FAM), out)

    print('END', it, test(ema, True), flush=True)
    torch.save(dict(w=w, deep=deep, sd=ema, fam=FAM), out)
    print('SAVED', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Train the small network.')
    parser.add_argument('minutes', type=float)
    parser.add_argument('out', help='the network, .pt')
    parser.add_argument('widths', nargs='?', default='24,32,64,112,160', help='channels of the five levels')
    parser.add_argument('--scans', default='/content/cc0', help='folder of the scans')
    parser.add_argument('--scan-list', default='/content/cc0.json')
    parser.add_argument('--reviewed', default='/content/corpus256.zip', help='archive of reviewed textures')
    parser.add_argument('--stock', default='/content/stock256.zip', help='archive of stock textures')
    parser.add_argument('--soft', default='/content/soft.pt', help="the teachers' judgement")
    parser.add_argument('--depths', default='1,2,3,4', help='blocks of the four lower levels')
    parser.add_argument('--batch-scans', type=int, default=96)
    parser.add_argument('--batch-pictures', type=int, default=160)
    parser.add_argument('--rate', type=float, default=4e-3)
    parser.add_argument('--seed', type=int, default=6)
    args = parser.parse_args()
    main(args.minutes, args.out, tuple(map(int, args.widths.split(','))), args.soft,
         (args.scans, args.scan_list, args.reviewed, args.stock), tuple(map(int, args.depths.split(','))),
         args.batch_scans, args.batch_pictures, args.rate, args.seed)
