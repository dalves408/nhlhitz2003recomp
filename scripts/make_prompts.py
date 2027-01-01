"""Draw the button icons and controllers the game shows for the device in use -> native/ui/art/prompts/*.png.

Everything here is drawn by this program: no photos, no logos, nothing from the disc. Needs Pillow and NumPy. ~10 s.

  pad_<style>.png   1024 x 1280: the controller, 1024 x 1024 with a white rim, then the same four times at 256 x 256
                    with an empty name plate and a rim in the colour of ports 1 to 4
  buttons.png       128 x 128 cells; a row per family, a column per Xbox button (see BUTTONS)
  keys.png          128 x 128 cells, 16 x 16: the key cap for every Windows virtual-key code; empty cell: no such key
  pad_keyboard.png  like the pads; the caps of the keys in use are put on it by the game (src/prompts.c)
"""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import math

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

OUT = Path(__file__).resolve().parent.parent / 'native/ui/art/prompts'
FONTS = Path('C:/Windows/Fonts')
SS = 3                                                   # drawn larger, then reduced
PORTS = [(20, 84, 200), (176, 18, 18), (22, 140, 22), (176, 168, 20)]
BUTTONS = ['A', 'B', 'X', 'Y', 'WHITE', 'BLACK', 'L', 'R', 'LR', 'START', 'BACK']
GREEN, RED, BLUE, AMBER = (52, 170, 30), (176, 26, 30), (36, 84, 222), (232, 160, 10)


def font(size, name='ariblk.ttf'):
    return ImageFont.truetype(str(FONTS / name), int(size))


# ---- curves ----------------------------------------------------------------------------------------------------------
def smooth(pts, steps=14, closed=True):
    """Catmull-Rom through the points; a point given twice stays a corner."""
    n, out = len(pts), []
    for i in range(n if closed else n - 1):
        p0, p1, p2, p3 = (np.array(pts[(i + k) % n] if closed else pts[min(max(i + k, 0), n - 1)], float)
                          for k in (-1, 0, 1, 2))
        for s in range(steps):
            t = s / steps
            out.append(tuple(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t
                                    + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3)))
    return out


def mirror(left):
    """The left half from the top middle round to the bottom middle -> the whole outline."""
    return left + [(1000 - x, y) for x, y in reversed(left[1:-1])]


def grad(size, top, bottom):
    w, h = size
    t = np.linspace(0, 1, h)[:, None, None]
    a = (np.array(top, float) * (1 - t) + np.array(bottom, float) * t).repeat(w, 1)
    return Image.fromarray(a.clip(0, 255).astype('uint8'), 'RGB')


def put(im, mask, fill):
    im.paste(fill if isinstance(fill, Image.Image) else Image.new('RGB', im.size, fill), (0, 0), mask)


class Canvas:
    """A 1000 x 1000 drawing at any size, with an alpha channel of its own."""
    def __init__(self, px):
        self.k = px / 1000
        self.im = Image.new('RGB', (px, px))
        self.a = Image.new('L', (px, px), 0)

    def mask(self, fn):
        m = Image.new('L', self.im.size, 0)
        fn(ImageDraw.Draw(m))
        return m

    def poly(self, pts):
        k = self.k
        return self.mask(lambda d: d.polygon([(x * k, y * k) for x, y in pts], fill=255))

    def disc(self, x, y, r, ry=None):
        k, ry = self.k, ry or r
        return self.mask(lambda d: d.ellipse([(x - r) * k, (y - ry) * k, (x + r) * k, (y + ry) * k], fill=255))

    def rrect(self, x0, y0, x1, y1, r):
        k = self.k
        return self.mask(lambda d: d.rounded_rectangle([x0 * k, y0 * k, x1 * k, y1 * k], r * k, fill=255))

    def fill(self, m, c, solid=True):
        put(self.im, m, c)
        if solid:
            self.a = ImageChops.lighter(self.a, m)

    def shade(self, m, top, bottom):
        b = m.getbbox()
        if not b:
            return
        g = Image.new('RGB', self.im.size)
        g.paste(grad((b[2] - b[0], b[3] - b[1]), top, bottom), b[:2])
        self.fill(m, g)

    def blur(self, m, r):
        return m.filter(ImageFilter.GaussianBlur(max(0.1, r * self.k)))

    def grow(self, m, r):
        """The shape made r wider all round (or narrower)."""
        v = self.blur(m, abs(r))
        t = 24 if r > 0 else 231
        return v.point(lambda p: min(255, max(0, (p - t) * 9 + 128)))

    def light(self, m, amount, colour=(255, 255, 255)):
        put(self.im, m.point(lambda p: int(p * amount)), colour)


# ---- the parts of a controller ---------------------------------------------------------------------------------------
def body(c, pts, top, bottom, rim=0.5):
    m = c.poly(smooth(pts))
    c.shade(m, top, bottom)
    inner = ImageChops.multiply(m, ImageChops.invert(c.blur(c.grow(m, -14), 10)))
    c.light(ImageChops.multiply(inner, c.mask(lambda d: d.rectangle([0, 0, 1e5, 330 * c.k], fill=255)).filter(
        ImageFilter.GaussianBlur(60 * c.k))), rim)                                      # light from above
    low = ImageChops.multiply(m, c.blur(ImageChops.offset(ImageChops.invert(m), 0, int(-26 * c.k)), 16))
    c.light(low, 0.55, (0, 0, 0))
    rng = np.random.default_rng(3)
    n = Image.fromarray(rng.integers(0, 26, (c.im.height // 3, c.im.width // 3), 'uint8')).resize(c.im.size)
    c.light(ImageChops.multiply(m, n.point(lambda p: p * 4)), 0.12)                     # grain
    return m


def stick(c, x, y, r, dark=(34, 36, 40), ring=(70, 74, 80)):
    c.light(c.blur(c.disc(x, y + 8, r * 1.15), 9), 0.6, (0, 0, 0))
    c.shade(c.disc(x, y, r), ring, (12, 12, 14))
    c.fill(c.disc(x, y, r * .9), (9, 9, 11))
    c.shade(c.disc(x, y - 3, r * .76), tuple(v + 46 for v in dark), tuple(v // 2 for v in dark))
    c.shade(c.disc(x, y - 3, r * .58), (20, 21, 24), tuple(v + 34 for v in dark))
    c.light(c.blur(c.disc(x - r * .2, y - r * .45, r * .3, r * .13), 5), .5)


def plus(c, x, y, r, w, colour=(40, 42, 47), well=None, split=False):
    if well:
        c.shade(c.disc(x, y, well), (16, 17, 19), (66, 69, 75))
    k = c.k

    def cross(d, r=r, w=w):
        for a, b in ((r, w), (w, r)):
            d.rounded_rectangle([(x - a) * k, (y - b) * k, (x + a) * k, (y + b) * k], w * .32 * k, fill=255)
    m = c.mask(cross)
    if split:                                            # four separate keys
        cut = c.mask(lambda d: [d.line([((x - r) * k, (y - r) * k), ((x + r) * k, (y + r) * k)], fill=255, width=int(13 * k)),
                                d.line([((x - r) * k, (y + r) * k), ((x + r) * k, (y - r) * k)], fill=255, width=int(13 * k))])
        m = ImageChops.subtract(m, ImageChops.lighter(cut, c.disc(x, y, w * .55)))
    c.light(c.blur(ImageChops.offset(m, 0, int(7 * k)), 6), .7, (0, 0, 0))
    c.shade(m, tuple(v + 40 for v in colour), tuple(max(0, v - 18) for v in colour))
    for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):    # the arrows
        px, py, s = x + dx * r * .68, y + dy * r * .68, w * .34
        c.fill(c.poly([(px + dx * s, py + dy * s), (px - dx * s * .6 + dy * s, py - dy * s * .6 + dx * s),
                       (px - dx * s * .6 - dy * s, py - dy * s * .6 - dx * s)]), (150, 154, 160))


def symbol(c, kind, x, y, r, colour):
    """A letter, or cross, circle, square, triangle."""
    k = c.k
    w = max(1, int(r * .3 * k))

    def d_(d):
        s = r * .5
        if kind == 'cross':
            for q in (1, -1):
                d.line([((x - s) * k, (y - s * q) * k), ((x + s) * k, (y + s * q) * k)], fill=255, width=w)
        elif kind == 'circle':
            s = r * .6
            d.ellipse([(x - s) * k, (y - s) * k, (x + s) * k, (y + s) * k], outline=255, width=w)
        elif kind == 'square':
            d.rectangle([(x - s) * k, (y - s) * k, (x + s) * k, (y + s) * k], outline=255, width=w)
        elif kind == 'triangle':
            p = [(x + math.sin(a) * r * .7, y + r * .1 - math.cos(a) * r * .7) for a in (0, 2 * math.pi / 3, 4 * math.pi / 3)]
            d.line([(a * k, b * k) for a, b in p + p[:2]], fill=255, width=w, joint='curve')
        else:
            d.text((x * k, y * k), kind, font=font(r * 1.15 * k), fill=255, anchor='mm')
    m = c.mask(d_)
    c.fill(m, colour, False)


def button(c, x, y, r, ball, kind=None, ink=(255, 255, 255)):
    c.light(c.blur(c.disc(x, y + 6, r * 1.12), 6), .7, (0, 0, 0))
    c.fill(c.disc(x, y, r * 1.1), (10, 10, 12))
    c.shade(c.disc(x, y, r), tuple(min(255, int(v * 1.25 + 24)) for v in ball), tuple(int(v * .5) for v in ball))
    if kind:
        symbol(c, kind, x, y, r, ink)
    c.light(c.blur(c.disc(x - r * .1, y - r * .58, r * .55, r * .24), r * .1), .55)


def pill(c, x, y, w, h, top=(70, 74, 80), bottom=(24, 25, 28)):
    c.shade(c.rrect(x - w, y - h, x + w, y + h, min(w, h)), top, bottom)


def four(c, x, y, gap, r, balls, kinds, inks):
    """Bottom, right, left, top: where A, B, X and Y are."""
    for (dx, dy), b, k, i in zip(((0, 1), (1, 0), (-1, 0), (0, -1)), balls, kinds, inks):
        button(c, x + dx * gap, y + dy * gap, r, b, k, i)


WHITE4, DARK4 = [(255, 255, 255)] * 4, [(38, 40, 46)] * 4
PS_KINDS = ['cross', 'circle', 'square', 'triangle']
PS_INKS = [(120, 170, 255), (255, 92, 92), (255, 140, 214), (66, 222, 172)]
GRIP = ((92, 97, 106), (26, 28, 32))


def shoulders(c, left, top, bottom):
    for p in (left, [(1000 - x, y) for x, y in left]):
        c.shade(c.poly(smooth(p)), top, bottom)


def pad_xbox360(c):
    shoulders(c, [(120, 235), (190, 165), (320, 158), (392, 200), (340, 250), (200, 260)], (60, 62, 66), (16, 16, 18))
    body(c, mirror([(500, 232), (420, 228), (360, 202), (300, 178), (200, 184), (130, 212), (85, 280), (40, 430), (8, 640),
                    (5, 760), (30, 832), (72, 856), (125, 840), (205, 765), (295, 700), (400, 676), (500, 672)]),
         (226, 229, 234), (132, 137, 146), .7)
    stick(c, 205, 345, 80, (70, 72, 78), (150, 154, 162))
    stick(c, 655, 540, 80, (70, 72, 78), (150, 154, 162))
    plus(c, 345, 540, 74, 27, (120, 124, 132), 98)
    c.shade(c.rrect(372, 326, 628, 386, 30), (150, 154, 162), (196, 200, 206))
    pill(c, 398, 356, 18, 14)
    pill(c, 602, 356, 18, 14)
    c.shade(c.disc(500, 356, 52), (238, 240, 243), (136, 140, 148))
    c.shade(c.disc(500, 356, 38), (190, 240, 130), (70, 150, 30))
    four(c, 800, 345, 72, 40, [GREEN, RED, BLUE, AMBER], 'ABXY', WHITE4)


def pad_xboxone(c):
    shoulders(c, [(110, 262), (185, 176), (330, 168), (400, 222), (330, 262), (200, 270)], (74, 78, 85), (16, 17, 19))
    body(c, mirror([(500, 228), (380, 226), (335, 206), (240, 198), (180, 214), (138, 266), (90, 365), (35, 540), (12, 680),
                    (18, 766), (50, 808), (92, 818), (138, 798), (200, 730), (268, 668), (325, 652), (500, 652)]), *GRIP)
    stick(c, 240, 368, 80)
    stick(c, 638, 515, 80)
    plus(c, 360, 518, 72, 27, (46, 49, 55), 90)
    c.shade(c.disc(500, 284, 46), (250, 251, 253), (150, 156, 166))
    c.fill(c.disc(500, 284, 34), (40, 43, 48))
    c.shade(c.disc(500, 284, 26), (240, 243, 248), (170, 176, 186))
    for x in (424, 576):
        c.shade(c.disc(x, 370, 22), (96, 101, 110), (30, 32, 36))
    pill(c, 500, 410, 22, 12)
    four(c, 760, 368, 68, 38, DARK4, 'ABXY', [(110, 226, 76), (255, 82, 74), (92, 150, 255), (255, 202, 44)])


def pad_ps4(c):
    shoulders(c, [(140, 262), (146, 216), (190, 200), (245, 206), (262, 250), (200, 270)], (78, 82, 90), (16, 17, 19))
    body(c, mirror([(500, 246), (270, 246), (238, 240), (165, 242), (132, 262), (86, 315), (50, 410), (16, 600), (12, 690),
                    (35, 758), (90, 795), (146, 778), (186, 728), (236, 622), (276, 594), (330, 590), (500, 590)]), *GRIP)
    for x in (190, 810):
        c.shade(c.disc(x, 384, 112), (40, 42, 47), (70, 74, 81))
    c.shade(c.rrect(344, 246, 656, 404, 20), (58, 61, 67), (32, 34, 38))
    c.light(c.rrect(352, 252, 648, 264, 6), .9, (70, 130, 255))                       # the light bar
    plus(c, 190, 384, 86, 30, (44, 46, 52), None, True)
    for x in (310, 690):
        pill(c, x, 294, 11, 24)
    for i in range(3):
        for j in range(5 - i % 2):
            c.fill(c.disc(468 + j * 16 + (i % 2) * 8, 430 + i * 13, 4), (12, 12, 14))
    stick(c, 340, 512, 82)
    stick(c, 660, 512, 82)
    c.shade(c.disc(500, 512, 26), (110, 115, 124), (34, 36, 40))
    four(c, 810, 384, 70, 37, DARK4, PS_KINDS, PS_INKS)


def pad_ps5(c):
    shoulders(c, [(125, 262), (132, 206), (190, 186), (250, 194), (272, 240), (200, 262)], (70, 73, 80), (18, 19, 22))
    body(c, mirror([(500, 210), (335, 212), (292, 222), (250, 212), (165, 212), (122, 232), (82, 275), (42, 425), (12, 620),
                    (18, 728), (60, 790), (118, 810), (152, 788), (192, 682), (232, 614), (300, 592), (500, 592)]),
         (246, 248, 252), (168, 175, 188), .6)
    c.shade(c.poly(smooth(mirror([(500, 408), (352, 408), (316, 392), (300, 410), (256, 470), (222, 560), (205, 640), (240, 612),
                                  (300, 593), (500, 592)]))), (52, 55, 62), (18, 19, 22))
    c.shade(c.poly(smooth(mirror([(500, 212), (326, 214), (316, 228), (326, 360), (352, 398), (500, 400)]))),
            (240, 243, 249), (200, 206, 217))
    edge = c.poly(smooth(mirror([(500, 212), (326, 214), (316, 228), (326, 360), (352, 398), (500, 400)])))
    c.light(ImageChops.subtract(c.grow(edge, 5), edge), .9, (70, 130, 255))
    plus(c, 190, 366, 84, 30, (196, 202, 212), None, True)
    for x in (268, 732):
        pill(c, x, 272, 10, 24, (150, 156, 167), (210, 215, 224))
    stick(c, 340, 498, 82)
    stick(c, 660, 498, 82)
    pill(c, 500, 498, 26, 14, (120, 125, 135), (40, 42, 47))
    four(c, 812, 366, 70, 37, [(216, 221, 230)] * 4, PS_KINDS, [(70, 78, 92)] * 4)


def pad_switchpro(c):
    shoulders(c, [(110, 222), (160, 166), (260, 152), (372, 160), (380, 200), (230, 216)], (74, 78, 85), (16, 17, 19))
    body(c, mirror([(500, 186), (270, 184), (190, 184), (116, 208), (70, 275), (50, 390), (12, 580), (2, 730), (16, 805),
                    (52, 838), (102, 826), (152, 776), (215, 690), (252, 640), (300, 632), (500, 632)]), *GRIP)
    stick(c, 222, 356, 84)
    stick(c, 628, 490, 84)
    plus(c, 344, 494, 74, 26, (46, 49, 55))
    for x, k in ((372, '-'), (628, '+')):
        c.shade(c.disc(x, 284, 20), (100, 105, 114), (30, 32, 36))
        symbol(c, k, x, 282, 24, (225, 228, 233))
    c.shade(c.rrect(404, 340, 440, 376, 6), (100, 105, 114), (30, 32, 36))
    c.shade(c.disc(578, 358, 20), (100, 105, 114), (30, 32, 36))
    four(c, 772, 356, 74, 39, DARK4, 'BAYX', WHITE4)


def pad_joycon(c):
    body(c, mirror([(500, 214), (300, 214), (246, 226), (226, 300), (210, 480), (160, 620), (120, 745), (135, 806), (182, 826),
                    (236, 800), (290, 700), (345, 640), (500, 632)]), (70, 74, 81), (24, 26, 30))
    for side, top, low in ((0, (52, 208, 240), (4, 120, 160)), (1, (255, 104, 92), (176, 30, 34))):
        x0, x1 = (118, 300) if not side else (700, 882)
        m = ImageChops.lighter(c.rrect(x0, 190, x1, 690, 86),
                               c.rrect(x1 - 90 if not side else x0, 190, x1 if not side else x0 + 90, 690, 10))
        c.shade(m, top, low)
        c.light(ImageChops.multiply(m, ImageChops.invert(c.blur(c.grow(m, -12), 8))), .35)
    stick(c, 210, 312, 60)
    stick(c, 790, 488, 60)
    for (dx, dy) in ((0, 1), (1, 0), (-1, 0), (0, -1)):
        button(c, 210 + dx * 46, 488 + dy * 46, 23, (38, 40, 46))
        c.fill(c.poly([(210 + dx * 57, 488 + dy * 57), (210 + dx * 40 + dy * 10, 488 + dy * 40 + dx * 10),
                       (210 + dx * 40 - dy * 10, 488 + dy * 40 - dx * 10)]), (210, 213, 219))
    four(c, 790, 312, 46, 24, DARK4, 'BAYX', WHITE4)
    c.fill(c.rrect(256, 224, 286, 232, 3), (20, 20, 22))
    c.fill(c.rrect(714, 224, 744, 232, 3), (20, 20, 22))
    c.fill(c.rrect(725, 213, 733, 243, 3), (20, 20, 22))
    c.shade(c.rrect(380, 330, 620, 520, 26), (40, 42, 47), (62, 65, 72))


def pad_keyboard(c):
    m = c.rrect(8, 250, 992, 700, 44)
    c.shade(m, *GRIP)
    c.light(ImageChops.multiply(m, ImageChops.invert(c.blur(c.grow(m, -12), 8))), .3)
    rows = [(13, 0), (13, .5), (12, .8), (11, 1.2)]
    for r, (n, off) in enumerate(rows):                  # the caps: where src/prompts.c puts the letters
        for i in range(14):
            x0 = 36 + (i + off) * 64.5
            x1 = min(x0 + 57, 964)
            if x1 - x0 < 30:
                continue
            if i == 13 or (i + 1 + off) * 64.5 + 36 + 30 > 964:
                x1 = 964
            if i == 0 and off:
                c.shade(c.rrect(36, 276 + r * 66, x0 - 8, 334 + r * 66, 9), (66, 70, 78), (34, 36, 41)) if off > .6 else None
            c.shade(c.rrect(x0, 276 + r * 66, x1, 334 + r * 66, 9), (66, 70, 78), (34, 36, 41))
    x = 36
    for w in (88, 72, 72, 380, 72, 72, 88):
        c.shade(c.rrect(x, 540, x + w, 600, 9), (66, 70, 78), (34, 36, 41))
        x += w + 14
    pill(c, 500, 650, 120, 9, (20, 21, 24), (60, 63, 70))


PADS = dict(xbox360=pad_xbox360, xboxone=pad_xboxone, ps4=pad_ps4, ps5=pad_ps5, switchpro=pad_switchpro, joycon=pad_joycon,
            keyboard=pad_keyboard)
TILT = 9                                                 # the large one leans the way the game's own does


def rimmed(c, rgb, width):
    """The drawing with a rim round it: RGBA."""
    a = c.grow(c.a, width)
    out = Image.new('RGB', c.im.size, rgb)
    out.paste(c.im, (0, 0), c.a)
    out.putalpha(ImageChops.lighter(a, c.a))
    return out


def fit(im, w, h, angle=0):
    if angle:
        im = im.rotate(angle, Image.BICUBIC, expand=True)
    im = im.crop(im.getbbox())
    k = min(w / im.width, h / im.height)
    # premultiplied: no dark fringe
    a = np.asarray(im, float)
    a = np.dstack([a[..., :3] * a[..., 3:] / 255, a[..., 3]])
    s = (max(1, round(im.width * k)), max(1, round(im.height * k)))
    ch = [Image.fromarray(a[..., i].astype('float32'), 'F').resize(s, Image.LANCZOS) for i in range(4)]
    b = np.stack([np.asarray(v) for v in ch], 2).clip(0, 255)
    al = np.maximum(b[..., 3:], 1e-3)
    b = np.dstack([(b[..., :3] * 255 / al).clip(0, 255), b[..., 3]])
    return Image.fromarray(b.round().astype('uint8'), 'RGBA')


def sheet(name):
    o = Image.new('RGBA', (1024, 1280))
    big = Canvas(1100 * 2)
    small = Canvas(256 * SS)
    for c in (big, small):
        PADS[name](c)
    im = fit(rimmed(big, (255, 255, 255), 13), 980, 980, 0 if name == 'keyboard' else TILT)
    o.paste(im, ((1024 - im.width) // 2, (1024 - im.height) // 2))
    for p, rgb in enumerate(PORTS):
        im = rimmed(small, rgb, 17)
        b = im.getbbox()
        # the game's own covers (8,50)-(246,216) of 256; its name plate is at (40,132)-(216,180)
        im = im.crop(b).resize((238, 166), Image.LANCZOS)
        cell = Image.new('RGBA', (256, 256))
        cell.paste(im, (9, 50))
        q = Image.new('L', (256 * 4, 256 * 4), 0)
        ImageDraw.Draw(q).rounded_rectangle([40 * 4, 130 * 4, 216 * 4, 181 * 4], 25 * 4, fill=255)
        cell.paste(Image.new('RGBA', cell.size, rgb + (255,)), (0, 0), q.resize(cell.size, Image.LANCZOS))
        q = Image.new('L', (256 * 4, 256 * 4), 0)
        ImageDraw.Draw(q).rounded_rectangle([46 * 4, 136 * 4, 210 * 4, 175 * 4], 19 * 4, fill=255)
        cell.paste(Image.new('RGBA', cell.size, (0, 0, 0, 255)), (0, 0), q.resize(cell.size, Image.LANCZOS))
        o.paste(cell, (p * 256, 1024))
    o.save(OUT / f'pad_{name}.png', optimize=True)
    return name


# ---- the icons -------------------------------------------------------------------------------------------------------
def icon_canvas():
    return Canvas(128 * 6)


def icon_done(c):
    im = c.im.copy()
    im.putalpha(c.a)
    return im.resize((128, 128), Image.LANCZOS)


def ball(colour, kind=None, ink=(255, 255, 255), tilt=-9):
    """The game's tilted glossy ball with a black rim."""
    c = icon_canvas()
    c.fill(c.disc(500, 500, 400, 486), (0, 0, 0))
    c.shade(c.disc(500, 500, 350, 436), tuple(min(255, int(v * 1.35 + 30)) for v in colour), tuple(int(v * .42) for v in colour))
    c.light(c.blur(c.disc(390, 240, 130, 90), 22), .9)
    if kind:
        for grow, ink_ in ((1, (0, 0, 0)), (0, ink)):
            m = Canvas(c.im.width)
            symbol(m, kind, 505, 520, 400 if len(kind) > 1 else 420, (255, 255, 255))
            g = m.im.convert('L')
            if grow:
                g = c.grow(g, 24)
            g = g.transform(g.size, Image.AFFINE, (1, .16, -.16 * 520 * c.k, 0, 1, 0), Image.BICUBIC)   # italic
            c.fill(ImageChops.multiply(g, c.disc(500, 500, 372, 458)), ink_, False)
    im = icon_done(c)
    return im.rotate(-tilt, Image.BICUBIC)


def plate(text, x0=150, x1=850, c=None):
    """The game's upright plate, for triggers and shoulder buttons."""
    own = c is None
    c = c or icon_canvas()
    c.fill(c.rrect(x0, 20, x1, 980, 90), (0, 0, 0))
    c.fill(c.rrect(x0 + 26, 46, x1 - 26, 954, 74), (236, 238, 242))
    c.shade(c.rrect(x0 + 74, 94, x1 - 74, 906, 44), (48, 50, 56), (0, 0, 0))
    k, w = c.k, (x1 - x0 - 170)
    size = 560
    while font(size * k).getlength(text) > w * k:
        size -= 10
    m = c.mask(lambda d: d.text(((x0 + x1) / 2 * k, 500 * k), text, font=font(size * k), fill=255, anchor='mm'))
    c.fill(m, (255, 255, 255), False)
    return icon_done(c) if own else None


def both(a, b):
    c = icon_canvas()
    plate(a, 0, 496, c)
    plate(b, 504, 1000, c)
    return icon_done(c)


def oval(kind):
    """Start and Back: a flat black oval with a mark."""
    c = icon_canvas()
    c.fill(c.disc(500, 500, 490, 400), (0, 0, 0))
    c.shade(c.disc(500, 500, 440, 350), (104, 108, 118), (16, 17, 20))
    c.light(c.blur(c.disc(420, 300, 170, 60), 20), .8)
    k = c.k

    def d_(d):
        if kind in ('menu', 'options'):
            for y in (400, 500, 600):
                d.rounded_rectangle([340 * k, (y - 22) * k, 660 * k, (y + 22) * k], 20 * k, fill=255)
        elif kind == 'view':
            d.rectangle([330 * k, 380 * k, 560 * k, 560 * k], outline=255, width=int(40 * k))
            d.rectangle([450 * k, 460 * k, 680 * k, 640 * k], fill=255)
        elif kind == 'share':
            d.rounded_rectangle([380 * k, 440 * k, 620 * k, 640 * k], 20 * k, outline=255, width=int(40 * k))
            d.polygon([(500 * k, 330 * k), (400 * k, 440 * k), (600 * k, 440 * k)], fill=255)
        elif kind in '<>':
            s = 1 if kind == '>' else -1
            d.polygon([((500 - 90 * s) * k, 370 * k), ((500 - 90 * s) * k, 630 * k), ((500 + 130 * s) * k, 500 * k)], fill=255)
        else:
            d.text((500 * k, 490 * k), kind, font=font(520 * k), fill=255, anchor='mm')
    c.fill(c.mask(d_), (240, 242, 246), False)
    return icon_done(c)


def buttons():
    ink = (236, 255, 226)
    xb = [ball(GREEN, 'A', ink), ball(RED, 'B'), ball(BLUE, 'X'), ball(AMBER, 'Y')]
    ps = [ball((34, 37, 46), k, i) for k, i in zip(PS_KINDS, PS_INKS)]
    p5 = [ball((34, 37, 46), k, (240, 244, 252)) for k in PS_KINDS]
    sw = [ball((48, 51, 60), k) for k in 'BAYX']
    fam = [xb + [plate('RB'), plate('LB'), plate('LT'), plate('RT'), both('LT', 'RT'), oval('>'), oval('<')],
           xb + [plate('RB'), plate('LB'), plate('LT'), plate('RT'), both('LT', 'RT'), oval('menu'), oval('view')],
           ps + [plate('R1'), plate('L1'), plate('L2'), plate('R2'), both('L2', 'R2'), oval('options'), oval('share')],
           p5 + [plate('R1'), plate('L1'), plate('L2'), plate('R2'), both('L2', 'R2'), oval('options'), oval('share')],
           sw + [plate('R'), plate('L'), plate('ZL'), plate('ZR'), both('ZL', 'ZR'), oval('+'), oval('-')]]
    o = Image.new('RGBA', (128 * len(BUTTONS), 128 * len(fam)))
    for r, row in enumerate(fam):
        for i, im in enumerate(row):
            o.paste(im, (i * 128, r * 128))
    o.save(OUT / 'buttons.png', optimize=True)
    return 'buttons'


KEYS = {0x01: 'LMB', 0x02: 'RMB', 0x04: 'MMB', 0x05: 'M4', 0x06: 'M5', 0x08: 'BKSP', 0x09: 'TAB', 0x0D: 'ENTER', 0x10: 'SHIFT',
        0x11: 'CTRL', 0x12: 'ALT', 0x13: 'PAUSE', 0x14: 'CAPS', 0x1B: 'ESC', 0x20: 'SPACE', 0x21: 'PGUP', 0x22: 'PGDN',
        0x23: 'END', 0x24: 'HOME', 0x25: 'left', 0x26: 'up', 0x27: 'right', 0x28: 'down', 0x2C: 'PRT', 0x2D: 'INS', 0x2E: 'DEL',
        0x5B: 'WIN', 0x5C: 'WIN', 0x5D: 'MENU', 0x6A: 'N*', 0x6B: 'N+', 0x6D: 'N-', 0x6E: 'N.', 0x6F: 'N/', 0x90: 'NUM',
        0x91: 'SCR', 0xA0: 'LSH', 0xA1: 'RSH', 0xA2: 'LCT', 0xA3: 'RCT', 0xA4: 'LALT', 0xA5: 'RALT', 0xBA: ';', 0xBB: '=',
        0xBC: ',', 0xBD: '-', 0xBE: '.', 0xBF: '/', 0xC0: '`', 0xDB: '[', 0xDC: '\\', 0xDD: ']', 0xDE: "'", 0xE2: '<'}
KEYS.update({v: chr(v) for v in [*range(0x30, 0x3A), *range(0x41, 0x5B)]})
KEYS.update({0x60 + i: f'N{i}' for i in range(10)})
KEYS.update({0x70 + i: f'F{i + 1}' for i in range(24)})


def keycap(text):
    c = icon_canvas()
    c.fill(c.rrect(30, 60, 970, 960, 150), (0, 0, 0))
    c.shade(c.rrect(64, 94, 936, 926, 122), (150, 155, 166), (66, 69, 77))               # the sides
    top = c.rrect(130, 110, 870, 800, 96)
    c.shade(top, (252, 253, 255), (196, 201, 211))
    k = c.k
    arrow = {'left': (-1, 0), 'right': (1, 0), 'up': (0, -1), 'down': (0, 1)}.get(text)
    if arrow:
        dx, dy = arrow
        m = c.poly([(500 + dx * 200, 455 + dy * 200), (500 - dx * 130 + dy * 210, 455 - dy * 130 + dx * 210),
                    (500 - dx * 130 - dy * 210, 455 - dy * 130 - dx * 210)])
    else:
        size = 620
        while font(size * k).getlength(text) > 660 * k:
            size -= 10
        m = c.mask(lambda d: d.text((500 * k, 455 * k), text, font=font(size * k), fill=255,
                                    anchor='mm'))
        b = m.getbbox()                                  # by the letter's own middle, not the line's
        m = ImageChops.offset(m, 0, int(455 * k - (b[1] + b[3]) / 2)) if text not in (',', '.', "'", '`', '-') else m
    c.fill(m, (16, 18, 24), False)
    return icon_done(c)


def keys():
    o = Image.new('RGBA', (2048, 2048))
    for vk, text in KEYS.items():
        o.paste(keycap(text), (vk % 16 * 128, vk // 16 * 128))
    o.save(OUT / 'keys.png', optimize=True)
    return 'keys'


def job(name):
    return buttons() if name == 'buttons' else keys() if name == 'keys' else sheet(name)


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(5) as ex:
        for n in ex.map(job, ['keys', 'buttons', *PADS]):
            print(n)
