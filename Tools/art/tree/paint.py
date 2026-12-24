"""Lemon tree textures: leaf atlas (galls, leaf-miner trails), rind, pulp, rust, vine, the pencil labels.
python Tools/art/tree/paint.py   -> Art/Export/tree/tex/*.png"""
import sys, os
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, f'{ROOT}/Tools/art/flora'); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import textures as T
import lemon
import species as SP
OUT = f'{ROOT}/Art/Export/tree/tex'; os.makedirs(OUT, exist_ok=True); T.OUT = OUT
rng = np.random.default_rng(41)

def leaf():
    a = T.Atlas('lemon'); sh = SP.SHAPES['lemon']
    pal = dict(f=('1c4a12', '3c7418'), b=('6b8c34', '84a648'), vein='a8c254', t='b4dc1e', young='7aac20', old='c8b428', dry='86551c', rough=.27, ret=30)
    for k in range(4):
        for side in 'fb':
            rect = SP.ATLAS['lemon'][(side, k)]
            T.paint_leaf(a, rect, sh, pal, k, side, 1200 + k * 7 + (side == 'b') * 3, gloss_spots=k >= 2)
            sl = a.region(rect); U, V = a.coords(rect)
            if k in (1, 2):                     # leaf-miner: a pale wandering tunnel that widens as the grub grows
                pts = [(.45, .25)]; ang = 1.2
                for i in range(60):
                    ang += rng.normal(0, .55); x, y = pts[-1]
                    x += np.cos(ang) * .018; y += np.sin(ang) * .011
                    if not (.25 < x < .75 and .15 < y < .85): ang += np.pi * .7; x, y = pts[-1]
                    pts.append((x, y))
                for i in range(len(pts) - 1):
                    x, y = pts[i]; w = .006 + .016 * i / len(pts)
                    m = np.exp(-(((U - x) ** 2 + (V - y) ** 2) / w ** 2))
                    a.bc[sl] = T.mix(a.bc[sl], T.col('cfd79a'), m * .9); a.t[sl] = T.mix(a.t[sl], T.col('f2f6b0'), m)
                    core = np.exp(-(((U - x) ** 2 + (V - y) ** 2) / (w * .22) ** 2)); a.bc[sl] = T.mix(a.bc[sl], T.col('4a3612'), core)
            if k in (0, 3):                     # galls: hard little pimples with a reddened lip
                for i in range(9):
                    x, y = rng.uniform(.3, .7), rng.uniform(.2, .8); r = rng.uniform(.012, .030)
                    d = np.hypot(U - x, (V - y) * 1.6) / r
                    a.h[sl] += np.sqrt(np.maximum(0, 1 - d ** 2)) * 11
                    a.bc[sl] = T.mix(a.bc[sl], T.col('9a6a24'), np.exp(-((d - .85) / .3) ** 2) * .8)
                    a.bc[sl] = T.mix(a.bc[sl], T.col('b8c448'), np.exp(-(d / .6) ** 2) * .8)
    T.paint_strip(a, SP.ATLAS['lemon']['stem'], '4a6420', '7c8c34', '90ac30', .5, 1300)
    T.paint_strip(a, SP.ATLAS['lemon']['extra'], '6a5a30', '9a8a50', '807030', .7, 1301)
    a.save()

def noise2(n, m, cell, seed):
    r = np.random.default_rng(seed)
    a = r.random((max(2, m // cell), max(2, n // cell)))
    a = np.pad(a, 2, mode='wrap')
    im = Image.fromarray((a * 255).astype(np.uint8)).resize(((a.shape[1]) * cell, (a.shape[0]) * cell), Image.BICUBIC)
    return np.asarray(im, np.float32)[2 * cell:2 * cell + m, 2 * cell:2 * cell + n] / 255.0

def save(name, bc, h, rough, ao=1.0, strength=1.0):
    gx = np.gradient(h, axis=1) * strength; gy = np.gradient(h, axis=0) * strength
    n = np.stack([-gx, -gy, np.ones_like(gx)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
    orm = np.stack([np.broadcast_to(ao, h.shape), np.broadcast_to(rough, h.shape), np.zeros(h.shape)], -1)
    for suf, img in (('BC', bc), ('N', n * .5 + .5), ('ORM', orm)):
        Image.fromarray((np.clip(img, 0, 1) * 255 + .5).astype(np.uint8), 'RGB').save(f'{OUT}/{name}_{suf}.png', compress_level=4)
    print('wrote', name)

def rind(name, lo, hi, scar):
    W, Ht = 2048, 1024
    big = noise2(W, Ht, 256, 5); mid = noise2(W, Ht, 64, 6); fine = noise2(W, Ht, 6, 7)
    # oil pores: dimples on a jittered grid
    dots = Image.new('L', (W, Ht), 0); d = ImageDraw.Draw(dots); r = np.random.default_rng(9)
    for y in range(0, Ht, 15):
        for x in range(0, W, 15):
            cx, cy = x + r.uniform(-5, 5), y + r.uniform(-5, 5); s = r.uniform(2.2, 5.0)
            d.ellipse([cx - s, cy - s, cx + s, cy + s], fill=int(r.uniform(150, 255)))
    p = np.asarray(dots.filter(ImageFilter.GaussianBlur(1.6)), np.float32) / 255
    bc = T.mix(T.col(lo), T.col(hi), (big - .5) * 1.6 + .5 + (mid - .5) * .6)
    bc = T.mix(bc, bc * .78, p * .7)
    bl = np.clip((noise2(W, Ht, 90, 11) - .66) * 5, 0, 1) * np.clip((noise2(W, Ht, 14, 12) - .35) * 3, 0, 1)
    bc = T.mix(bc, T.col(scar), bl * .8)
    bc = bc * (1 + (fine - .5) * .10)[..., None]
    save(name, bc, -p * 3.2 + fine * .8 + mid * 1.5, .30 + p * .18 + bl * .35 + (mid - .5) * .1, 1 - p * .25, 1.0)

def pulp():
    N = 1024
    y, x = np.mgrid[0:N, 0:N] / (N / 2) - 1
    r = np.hypot(x, y); th = np.arctan2(y, x)
    seg = np.abs(np.sin(th * 4.5)); fib = noise2(N, N, 5, 21); big = noise2(N, N, 40, 22)
    vesicle = noise2(N, N, 16, 23)
    bc = T.mix(T.col('e8c21c'), T.col('fbe876'), (vesicle - .5) * 2.4 + .5 + (fib - .5))
    memb = np.maximum(np.exp(-(seg / .09) ** 2), np.exp(-((r - .08) / .08) ** 2))
    bc = T.mix(bc, T.col('f6efc4'), np.clip(memb + (r < .1), 0, 1))
    bc = T.mix(bc, T.col('f4eecd'), np.clip((r - .79) * 30, 0, 1))       # pith
    bc = T.mix(bc, T.col('e9bd14'), np.clip((r - .91) * 40, 0, 1))       # skin edge
    for i in range(5):
        a = i * 1.7 + .4; cx, cy = np.cos(a) * .27, np.sin(a) * .27
        u = (x - cx) * np.cos(a) + (y - cy) * np.sin(a); v = -(x - cx) * np.sin(a) + (y - cy) * np.cos(a)
        pip = np.clip((1 - (u / .11) ** 2 - (v / .05) ** 2) * 5, 0, 1); bc = T.mix(bc, T.col('e2d29a'), pip)
    save('tree_pulp', bc, vesicle * 7 + fib * 2 - memb * 3, .08 + memb * .35 + np.clip((r - .8) * 5, 0, 1) * .4, 1.0, 1.0)

def rust():
    N = 1024
    a = noise2(N, N, 128, 31); b = noise2(N, N, 24, 32); c = noise2(N, N, 5, 33)
    m = np.clip((a * .6 + b * .4 - .42) * 5, 0, 1)
    bc = T.mix(T.col('4c4640'), T.mix(T.col('5a2a0e'), T.col('a0561c'), (b - .5) * 2 + .5 + (c - .5)), m)
    save('tree_rust', bc, m * 3 + c * 2 + b * 3, .42 + m * .45, 1.0, 1.0)

def vine():
    N = 1024
    f = noise2(N, N // 8, 8, 41); f = np.asarray(Image.fromarray((f * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC), np.float32) / 255
    a = noise2(N, N, 64, 42); c = noise2(N, N, 6, 43)
    bc = T.mix(T.col('3c3a18'), T.col('6c6a2c'), (a - .5) * 2.4 + .5 + (c - .5) * .6)
    bc = T.mix(bc, T.col('5c3c1c'), np.clip((noise2(N, N, 200, 44) - .5) * 4, 0, 1))
    save('tree_vine', bc * (1 + (f - .5) * .4)[..., None], f * 5 + c * 2, .62 + (c - .5) * .2, 1.0, 1.0)

def pencil(name, lines, seed):
    W, H = 1024, 512
    wood = noise2(W, H // 8, 4, seed); wood = np.asarray(Image.fromarray((wood * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC), np.float32) / 255
    big = noise2(W, H, 128, seed + 1); fine = noise2(W, H, 4, seed + 2)
    bc = T.mix(T.col('d8cdae'), T.col('efe7d0'), (big - .5) * 2 + .5)          # a painted wooden label gone chalky
    bc = bc * (1 + (wood - .5) * .16 + (fine - .5) * .08)[..., None]
    dirt = np.clip((noise2(W, H, 48, seed + 3) - .55) * 3, 0, 1)
    yy, xx = np.mgrid[0:H, 0:W]; edge = np.clip(1 - np.minimum(np.minimum(xx, W - xx), np.minimum(yy, H - yy)) / 60, 0, 1)
    bc = T.mix(bc, T.col('6a5434'), np.clip(dirt * .5 + edge * (.4 + big * .5), 0, 1))
    im = Image.new('L', (W, H), 0); d = ImageDraw.Draw(im)
    font = None
    for f in ('segoepr.ttf', 'Inkfree.ttf', 'comic.ttf', 'Comic Sans MS.ttf'):
        for _d in ('C:/Windows/Fonts/', '/System/Library/Fonts/Supplemental/', '/Library/Fonts/'):
            try: font = ImageFont.truetype(_d + f, 96); break
            except OSError: pass
        if font is not None: break
    for i, t in enumerate(lines):
        w = d.textlength(t, font=font); d.text(((W - w) / 2 + (i % 2) * 14 - 7, 90 + i * 170), t, font=font, fill=255)
    ink = np.asarray(im.rotate(1.6, Image.BICUBIC), np.float32) / 255 * (.55 + .45 * np.clip((fine - .2) * 2, 0, 1))
    bc = T.mix(bc, T.col('2a2a30'), ink * .95)
    save(name, bc, wood * 2 + fine - ink * 1.2, .72 - ink * .35, 1.0, 1.0)

if __name__ == '__main__':
    leaf(); rind('tree_rind', 'e6b812', 'fbdc2c', '8a6a1c'); rind('tree_rindg', '3e6412', '8ca41e', '6a5a18'); pulp(); rust(); vine()
    pencil('tree_label', ['Moved the lemon.', 'Lemon moved back.'], 61)
    pencil('tree_tag', ['Watered 4:10.', 'Tomorrow the roof.'], 71)
