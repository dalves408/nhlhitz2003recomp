"""Draw the artwork for the settings app, the in-game overlays and Setup (original art in the look of NHL
Hitz 20-03's menus, manual and cover; nothing is taken from the game).

    python scripts/make_ui_art.py

Writes native/ui/art/: back.png (the menu blue, a faint rink seen from above, ice scratches, light
swooshes and fire along the bottom), wordmark.png (a chrome, fire-filled HITZ with a red 20-03 plate)
and, for Setup, wizard_back.png, wizard_image.png and wizard_small_*.png. Needs Pillow and numpy and
the Windows fonts Arial Black and Bahnschrift.
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'native' / 'ui' / 'art'
ICON = ROOT / 'native' / 'resources' / 'nhl_hitz_2003.png'
FONTS = Path('C:/Windows/Fonts')

BG_TOP, BG_MID, BG_BOT = (12, 46, 108), (6, 26, 66), (2, 9, 24)
ORANGE, RED, YELLOW = (255, 122, 0), (214, 34, 24), (255, 212, 0)
CHROME = (198, 204, 214)


def font(name, size):
    return ImageFont.truetype(str(FONTS / name), size)


def gradient(w, h):
    y = np.linspace(0, 1, h)[:, None]
    mid = 0.4
    top, midc, bot = (np.array(c, float) for c in (BG_TOP, BG_MID, BG_BOT))
    a = np.where(y < mid, top + (midc - top) * (y / mid)[..., None][:, 0],
                 midc + (bot - midc) * ((y - mid) / (1 - mid))[..., None][:, 0])
    return np.broadcast_to(a[:, None, :], (h, w, 3)).copy()


def value_noise(w, h, scale, rng, stretch=1.0):
    """Smooth noise: random values on a coarse grid, bicubic-resized (stretch > 1 makes it taller)."""
    gw, gh = max(2, int(w / scale) + 2), max(2, int(h / (scale * stretch)) + 2)
    grid = Image.fromarray((rng.random((gh, gw)) * 255).astype(np.uint8), 'L')
    return np.asarray(grid.resize((w, h), Image.BICUBIC), float) / 255


def fire(w, h, rng):
    """RGBA flames rising from the bottom edge: tall tongues, hottest at the base."""
    n = np.zeros((h, w))
    amp, total = 1.0, 0.0
    for scale in (70, 34, 16, 8):
        n += value_noise(w, h, scale, rng, stretch=3.2) * amp
        total += amp
        amp *= 0.55
    n /= total
    warp = value_noise(w, h, 120, rng, stretch=1.5)
    y = np.linspace(1, 0, h)[:, None]                   # 0 at the bottom, 1 at the top
    tongues = (n - 0.5) * 2.2 + (warp - 0.5) * 0.6
    heat = np.clip(1.0 - y * 1.55 + tongues * (0.35 + y * 0.9), 0, 1)
    heat = heat ** 1.35
    stops = np.array([[0, 0, 0], [90, 6, 2], [190, 26, 12], [240, 84, 6], [255, 146, 10], [255, 206, 60]], float)
    pos = np.array([0, 0.18, 0.38, 0.6, 0.8, 1.0])
    rgb = np.stack([np.interp(heat, pos, stops[:, c]) for c in range(3)], -1)
    alpha = np.clip(heat * 1.6, 0, 1) * np.clip(1.15 - y * 0.6, 0, 1)
    img = Image.fromarray(np.dstack([rgb, alpha * 255]).astype(np.uint8), 'RGBA')
    return np.asarray(img.filter(ImageFilter.GaussianBlur(1.2)))


def rink(w, h, scale=1.0):
    """A rink seen from above, in faint lines, as RGBA."""
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    s = scale
    x0, y0, x1, y1 = int(-0.15 * w), int(0.12 * h), int(1.15 * w), int(0.98 * h)
    rad = int((y1 - y0) * 0.28)
    d.rounded_rectangle([x0, y0, x1, y1], radius=rad, outline=(170, 210, 255, 70), width=int(5 * s))
    cx = (x0 + x1) // 2 + int(0.18 * w)
    cy = (y0 + y1) // 2
    d.line([(cx, y0), (cx, y1)], fill=(220, 40, 40, 70), width=int(10 * s))          # red line
    for off in (-0.21, 0.21):                                                         # blue lines
        x = cx + int(off * (x1 - x0))
        d.line([(x, y0), (x, y1)], fill=(60, 120, 255, 70), width=int(12 * s))
    r = int((y1 - y0) * 0.17)
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(80, 140, 255, 70), width=int(4 * s))
    d.ellipse([cx - 8 * s, cy - 8 * s, cx + 8 * s, cy + 8 * s], fill=(80, 140, 255, 90))
    for fx in (-0.36, 0.36):                                                          # end-zone circles
        for fy in (-0.24, 0.24):
            px, py = cx + int(fx * (x1 - x0)), cy + int(fy * (y1 - y0))
            d.ellipse([px - r, py - r, px + r, py + r], outline=(220, 40, 40, 60), width=int(4 * s))
            d.ellipse([px - 7 * s, py - 7 * s, px + 7 * s, py + 7 * s], fill=(220, 40, 40, 80))
    return img


def scratches(w, h, rng, count=140):
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for _ in range(count):
        x, y = rng.random() * w, rng.random() * h
        r = 60 + rng.random() * 400
        a0 = rng.random() * 360
        d.arc([x - r, y - r, x + r, y + r], a0, a0 + 10 + rng.random() * 35,
              fill=(200, 225, 255, int(18 + rng.random() * 26)), width=1)
    return img


def swooshes(w, h):
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.arc([-w * 0.5, h * 0.22, w * 1.5, h * 2.1], 192, 348, fill=(70, 150, 240, 120), width=int(w * 0.012))
    d.arc([-w * 0.3, h * 0.38, w * 1.25, h * 2.4], 196, 344, fill=(150, 210, 255, 150), width=max(2, int(w * 0.003)))
    glow = img.filter(ImageFilter.GaussianBlur(w * 0.01))
    return Image.alpha_composite(glow, img)


def vignette(w, h):
    yy, xx = np.mgrid[0:h, 0:w]
    d = np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2)
    a = np.clip((d - 0.7) / 0.7, 0, 1) * 150
    return Image.fromarray(np.dstack([np.zeros((h, w, 3)), a]).astype(np.uint8), 'RGBA')


def background(w, h, seed=3, fire_share=0.3):
    rng = np.random.default_rng(seed)
    base = Image.fromarray(gradient(w, h).astype(np.uint8), 'RGB').convert('RGBA')
    base = Image.alpha_composite(base, rink(w, h, w / 1520))
    base = Image.alpha_composite(base, scratches(w, h, rng))
    base = Image.alpha_composite(base, swooshes(w, h))
    fh = int(h * fire_share)
    flames = Image.fromarray(fire(w, fh, rng), 'RGBA')
    layer = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    layer.paste(flames, (0, h - fh))
    base = Image.alpha_composite(base, layer)
    return Image.alpha_composite(base, vignette(w, h)).convert('RGB')


def wordmark(height=220):
    """HITZ in a fire fill with a black outline and a chrome rim, slanted, and a red 20-03 plate."""
    f = font('ariblk.ttf', int(height * 0.78))
    probe = ImageDraw.Draw(Image.new('L', (1, 1)))
    l, t, r, b = probe.textbbox((0, 0), 'HITZ', font=f)
    tw, th = r - l, b - t
    pad = int(height * 0.12)
    w, h = tw + pad * 4, int(th + pad * 2 + height * 0.42)
    mask = Image.new('L', (w, h), 0)
    ImageDraw.Draw(mask).text((pad * 2 - l, pad - t), 'HITZ', font=f, fill=255)
    shear = 0.22                                       # the cover's lean
    tilt = lambda im: im.transform(im.size, Image.AFFINE, (1, shear, -shear * h * 0.5, 0, 1, 0), Image.BICUBIC)
    mask = tilt(mask)
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    chrome_rim = mask.filter(ImageFilter.MaxFilter(int(height * 0.09) | 1))
    black_rim = mask.filter(ImageFilter.MaxFilter(int(height * 0.05) | 1))
    ys = np.linspace(0, 1, h)[:, None]
    chrome = np.dstack([np.broadcast_to(np.interp(ys, [0, 0.45, 0.55, 1], [250, 150, 230, 120]), (h, w))] * 3)
    out.paste(Image.fromarray(chrome.astype(np.uint8), 'RGB'), (0, 0), chrome_rim)
    out.paste((10, 10, 12), (0, 0), black_rim)
    firefill = np.dstack([np.interp(ys, [0.15, 0.45, 0.8], [255, 255, 200]) * np.ones((1, w)),
                          np.interp(ys, [0.15, 0.45, 0.8], [236, 130, 30]) * np.ones((1, w)),
                          np.interp(ys, [0.15, 0.45, 0.8], [120, 10, 10]) * np.ones((1, w))])
    out.paste(Image.fromarray(firefill.astype(np.uint8), 'RGB'), (0, 0), mask)
    # the 20-03 plate under the word
    pf = font('ariblk.ttf', int(height * 0.26))
    pl, pt, pr, pb = probe.textbbox((0, 0), '20-03', font=pf)
    plate_w, plate_h = (pr - pl) + int(height * 0.5), (pb - pt) + int(height * 0.12)
    px, py = (w - plate_w) // 2 + int(height * 0.05), h - plate_h - int(height * 0.04)
    k = plate_h // 2
    d = ImageDraw.Draw(out)
    d.polygon([(px + k, py), (px + plate_w, py), (px + plate_w - k, py + plate_h), (px, py + plate_h)],
              fill=(196, 28, 22, 255), outline=CHROME, width=max(2, height // 60))
    d.text((px + (plate_w - (pr - pl)) / 2 - pl, py + (plate_h - (pb - pt)) / 2 - pt), '20-03', font=pf, fill=(255, 255, 255))
    shadow = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    shadow.putalpha(out.getchannel('A').filter(ImageFilter.GaussianBlur(height * 0.04)).point(lambda a: a * 0.7))
    return Image.alpha_composite(shadow, out).crop(out.getbbox())


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    background(1520, 1200).save(OUT / 'back.png', optimize=True)
    wordmark(220).save(OUT / 'wordmark.png', optimize=True)
    icon = Image.open(ICON).convert('RGBA')
    icon.resize((128, 128), Image.LANCZOS).save(OUT / 'puck.png', optimize=True)

    # Setup: behind every page (Inno's 497:360), darker so the page text reads well
    back = background(1491, 1080, seed=7, fire_share=0.24)
    back = Image.blend(back, Image.new('RGB', back.size, (0, 0, 0)), 0.30)
    back.save(OUT / 'wizard_back.png', optimize=True)
    # the Welcome and Finished pages' side picture (164:314)
    w, h = 410, 785
    side = background(w, h, seed=11, fire_share=0.42).convert('RGBA')
    puck = icon.resize((250, 250), Image.LANCZOS)
    side.alpha_composite(puck, ((w - 250) // 2, 70))
    wm = wordmark(150)
    wm = wm.resize((w - 50, int(wm.height * (w - 50) / wm.width)), Image.LANCZOS)
    side.alpha_composite(wm, (25, 340))
    d = ImageDraw.Draw(side)
    small = font('bahnschrift.ttf', 24)
    for i, text in enumerate(('Original Xbox NHL Hitz 20-03,', 'native on Windows')):
        tw = d.textlength(text, font=small)
        d.text(((w - tw) / 2, 340 + wm.height + 24 + i * 32), text, font=small, fill=(230, 236, 246))
    side.convert('RGB').save(OUT / 'wizard_image.png', optimize=True)
    # the Linux Setup window's sidebar (225 x 600)
    w, h = 225, 600
    lside = background(w, h, seed=13, fire_share=0.34).convert('RGBA')
    lside.alpha_composite(icon.resize((150, 150), Image.LANCZOS), ((w - 150) // 2, 36))
    wm = wordmark(110)
    wm = wm.resize((w - 30, int(wm.height * (w - 30) / wm.width)), Image.LANCZOS)
    lside.alpha_composite(wm, (15, 200))
    d = ImageDraw.Draw(lside)
    tag = font('bahnschrift.ttf', 20)
    tw = d.textlength('LINUX SETUP', font=tag)
    d.text(((w - tw) / 2, 212 + wm.height), 'LINUX SETUP', font=tag, fill=(255, 212, 0))
    lside.convert('RGB').save(OUT / 'linux_side.png', optimize=True)
    for size in (55, 64, 80, 96, 128):
        icon.resize((size, size), Image.LANCZOS).save(OUT / f'wizard_small_{size}.png', optimize=True)
    for p in sorted(OUT.iterdir()):
        print(p.name, Image.open(p).size, p.stat().st_size)


if __name__ == '__main__':
    main()
