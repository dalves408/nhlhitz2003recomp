"""README banner and GitHub social preview, drawn from the project's own menu art (scripts/make_ui_art.py):
nothing is taken from the game.

    python scripts/make_readme_art.py

Writes docs/images/header.png (1280 x 400) and docs/images/social-preview.png (1280 x 640, for GitHub's
Settings > General > Social preview). Needs Pillow and numpy and the Windows fonts Arial Black and Bahnschrift."""
from PIL import Image, ImageDraw

from make_ui_art import ICON, ROOT, background, font, wordmark

DOCS = ROOT / 'docs' / 'images'


def banner(w, h):
    im = background(w, h, seed=7, fire_share=.34).convert('RGBA')
    puck = Image.open(ICON).convert('RGBA')              # the game icon
    s = min(int(h * .8), 330)
    puck = puck.resize((s, s), Image.LANCZOS)
    im.alpha_composite(puck, (int(w * .78) - s // 2, (h - s) // 2))
    word = wordmark(230)
    x, y = int(w * .07), h // 2 - 178
    im.alpha_composite(word, (x, y))
    d = ImageDraw.Draw(im)
    y += word.height + 16
    d.text((x + 8, y), 'NATIVE PC RECOMPILATION', font=font('ariblk.ttf', 27), fill=(255, 212, 0),
           stroke_width=3, stroke_fill=(2, 9, 24))
    d.text((x + 8, y + 44), 'Windows and Linux  |  up to 4 players, on one PC or online', font=font('bahnschrift.ttf', 23),
           fill=(240, 244, 250), stroke_width=3, stroke_fill=(2, 9, 24))
    return im.convert('RGB')


def main():
    DOCS.mkdir(parents=True, exist_ok=True)
    banner(1280, 400).save(DOCS / 'header.png', optimize=True)
    banner(1280, 640).save(DOCS / 'social-preview.png', optimize=True)


if __name__ == '__main__':
    main()
