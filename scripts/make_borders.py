"""Draw the six borders that come with the game (native/borders/*.png): original art, made here from nothing but shapes
and noise. 2520x1080, which is 21:9: a 4:3 picture covers x 540..1979, 16:9 screens show x 300..2219, 16:10 ones
396..2123. So what matters stands at x 410..530 and mirrored at the right. Needs Pillow and numpy.

    python scripts/make_borders.py [name ...]
"""
import sys
from multiprocessing import Process
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[1] / 'native/borders'
W, H = 2520, 1080
HW = W // 2
Y, X = np.mgrid[0:H, 0:HW].astype(np.float32)          # the left half; the right one is its mirror image
S = 3                                                  # shapes are drawn this much larger, then reduced


def blur_axis(a, r, axis):
    if r <= 0:
        return a
    n = a.shape[axis]
    pad = min(n - 1, int(4 * r) + 1)
    a = np.moveaxis(a, axis, 0)
    a = np.concatenate([a[pad:0:-1], a, a[-2:-pad - 2:-1]])              # mirrored at the ends
    f = np.exp(-2 * (np.pi * r * np.fft.rfftfreq(len(a))) ** 2).reshape((-1,) + (1,) * (a.ndim - 1))
    a = np.fft.irfft(np.fft.rfft(a, axis=0) * f, len(a), axis=0)[pad:pad + n]
    return np.moveaxis(a, 0, axis).astype(np.float32)


def blur(a, r):
    return blur_axis(blur_axis(a, r, 0), r, 1)


def sample(g, y, x, smooth=False):
    """g at the places (y, x), between its points by straight lines or a smooth step."""
    y, x = np.clip(y, 0, g.shape[0] - 1.001), np.clip(x, 0, g.shape[1] - 1.001)
    iy, ix = y.astype(int), x.astype(int)
    fy, fx = y - iy, x - ix
    if smooth:
        fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    top = g[iy, ix] * (1 - fx) + g[iy, ix + 1] * fx
    return (top * (1 - fy) + (g[iy + 1, ix] * (1 - fx) + g[iy + 1, ix + 1] * fx) * fy).astype(np.float32)


def noise(rng, cells, octaves=5, stretch=(1, 1)):
    out = np.zeros((H, HW), np.float32)
    for o in range(octaves):
        c = cells * 2 ** o
        gh, gw = max(2, int(H / HW * c * stretch[0])) + 3, max(2, int(c * stretch[1])) + 3
        g = rng.random((gh, gw)).astype(np.float32)
        out += sample(g, Y / H * (gh - 3) + 1, X / HW * (gw - 3) + 1, True) / 2 ** o
    return (out - out.min()) / (out.max() - out.min())


def ramp(t, stops):
    p = [s[0] for s in stops]
    return np.stack([np.interp(t, p, [s[1][i] for s in stops]) for i in range(3)], -1).astype(np.float32)


def shapes(draw):
    """A mask (0..1) of what draw(ImageDraw, S) puts on it."""
    im = Image.new('L', (HW * S, H * S))
    draw(ImageDraw.Draw(im), S)
    return np.asarray(im.resize((HW, H), Image.LANCZOS), np.float32) / 255


def over(base, mask, colour):
    c = np.asarray(colour, np.float32)
    return base + (c - base) * mask[..., None]


def glow(mask, r, k):
    return blur(mask, r) * k


def save(name, a, grain=0.9, seed=0):
    a = a + np.random.default_rng(seed).normal(0, grain, a.shape[:2])[..., None]
    a = np.clip(a, 0, 255).astype(np.uint8)
    Image.fromarray(np.concatenate([a, a[:, ::-1]], 1)).save(OUT / f'{name}.png', optimize=True)
    print(name, (OUT / f'{name}.png').stat().st_size // 1024, 'KB')


def fire():
    rng = np.random.default_rng(3)
    a, b = noise(rng, 5, 5, (0.55, 1.5)), noise(rng, 9, 5, (0.6, 1.5))
    wob = (noise(rng, 7, 4) - 0.5) * 70
    up = (H - Y) / H                                                    # 0 at the foot
    yy, xx = np.clip(Y + 90 * (b - .5), 0, H - 1), np.clip(X + wob * (0.4 + up), 0, HW - 1)
    a = sample(a, yy, xx)
    lick = np.abs(np.sin((xx + wob) / 47.0) * .5 + np.sin(xx / 21.0 + 2 * a) * .25)
    heat = 0.98 - up * (0.85 + 0.9 * lick) + (a - 0.5) * 1.05 + (b - .5) * .35
    img = ramp(heat, [(0, (7, 6, 14)), (.22, (26, 7, 12)), (.4, (110, 14, 6)), (.58, (214, 48, 8)), (.75, (255, 128, 16)),
                      (.92, (255, 196, 60)), (1.25, (255, 240, 170))])
    sparks = np.zeros((H, HW), np.float32)
    for _ in range(420):
        x, y, r = rng.integers(0, HW), int(H * rng.random() ** .75 * .92), rng.random()
        sparks[y:y + 1 + int(4 * r), x:x + 1 + int(2 * r)] = .4 + .6 * r
    img += (sparks[..., None] * (255, 190, 90)) + glow(sparks, 5, 9)[..., None] * (255, 96, 10)
    save('1 Fire', img)


def ice():
    rng = np.random.default_rng(8)
    n, m = noise(rng, 3, 5), noise(rng, 14, 4)
    light = np.exp(-(((X - 430) / 420) ** 2 + ((Y - 300) / 520) ** 2))
    img = ramp(.25 + .35 * n + .1 * m + .4 * light, [(0, (22, 62, 112)), (.45, (74, 138, 190)), (.8, (160, 208, 234)), (1, (232, 247, 254))])
    lines = np.zeros((H, HW), np.float32)
    for w, count, bright in ((1, 150, .35), (2, 46, .6), (4, 12, .85)):       # the skates' cuts: long arcs
        def cut(d, s, w=w, count=count):
            for _ in range(count):
                r = rng.uniform(300, 2400)
                x, y, t = rng.uniform(0, HW), rng.uniform(0, H), rng.uniform(0, 360)
                cx, cy = x + r * np.cos(np.radians(t)), y + r * np.sin(np.radians(t))
                d.arc([(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s], t + 180 - rng.uniform(4, 24), t + 180 + rng.uniform(2, 16), fill=255, width=w * s // 2 + 1)
        lines = np.maximum(lines, shapes(cut) * bright)
    img = over(img, np.roll(lines, 2, 0) * .45, (18, 58, 104))
    img = over(img, lines * .8, (246, 252, 255))
    frost = np.clip((noise(rng, 26, 4) - .55) * 3, 0, 1) * np.clip(np.abs(Y - H / 2) / (H / 2) * 1.5 - .55, 0, 1)
    save('2 Ice', over(img, frost * .8, (244, 251, 255)))


def rink():
    rng = np.random.default_rng(4)
    img = ramp(.5 + .5 * noise(rng, 3, 5), [(0, (196, 214, 226)), (.5, (222, 234, 242)), (1, (240, 246, 250))])
    red, blue = (196, 28, 36), (24, 70, 168)

    def scratches(d, s):
        for _ in range(260):
            x, y, t, n = rng.uniform(0, HW), rng.uniform(0, H), rng.uniform(0, np.pi), rng.uniform(20, 170)
            d.line([x * s, y * s, (x + n * np.cos(t)) * s, (y + n * np.sin(t)) * s], fill=255, width=2)
    img = over(img, shapes(scratches) * .55, (168, 192, 210))
    cx, cy, r = 462, 540, 205

    def reds(d, s):
        d.ellipse([(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s], outline=255, width=11 * s)
        d.ellipse([(cx - 30) * s, (cy - 30) * s, (cx + 30) * s, (cy + 30) * s], fill=255)
        for sx in (-1, 1):
            for sy in (-1, 1):                                          # the marks around the spot, and at the circle
                x, y = cx + sx * 52, cy + sy * 26
                d.line([(x + sx * 64) * s, y * s, x * s, y * s, x * s, (y + sy * 52) * s], fill=255, width=8 * s)
        d.rectangle([0, 92 * s, HW * s, 99 * s], fill=255)
        d.rectangle([0, (H - 99) * s, HW * s, (H - 92) * s], fill=255)
    img = over(img, shapes(reds) * .92, red)
    img = over(img, shapes(lambda d, s: [d.rectangle([0, y * s, HW * s, (y + 34) * s], fill=255) for y in (226, H - 260)]) * .9, blue)
    gloss = np.clip(1 - np.abs(Y - 380 - X * .25) / 260, 0, 1) ** 2
    img = over(img, gloss * .35, (255, 255, 255))
    edge = np.minimum(Y, H - 1 - Y)                                     # the boards with their kick plate and rail
    img = over(img, (edge < 74).astype(np.float32), (238, 241, 245))
    img = over(img, ((edge > 54) & (edge < 74)).astype(np.float32), (246, 190, 28))
    img = over(img, (edge < 12).astype(np.float32), blue)
    img *= 1 - .45 * np.exp(-np.clip(edge - 74, 0, None) / 12)[..., None] * (edge >= 74)[..., None]
    save('3 Rink', img)


def arena():
    rng = np.random.default_rng(12)
    img = ramp(Y / H + .1 * noise(rng, 4, 4), [(0, (6, 8, 20)), (.5, (11, 17, 44)), (.82, (16, 34, 84)), (1, (30, 66, 130))])
    crowd = np.zeros((H, HW, 3), np.float32)
    tint = np.array([(70, 84, 130), (110, 60, 70), (60, 90, 140), (130, 120, 110), (40, 48, 84)], np.float32)
    im = Image.new('RGB', (HW * 2, H * 2))
    d = ImageDraw.Draw(im)
    for row in range(26):                                               # heads and shoulders, row over row
        y = (470 + row * 17) * 2
        for x in range(-20, HW * 2, 27):
            x += rng.integers(-5, 6)
            c = tuple(int(v) for v in tint[rng.integers(0, 5)] * rng.uniform(.35, .95) * (.45 + .6 * row / 26))
            d.ellipse([x - 6, y - 22, x + 6, y - 8], fill=c)
            d.ellipse([x - 12, y - 9, x + 12, y + 22], fill=c)
    crowd = np.asarray(im.resize((HW, H), Image.LANCZOS), np.float32)
    img += blur(crowd, 1.1)
    flashes = np.zeros((H, HW), np.float32)
    for _ in range(46):
        flashes[rng.integers(470, 900), rng.integers(0, HW)] = 1
    img += (glow(flashes, 1.6, 9) + glow(flashes, 9, 90))[..., None] * (210, 228, 255)
    for x0, ang, c in ((180, .34, (80, 140, 255)), (470, -.16, (255, 150, 40)), (470, .2, (120, 180, 255)), (760, -.3, (90, 150, 255))):
        off = np.abs((X - x0) - (Y - 60) * np.tan(ang))                 # beams from the lamps
        wide = 10 + np.clip(Y - 60, 0, None) * .16
        beam = np.exp(-(off / wide) ** 2) * np.clip(1 - Y / 1000, 0, 1) * (Y > 60)
        img += beam[..., None] * c * np.float32(.75)
    lamps = shapes(lambda d, s: [d.ellipse([(x - 17) * s, 42 * s, (x + 17) * s, 76 * s], fill=255) for x in (180, 470, 760)])
    truss = shapes(lambda d, s: [d.line([x * s, 14 * s, (x + 45) * s, 50 * s, (x + 90) * s, 14 * s], fill=255, width=4 * s) for x in range(-20, HW, 90)]
                   + [d.rectangle([0, y * s, HW * s, (y + 5) * s], fill=255) for y in (11, 48)])
    img = over(img, truss, (62, 72, 100))
    img += (glow(lamps, 26, 2.6) + lamps)[..., None] * (225, 236, 255)
    ice_ = np.clip((Y - 925) / 6, 0, 1)
    img = over(img, ice_, (196, 220, 240))
    img -= (ice_ * np.clip((Y - 925) / 260, 0, 1))[..., None] * (60, 40, 20)
    img = over(img, ((Y > 905) & (Y < 931)).astype(np.float32), (246, 190, 28))
    img = over(img, ((Y > 860) & (Y <= 905)).astype(np.float32), (226, 232, 240))
    save('4 Arena', img)


def steel():
    rng = np.random.default_rng(6)
    brushed = blur_axis(rng.normal(0, 1, (H, HW)).astype(np.float32), 46, 1)
    brushed /= brushed.std()
    plate = ramp(.5 + .5 * np.sin(Y / H * 5.2 + .6), [(0, (36, 40, 48)), (.5, (62, 68, 79)), (1, (98, 105, 118))]) + brushed[..., None] * 5
    img = plate
    dark, light = np.zeros((H, HW), np.float32), np.zeros((H, HW), np.float32)
    for x in (150, 396, 540, 830):                                      # seams between the plates
        dark += np.exp(-((X - x) / 2.2) ** 2); light += np.exp(-((X - x - 4) / 1.6) ** 2)
    for y in (0, 270, 810, H):
        on = (X < 540)
        dark += np.exp(-((Y - y) / 2.2) ** 2) * on; light += np.exp(-((Y - y - 4) / 1.6) ** 2) * on
    img = over(img, np.clip(dark, 0, 1), (10, 11, 15)); img = over(img, np.clip(light, 0, 1) * .5, (176, 184, 198))
    spots = [(x, y) for x in (172, 374, 418, 518) for y in (24, 246, 294, 786, 834, 1056)]
    hole = shapes(lambda d, s: [d.ellipse([(x - 10) * s, (y - 10) * s, (x + 10) * s, (y + 10) * s], fill=255) for x, y in spots])
    head = shapes(lambda d, s: [d.ellipse([(x - 8) * s, (y - 8) * s, (x + 8) * s, (y + 8) * s], fill=255) for x, y in spots])
    shine = shapes(lambda d, s: [d.ellipse([(x - 5) * s, (y - 6) * s, (x + 1) * s, y * s], fill=255) for x, y in spots])
    img = over(img, blur(hole, 2), (12, 13, 17)); img = over(img, head, (132, 140, 154)); img = over(img, blur(shine, 1.2), (226, 232, 242))

    def bolts(d, s):                                                    # two lightning slashes, as on a helmet
        for k in (0, 1):
            x, y = 468 + k * 34 - 17, 330 + k * 26
            d.polygon([(px * s, py * s) for px, py in ((x + 30, y), (x - 34, y + 212), (x - 2, y + 200), (x - 30, y + 400), (x + 36, y + 160), (x + 4, y + 172))], fill=255)
    b = shapes(bolts)
    img = over(img, np.roll(blur(b, 4), (6, 5), (0, 1)) * .8, (6, 6, 9))
    img = over(img, b, (0, 0, 0)) + b[..., None] * ramp((Y - 330) / 430, [(0, (255, 214, 60)), (.5, (255, 128, 12)), (1, (206, 30, 20))])
    stripe = ((X + Y) % 56 < 28)
    band = ((Y > 1030) | (Y < 50)) & (X < 1260)
    img = over(img, (band & stripe).astype(np.float32) * .92, (240, 172, 20)); img = over(img, (band & ~stripe).astype(np.float32) * .92, (20, 21, 26))
    img *= .82 + .18 * np.clip(1.6 - np.abs(X - 450) / 420, 0, 1)[..., None]
    save('5 Steel', img)


def neon():
    rng = np.random.default_rng(9)
    hor = 640.0
    img = ramp(Y / H, [(0, (9, 5, 28)), (.45, (44, 10, 74)), (.59, (150, 26, 110)), (.595, (14, 6, 34)), (1, (6, 3, 18))])
    stars = np.zeros((H, HW), np.float32)
    for _ in range(190):
        stars[rng.integers(0, 520), rng.integers(0, HW)] = rng.uniform(.3, 1)
    img += (stars + glow(stars, 1.3, 5))[..., None] * (230, 220, 255)
    z = np.clip(Y - hor, 1e-3, None)                                    # the floor's grid, running to the horizon
    row = 2600 / z + .35
    gx = np.abs(((X - HW) / z * 1.9 + .5) % 1 - .5) * z / 1.9
    gy = np.abs((row + .5) % 1 - .5) / (2600 / z ** 2)
    line = (np.exp(-(gx / 1.5) ** 2) + np.exp(-(gy / 1.5) ** 2)) * (Y > hor) * np.clip((Y - hor) / 200, 0, 1)
    img += (np.clip(line, 0, 1) + glow(np.clip(line, 0, 1), 7, 1.2))[..., None] * (34, 196, 255)

    def sticks(d, s):                                                   # two crossed sticks, as tubes
        for m in (-1, 1):
            p = [(462 + m * 54, 86), (462 - m * 46, 462), (462 - m * 62, 492), (462 - m * 108, 500)]
            d.line([(x * s, y * s) for x, y in p], fill=255, width=9 * s, joint='curve')
            for x, y in (p[0], p[-1]):
                d.ellipse([(x - 4.5) * s, (y - 4.5) * s, (x + 4.5) * s, (y + 4.5) * s], fill=255)
    a = shapes(sticks)
    p = shapes(lambda d, s: [d.ellipse([(462 - 44) * s, (556 - 17) * s, (462 + 44) * s, (556 + 17) * s], outline=255, width=6 * s),
                             d.arc([(462 - 44) * s, (574 - 17) * s, (462 + 44) * s, (574 + 17) * s], 0, 180, fill=255, width=6 * s),
                             d.line([421 * s, 556 * s, 421 * s, 574 * s], fill=255, width=6 * s), d.line([503 * s, 556 * s, 503 * s, 574 * s], fill=255, width=6 * s)])
    for m, c in ((a, (255, 52, 158)), (p, (255, 176, 40))):
        img += (glow(m, 22, 2.4) + glow(m, 6, 1.0))[..., None] * c
        img = over(img, m, tuple(.45 * v + .55 * 255 for v in c))
    for y, c in ((26, (34, 196, 255)), (H - 26, (255, 52, 158))):
        t = np.exp(-((Y - y) / 2.4) ** 2)
        img += (t + np.exp(-np.abs(Y - y) / 14) * .7)[..., None] * c
    save('6 Neon', img, 0.7)


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    todo = [Process(target=f) for f in (fire, ice, rink, arena, steel, neon) if len(sys.argv) < 2 or f.__name__ in sys.argv[1:]]
    for p in todo:
        p.start()
    for p in todo:
        p.join()
