"""Paint the atlas texture sets for the close-up props (system Python, numpy + PIL).
python Tools/art/props/textures.py [seedpacket cork bookcloth matchbox salt]
Writes Art/Textures/<slot>/<slot>_{BC,N,ORM,H}.png (2048, DirectX normals) and <slot>.json."""
import json, math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(__file__))
import layout as L

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
S = L.SIZE
F32 = np.float32


def noise(cell, seed, w=S, h=S):
    r = np.random.default_rng(seed)
    g = r.random((max(2, int(h / cell) + 2), max(2, int(w / cell) + 2))).astype(F32)
    im = Image.fromarray(g, 'F').resize((int(g.shape[1] * cell) + 1, int(g.shape[0] * cell) + 1), Image.BICUBIC)
    return np.asarray(im, F32)[:h, :w]


def fbm(cell, seed, octs=4, w=S, h=S):
    a, t, amp = np.zeros((h, w), F32), 0.0, 1.0
    for o in range(octs):
        a += amp * noise(max(1.0, cell / 2 ** o), seed + o * 17, w, h)
        t += amp
        amp *= 0.55
    return a / t


def sm(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blur(a, r):
    r = int(r)
    for ax in (0, 1):
        p = np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(2)], mode='edge')
        c = np.cumsum(p, axis=ax, dtype=np.float64)
        n = a.shape[ax]
        a = ((np.take(c, range(2 * r + 1, 2 * r + 1 + n), axis=ax) - np.take(c, range(0, n), axis=ax)) / (2 * r + 1)).astype(F32)
    return a


class Canvas:
    """Antialiased coverage mask: draw at 2x, read back at 1x."""

    def __init__(self):
        self.im = Image.new('L', (S * 2, S * 2), 0)
        self.d = ImageDraw.Draw(self.im)

    def line(self, pts, w=2.0, v=255):
        p = [(float(x) * 2, float(y) * 2) for x, y in pts]
        self.d.line(p, fill=v, width=max(1, int(round(w * 2))), joint='curve')

    def poly(self, pts, v=255):
        self.d.polygon([(float(x) * 2, float(y) * 2) for x, y in pts], fill=v)

    def disc(self, x, y, rx, ry=None, v=255):
        ry = rx if ry is None else ry
        self.d.ellipse([(x - rx) * 2, (y - ry) * 2, (x + rx) * 2, (y + ry) * 2], fill=v)

    def text(self, x, y, s, size, face='georgia.ttf', track=0.0, v=255, maxw=None, stroke=0):
        while True:
            f = None
            _MAC = {'georgiab.ttf': 'Georgia Bold.ttf', 'georgiai.ttf': 'Georgia Italic.ttf', 'georgia.ttf': 'Georgia.ttf'}
            for _d in ('C:/Windows/Fonts/', '/System/Library/Fonts/Supplemental/', '/Library/Fonts/'):
                for _n in (face, _MAC.get(face, face)):
                    try: f = ImageFont.truetype(_d + _n, int(size * 2)); break
                    except OSError: pass
                if f is not None: break
            if f is None: raise OSError('font not found: ' + face)
            widths = [f.getlength(c) + track * 2 for c in s]
            total = sum(widths) - track * 2
            if maxw is None or total <= maxw * 2:
                break
            size *= 0.96
        cx = x * 2 - total / 2
        for c, wd in zip(s, widths):
            self.d.text((cx, y * 2), c, font=f, fill=v, anchor='lm', stroke_width=int(stroke * 2), stroke_fill=v)
            cx += wd

    def get(self):
        return np.asarray(self.im.resize((S, S), Image.LANCZOS), F32) / 255.0


def over(bc, mask, col, a=1.0):
    m = (mask * a)[..., None]
    return bc * (1 - m) + np.array(col, F32) / 255.0 * m


def save(slot, bc, height, rough, metal=None, ppm=400.0, extra=None):
    """height in metres; ppm = pixels per metre (scalar or array)."""
    d = f'{ROOT}/Art/Textures/{slot}'
    os.makedirs(d, exist_ok=True)
    u8 = lambda a: (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)
    Image.fromarray(u8(bc), 'RGB').save(f'{d}/{slot}_BC.png', compress_level=4)
    dx = np.gradient(height, axis=1) * ppm
    dy = np.gradient(height, axis=0) * ppm
    n = np.stack([-dx, -dy, np.ones_like(dx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    Image.fromarray(u8(n * 0.5 + 0.5), 'RGB').save(f'{d}/{slot}_N.png', compress_level=4)
    ao = np.clip(1 - np.maximum(blur(height, 6) - height, 0) * ppm * 0.22, 0.25, 1)
    metal = np.zeros_like(rough) if metal is None else metal
    Image.fromarray(u8(np.stack([ao, rough, metal], -1)), 'RGB').save(f'{d}/{slot}_ORM.png', compress_level=4)
    lo, hi = float(height.min()), float(height.max())
    h16 = ((height - lo) / max(hi - lo, 1e-6) * 65535).astype(np.uint16)
    Image.fromarray(h16).save(f'{d}/{slot}_H.png', compress_level=4)
    meta = {'name': slot, 'atlas': True, 'uv': 'UV0 atlas, 0..1, no tiling', 'size': S, 'normal': 'DirectX',
            'relief_cm': round((hi - lo) * 100, 2)}
    meta.update(extra or {})
    json.dump(meta, open(f'{d}/{slot}.json', 'w'), indent=1)
    print('TEX', slot, 'ok')


def curve(p0, p1, p2, p3, n=60):
    t = np.linspace(0, 1, n)[:, None]
    p0, p1, p2, p3 = (np.array(p, float) for p in (p0, p1, p2, p3))
    return (1 - t) ** 3 * p0 + 3 * (1 - t) ** 2 * t * p1 + 3 * (1 - t) * t * t * p2 + t ** 3 * p3


# ---------------------------------------------------------------- seed packets
class Art:
    def __init__(self):
        self.ink, self.wash = Canvas(), {}

    def w(self, name):
        return self.wash.setdefault(name, Canvas())


def leaf(a, base, ang, ln, wd, rng):
    """Heart-shaped leaf with veins and engraver's hatching."""
    c, s = math.cos(ang), math.sin(ang)
    R = lambda x, y: (base[0] + x * c - y * s, base[1] + x * s + y * c)
    t = np.linspace(0, 1, 60)
    half = wd * np.sin(math.pi * np.clip(t * 0.93 + 0.07, 0, 1)) ** 0.75 * (1 - t ** 3 * 0.55)
    x = t * ln - 0.14 * ln * np.exp(-t * 9)
    up = [R(xx, h) for xx, h in zip(x, half)]
    dn = [R(xx, -h) for xx, h in zip(x, half)]
    outline = up + [R(ln * 1.07, 0)] + dn[::-1] + [R(0.04 * ln, 0)]
    a.ink.poly(outline, 0)
    for k in a.wash:
        a.wash[k].poly(outline, 0)
    a.w('leaf').poly(outline)
    a.ink.line(outline + [outline[0]], 3.2)
    a.ink.line([R(0.02 * ln, 0), R(ln * 1.02, 0)], 3.0)
    for k in range(6):
        u = 0.1 + 0.13 * k
        for sd in (1, -1):
            h = float(np.interp(u + 0.2, t, half)) * 0.9
            a.ink.line(curve(R(u * ln, 0), R((u + 0.08) * ln, sd * h * 0.45), R((u + 0.14) * ln, sd * h * 0.75), R((u + 0.2) * ln, sd * h), 20), 1.8)
    for k in range(70):
        u = rng.uniform(0.05, 0.9)
        h = float(np.interp(u, t, half))
        v0 = rng.uniform(0.08, 0.55) * h
        a.ink.line([R(u * ln, -v0), R((u + 0.06) * ln, -v0 - 0.3 * h)], 1.2, 210)


def bloom(a, cx, cy, R, rng, rot=0.0):
    """Open moonflower seen face on: five shallow lobes, star ribs, radiating hatching."""
    th = np.linspace(0, math.tau, 240)
    rr = R * (1 + 0.07 * np.cos(5 * (th - rot)) + 0.018 * np.sin(17 * th) + 0.012 * np.sin(31 * th + 1))
    out = np.stack([cx + rr * np.cos(th), cy + rr * np.sin(th) * 0.96], 1)
    a.ink.poly(out, 0)
    for k in a.wash:
        a.wash[k].poly(out, 0)
    a.w('petal').poly(out)
    a.ink.line(np.r_[out, out[:1]], 3.6)
    for i in range(5):
        g = rot + i * math.tau / 5
        for d in (-0.09, 0.09):
            a.ink.line(curve((cx, cy), (cx + 0.35 * R * math.cos(g + d * 2.4), cy + 0.35 * R * math.sin(g + d * 2.4)),
                             (cx + 0.7 * R * math.cos(g + d), cy + 0.7 * R * math.sin(g + d)),
                             (cx + 1.05 * R * math.cos(g), cy + 1.0 * R * math.sin(g))), 2.2)
        a.w('rib').poly([(cx, cy), (cx + R * math.cos(g - 0.11), cy + R * math.sin(g - 0.11)),
                         (cx + 1.06 * R * math.cos(g), cy + 1.02 * R * math.sin(g)),
                         (cx + R * math.cos(g + 0.11), cy + R * math.sin(g + 0.11))])
    for k in range(260):
        g = rng.uniform(0, math.tau)
        r0 = rng.uniform(0.1, 0.55) * R
        r1 = r0 + rng.uniform(0.07, 0.3) * R
        a.ink.line([(cx + r0 * math.cos(g), cy + r0 * math.sin(g)), (cx + r1 * math.cos(g + 0.02), cy + r1 * math.sin(g + 0.02))], 1.1, 190)
    a.w('throat').disc(cx, cy, R * 0.2)
    a.ink.disc(cx, cy, R * 0.075, v=190)
    for i in range(5):
        g = rot + 0.6 + i * 1.23
        e = (cx + R * 0.24 * math.cos(g), cy + R * 0.24 * math.sin(g))
        a.ink.line([(cx, cy), e], 2.0)
        a.ink.disc(*e, 8, 5)


def bud(a, base, tip, w):
    """Furled spiral bud."""
    b, t = np.array(base, float), np.array(tip, float)
    ax = t - b
    n = np.array((-ax[1], ax[0])) / np.linalg.norm(ax)
    u = np.linspace(0, 1, 40)
    prof = w * np.sin(math.pi * np.clip(u * 0.9 + 0.04, 0, 1)) ** 0.9
    left = [b + ax * q + n * p for q, p in zip(u, prof)]
    right = [b + ax * q - n * p for q, p in zip(u, prof)]
    out = left + right[::-1]
    a.ink.poly(out, 0)
    a.w('petal').poly(out)
    a.ink.line(out + [out[0]], 3.0)
    for k in range(6):
        s = 0.1 + 0.13 * k
        a.ink.line(curve(b + ax * s - n * np.interp(s, u, prof), b + ax * (s + 0.08), b + ax * (s + 0.2),
                         b + ax * min(1, s + 0.3) + n * np.interp(min(1, s + 0.3), u, prof), 24), 2.0)
    for sd in (1, -1):
        a.w('leaf').poly([b - ax * 0.02, b + ax * 0.34 + n * sd * w * 0.9, b + ax * 0.12])
        a.ink.line([b, b + ax * 0.34 + n * sd * w * 0.9, b + ax * 0.12], 2.4)


def moon_art(rng):
    a = Art()
    sky = a.w('sky')
    sky.disc(720, 990, 505, 545)
    a.ink.d.ellipse([(720 - 505) * 2, (990 - 545) * 2, (720 + 505) * 2, (990 + 545) * 2], outline=255, width=8)
    for k in range(120):
        y = 450 + k * 9.2
        half = 505 * math.sqrt(max(0, 1 - ((y - 990) / 545) ** 2))
        a.ink.line([(720 - half + 4, y), (720 + half - 4, y + rng.uniform(-1, 1))], 1.0, int(70 + 60 * (k < 55)))
    a.w('moon').disc(1010, 640, 82)
    a.w('sky').disc(975, 615, 74)
    a.ink.disc(975, 615, 74, v=0)
    for _ in range(46):
        x, y = rng.uniform(280, 1160), rng.uniform(470, 900)
        a.w('moon').disc(x, y, rng.uniform(2, 5))
    vine = curve((330, 1560), (260, 1150), (660, 1360), (640, 1000), 80)
    v2 = curve((420, 1380), (820, 1500), (1000, 1200), (1130, 790), 80)
    for v in (vine, v2):
        a.w('stem').line(v, 17)
        a.ink.line(v + (-8, 0), 2.6)
        a.ink.line(v + (8, 2), 2.6)
    for (x, y, sgn) in ((300, 900, 1), (1140, 800, -1), (900, 1470, 1)):
        t = np.linspace(0, 1, 120)
        g = 8.5 * t
        a.ink.line(np.stack([x + sgn * 70 * (1 - t) * np.cos(g), y - 70 * (1 - t) * np.sin(g) + 40 * t], 1), 3.0)
    leaf(a, (470, 1300), math.radians(196), 205, 112, rng)
    leaf(a, (640, 1390), math.radians(72), 185, 104, rng)
    leaf(a, (900, 1300), math.radians(22), 225, 118, rng)
    leaf(a, (520, 830), math.radians(214), 165, 90, rng)
    bud(a, (420, 905), (330, 640), 52)
    bud(a, (1060, 990), (1185, 790), 36)
    bloom(a, 700, 930, 300, rng, -1.45)
    bloom(a, 955, 1265, 152, rng, 0.3)
    return a


def frond(a, base, ctrl1, ctrl2, tip, wmax, rng, sori=True):
    mid = curve(base, ctrl1, ctrl2, tip, 120)
    d = np.gradient(mid, axis=0)
    n = np.stack([-d[:, 1], d[:, 0]], 1)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    u = np.linspace(0, 1, 120)
    w = wmax * np.clip(np.sin(math.pi * np.clip(u * 0.9 + 0.02, 0, 1)), 0, 1) ** 0.45 * sm(0.04, 0.2, u) * (1 - 0.35 * u ** 4)
    wav = 1 + 0.09 * np.sin(u * 55 + rng.uniform(0, 6)) * sm(0.15, 0.4, u)
    left = mid + n * (w * wav)[:, None]
    right = mid - n * (w * (2 - wav))[:, None]
    out = np.r_[left, mid[-1:] + d[-1] * 3, right[::-1]]
    a.ink.poly(out, 0)
    for k in a.wash:
        a.wash[k].poly(out, 0)
    a.w('leaf').poly(out)
    a.ink.line(np.r_[out, out[:1]], 3.2)
    a.ink.line(mid, 4.0)
    for i in range(8, 114, 3):
        for side, sgn in ((left, 1), (right, -1)):
            j = min(119, i + 7)
            a.ink.line([mid[i] + n[i] * sgn * 3, side[j] * 0.93 + mid[j] * 0.07], 1.2, 170)
    if sori:
        for i in range(46, 100, 8):
            for side in (left, right):
                j = min(119, i + 9)
                p, q = mid[i] * 0.7 + side[i] * 0.3, mid[j] * 0.3 + side[j] * 0.7
                a.w('sorus').line([p, q], 11)
                a.ink.line([p, q], 2.0, 200)


def fern_art(rng):
    a = Art()
    a.w('ground').disc(720, 990, 505, 545)
    a.ink.d.ellipse([(720 - 505) * 2, (990 - 545) * 2, (720 + 505) * 2, (990 + 545) * 2], outline=255, width=8)
    for k in range(90):
        y = 1180 + k * 3.9
        half = 505 * math.sqrt(max(0, 1 - ((y - 990) / 545) ** 2))
        x = 720 - half + 8
        while x < 720 + half - 40:
            ln = rng.uniform(14, 46)
            a.ink.line([(x, y + rng.uniform(-3, 3)), (x + ln, y + rng.uniform(-3, 3))], 1.1, int(60 + 120 * k / 90))
            x += ln + rng.uniform(8, 40)
    base = (700, 1400)
    frond(a, base, (560, 1150), (250, 1050), (265, 800), 62, rng)
    frond(a, base, (850, 1180), (1130, 1080), (1180, 840), 62, rng)
    frond(a, base, (640, 1100), (420, 800), (455, 545), 78, rng)
    frond(a, base, (790, 1080), (920, 850), (975, 575), 76, rng)
    frond(a, base, (700, 1100), (660, 760), (735, 470), 92, rng)
    t = np.linspace(0, 1, 160)
    g = -0.6 + 9 * t
    cur = np.stack([800 + 74 * (1 - 0.8 * t) * np.cos(g), 1170 + 74 * (1 - 0.8 * t) * np.sin(g)], 1)
    stalk = curve((700, 1400), (800, 1360), (880, 1290), cur[0], 40)
    for p in (stalk, cur):
        a.w('leaf').line(p, 30)
        a.ink.line(p, 4)
    for x, y, rx, ry in ((560, 1430, 130, 55), (760, 1455, 150, 48), (900, 1420, 100, 45)):
        a.w('stone').disc(x, y, rx, ry)
        a.ink.d.arc([(x - rx) * 2, (y - ry) * 2, (x + rx) * 2, (y + ry) * 2], 180, 360, fill=255, width=6)
        for k in range(40):
            px = x + rng.uniform(-rx, rx) * 0.85
            py = y + rng.uniform(-ry, ry) * 0.6
            a.ink.line([(px, py), (px + 9, py - 5)], 1.4, 200)
    for k in range(26):
        x = 700 + rng.uniform(-60, 60)
        a.ink.line(curve((x, 1405), (x + rng.uniform(-30, 30), 1450), (x + rng.uniform(-60, 60), 1470), (x + rng.uniform(-90, 90), 1495), 16), 1.6)
    return a


def frame(ink):
    for inset, w in ((52, 10), (74, 3), (112, 3)):
        x0, y0, x1, y1 = inset, inset, 1440 - inset, 1980 - inset
        ink.line([(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)], w)
    for x in np.arange(120, 1330, 34):
        ink.disc(x, 93, 7)
        ink.disc(x, 1887, 7)
        ink.line([(x + 9, 93), (x + 25, 93)], 2.5)
        ink.line([(x + 9, 1887), (x + 25, 1887)], 2.5)
    for y in np.arange(136, 1860, 34):
        ink.disc(93, y, 7)
        ink.disc(1347, y, 7)
    t = np.linspace(0, 1, 90)
    for cx, cy, sx, sy in ((130, 130, 1, 1), (1310, 130, -1, 1), (130, 1850, 1, -1), (1310, 1850, -1, -1)):
        for swap in (False, True):
            px = 150 * t - 10 * t
            py = 30 + 34 * np.sin(t * 7.0) * (1 - t)
            if swap:
                px, py = py, px
            ink.line(np.stack([cx + sx * px, cy + sy * py], 1), 3.2)
        ink.disc(cx + sx * 30, cy + sy * 30, 13)


def packet(slot, seed, title, latin, art_fn, lines, washes):
    rng = np.random.default_rng(seed)
    a = art_fn(rng)
    ink = a.ink
    frame(ink)
    ink.text(720, 208, 'THISTLEDOWN & VANE\'S', 46, 'georgia.ttf', 8)
    ink.text(720, 305, title, 138, 'georgiab.ttf', 4, maxw=1150)
    ink.text(720, 405, latin, 52, 'georgiai.ttf', 2)
    ink.line([(330, 448), (1110, 448)], 3)
    ink.text(720, 1615, lines[0], 62, 'georgiab.ttf', 5, maxw=1120)
    ink.text(720, 1698, lines[1], 44, 'georgiai.ttf', 1, maxw=1120)
    ink.text(720, 1765, 'SEEDSMEN  \u00b7  AMBRELFORD', 40, 'georgia.ttf', 6)
    ink.disc(1210, 1545, 68, v=0)
    ink.d.ellipse([(1142) * 2, 1477 * 2, 1278 * 2, 1613 * 2], outline=255, width=8)
    ink.text(1210, 1545, '3d.', 62, 'georgiab.ttf')
    # back of the packet
    bx = (1456 + 2048) // 2
    ink.text(bx, 80, title, 46, 'georgiab.ttf', 2, maxw=540)
    for i, s in enumerate(('Sow thinly in pots of sifted', 'loam, a finger deep, and set', 'them by the warm end of the', 'house. Keep just moist. When',
                           'the third leaf shows, prick', 'out singly and give the young', 'plants something to climb',
                           'or a cool wall to rest on.', '', 'Each packet counted by hand.', 'Lot No. 27  \u00b7  Keep dry.')):
        ink.text(bx, 165 + i * 45, s, 34, 'georgia.ttf', 0, maxw=545)
    ink.line([(1490, 125), (2010, 125)], 3)
    ink.line([(1490, 680), (2010, 680)], 3)

    n1, n2, n3 = fbm(260, seed + 1), fbm(48, seed + 2), fbm(5, seed + 3)
    fib = noise(2.2, seed + 4)
    bc = np.empty((S, S, 3), F32)
    bc[:] = np.array((216, 196, 152), F32) / 255
    bc *= (0.9 + 0.2 * n1 + 0.08 * (n2 - 0.5) + 0.10 * (n3 - 0.5))[..., None]
    bc = over(bc, sm(0.72, 0.9, fib), (250, 240, 210), 0.35)
    bc = over(bc, sm(0.25, 0.1, fib), (130, 105, 70), 0.3)
    wn = 0.62 + 0.55 * fbm(70, seed + 5)
    for name, col, al in washes:
        if name in a.wash:
            m = np.roll(a.wash[name].get(), (5, -4), (0, 1))
            bc = over(bc, np.clip(m * wn, 0, 1), col, al)
    m_ink = ink.get()
    fade = np.clip(0.93 - 0.55 * sm(0.52, 0.8, fbm(120, seed + 6)) - 0.5 * sm(0.62, 0.85, noise(3, seed + 7)), 0.15, 1)
    bc = over(bc, m_ink * fade, (58, 40, 30), 0.95)

    Y, X = np.mgrid[0:S, 0:S].astype(F32)
    # water stain: warped blot with a dark tide line
    wob = fbm(150, seed + 8) - 0.5
    d = np.hypot((X - 260) / 420, (Y - 1700) / 360) + wob * 0.55
    bc *= (1 - 0.13 * sm(1.0, 0.9, d))[..., None]
    bc = over(bc, np.exp(-((d - 0.97) / 0.028) ** 2), (122, 86, 48), 0.55)
    # foxing
    fox = Canvas()
    for _ in range(420):
        x, y = rng.uniform(0, 2048), rng.uniform(0, 1980)
        r = rng.gamma(1.6, 3.2)
        fox.disc(x, y, r, r * rng.uniform(0.6, 1.2), int(rng.uniform(80, 255)))
    fm = blur(fox.get(), 2) * sm(0.3, 0.75, fbm(14, seed + 9)) * 1.5
    bc = over(bc, np.clip(fm, 0, 1), (140, 84, 40), 0.75)

    # creases, crimp, seed bumps (shared with the mesh)
    bumps, creases = L.packet_data(seed)
    height = (fbm(3, seed + 10, 3) * 0.006 + n3 * 0.004).astype(F32)
    px = lambda x, z: (((x + 2) / 4) * 1440, (1 - z / 5.5) * 1980)
    cr = Canvas()
    for x0, z0, x1, z1 in creases:
        p0, p1 = np.array(px(x0, z0)), np.array(px(x1, z1))
        pts = [p0 + (p1 - p0) * t + rng.normal(0, 3, 2) for t in np.linspace(0, 1, 40)]
        cr.line(pts, 4)
    cm = cr.get()
    broken = sm(0.34, 0.68, fbm(9, seed + 11))
    soft = blur(cm, 7)
    bc *= (1 - 0.22 * np.clip(np.roll(soft, 7, 0) * 2 - cm, 0, 1))[..., None]
    bc = over(bc, np.clip(blur(cm, 1) * broken * 1.3, 0, 1), (240, 230, 204), 0.6)
    height -= soft * 0.014
    wear = np.zeros((S, S), F32)
    for x, z, h, r in bumps:
        cx, cy = px(x, z)
        rp = int(r * 360) + 3
        x0, x1, y0, y1 = max(0, int(cx) - rp), min(1440, int(cx) + rp), max(0, int(cy) - rp), min(1980, int(cy) + rp)
        q = np.hypot((X[y0:y1, x0:x1] - cx) / (r * 360), (Y[y0:y1, x0:x1] - cy) / (r * 360))
        wear[y0:y1, x0:x1] = np.maximum(wear[y0:y1, x0:x1], np.clip(1 - q / 0.75, 0, 1) * min(1, h * 6))
    wm = np.clip(wear * sm(0.3, 0.8, fbm(3, seed + 12, 3)) * 1.1, 0, 1)
    bc = over(bc, wm, (232, 220, 192), 0.3)
    # rubbed, grubby edges
    edge = np.minimum(np.minimum(X, 1440 - X), np.minimum(Y, 1980 - Y))
    edge = np.where((X < 1440) & (Y < 1980), edge, 999)
    bc = over(bc, sm(70, 8, edge + (n2 - 0.5) * 70), (146, 116, 74), 0.45)
    bc = over(bc, sm(16, 2, edge + (noise(6, seed + 13) - 0.5) * 30), (246, 238, 216), 0.7)
    height += m_ink * 0.0015
    rough = 0.82 + 0.12 * (n2 - 0.5) - 0.07 * m_ink
    save(slot, np.clip(bc, 0, 1), height, rough, ppm=360.0)


def seedpacket():
    packet('seedpacket', 7, 'MOONFLOWER', 'Ipomoea alba  \u00b7  the night-blooming climber', moon_art,
           ('OPENS AT DUSK', 'Half-hardy annual. Sow under glass in April.'),
           [('sky', (52, 70, 108), 0.88), ('moon', (238, 222, 160), 0.95), ('stem', (104, 118, 62), 0.85), ('leaf', (92, 116, 64), 0.85),
            ('petal', (242, 237, 220), 0.96), ('rib', (196, 208, 156), 0.55), ('throat', (188, 186, 92), 0.7)])
    packet('seedpacketb', 19, 'HART\'S-TONGUE FERN', 'Asplenium scolopendrium', fern_art,
           ('FOR SHADED WALLS', 'Hardy evergreen. Sow spores on damp brick.'),
           [('ground', (206, 178, 112), 0.5), ('stone', (128, 118, 100), 0.75), ('leaf', (78, 118, 52), 0.88), ('sorus', (146, 80, 32), 0.85)])


# ---------------------------------------------------------------- cork
def cork():
    side, top_pits, bot_pits = L.cork_data()
    rng = np.random.default_rng(42)
    n1, n2, n3, n4 = fbm(130, 51), fbm(26, 52), fbm(6, 53), noise(2.4, 54)
    bc = np.empty((S, S, 3), F32)
    bc[:] = np.array((194, 152, 104), F32) / 255
    bc *= (0.86 + 0.36 * n1 + 0.22 * (n2 - 0.5) + 0.2 * (n3 - 0.5))[..., None]
    # granular cells
    gran = sm(0.55, 0.75, noise(9, 55))
    bc = over(bc, gran, (212, 172, 122), 0.45)
    bc = over(bc, sm(0.32, 0.18, noise(7, 56)), (112, 74, 44), 0.55)
    bc = over(bc, sm(0.78, 0.9, n4), (92, 60, 36), 0.6)
    height = (n2 * 0.012 + n3 * 0.007 + gran * 0.004).astype(F32)
    dark = Canvas()
    fine = Canvas()

    def blot(c, x, y, rx, ry, ang, v):
        th = np.linspace(0, math.tau, 22)
        k = 1 + 0.45 * rng.uniform(-1, 1, 22)
        k[-1] = k[0]
        ex, ey = rx * np.cos(th) * k, ry * np.sin(th) * k
        c.poly(np.stack([x + ex * math.cos(ang) - ey * math.sin(ang), y + ex * math.sin(ang) + ey * math.cos(ang)], 1), v)

    x0, y0, x1, y1 = L.CORK['side']
    for th, z, hl, hh, dp in side:
        px, py = th * 2048, y1 - z / 1.3 * (y1 - y0)
        v = int(120 + 135 * min(1, dp / 0.016))
        for off in (-2048, 0, 2048):
            blot(dark, px + off, py, hl * 2048 * 1.05, hh / 1.3 * 860 * 1.1, rng.uniform(-0.08, 0.08), v)
    for key, pits in (('top', top_pits), ('bottom', bot_pits)):
        rx0, ry0, rx1, ry1 = L.CORK[key]
        cx, cy, k = (rx0 + rx1) / 2, (ry0 + ry1) / 2, (rx1 - rx0) / 1.04
        for x, y, rx, ry, ang, dp in pits:
            blot(dark, cx + x * k, cy - y * k, rx * k, ry * k, -ang, min(255, int(140 + 115 * dp / 0.012)))
    for _ in range(2600):
        x, y = rng.uniform(0, 2048), rng.uniform(0, 1780)
        ln = rng.uniform(3, 20)
        a = rng.normal(0, 0.25)
        fine.line([(x, y), (x + ln * math.cos(a), y + ln * math.sin(a))], rng.uniform(1, 2.6), int(rng.uniform(70, 200)))
    dm, fm = dark.get(), fine.get()
    rag = np.clip(dm * (0.55 + 0.9 * fbm(5, 57)), 0, 1)
    bc = over(bc, np.clip(blur(dm, 5) * 1.3, 0, 1), (128, 82, 46), 0.45)
    bc = over(bc, rag, (72, 44, 26), 0.85)
    bc = over(bc, fm, (100, 62, 34), 0.6)
    height -= blur(rag, 2) * 0.022 + fm * 0.004
    rough = 0.86 + 0.1 * (n3 - 0.5)
    # wine: bottom face and the lower part of the side, with a ragged tide line and capillary streaks
    Y, X = np.mgrid[0:S, 0:S].astype(F32)
    z = (y1 - Y) / (y1 - y0) * 1.3
    streak = noise(1.0, 58, 2048, 1)[0]
    streak = blur(np.tile(noise(14, 59, 2048, 2)[0], (2, 1)), 2)[0]
    line = 0.3 + (fbm(90, 60) - 0.5) * 0.16 + (streak[None, :] - 0.5) * 0.14
    wine = np.where(Y < y1 + 8, sm(line + 0.012, line - 0.03, z), 0.0)
    rx0, ry0, rx1, ry1 = L.CORK['bottom']
    d = np.hypot(X - (rx0 + rx1) / 2, Y - (ry0 + ry1) / 2)
    wine = np.maximum(wine, sm(460, 440, d))
    var = 0.7 + 0.6 * fbm(60, 61)
    tint = np.array((116, 30, 48), F32) / 255
    w = np.clip(wine * var * 0.86, 0, 0.95)[..., None]
    bc = bc * (1 - w) + (bc * 0.35 + tint * 0.65) * w
    tide = np.where(Y < y1, np.exp(-((z - line) / 0.011) ** 2), 0)
    bc = over(bc, tide, (66, 14, 30), 0.7)
    ring = np.exp(-((d - 300 - (n2 - 0.5) * 60) / 9) ** 2) * (d < 460)
    bc = over(bc, ring, (60, 10, 26), 0.6)
    rough = rough - 0.14 * np.clip(wine, 0, 1)
    # corkscrew bore: torn, darker, spiral scoring
    hx0, hy0, hx1, hy1 = L.CORK['hole']
    hole = (Y >= hy0) & (Y < hy1)
    spiral = np.sin((X / 2048 * 2 + (Y - hy0) / 70) * math.tau)
    bc = np.where(hole[..., None], bc * (0.55 + 0.12 * spiral + 0.3 * (n3 - 0.5))[..., None], bc)
    height += np.where(hole, spiral * 0.006, 0)
    save('cork', np.clip(bc, 0, 1), height, rough, ppm=640.0)


# ---------------------------------------------------------------- book
def bookcloth():
    rng = np.random.default_rng(61)
    Y, X = np.mgrid[0:S, 0:S].astype(F32)
    n1, n2, n3 = fbm(210, 62), fbm(34, 63), fbm(5, 64)
    wx = 0.5 + 0.5 * np.sin(X * math.tau / 5.0 + noise(11, 65) * 5)
    wy = 0.5 + 0.5 * np.sin(Y * math.tau / 5.0 + noise(11, 66) * 5)
    weave = np.where(((X // 5 + Y // 5) % 2) == 0, wx, wy).astype(F32)
    slub = noise(3, 67)
    bc = np.empty((S, S, 3), F32)
    bc[:] = np.array((42, 74, 58), F32) / 255
    bc *= (0.72 + 0.5 * n1 + 0.3 * (n2 - 0.5) + 0.34 * (weave - 0.5) + 0.3 * (slub - 0.5))[..., None]
    height = (weave * 0.0045 + n2 * 0.004 + n3 * 0.002).astype(F32)
    rough = 0.8 + 0.12 * (n2 - 0.5)
    metal = np.zeros((S, S), F32)
    blind, gilt = Canvas(), Canvas()

    def box(c, r, inset, w):
        x0, y0, x1, y1 = r
        c.line([(x0 + inset, y0 + inset), (x1 - inset, y0 + inset), (x1 - inset, y1 - inset), (x0 + inset, y1 - inset), (x0 + inset, y0 + inset)], w)

    for key in ('front', 'back'):
        r = L.BOOK[key]
        k = (r[2] - r[0]) / 1344
        for inset, w in ((58, 13), (88, 4), (128, 4)):
            box(blind, r, inset * k, w * k)
        x0, y0, x1, y1 = r
        for cx, cy, sx, sy in ((x0 + 128 * k, y0 + 128 * k, 1, 1), (x1 - 128 * k, y0 + 128 * k, -1, 1),
                               (x0 + 128 * k, y1 - 128 * k, 1, -1), (x1 - 128 * k, y1 - 128 * k, -1, -1)):
            t = np.linspace(0, 1, 80)
            for q in (0.0, 1.0):
                px = (16 + 95 * t * (1 - q) + q * (46 * np.sin(t * 6) * (1 - t) + 16)) * k
                py = (16 + 95 * t * q + (1 - q) * (46 * np.sin(t * 6) * (1 - t))) * k
                blind.line(np.stack([cx + sx * px, cy + sy * py], 1), 6 * k)
    # gilt glasshouse emblem on the front board
    cx, cy = 672, 480
    for q in (0, 1):
        s = 1 - q * 0.14
        pts = [(cx - 170 * s, cy + 130 * s), (cx - 170 * s, cy - 40 * s), (cx, cy - 170 * s), (cx + 170 * s, cy - 40 * s),
               (cx + 170 * s, cy + 130 * s), (cx - 170 * s, cy + 130 * s)]
        gilt.line(pts, 7 - 3 * q)
    for dx in (-85, 0, 85):
        gilt.line([(cx + dx, cy + 112), (cx + dx, cy - 40 - (100 - abs(dx)) * 0.9)], 4)
    gilt.line([(cx - 146, cy - 30), (cx + 146, cy - 30)], 4)
    gilt.d.ellipse([(cx - 250) * 2, (cy - 250) * 2, (cx + 250) * 2, (cy + 250) * 2], outline=255, width=9)
    # spine: title between raised bands
    sx0, sy0, sx1, sy1 = L.BOOK['spine']
    mid = (sy0 + sy1) / 2
    ppm = (sx1 - sx0) / 7.0
    bx = lambda x: sx0 + (x + 3.5) * ppm
    for xb in (-2.95, -2.55, 2.55, 2.95):
        for d in (-13, 13):
            gilt.line([(bx(xb) + d, sy0), (bx(xb) + d, sy1)], 4)
    gilt.text(bx(0), mid, 'THE GLASSHOUSE COMPANION', 96, 'georgiab.ttf', 3, maxw=4.8 * ppm)
    for xx in (-3.22, 3.22):
        gilt.disc(bx(xx), mid, 14)
        for a in range(8):
            gilt.line([(bx(xx), mid), (bx(xx) + 34 * math.cos(a * math.pi / 4), mid + 34 * math.sin(a * math.pi / 4))], 3)
    bm = blind.get()
    deb = blur(bm, 3)
    height -= deb * 0.016
    bc *= (1 - 0.38 * bm)[..., None]
    rough -= 0.14 * bm
    gm = gilt.get()
    keep = np.clip(1.25 - 1.6 * sm(0.55, 0.78, fbm(17, 68)) - 1.0 * sm(0.66, 0.84, noise(4, 69)), 0, 1)
    height -= blur(gm, 2) * 0.008
    g = gm * keep
    bc = over(bc, gm * (1 - keep), (26, 36, 28), 0.6)
    bc = over(bc, g, (214, 170, 82), 0.97)
    bc *= (1 + g * 0.28 * (n3 - 0.5))[..., None]
    metal = g
    rough = rough * (1 - g) + (0.3 + 0.2 * n2) * g
    # sun fade, scratches, and wear through to the board at corners and edges
    bc = over(bc, sm(0.52, 0.8, fbm(340, 70)) * (1 - g), (112, 128, 98), 0.28)
    scr = Canvas()
    for _ in range(900):
        x, y = rng.uniform(0, 2048), rng.uniform(0, 1312)
        a, ln = rng.uniform(0, math.pi), rng.gamma(1.5, 22)
        scr.line([(x, y), (x + ln * math.cos(a), y + ln * math.sin(a))], rng.uniform(0.7, 1.8), int(rng.uniform(40, 170)))
    scm = scr.get() * (Y < 1312)
    bc = over(bc, scm, (146, 160, 134), 0.55)
    wear = np.zeros((S, S), F32)
    rag = (fbm(22, 71) - 0.5) * 60 + (noise(4, 72) - 0.5) * 14
    for key in ('front', 'back', 'spine'):
        x0, y0, x1, y1 = L.BOOK[key]
        inside = (X >= x0) & (X < x1) & (Y >= y0) & (Y < y1)
        ex = np.minimum(X - x0, x1 - X)
        ey = np.minimum(Y - y0, y1 - Y)
        k = (x1 - x0) / 1344 if key != 'spine' else 1.0
        corner = np.hypot(ex, ey) + rag
        edge = np.minimum(ex, ey) + rag * 0.5
        w = np.maximum(sm(95 * k, 55 * k, corner), sm(15, 2, edge))
        if key == 'spine':
            w = np.maximum(sm(40, 6, ey + rag * 0.6), sm(70, 30, corner))
        wear = np.where(inside, w, wear)
    halo = np.clip(blur(wear, 12) * 2.2, 0, 1) * (1 - wear)
    bc = over(bc, halo, (128, 138, 112), 0.6)
    board = np.array((158, 130, 92), F32) / 255 * (0.8 + 0.4 * n2 + 0.3 * (n3 - 0.5))[..., None]
    bc = bc * (1 - wear[..., None]) + board * wear[..., None]
    threads = sm(0.6, 0.8, noise(2, 73)) * np.clip(blur(wear, 4) * 3, 0, 1) * (1 - sm(0.8, 1.0, wear))
    bc = over(bc, threads, (176, 186, 160), 0.8)
    height -= wear * 0.012
    metal = metal * (1 - wear)
    # page edges: hundreds of separate leaves, grimier at the top, a few stained
    px0, py0, px1, py1 = L.BOOK['pages']
    h, w = py1 - py0, px1 - px0
    leafv = blur(noise(1.0, 74, 2, h)[:, :1].repeat(1, 1), 0)[:, 0]
    yy = np.arange(h)[:, None] + (fbm(120, 75, 3, w, h) - 0.5) * 10 + (fbm(16, 76, 2, w, h) - 0.5) * 2.5
    lv = np.interp(yy, np.arange(h), leafv)
    cream = np.array((212, 192, 150), F32) / 255 * (0.62 + 0.62 * lv + 0.2 * (fbm(90, 77, 3, w, h) - 0.5))[..., None]
    gap = sm(0.28, 0.12, lv)
    cream = cream * (1 - 0.5 * gap[..., None])
    fx = sm(0.68, 0.86, fbm(11, 78, 3, w, h))
    cream = cream * (1 - fx[..., None] * 0.7) + np.array((134, 92, 50), F32) / 255 * fx[..., None] * 0.7
    bc[py0:py1, px0:px1] = cream
    height[py0:py1, px0:px1] = (lv * 0.01 - gap * 0.008).astype(F32)
    rough[py0:py1, px0:px1] = 0.9
    metal[py0:py1, px0:px1] = 0
    # inner board paper (marbled endpaper) and the silk ribbon
    bx0, by0, bx1, by1 = L.BOOK['board']
    sw = fbm(130, 79)[by0:by1] * 14 + np.sin(X[by0:by1] / 90 + fbm(70, 80)[by0:by1] * 8) * 1.2
    vein = (0.5 + 0.5 * np.sin(sw * 3.1))[..., None]
    marb = np.array((176, 150, 112), F32) / 255 * vein + np.array((96, 60, 48), F32) / 255 * (1 - vein)
    bc[by0:by1] = marb * (0.85 + 0.3 * n2[by0:by1])[..., None]
    height[by0:by1] = n3[by0:by1] * 0.002
    rx0, ry0, rx1, ry1 = L.BOOK['ribbon']
    silk = np.array((128, 30, 36), F32) / 255 * (0.8 + 0.25 * np.sin(Y[ry0:ry1, rx0:rx1] * 1.4) + 0.35 * (n2[ry0:ry1, rx0:rx1] - 0.5))[..., None]
    bc[ry0:ry1, rx0:rx1] = silk
    height[ry0:ry1, rx0:rx1] = (np.sin(Y[ry0:ry1, rx0:rx1] * 1.4) * 0.001).astype(F32)
    rough[ry0:ry1, rx0:rx1] = 0.45
    save('bookcloth', np.clip(bc, 0, 1), height, rough, metal, ppm=200.0)


# ---------------------------------------------------------------- matchbox
def matchbox():
    rng = np.random.default_rng(81)
    Y, X = np.mgrid[0:S, 0:S].astype(F32)
    n1, n2, n3 = fbm(150, 82), fbm(30, 83), fbm(5, 84)
    bc = np.empty((S, S, 3), F32)
    bc[:] = np.array((196, 168, 118), F32) / 255
    bc *= (0.86 + 0.28 * n1 + 0.14 * (n2 - 0.5) + 0.2 * (n3 - 0.5))[..., None]
    height = (n3 * 0.0016 + n2 * 0.001).astype(F32)
    rough = 0.78 + 0.14 * (n2 - 0.5)
    red, cream, ink, blue = Canvas(), Canvas(), Canvas(), Canvas()
    # label on the top face
    red.poly([(40, 40), (1710, 40), (1710, 1110), (40, 1110)])
    cream.poly([(100, 100), (1650, 100), (1650, 1050), (100, 1050)])
    for inset, w in ((68, 7), (126, 9), (148, 3)):
        ink.line([(inset, inset), (1750 - inset, inset), (1750 - inset, 1150 - inset), (inset, 1150 - inset), (inset, inset)], w)
    ink.text(875, 235, 'PALE  LANTERN', 138, 'georgiab.ttf', 6, maxw=1380)
    blue.disc(875, 600, 262)
    ink.d.ellipse([(875 - 262) * 2, (600 - 262) * 2, (875 + 262) * 2, (600 + 262) * 2], outline=255, width=14)
    cream.disc(960, 520, 78, v=255)
    for k in range(36):
        a = k * math.tau / 36
        ink.line([(875 + 282 * math.cos(a), 600 + 282 * math.sin(a)), (875 + (322 if k % 2 else 350) * math.cos(a), 600 + (322 if k % 2 else 350) * math.sin(a))], 6)
    moth = Canvas()
    for s in (-1, 1):
        up = np.r_[curve((875, 590), (875 + s * 90, 420), (875 + s * 250, 420), (875 + s * 230, 540)),
                   curve((875 + s * 230, 540), (875 + s * 210, 620), (875 + s * 90, 620), (875, 620))]
        lo = np.r_[curve((875, 620), (875 + s * 120, 640), (875 + s * 180, 720), (875 + s * 100, 770)),
                   curve((875 + s * 100, 770), (875 + s * 40, 780), (875 + s * 20, 700), (875, 660))]
        for w_ in (up, lo):
            moth.poly(w_)
            ink.line(np.r_[w_, w_[:1]], 6)
            for k in range(2, len(w_) - 2, 9):
                ink.line([(875 + s * 8, 620), w_[k] * 0.82 + np.array((875, 620)) * 0.18], 2.6)
        ink.disc(875 + s * 150, 520, 26)
        cream.disc(875 + s * 150, 520, 12)
        ink.line(curve((875, 560), (875 + s * 20, 470), (875 + s * 60, 430), (875 + s * 120, 385)), 5)
    ink.disc(875, 625, 24, 90)
    ink.text(875, 905, 'SAFETY  MATCHES', 92, 'georgiab.ttf', 10, maxw=1300)
    ink.text(875, 1000, 'made for the conservatory  \u00b7  Ambrelford  \u00b7  average 40', 46, 'georgiai.ttf', 1, maxw=1380)
    for x in (205, 1545):
        ink.disc(x, 600, 52)
        cream.disc(x, 600, 34)
        ink.text(x, 602, 'P L'.split()[x > 875], 46, 'georgiab.ttf')
    bc = over(bc, red.get(), (150, 48, 36), 0.93)
    cm = cream.get()
    bc = over(bc, cm * (0.85 + 0.3 * n2), (226, 204, 154), 0.97)
    bc = over(bc, blue.get() * (1 - cm) * (0.8 + 0.4 * n2), (44, 58, 92), 0.95)
    bc = over(bc, moth.get(), (214, 184, 112), 0.98)
    im = ink.get()
    fade = np.clip(0.95 - 0.5 * sm(0.56, 0.8, fbm(90, 85)) - 0.5 * sm(0.66, 0.86, noise(3, 86)), 0.15, 1)
    bc = over(bc, im * fade, (44, 28, 22), 0.95)
    height += im * 0.0012 + red.get() * 0.0008
    # sides: printed card, and the striker strip with red phosphor grit and scratches
    for key in ('striker', 'side'):
        x0, y0, x1, y1 = L.MATCH[key]
        bc[y0:y1, x0:x1] = np.array((150, 48, 36), F32) / 255 * (0.8 + 0.4 * n2[y0:y1, x0:x1])[..., None]
        sx0, sy0, sx1, sy1 = x0 + 34, y0 + 46, x1 - 34, y1 - 46
        g = noise(3.2, 87 if key == 'side' else 88)[sy0:sy1, sx0:sx1]
        base = np.array((74, 42, 32), F32) / 255 * (0.55 + 0.9 * g + 0.3 * (n2[sy0:sy1, sx0:sx1] - 0.5))[..., None]
        base = np.where((g > 0.73)[..., None], np.array((160, 126, 104), F32) / 255, base)
        bc[sy0:sy1, sx0:sx1] = base
        height[sy0:sy1, sx0:sx1] = (g * 0.004).astype(F32)
        rough[sy0:sy1, sx0:sx1] = 0.93
        sc = Canvas()
        for _ in range(70):
            cx = rng.normal((sx0 + sx1) / 2, (sx1 - sx0) * 0.2)
            cy = rng.uniform(sy0 + 8, sy1 - 8)
            ln, sl = rng.uniform(40, 330), rng.normal(0, 0.09)
            sc.line([(cx - ln / 2, cy - ln * sl / 2), (cx, cy + rng.normal(0, 3)), (cx + ln / 2, cy + ln * sl / 2)], rng.uniform(1.2, 4.2), int(rng.uniform(110, 255)))
        scm = sc.get()
        scm[:sy0] = 0
        scm[sy1:] = 0
        bc = over(bc, scm * (0.6 + 0.8 * noise(6, 89)), (206, 176, 146), 0.8)
        height -= scm * 0.003
        rough = rough - scm * 0.3
    x0, y0, x1, y1 = L.MATCH['end']
    bc[y0:y1, x0:x1] = np.array((150, 48, 36), F32) / 255 * (0.8 + 0.4 * n2[y0:y1, x0:x1])[..., None]
    t = Canvas()
    t.text((x0 + x1) / 2, (y0 + y1) / 2, 'PALE LANTERN', 58, 'georgiab.ttf', 2, maxw=520)
    x0b, y0b, x1b, y1b = L.MATCH['bottom']
    for k, s in enumerate(('Strike away from', 'your person and', 'from dry leaves.', '', 'Keep from damp.')):
        t.text((x0b + x1b) / 2, y0b + 110 + k * 82, s, 64, 'georgiai.ttf')
    t.line([(x0b + 30, y0b + 30), (x1b - 30, y0b + 30), (x1b - 30, y1b - 30), (x0b + 30, y1b - 30), (x0b + 30, y0b + 30)], 6)
    bc = over(bc, t.get() * fade, (32, 22, 18), 0.9)
    # tray card, matchwood, heads, bare torn paper
    x0, y0, x1, y1 = L.MATCH['card']
    bc[y0:y1, x0:x1] = np.array((168, 148, 112), F32) / 255 * (0.75 + 0.5 * noise(2.5, 90)[y0:y1, x0:x1] + 0.3 * (n2[y0:y1, x0:x1] - 0.5))[..., None]
    x0, y0, x1, y1 = L.MATCH['wood']
    grain = blur(noise(1.0, 91, 4, S), 0)[y0:y1, :1]
    grain = np.tile(noise(3, 92, 8, y1 - y0)[:, :1], (1, x1 - x0))
    bc[y0:y1, x0:x1] = np.array((206, 166, 112), F32) / 255 * (0.68 + 0.6 * grain + 0.25 * (n2[y0:y1, x0:x1] - 0.5))[..., None]
    height[y0:y1, x0:x1] = (grain * 0.0015).astype(F32)
    x0, y0, x1, y1 = L.MATCH['head']
    g = noise(3, 93)[y0:y1, x0:x1]
    bc[y0:y1, x0:x1] = np.array((132, 36, 30), F32) / 255 * (0.65 + 0.75 * g)[..., None]
    height[y0:y1, x0:x1] = (g * 0.004).astype(F32)
    rough[y0:y1, x0:x1] = 0.55
    x0, y0, x1, y1 = L.MATCH['paper']
    bc[y0:y1, x0:x1] = np.array((226, 212, 180), F32) / 255 * (0.72 + 0.5 * noise(2.2, 94)[y0:y1, x0:x1] + 0.3 * (n3[y0:y1, x0:x1] - 0.5))[..., None]
    # rubbed corners showing fibre, thumb grime, foxing on the label
    rag = (fbm(18, 95) - 0.5) * 70 + (noise(3, 96) - 0.5) * 18
    for key in ('label', 'bottom', 'striker', 'side', 'end'):
        x0, y0, x1, y1 = L.MATCH[key]
        ex, ey = np.minimum(X - x0, x1 - X), np.minimum(Y - y0, y1 - Y)
        inside = (ex >= 0) & (ey >= 0)
        torn = np.maximum(sm(80, 52, np.hypot(ex, ey) + rag), sm(11, 1, np.minimum(ex, ey) + rag * 0.35)) * inside
        bc = over(bc, torn, (230, 217, 186), 0.95)
        height -= torn * 0.0025
        rough = rough + 0.12 * torn
    bc *= (1 - 0.24 * sm(0.5, 0.82, fbm(120, 97)) * (Y < 1770))[..., None]
    fox = sm(0.74, 0.86, fbm(13, 98)) * (Y < 1725)
    bc = over(bc, fox, (130, 80, 40), 0.5)
    save('matchbox', np.clip(bc, 0, 1), height, np.clip(rough, 0.05, 1), ppm=900.0)


# ---------------------------------------------------------------- salt (tileable, 0.5 m)
def salt():
    rng = np.random.default_rng(101)
    n = 2048
    def tile(cell, seed):
        r = np.random.default_rng(seed)
        k = n // cell
        g = r.random((k, k)).astype(F32)
        g = np.pad(g, 2, mode='wrap')
        im = Image.fromarray(g, 'F').resize(((k + 4) * cell, (k + 4) * cell), Image.BICUBIC)
        return np.asarray(im, F32)[2 * cell:2 * cell + n, 2 * cell:2 * cell + n]
    a, b, c = tile(256, 1), tile(32, 2), tile(4, 3)
    Y, X = np.mgrid[0:n, 0:n].astype(F32)
    steps = np.zeros((n, n), F32)
    for k, (fx, fy, cell) in enumerate(((9, 0, 128), (0, 11, 64), (13, 13, 128))):
        ph = (X * fx + Y * fy) / n + tile(cell, 10 + k) * 0.9
        steps += (np.mod(ph, 1.0) > 0.5) * 0.33
    bc = np.array((232, 231, 226), F32) / 255 * (0.86 + 0.16 * a + 0.1 * (b - 0.5) + 0.06 * (steps - 0.5))[..., None]
    bc = over(bc, sm(0.66, 0.85, tile(64, 20)), (206, 196, 184), 0.5)
    bc = over(bc, sm(0.82, 0.92, c), (150, 138, 120), 0.55)
    height = blur(steps, 2) * 0.0035 + b * 0.002 + c * 0.0006
    rough = np.clip(0.14 + 0.3 * sm(0.45, 0.75, b) + 0.2 * (c - 0.5), 0.06, 0.7)
    save('salt', np.clip(bc, 0, 1), height.astype(F32), rough, ppm=4096.0,
         extra={'atlas': False, 'uv': 'tileable', 'tile_m': 0.5, 'look': 'milky translucent halite; give it subsurface or a little opacity in engine'})


if __name__ == '__main__':
    todo = sys.argv[1:] or ['seedpacket', 'cork', 'bookcloth', 'matchbox', 'salt']
    for t in todo:
        globals()[t]()
