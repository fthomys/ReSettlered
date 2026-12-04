#!/usr/bin/env python3
"""Draw the ReSettlered logo: a gold blackletter R.

    tools/logo.py [--font FONT.ttf] [--out assets]

The R takes after the lettering of the game's title, gold from light at
the top to deep orange at the bottom, with a dark brown outline and a
drop shadow, drawn in UnifrakturCook (third_party/unifrakturcook, SIL Open
Font License). The game's own lettering belongs to Blue Byte, so the logo
only takes its style.

Writes logo.png (1024 pixels, for Discord) and icon-<size>.png for the
window icon, which the build puts into the program. Each size is drawn on
its own at four times the size and scaled down, so the outline keeps its
weight in the small ones. Needs Pillow; only for changing the logo, the
build uses the PNG files.
"""
import argparse
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

CHECKOUT = Path(__file__).resolve().parent.parent
ICON_SIZES = (16, 24, 32, 48, 64, 128, 256)
LOGO_SIZE = 1024

GOLD = [(0.0, (255, 248, 170)), (0.3, (255, 216, 64)), (0.68, (242, 152, 22)), (1.0, (176, 76, 6))]
OUTLINE = (52, 24, 4, 255)
SHADOW = (16, 8, 0, 180)
HIGHLIGHT = (255, 255, 230, 190)


def gradient(size, top, bottom):
    """GOLD from row `top` to row `bottom`, as an image of size x size"""
    col = Image.new("RGBA", (1, size))
    for y in range(size):
        f = min(1.0, max(0.0, (y - top) / max(1, bottom - top)))
        for (a, ca), (b, cb) in zip(GOLD, GOLD[1:]):
            if a <= f <= b:
                k = (f - a) / (b - a)
                col.putpixel((0, y), tuple(round(ca[i] + (cb[i] - ca[i]) * k) for i in range(3)) + (255,))
                break
    return col.resize((size, size))


def draw(font_path, size):
    n = 4 * size
    height = 0.86 * n           # the R's ink, leaving room for outline and shadow
    font = ImageFont.truetype(str(font_path), 100)
    left, top, right, bottom = font.getbbox("R")
    font = ImageFont.truetype(str(font_path), round(100 * height / (bottom - top)))
    left, top, right, bottom = font.getbbox("R")
    org = (n / 2 - (left + right) / 2, n / 2 - (top + bottom) / 2)

    def mask(stroke):
        m = Image.new("L", (n, n), 0)
        ImageDraw.Draw(m).text(org, "R", font=font, fill=255, stroke_width=stroke, stroke_fill=255)
        return m

    glyph, outline = mask(0), mask(max(1, round(height / 40)))
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    off = max(1, round(height / 30))
    shadow = ImageChops.offset(outline, off, off).filter(ImageFilter.GaussianBlur(height / 70))
    img.paste(Image.new("RGBA", (n, n), SHADOW), (0, 0), shadow)
    img.paste(Image.new("RGBA", (n, n), OUTLINE), (0, 0), outline)
    img.paste(gradient(n, org[1] + top, org[1] + bottom), (0, 0), glyph)
    # a thin light edge at the upper left of each stroke, like the game's lettering
    k = max(1, round(height / 110))
    edge = ImageChops.subtract(glyph, ImageChops.offset(glyph, k, k))
    img.paste(Image.new("RGBA", (n, n), HIGHLIGHT), (0, 0), edge)
    return img.resize((size, size), Image.LANCZOS)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--font", type=Path,
                    default=CHECKOUT / "third_party/unifrakturcook/UnifrakturCook-Bold.ttf")
    ap.add_argument("--out", type=Path, default=CHECKOUT / "assets")
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    draw(args.font, LOGO_SIZE).save(args.out / "logo.png", optimize=True)
    for size in ICON_SIZES:
        draw(args.font, size).save(args.out / f"icon-{size}.png", optimize=True)
    print(f"logo.png and {len(ICON_SIZES)} icons in {args.out}")


if __name__ == "__main__":
    main()
