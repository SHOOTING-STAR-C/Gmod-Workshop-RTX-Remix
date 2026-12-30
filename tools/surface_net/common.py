"""What teach.py and student.py share: the families, the small network, its input and the training pictures."""
import math
import re

import torch
import torch.nn as nn
import torch.nn.functional as F

FAM = ['metal', 'painted', 'wood', 'concrete', 'asphalt', 'brick', 'stone', 'ground', 'plaster', 'tile', 'marble',
       'fabric', 'leather', 'paper', 'plastic', 'foliage', 'skin', 'other']
K = len(FAM)
ID = {f: i for i, f in enumerate(FAM)}

# the first family whose pattern is found wins, so the narrow ones come first
SCAN_RULES = [
    ('painted', 'paintedmetal|painted_metal|painted metal|corrugated.*paint|metal.*paint|paint.*metal|shutter'
                '|garage.*door'),
    ('metal', 'metal|rust|steel|diamondplate|iron|copper|brass|gold|alumin|chain|foil|corrugated|grate'),
    ('wood', 'paintedwood|planks|wood|parquet|laminate|plywood|bamboo|chip|cork|hardwood'),
    ('marble', 'marble|terrazzo|onyx|granite|travertine|polished'),
    ('tile', 'tiles|porcelain|ceramic|tile|mosaic'),
    ('brick', 'brick'),
    ('asphalt', 'asphalt|road|tarmac'),
    ('ground', 'ground|grass|gravel|sand|soil|mud|dirt|snow|terrain|trail|moss|beach|forest|pebble|aerial'),
    ('plaster', 'plaster|paintedplaster|stucco|drywall|officeceiling|ceiling'),
    ('fabric', 'fabric|carpet|wicker|rope|cloth|denim|knit|leather.*fabric|curtain|towel|jute|rattan|thatch'),
    ('leather', 'leather'),
    ('paper', 'paper|cardboard|wallpaper'),
    ('plastic', 'plastic|rubber|foam|tarp|vinyl|linoleum|acoustic'),
    ('foliage', 'leaf|leaves|ivy|foliage|hedge'),
    ('concrete', 'concrete|cement'),
    ('stone', 'rock|stone|paving|cobble|cliff|slate|bark|roof|shingle'),
]


def fam_scan(name, cat):
    """A scan's family from its name, then from its name and categories; None when neither says."""
    s = (name + ' ' + cat).lower()
    n = name.lower()
    for f, r in SCAN_RULES:
        if re.search(r, n):
            return f
    for f, r in SCAN_RULES:
        if re.search(r, s):
            return f
    return None


# the class of a reviewed texture -> its family
GAME = {
    'metal': 'metal', 'chrome': 'metal', 'stainless': 'metal', 'brass': 'metal', 'floor_plate': 'metal',
    'gun_metal': 'metal', 'painted_metal': 'painted', 'hull': 'painted', 'console': 'painted', 'appliance': 'painted',
    'car_paint': 'painted', 'gun_painted': 'painted', 'lamp_post': 'painted', 'wood': 'wood', 'wood_floor': 'wood',
    'painted_wood': 'wood', 'concrete': 'concrete', 'wet_concrete': 'concrete', 'asphalt': 'asphalt',
    'brick': 'brick', 'stone': 'stone', 'rock': 'stone', 'cliff': 'stone', 'bark': 'stone', 'ground': 'ground',
    'grass': 'ground', 'terrain': 'ground', 'snow': 'ground', 'plaster': 'plaster', 'stucco': 'plaster',
    'ceiling_tile': 'plaster', 'tile': 'tile', 'pool_tile': 'tile', 'ceramic': 'tile', 'marble': 'marble',
    'carpet': 'fabric', 'fabric': 'fabric', 'leather': 'leather', 'paper': 'paper', 'cardboard': 'paper',
    'wallpaper': 'paper', 'poster': 'paper', 'sign': 'paper', 'plastic': 'plastic', 'rubber': 'plastic',
    'foliage': 'foliage', 'skin': 'skin', 'skin_creature': 'skin', 'hair': 'skin', 'character': 'fabric',
    'gun': 'metal', 'machine': 'painted',
}

# 0: scans, 1: game textures. Each has its own statistics; the exported network uses the game's (AdaBN).
DOM = [0]


class C(nn.Module):
    """A 3x3 convolution, normalisation, scale, bias and ReLU; adds its input when the shape stays."""

    def __init__(s, i, o, st=1):
        super().__init__()
        s.c = nn.Conv2d(i, o, 3, st, 1, padding_mode='replicate', bias=False)
        s.n = nn.ModuleList([nn.BatchNorm2d(o, affine=False, momentum=.05) for _ in range(2)])
        s.g = nn.Parameter(torch.ones(o))
        s.b = nn.Parameter(torch.zeros(o))
        s.r = (i == o and st == 1)

    def forward(s, x):
        y = F.relu(s.n[DOM[0]](s.c(x)) * s.g[None, :, None, None] + s.b[None, :, None, None])
        return y + x if s.r else y


class Net(nn.Module):
    """256x256 in, 128x128 out. Plain 3x3 convolutions, ReLU, sums; halving by stride, doubling by repetition.

    deep: how many convolutions with a sum follow at each size.
    """

    def __init__(s, w=(24, 32, 64, 112, 160), deep=(1, 2, 3, 4)):
        super().__init__()
        a, b, c, d, e = w
        s.w = w
        s.deep = deep

        def many(n, k):
            return nn.Sequential(*[C(n, n) for _ in range(k)])

        s.a = C(5, a, 2)
        s.b1 = C(a, b)
        s.b2 = many(b, deep[0])
        s.c1 = C(b, c, 2)
        s.c2 = many(c, deep[1])
        s.d1 = C(c, d, 2)
        s.d2 = many(d, deep[2])
        s.e1 = C(d, e, 2)
        s.e2 = many(e, deep[3])
        s.g = nn.Linear(e * 2, e)
        s.ud = C(e, d)
        s.d3 = C(d, d)
        s.uc = C(d, c)
        s.c3 = C(c, c)
        s.ub = C(c, b)
        s.b3 = C(b, b)
        s.out = nn.Conv2d(b, K + 3, 1)
        s.cls = nn.Linear(e, K)

    def forward(s, x):
        """Returns families, metal, roughness and log variance per spot, and the families of the whole picture."""
        def up(t):
            return F.interpolate(t, scale_factor=2, mode='nearest')

        b = s.b2(s.b1(s.a(x)))
        c = s.c2(s.c1(b))
        d = s.d2(s.d1(c))
        e = s.e2(s.e1(d))
        g = F.relu(s.g(torch.cat([e.mean((2, 3)), e.amax((2, 3))], 1)))
        e = e + g[:, :, None, None]
        y = s.d3(up(s.ud(e)) + d)
        y = s.c3(up(s.uc(y)) + c)
        y = s.b3(up(s.ub(y)) + b)
        o = s.out(y)
        return o[:, :K], o[:, K], o[:, K + 1], o[:, K + 2], s.cls(g)


def feat(rgb):
    """The network's five input planes: colour, brightness against the picture's own, and colourfulness."""
    l = (rgb * rgb.new_tensor([.299, .587, .114])[None, :, None, None]).sum(1, keepdim=True)
    m = l.mean((2, 3), keepdim=True)
    sd = l.std((2, 3), keepdim=True).clamp_min(.04)
    spread = rgb.amax(1, keepdim=True) - rgb.amin(1, keepdim=True)
    return torch.cat([(rgb - .45) * 2, (l - m) / sd * .5, spread * 3 - .5], 1)


dev = 'cuda'
DT = torch.bfloat16 if torch.cuda.get_device_capability()[0] >= 8 else torch.float16
SC = torch.amp.GradScaler('cuda', enabled=DT == torch.float16)


def dxt(x):
    """What 4x4 block compression does to colours."""
    n, c, h, w = x.shape
    b = x.view(n, c, h // 4, 4, w // 4, 4).permute(0, 2, 4, 1, 3, 5).reshape(-1, c, 16)
    l = (b * b.new_tensor([.3, .59, .11])[None, :, None]).sum(1)
    i0, i1 = l.argmin(1), l.argmax(1)
    r = torch.arange(len(b), device=b.device)
    e0, e1 = b[r, :, i0], b[r, :, i1]
    q = b.new_tensor([31., 63., 31.])[None]
    e0, e1 = (e0 * q).round() / q, (e1 * q).round() / q
    d = e1 - e0
    t = (((b - e0[:, :, None]) * d[:, :, None]).sum(1) / (d * d).sum(1, keepdim=True).clamp_min(1e-5)).clamp(0, 1)
    t = (t * 3).round() / 3
    blocks = e0[:, :, None] + d[:, :, None] * t[:, None]
    return blocks.view(n, h // 4, w // 4, c, 4, 4).permute(0, 3, 1, 4, 2, 5).reshape(n, c, h, w)


def degrade(rgb, s, g):
    """Makes a scan's colours look like a game texture; s holds the slopes of its relief."""
    n = len(rgb)

    def U(a, b, *sh):
        return torch.empty(n, *sh, device=dev).uniform_(a, b)

    # light painted into the colours
    ang = U(0, 6.283)
    el = U(.35, .9)
    lx, ly = torch.cos(ang) * el, -torch.sin(ang).abs() * el
    z = 1 / torch.sqrt(1 + s[:, 0]**2 + s[:, 1]**2)
    sh = (s[:, 0] * lx[:, None, None] + s[:, 1] * ly[:, None, None] + .8) * z / .8
    k = (U(0, 1) * (U(0, 1) < .65)).view(-1, 1, 1)
    rgb = rgb * (1 + (sh.clamp(.2, 1.8) - 1) * k)[:, None]
    # tone, contrast, saturation and tint
    rgb = rgb.clamp(1e-4, 1)**U(.7, 1.5, 1, 1, 1)
    m = rgb.mean((2, 3), keepdim=True)
    rgb = (rgb - m) * U(.7, 1.35, 1, 1, 1) + m * U(.65, 1.25, 1, 1, 1)
    l = rgb.mean(1, keepdim=True)
    rgb = l + (rgb - l) * U(.6, 1.3, 1, 1, 1)
    rgb = rgb * U(.88, 1.12, 3, 1, 1)
    rgb = rgb.clamp(0, 1)
    if g.random() < .6:
        f = g.choice([128, 160, 192, 224])
        small = F.interpolate(rgb, size=(f, f), mode='area')
        rgb = F.interpolate(small, size=(256, 256), mode='bilinear', align_corners=False)
    return dxt(rgb) if g.random() < .75 else rgb


def crop(X, ids, g):
    """Turned, scaled pieces of the scans ids of X, (n,7,256,256): colour, slopes, roughness, metal."""
    n = len(ids)
    b = X[ids].float().permute(0, 3, 1, 2)
    sc = torch.empty(n, device=dev).uniform_(.42, 1.0)
    fl = torch.randint(0, 2, (n,), device=dev) * 2 - 1
    a = torch.randint(0, 4, (n,), device=dev) * math.pi / 2
    c, si = torch.cos(a), torch.sin(a)
    tx = (1 - sc) * torch.empty(n, device=dev).uniform_(-1, 1)
    ty = (1 - sc) * torch.empty(n, device=dev).uniform_(-1, 1)
    A = torch.stack([torch.stack([c * sc * fl, -si * sc, tx], 1), torch.stack([si * sc * fl, c * sc, ty], 1)], 1)
    grid = F.affine_grid(A, (n, 7, 256, 256), align_corners=False)
    o = F.grid_sample(b, grid, mode='bilinear', padding_mode='reflection', align_corners=False)
    # the slopes turn and mirror with the picture
    s = (o[:, 3:5] - 127.5) / 42.5
    x = (c.view(-1, 1, 1) * s[:, 0] + si.view(-1, 1, 1) * s[:, 1]) * fl.view(-1, 1, 1)
    y = -si.view(-1, 1, 1) * s[:, 0] + c.view(-1, 1, 1) * s[:, 1]
    return o[:, :3] / 255, torch.stack([x, y], 1), o[:, 5] / 255, o[:, 6] / 255


def rects(n, g, k):
    """Which of k pieces each pixel of a sheet shows."""
    m = torch.zeros(n, 256, 256, dtype=torch.long, device=dev)
    yy, xx = torch.meshgrid(torch.arange(256, device=dev), torch.arange(256, device=dev), indexing='ij')
    for i in range(n):
        for j in range(1, k):
            for _ in range(g.randint(1, 3)):
                w, h = g.randint(16, 150), g.randint(16, 150)
                x, y = g.randint(-20, 240), g.randint(-20, 240)
                if g.random() < .7:
                    r = (xx >= x) & (xx < x + w) & (yy >= y) & (yy < y + h)
                else:
                    r = ((xx - x)**2 / (w * w / 4) + (yy - y)**2 / (h * h / 4)) < 1
                m[i][r] = j
    return m
