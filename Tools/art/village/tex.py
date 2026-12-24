"""Village textures: python Tools/art/village/tex.py [name ...]  -> Art/Export/village/tex/<name>_{BC,N,ORM,H}.png
Everything is seeded; tileable unless the name says atlas. No brands: every word on a label is invented."""
import os, sys, zlib, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from scipy.ndimage import gaussian_filter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
OUT = os.path.join(ROOT, 'Art', 'Export', 'village', 'tex')
N = 1024
FONT_DIRS = ('C:/Windows/Fonts/', '/System/Library/Fonts/Supplemental/', '/Library/Fonts/')
FONT_MAC = {'georgiab.ttf': 'Georgia Bold.ttf', 'georgiai.ttf': 'Georgia Italic.ttf', 'georgia.ttf': 'Georgia.ttf', 'timesbd.ttf': 'Times New Roman Bold.ttf', 'timesi.ttf': 'Times New Roman Italic.ttf'}
rng = np.random.default_rng(1)

def vn(cells, seed=None, n=N):
    """tileable value noise 0..1"""
    r = rng if seed is None else np.random.default_rng(seed)
    g = r.random((cells, cells))
    x = np.arange(n) * cells / n
    i = x.astype(int); f = x - i; f = f * f * (3 - 2 * f); j = (i + 1) % cells
    a = g[i][:, i] * (1 - f)[None, :] + g[i][:, j] * f[None, :]
    b = g[j][:, i] * (1 - f)[None, :] + g[j][:, j] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]

def fbm(c, oct=4, n=N):
    o = 0; a = 1.0; t = 0
    for k in range(oct):
        o = o + a * vn(min(c * 2 ** k, n), n=n); t += a; a *= .55
    return o / t

def cells(count, n=N):
    """tileable worley: (d1, d2, id) in cell units"""
    g = count
    pts = rng.random((g, g, 2)); ids = rng.random((g, g))
    x = np.arange(n) * g / n
    X, Y = np.meshgrid(x, x)
    ix = X.astype(int); iy = Y.astype(int)
    d1 = np.full((n, n), 9.0); d2 = d1.copy(); idv = np.zeros((n, n))
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cx = (ix + dx) % g; cy = (iy + dy) % g
            px = ix + dx + pts[cy, cx, 0]; py = iy + dy + pts[cy, cx, 1]
            d = np.hypot(X - px, Y - py)
            closer = d < d1
            d2 = np.where(closer, d1, np.minimum(d2, d))
            idv = np.where(closer, ids[cy, cx], idv)
            d1 = np.where(closer, d, d1)
    return d1, d2, idv

def sm(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)

def col(c):
    return np.array(c, float)[None, None, :] / 255.0

def mix(a, b, t):
    return a + (b - a) * t[..., None]

def scratches(count, length=(20, 160), width=1, n=N):
    im = Image.new('L', (n, n), 0); d = ImageDraw.Draw(im)
    for _ in range(count):
        x, y = rng.random(2) * n; a = rng.random() * 6.283; L = rng.uniform(*length)
        d.line([(x, y), (x + math.cos(a) * L, y + math.sin(a) * L)], fill=int(rng.uniform(90, 255)), width=width)
    return np.asarray(im.filter(ImageFilter.GaussianBlur(.6)), float) / 255

def save(name, bc, h, rough, ao=None, metal=0.0, nstr=4.0):
    n = bc.shape[0]
    h = np.clip(h, 0, 1)
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * .5 * nstr * n / 256
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * .5 * nstr * n / 256
    nm = np.dstack([-dx, -dy, np.ones_like(h)])
    nm /= np.linalg.norm(nm, axis=2, keepdims=True)
    ao = np.clip(1 - np.clip(gaussian_filter(h, 6, mode='wrap') - h, 0, 1) * 2.2, 0, 1) if ao is None else ao
    orm = np.dstack([ao, np.clip(rough * np.ones_like(h), 0, 1), np.full_like(h, metal) if np.isscalar(metal) else metal])
    def w(a, suf, mode='RGB'):
        Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8), mode).save(os.path.join(OUT, f'{name}_{suf}.png'))
    w(bc, 'BC'); w(nm * .5 + .5, 'N'); w(orm, 'ORM'); w(h, 'H', 'L')
    print('tex', name)

TEX = {}
def tex(f):
    TEX[f.__name__] = f
    return f

# ---------------------------------------------------------------- suitcase
@tex
def v_leather():
    d1, d2, idv = cells(70)
    peb = sm(0, .22, d2 - d1)
    crease = 1 - sm(.0, .1, np.abs(fbm(5, 5) - .5))
    wear = sm(.56, .74, fbm(4, 6))
    base = mix(col((74, 36, 18)), col((112, 62, 30)), fbm(6, 5))
    base = base * (.72 + .36 * peb)[..., None] * (.93 + .14 * idv)[..., None]
    base = mix(base, col((168, 122, 76)), wear * (.35 + .65 * peb) * .85)
    base = mix(base, col((30, 16, 9)), crease * .5)
    sc = scratches(500)
    base = mix(base, col((180, 140, 100)), sc * .45)
    h = .45 + .28 * peb - .25 * crease - .18 * sc + .12 * (fbm(3) - .5)
    save('v_leather', base, h, .42 + .22 * wear + .18 * (1 - peb) + .1 * (fbm(40) - .5), nstr=2.6)

@tex
def v_lining():
    weave = (np.sin(np.arange(N) * 2 * math.pi * 190 / N)[None, :] + np.sin(np.arange(N) * 2 * math.pi * 190 / N)[:, None]) * .25 + .5
    base = mix(col((34, 46, 74)), col((48, 66, 96)), fbm(5, 5))
    im = Image.new('L', (N, N), 0); d = ImageDraw.Draw(im)
    def star(x, y, r, a, k=5):
        p = []
        for i in range(k * 2):
            t = a + i * math.pi / k
            rr = r if i % 2 == 0 else r * .42
            p.append((x + rr * math.cos(t), y + rr * math.sin(t)))
        for ox in (-N, 0, N):
            for oy in (-N, 0, N):
                d.polygon([(px + ox, py + oy) for px, py in p], fill=255)
    g = 4
    for j in range(g):
        for i in range(g):
            x = (i + .5 + (j % 2) * .5 + rng.uniform(-.14, .14)) * N / g; y = (j + .5 + rng.uniform(-.14, .14)) * N / g
            star(x, y, rng.uniform(30, 52), rng.random() * 6, 5 if rng.random() < .7 else 8)
            for k in range(3):
                xx, yy = x + rng.uniform(-110, 110), y + rng.uniform(-110, 110); r = rng.uniform(3, 8)
                d.ellipse([xx - r, yy - r, xx + r, yy + r], fill=220)
    st = np.asarray(im.filter(ImageFilter.GaussianBlur(.8)), float) / 255
    ink = st * sm(.18, .55, fbm(30, 4))           # print worn thin
    base = mix(base, col((214, 186, 118)), ink * .95)
    stain = sm(.55, .75, fbm(3, 6))
    ring = sm(.0, .035, .035 - np.abs(fbm(3, 6) - .62))
    base = mix(base, col((92, 76, 48)), stain * .28 + ring * .4)
    base = base * (.9 + .16 * weave)[..., None]
    fox = sm(.8, .9, fbm(60, 3))
    base = mix(base, col((110, 78, 40)), fox * .6)
    crumple = fbm(6, 5)
    save('v_lining', base, .4 + .2 * weave * .3 + .35 * crumple + .03 * ink, .82 - .12 * ink, nstr=2.2)

def paper_base(n, c=(226, 214, 186)):
    base = mix(col(c), col((c[0] - 34, c[1] - 38, c[2] - 44)), sm(.45, .75, fbm(5, 6, n)))
    fib = fbm(180, 2, n)
    base = base * (.92 + .16 * fib)[..., None]
    return base, fib

def font(name, s):
    for _d in FONT_DIRS:
        for _n in (name, FONT_MAC.get(name, name)):
            try: return ImageFont.truetype(_d + _n, s)
            except OSError: pass
    raise OSError('font not found: ' + name)

def ctext(d, xy, s, f, fill):
    b = d.textbbox((0, 0), s, font=f)
    d.text((xy[0] - (b[2] - b[0]) / 2, xy[1] - (b[3] - b[1]) / 2 - b[1]), s, font=f, fill=fill)

@tex
def v_labels():
    """atlas 2x2 of travel labels, each a full cell"""
    base, fib = paper_base(N)
    im = Image.fromarray((base * 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    c = N // 2
    specs = [('SAINT OLLIN', 'HOTEL DES LUCIOLES', (150, 52, 40), (233, 219, 186), 'sun'),
             ('LAKE VERRE', 'FERRY & BOAT LINE', (38, 82, 104), (224, 222, 200), 'boat'),
             ('MONTE BRUME', 'BY NIGHT TRAIN', (52, 78, 52), (232, 206, 140), 'hill'),
             ('PORT AMARIS', 'PENSION DU PHARE', (60, 44, 78), (232, 180, 120), 'tower')]
    for k, (t, s, ink, pap, pic) in enumerate(specs):
        ox, oy = (k % 2) * c, (k // 2) * c
        d.rectangle([ox + 14, oy + 14, ox + c - 14, oy + c - 14], fill=pap, outline=ink, width=12)
        d.rectangle([ox + 36, oy + 36, ox + c - 36, oy + c - 36], outline=ink, width=3)
        cx, cy = ox + c // 2, oy + c // 2 + 10
        d.ellipse([cx - 110, cy - 110, cx + 110, cy + 90], fill=tuple(int(a * .45 + b * .55) for a, b in zip(ink, pap)))
        if pic == 'sun':
            for i in range(24):
                a = i * math.pi / 12
                d.line([(cx, cy - 10), (cx + 105 * math.cos(a), cy - 10 + 105 * math.sin(a))], fill=pap, width=5)
            d.ellipse([cx - 42, cy - 52, cx + 42, cy + 32], fill=(214, 150, 60))
        if pic == 'boat':
            d.polygon([(cx - 80, cy + 20), (cx + 85, cy + 20), (cx + 55, cy + 55), (cx - 55, cy + 55)], fill=ink)
            d.polygon([(cx - 4, cy + 12), (cx - 4, cy - 95), (cx + 70, cy + 12)], fill=pap)
            for i in range(4):
                d.arc([cx - 100 + i * 50, cy + 50, cx - 45 + i * 50, cy + 82], 200, 340, fill=ink, width=5)
        if pic == 'hill':
            d.polygon([(cx - 108, cy + 55), (cx - 20, cy - 70), (cx + 30, cy), (cx + 60, cy - 30), (cx + 108, cy + 55)], fill=ink)
            d.polygon([(cx - 20, cy - 70), (cx - 46, cy - 33), (cx - 5, cy - 42)], fill=pap)
            d.ellipse([cx + 45, cy - 92, cx + 82, cy - 55], fill=pap)
        if pic == 'tower':
            d.polygon([(cx - 22, cy + 60), (cx - 12, cy - 60), (cx + 12, cy - 60), (cx + 22, cy + 60)], fill=ink)
            d.rectangle([cx - 18, cy - 82, cx + 18, cy - 60], fill=(214, 150, 60))
            d.polygon([(cx + 18, cy - 76), (cx + 105, cy - 98), (cx + 105, cy - 50)], fill=pap)
        ctext(d, (cx, oy + 82), t, font('georgiab.ttf', 52), ink)
        ctext(d, (cx, oy + c - 72), s, font('georgia.ttf', 29), ink)
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.5)), float) / 255
    worn = sm(.6, .72, fbm(9, 6))
    a = mix(a, base * .96, worn * .75)
    crease = 1 - sm(0, .03, np.abs(fbm(3, 4) - .5))
    a = mix(a, col((236, 228, 205)), crease * .4) * (.93 + .14 * fib)[..., None]
    save('v_labels', a, .5 + .1 * fib - .2 * crease - .1 * worn, .68 + .15 * worn, nstr=1.6)

@tex
def v_stamps():
    """atlas 4x2 of stamps: paper margin, one picture each"""
    base, fib = paper_base(N, (232, 224, 204))
    im = Image.fromarray((base * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    w, h = N // 4, N // 2
    inks = [(148, 46, 46), (40, 84, 120), (60, 100, 62), (120, 78, 36), (90, 56, 110), (32, 100, 100), (160, 90, 30), (70, 70, 80)]
    for k in range(8):
        ox, oy = (k % 4) * w, (k // 4) * h; ink = inks[k]
        d.rectangle([ox + 26, oy + 30, ox + w - 26, oy + h - 30], fill=ink)
        cx, cy = ox + w // 2, oy + h // 2
        light = tuple(int(150 + i * .4) for i in ink)
        if k % 4 == 0:
            d.ellipse([cx - 52, cy - 110, cx + 52, cy - 6], fill=(238, 224, 170))
            d.ellipse([cx - 22, cy - 118, cx + 72, cy - 24], fill=ink)
            d.polygon([(cx - 90, cy + 130), (cx - 10, cy + 20), (cx + 40, cy + 90), (cx + 90, cy + 60), (cx + 100, cy + 130)], fill=light)
        elif k % 4 == 1:
            for i in range(9):
                a = -math.pi / 2 + (i - 4) * .34
                x2, y2 = cx + 95 * math.cos(a), cy + 50 + 150 * math.sin(a)
                d.line([(cx, cy + 90), (x2, y2)], fill=light, width=9)
                d.ellipse([x2 - 18, y2 - 24, x2 + 18, y2 + 24], fill=light)
        elif k % 4 == 2:
            d.ellipse([cx - 80, cy - 55, cx + 55, cy + 45], fill=light)
            d.polygon([(cx + 40, cy - 5), (cx + 100, cy - 55), (cx + 100, cy + 45)], fill=light)
            d.ellipse([cx - 55, cy - 28, cx - 35, cy - 8], fill=ink)
            for i in range(5):
                d.arc([cx - 40 + i * 18, cy - 40, cx - 5 + i * 18, cy + 35], 120, 240, fill=ink, width=4)
        else:
            d.rectangle([cx - 55, cy - 20, cx + 55, cy + 110], fill=light)
            d.polygon([(cx - 75, cy - 20), (cx, cy - 100), (cx + 75, cy - 20)], fill=(226, 190, 130))
            d.rectangle([cx - 18, cy + 45, cx + 18, cy + 110], fill=ink)
        ctext(d, (cx, oy + h - 55), str([2, 5, 10, 25, 3, 8, 15, 40][k]), font('georgiab.ttf', 40), (240, 232, 212))
        for t in np.arange(0, w + 1, 32):
            for yy in (oy, oy + h):
                d.ellipse([ox + t - 10, yy - 10, ox + t + 10, yy + 10], fill=(70, 56, 44))
        for t in np.arange(0, h + 1, 32):
            for xx in (ox, ox + w):
                d.ellipse([xx - 10, oy + t - 10, xx + 10, oy + t + 10], fill=(70, 56, 44))
    d.ellipse([310, 330, 620, 640], outline=(40, 36, 34), width=5); d.arc([340, 360, 590, 610], 0, 360, fill=(40, 36, 34), width=3)
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.6)), float) / 255
    a = mix(a, base, sm(.58, .75, fbm(14, 5)) * .55) * (.92 + .16 * fib)[..., None]
    save('v_stamps', a, .5 + .14 * fib, .74, nstr=1.5)

@tex
def v_card():
    fib = fbm(160, 2); mott = fbm(5, 6)
    base = mix(col((150, 118, 78)), col((178, 146, 102)), mott) * (.86 + .28 * fib)[..., None]
    fleck = sm(.74, .82, fbm(120, 2))
    base = mix(base, col((80, 60, 40)), fleck * .7)
    flute = np.sin(np.arange(N) * 2 * math.pi * 26 / N)[None, :] * np.ones((N, 1))
    stain = sm(.6, .78, fbm(3, 6))
    base = mix(base, col((104, 74, 44)), stain * .45)
    save('v_card', base * (1 + .035 * flute)[..., None], .5 + .08 * flute + .16 * fib + .1 * mott, .88, nstr=2.4)

@tex
def v_matchprint():
    """a matchbox wrapper: blue field, cream band, little lantern. Full tile = one box face."""
    base, fib = paper_base(N, (224, 208, 170))
    im = Image.fromarray((base * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    d.rectangle([40, 40, N - 40, N - 40], fill=(36, 70, 96))
    d.rectangle([84, 84, N - 84, N - 84], outline=(226, 198, 120), width=12)
    d.rectangle([84, 190, N - 84, 330], fill=(228, 214, 180))
    ctext(d, (N / 2, 260), 'LITTLE LANTERN', font('georgiab.ttf', 92), (150, 46, 36))
    ctext(d, (N / 2, 828), 'SAFETY MATCHES', font('georgia.ttf', 72), (228, 214, 180))
    d.polygon([(430, 460), (594, 460), (640, 700), (384, 700)], fill=(232, 172, 68))
    d.rectangle([410, 700, 614, 740], fill=(226, 198, 120)); d.rectangle([450, 420, 574, 460], fill=(226, 198, 120))
    d.arc([430, 350, 594, 470], 180, 360, fill=(226, 198, 120), width=14)
    for i in range(14):
        a = i * math.pi / 7
        d.line([(512 + 190 * math.cos(a), 578 + 150 * math.sin(a)), (512 + 260 * math.cos(a), 578 + 200 * math.sin(a))], fill=(226, 198, 120), width=8)
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.7)), float) / 255
    worn = sm(.56, .7, fbm(8, 6))
    a = mix(a, base * .9, worn * .7) * (.9 + .2 * fib)[..., None]
    save('v_matchprint', a, .5 + .15 * fib - .1 * worn, .7 + .15 * worn, nstr=1.8)

def paint_tin(name, paint, text):
    base, fib = paper_base(N, (200, 196, 186))
    metal = mix(col((150, 146, 138)), col((188, 182, 170)), fbm(30, 4))
    rust = mix(col((118, 62, 28)), col((70, 36, 18)), fbm(40, 4))
    im = Image.new('RGB', (N, N), paint); d = ImageDraw.Draw(im)
    for y in (90, 150, 880, 940):
        d.rectangle([0, y, N, y + 22], fill=(222, 192, 112))
    if text:
        ctext(d, (N / 2, 360), text, font('georgiab.ttf', 170), (240, 226, 186))
        ctext(d, (N / 2, 700), 'IN OIL  -  NET 4 OZ', font('georgia.ttf', 62), (240, 226, 186))
        d.ellipse([330, 450, 700, 610], fill=(196, 204, 208)); d.polygon([(690, 530), (800, 450), (800, 610)], fill=(196, 204, 208))
        d.ellipse([370, 500, 400, 530], fill=paint)
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.7)), float) / 255 * (.85 + .3 * fbm(7, 5))[..., None]
    n1 = fbm(8, 6); chip = sm(.66, .675, n1); edge = sm(.62, .67, n1) - chip
    sc = scratches(260)
    a = mix(a, metal, np.clip(chip + sc * .7, 0, 1))
    r = sm(.62, .75, fbm(6, 6)) * sm(.4, .7, fbm(50, 3))
    a = mix(a, rust, np.clip(r + edge * .8, 0, 1))
    m = np.clip(chip + sc * .7 - r, 0, 1)
    h = .5 - .12 * chip + .06 * edge + .1 * fbm(4) + .1 * r * fbm(90, 2) - .08 * sc
    save(name, a, h, .34 + .4 * r + .1 * (fbm(30) - .5) * 2, metal=m, nstr=2.0)

@tex
def v_tin():
    paint_tin('v_tin', (150, 44, 34), 'SARDINES')

@tex
def v_tinplain():
    paint_tin('v_tinplain', (46, 96, 84), None)

@tex
def v_enamel():
    base = mix(col((226, 214, 180)), col((206, 190, 150)), fbm(4, 5))
    im = Image.fromarray((base * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    for gx in range(3):
        for gy in range(3):
            x = (gx + .5 + (gy % 2) * .5) * N / 3 + rng.uniform(-30, 30); y = (gy + .5) * N / 3 + rng.uniform(-30, 30)
            x %= N
            for k in range(6):
                a = k * math.pi / 3 + gx
                cx, cy = x + 44 * math.cos(a), y + 44 * math.sin(a)
                d.ellipse([cx - 32, cy - 32, cx + 32, cy + 32], fill=(52, 84, 134))
                d.ellipse([cx - 18, cy - 18, cx + 12, cy + 12], fill=(96, 128, 172))
            d.ellipse([x - 24, y - 24, x + 24, y + 24], fill=(208, 162, 66))
            for k in range(3):
                a = k * 2.1 + gy
                d.ellipse([x + 100 * math.cos(a) - 16, y + 100 * math.sin(a) - 38, x + 100 * math.cos(a) + 16, y + 100 * math.sin(a) + 38], fill=(70, 108, 70))
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(1.1)), float) / 255
    d1, d2, _ = cells(16); craze = 1 - sm(0, .02, d2 - d1)
    a = mix(a, col((110, 86, 56)), craze * .45)
    chipn = fbm(9, 6); chip = sm(.74, .75, chipn); rim = sm(.71, .74, chipn) - chip
    a = mix(a, col((34, 30, 30)), chip); a = mix(a, col((120, 70, 40)), rim)
    save('v_enamel', a, .5 - .2 * chip - .03 * craze + .06 * fbm(5), .12 + .5 * chip + .15 * craze + .08 * fbm(20), nstr=1.6)

def cloth(name, c1, c2, mode):
    x = np.arange(N)
    t = 96
    th = np.sin(x * 2 * math.pi * t / N)
    over = ((x[None, :] * t // N) + (x[:, None] * t // N)) % 2
    h = np.where(over == 0, np.abs(np.sin(x * math.pi * t / N))[None, :] * np.ones((N, 1)), np.abs(np.sin(x * math.pi * t / N))[:, None] * np.ones((1, N)))
    h = h * (.8 + .4 * fbm(128, 2))
    if mode == 'gingham':
        s = ((x * 8 // N) % 2).astype(float)
        k = (s[None, :] + s[:, None]) / 2
    elif mode == 'stripe':
        k = (((x * 7 // N) % 2).astype(float))[None, :] * np.ones((N, 1))
    elif mode == 'patch':
        _, _, idv = cells(4)
        k = (idv > .6).astype(float)
    else:
        k = fbm(6, 4) * .5
    base = mix(col(c1), col(c2), k)
    base = base * (.66 + .46 * h)[..., None] * (.9 + .2 * fbm(9, 5))[..., None]
    stain = sm(.62, .8, fbm(4, 6))
    base = mix(base, col((120, 100, 70)), stain * .3)
    save(name, base, .3 + .45 * h + .2 * fbm(5), .9, nstr=2.0)

@tex
def v_linen(): cloth('v_linen', (222, 214, 196), (196, 186, 164), 'plain')
@tex
def v_gingham(): cloth('v_gingham', (222, 214, 196), (164, 46, 40), 'gingham')
@tex
def v_stripe(): cloth('v_stripe', (214, 208, 190), (48, 76, 112), 'stripe')
@tex
def v_wool(): cloth('v_wool', (176, 120, 40), (112, 132, 76), 'patch')

@tex
def v_rubber():
    base = mix(col((160, 30, 26)), col((196, 52, 36)), fbm(4, 5))
    stretch = sm(.45, .7, fbm(3, 4))
    base = mix(base, col((226, 112, 82)), stretch * .35)
    bloom = sm(.55, .8, fbm(10, 5))
    base = mix(base, col((198, 150, 140)), bloom * .22)
    d1, d2, _ = cells(120); pore = sm(.0, .15, d1)
    save('v_rubber', base, .5 + .08 * pore + .2 * fbm(9, 4), .34 + .25 * bloom + .08 * fbm(60), nstr=1.3)

def chitin(name, c1, c2, sheen, rough, pits=90):
    d1, d2, idv = cells(pits)
    pit = 1 - sm(.05, .3, d1)
    mott = sm(.45, .68, fbm(7, 5))
    base = mix(col(c1), col(c2), mott)
    base = mix(base, col(sheen), sm(.6, .85, fbm(3, 5)) * .45)
    base = base * (1 - .35 * pit)[..., None] * (.9 + .2 * idv)[..., None]
    dusty = sm(.62, .8, fbm(12, 5))
    base = mix(base, col((150, 134, 108)), dusty * .28)
    save(name, base, .55 - .25 * pit + .18 * fbm(6, 5), rough + .3 * dusty + .12 * pit, nstr=2.0)

@tex
def v_louse(): chitin('v_louse', (38, 40, 44), (78, 76, 74), (92, 76, 58), .34)
@tex
def v_shield(): chitin('v_shield', (38, 70, 34), (104, 88, 34), (26, 92, 78), .24, 60)
@tex
def v_spring(): chitin('v_spring', (108, 92, 128), (158, 128, 134), (80, 92, 140), .42, 140)
@tex
def v_limb(): chitin('v_limb', (30, 24, 20), (70, 52, 36), (96, 70, 40), .3, 120)

@tex
def v_leaf():
    d1, d2, idv = cells(22); vein = 1 - sm(0, .07, d2 - d1)
    y = np.arange(N) / N
    X, Y = np.meshgrid(y, y)
    mid = 1 - sm(.004, .018, np.abs(Y - .5 + .02 * np.sin(X * 12.56)))
    side = 1 - sm(.02, .09, np.abs(((X * 9 - np.abs(Y - .5) * 6) % 1) - .5))
    base = mix(col((62, 84, 30)), col((120, 104, 36)), fbm(4, 6))
    base = mix(base, col((122, 72, 26)), sm(.58, .75, fbm(5, 6)))
    base = mix(base, col((176, 164, 92)), np.clip(vein * .35 + mid * .9 + side * .4, 0, 1))
    spot = sm(.76, .82, fbm(26, 3))
    base = mix(base, col((50, 30, 16)), spot)
    save('v_leaf', base * (.85 + .3 * idv)[..., None], .4 + .25 * mid + .15 * side + .12 * vein + .15 * fbm(10), .5 + .25 * spot, nstr=2.4)

@tex
def v_sugar():
    d1, d2, idv = cells(46); e1, e2, id2 = cells(110)
    base = mix(col((214, 208, 196)), col((248, 244, 234)), idv)
    base = mix(base, col((255, 252, 244)), (id2 > .82).astype(float))
    h = .3 + .5 * idv * sm(0, .3, d2 - d1) + .2 * id2
    save('v_sugar', base, h, .18 + .6 * idv, nstr=3.0)

@tex
def v_bone():
    y = np.arange(N) / N
    X, Y = np.meshgrid(y, y)
    grain = np.sin((Y * 40 + fbm(3, 5) * 9) * 2 * math.pi)
    base = mix(col((216, 198, 152)), col((190, 160, 108)), sm(.3, 1, grain) * .5 + .5 * sm(.5, .75, fbm(5, 6)))
    crack = 1 - sm(0, .012, np.abs(fbm(5, 5) - .5))
    base = mix(base, col((110, 80, 48)), crack * .5)
    save('v_bone', base, .5 + .05 * grain - .1 * crack + .08 * fbm(30), .34 + .25 * sm(.4, .8, fbm(6, 4)), nstr=1.4)

@tex
def v_ricepaper():
    base = mix(col((230, 220, 194)), col((208, 190, 154)), fbm(5, 6))
    fib = scratches(2600, (10, 60))
    base = mix(base, col((150, 126, 92)), fib * .35)
    petal = sm(.79, .84, fbm(18, 3))
    base = mix(base, col((172, 70, 60)), petal * .8)
    save('v_ricepaper', base, .4 + .3 * fib + .25 * fbm(8, 5), .82, nstr=1.8)

@tex
def v_dial():
    """clock face, whole tile = dial"""
    base, fib = paper_base(N, (234, 224, 196))
    im = Image.fromarray((base * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    c = N / 2
    d.ellipse([30, 30, N - 30, N - 30], outline=(40, 30, 24), width=10)
    d.ellipse([80, 80, N - 80, N - 80], outline=(40, 30, 24), width=4)
    for i in range(60):
        a = i * math.pi / 30
        r0 = 432 if i % 5 else 408
        d.line([(c + r0 * math.sin(a), c - r0 * math.cos(a)), (c + 460 * math.sin(a), c - 460 * math.cos(a))], fill=(40, 30, 24), width=5 if i % 5 else 14)
    for i, t in enumerate(['XII', 'I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI']):
        a = i * math.pi / 6
        ctext(d, (c + 340 * math.sin(a), c - 340 * math.cos(a)), t, font('timesbd.ttf', 84), (38, 28, 22))
    ctext(d, (c, c + 150), 'thimble row', font('georgiai.ttf', 52), (96, 60, 40))
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.7)), float) / 255
    a = mix(a, col((150, 112, 64)), sm(.55, .8, fbm(4, 6)) * .35)
    save('v_dial', a, .5 + .1 * fib, .45, nstr=1.0)

@tex
def v_zip():
    """zip fastener seen from above: two tapes and interlocking teeth; u repeats, v is across"""
    n = N
    y = np.arange(n) / n
    X, Y = np.meshgrid(y, y)
    tape = (np.sin(X * 2 * math.pi * 80) * np.sin(Y * 2 * math.pi * 80)) * .5 + .5
    base = mix(col((52, 40, 34)), col((84, 64, 48)), tape * .6 + .4 * fbm(9, 4))
    k = 10
    top = (((X * k) % 1) < .56) & (Y > .36) & (Y < .57)
    bot = ((((X * k) + .5) % 1) < .56) & (Y > .43) & (Y < .64)
    tooth = gaussian_filter((top | bot).astype(float), 3, mode='wrap')
    brass = mix(col((150, 112, 50)), col((214, 176, 96)), fbm(14, 5))
    tarn = sm(.55, .75, fbm(7, 6))
    brass = mix(brass, col((74, 62, 34)), tarn * .7)
    base = mix(base, brass, sm(.35, .7, tooth))
    stitch = (((X * 40) % 1) < .6) & ((np.abs(Y - .16) < .012) | (np.abs(Y - .84) < .012))
    base = mix(base, col((170, 140, 100)), gaussian_filter(stitch.astype(float), 1.5))
    m = sm(.35, .7, tooth) * (1 - tarn * .5)
    save('v_zip', base, .3 + .15 * tape * (1 - tooth) + .6 * tooth, .6 - .35 * m, metal=m, nstr=3.0)

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for name in (sys.argv[1:] or TEX):
        rng = np.random.default_rng(zlib.crc32(name.encode()))
        TEX[name]()
