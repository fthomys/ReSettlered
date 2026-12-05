#!/usr/bin/env python3
"""Draw the ReSettlered II logo: a gold blackletter R with a Roman II.

    tools/logo.py [--font FONT.ttf] [--out assets]

The R takes after the lettering of the game's title, gold from light at
the top to deep orange at the bottom, with a dark brown outline and a
drop shadow, drawn in UnifrakturCook (third_party/unifrakturcook, SIL Open
Font License). It fills the picture; a large II in Roman capitals (Cinzel
Black, third_party/cinzel, SIL Open Font License) lies over its lower
right leg, in the same gold, with a thinner and darker outline and a
shadow of its own, so it stands out from the R. The game's own lettering
belongs to Blue Byte, so the logo only takes its style.

Writes logo.png (1024 pixels, for Discord), icon-<size>.png for the
window icon, which the build puts into the program, and the same pictures
as icon.ico (the Windows program and its installer) and icon.icns (the
macOS app), which tools/package.sh uses. Each size is drawn on its own at
four times the size and scaled down, so the outline keeps its weight in
the small ones.

The Windows installer (packaging/windows/installer.iss) gets pictures in
the launcher window's look, each in the sizes Inno Setup asks for at 100,
150, 200 and 250 percent display scaling, since it picks the closest one:
installer-back-*.png, the dark stone behind its pages; installer-side-*.png,
a framed window with the logo for its first and last page; and
installer-small-*.png, the R for the corner of the other pages.

Needs Pillow; only for changing the logo, the build uses the files.
"""
import argparse
import random
from array import array
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

CHECKOUT = Path(__file__).resolve().parent.parent
NUMERAL_FONT = CHECKOUT / "third_party/cinzel/Cinzel-Black.ttf"
ICON_SIZES = (16, 24, 32, 48, 64, 128, 256)
LOGO_SIZE = 1024

GOLD = [(0.0, (255, 248, 170)), (0.3, (255, 216, 64)), (0.68, (242, 152, 22)), (1.0, (176, 76, 6))]
OUTLINE = (52, 24, 4, 255)
NUMERAL_OUTLINE = (30, 13, 2, 255)      # darker than the R's, so the II stands out on it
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


def fitted(path, text, height):
    """the font at the size whose ink of `text` is `height` high, and the ink's box"""
    font = ImageFont.truetype(str(path), 100)
    left, top, right, bottom = font.getbbox(text)
    font = ImageFont.truetype(str(path), round(100 * height / (bottom - top)))
    return font, font.getbbox(text)


def shifted(mask, d):
    """moved right and down by d, without wrapping round the edges"""
    out = Image.new(mask.mode, mask.size, 0)
    out.paste(mask, (d, d))
    return out


def grown(mask, r):
    """everything within about r pixels of the mask"""
    return mask.filter(ImageFilter.BoxBlur(max(1, r))).point(lambda v: 255 if v > 10 else 0)


def lettering(img, glyph, outline, colour, shadow_off, blur, top, bottom, light):
    """gold letters as the game's title has them: a shadow, a dark outline,
    gold from light to orange, a thin light edge at the upper left"""
    n = img.size[0]
    img.alpha_composite(Image.composite(Image.new("RGBA", (n, n), SHADOW), Image.new("RGBA", (n, n), (0, 0, 0, 0)),
                                        shifted(outline, shadow_off).filter(ImageFilter.GaussianBlur(blur))))
    img.paste(Image.new("RGBA", (n, n), colour), (0, 0), outline)
    img.paste(gradient(n, top, bottom), (0, 0), glyph)
    img.paste(Image.new("RGBA", (n, n), HIGHLIGHT), (0, 0), ImageChops.subtract(glyph, shifted(glyph, light)))


def draw(font_path, size):
    n = 4 * size
    height = 0.84 * n           # the R's ink: nearly all of the picture
    r_font, r_box = fitted(font_path, "R", height)
    r_org = (0.03 * n - r_box[0], 0.03 * n - r_box[1])
    stroke = max(1, round(height / 40))

    def r_mask(width):
        m = Image.new("L", (n, n), 0)
        ImageDraw.Draw(m).text(r_org, "R", font=r_font, fill=255, stroke_width=width, stroke_fill=255)
        return m

    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    lettering(img, r_mask(0), r_mask(stroke), OUTLINE, max(1, round(height / 30)), height / 70,
              r_org[1] + r_box[1], r_org[1] + r_box[3], max(1, round(height / 110)))
    # The II over the R's lower right leg, in Roman capitals, since the
    # blackletter's I reads as J. Each I is set on its own with a little
    # air between them, or their serifs run into one block.
    ii_height = 0.41 * n
    i_font, i_box = fitted(NUMERAL_FONT, "I", ii_height)
    w = i_box[2] - i_box[0]
    right, bottom = 0.945 * n, 0.95 * n
    ii = Image.new("L", (n, n), 0)
    for x in (right - w, right - 2.12 * w):
        ImageDraw.Draw(ii).text((x - i_box[0], bottom - i_box[3]), "I", font=i_font, fill=255)
    # the shadow as wide as a full outline; the outline itself thinner
    # (60 percent of the R's) and darker, so the II stays light
    shadow_ring = grown(ii, stroke)
    off = max(1, round(n / 90))
    img.alpha_composite(Image.composite(Image.new("RGBA", (n, n), SHADOW), Image.new("RGBA", (n, n), (0, 0, 0, 0)),
                                        shifted(shadow_ring, off).filter(ImageFilter.GaussianBlur(n / 120))))
    box = ii.getbbox()
    img.paste(Image.new("RGBA", (n, n), NUMERAL_OUTLINE), (0, 0), grown(ii, max(1, round(stroke * 0.6))))
    img.paste(gradient(n, box[1], box[3]), (0, 0), ii)
    img.paste(Image.new("RGBA", (n, n), HIGHLIGHT), (0, 0),
              ImageChops.subtract(ii, shifted(ii, max(1, round(ii_height / 90)))))
    return img.resize((size, size), Image.LANCZOS)


# The launcher's textures (runtime/ui.c): blotches of a few colours, each
# covering the share of the area up to its number
STONE = [((0x1a, 0x1b, 0x21), 0.55), ((0x20, 0x22, 0x29), 0.82),
         ((0x27, 0x29, 0x31), 0.96), ((0x31, 0x34, 0x3d), 1.0)]
EDGE = [((0x8e, 0x92, 0x75), 0.25), ((0xae, 0xae, 0x96), 0.70), ((0xc3, 0xc7, 0xb2), 1.0)]
FRAME_INSIDE = (0x0e, 0x10, 0x14)
TITLE_TOP, TITLE_BOTTOM, TITLE_SHADOW = (0xff, 0xe7, 0x72), (0xd8, 0x7a, 0x10), (0x34, 0x18, 0x04)

# Inno Setup's picture areas at 100, 150, 200 and 250 percent (its help
# for WizardImageFile, WizardSmallImageFile and WizardBackImageFile)
SIDE_SIZES = ((202, 386), (336, 643), (430, 824), (534, 1022))
SMALL_SIZES = (58, 97, 124, 159)
BACK_SIZES = ((596, 432), (994, 720), (1272, 922), (1630, 1148))


def mottled(w, h, grain, shades, seed):
    """Value noise of four octaves cut into the shares of `shades`, as ui.c
    makes it; a coarse grid of random values scaled up smoothly is the
    noise of one octave."""
    rng = random.Random(seed)
    total = [0.0] * (w * h)
    amp, g = 0.5, grain
    for _ in range(4):
        gw, gh = int(w / g) + 3, int(h / g) + 3
        grid = Image.new("F", (gw, gh))
        grid.putdata([rng.random() for _ in range(gw * gh)])
        octave = array("f", grid.resize((w, h), Image.BICUBIC, box=(0, 0, w / g, h / g)).tobytes())
        total = [t + amp * v for t, v in zip(total, octave)]
        amp, g = amp / 2, g / 2
    ranked = sorted(total)
    limits = [ranked[min(len(ranked) - 1, int(share * (len(ranked) - 1)))] for _, share in shades]
    last = len(limits) - 1
    index = Image.new("P", (w, h))
    index.putdata([next((i for i, lim in enumerate(limits) if v <= lim), last) for v in total])
    palette = []
    for colour, _ in shades:
        palette += colour
    index.putpalette(palette)
    return index


def gold_text(img, parts, centre_x, top, shadow_off):
    """`parts`, pairs of text and font set on one baseline, in the launcher
    title's gold, light at the top of the letters and orange below, over a
    dark brown shadow"""
    widths = [font.getlength(text) for text, font in parts]
    asc = min(font.getbbox(text, anchor="ls")[1] for text, font in parts)
    desc = max(font.getbbox(text, anchor="ls")[3] for text, font in parts)
    baseline = top - asc
    x = centre_x - sum(widths) / 2
    mask = Image.new("L", img.size, 0)
    pen = ImageDraw.Draw(mask)
    for (text, font), w in zip(parts, widths):
        pen.text((round(x), baseline), text, font=font, fill=255, anchor="ls")
        x += w
    t, bottom = asc, desc
    img.paste(Image.new("RGBA", img.size, TITLE_SHADOW + (255,)),
              (0, 0), ImageChops.offset(mask, shadow_off, shadow_off))
    shade = Image.new("RGBA", (1, img.size[1]))
    y0, y1 = baseline + t, baseline + bottom
    for y in range(img.size[1]):
        f = min(1.0, max(0.0, (y - y0) / max(1, y1 - y0)))
        shade.putpixel((0, y), tuple(round(TITLE_TOP[i] + (TITLE_BOTTOM[i] - TITLE_TOP[i]) * f)
                                     for i in range(3)) + (255,))
    img.paste(shade.resize(img.size), (0, 0), mask)


def side_image(font_path, w, h):
    """A window as the launcher frames them: a black line, a raised edge of
    light stone, a dark inside; the logo in it with the name below."""
    px = w / SIDE_SIZES[0][0]                  # one pixel at 100 percent
    img = Image.new("RGBA", (w, h), (0, 0, 0, 255))
    line, edge = max(1, round(px)), max(2, round(3 * px))
    stone = mottled(w, h, max(1.0, 1.5 * px), EDGE, 37).convert("RGBA")
    inner = (line, line, w - line, h - line)
    img.paste(stone.crop(inner), inner[:2])
    # the lower and right edges in black, so the window stands out
    pen = ImageDraw.Draw(img)
    pen.rectangle((w - line - edge, line, w - line - 1, h - line - 1), fill=(0, 0, 0, 255))
    pen.rectangle((line, h - line - edge, w - line - 1, h - line - 1), fill=(0, 0, 0, 255))
    pen.rectangle((line + edge, line + edge, w - line - edge - 1, h - line - edge - 1),
                   fill=FRAME_INSIDE + (255,))
    size = round(0.62 * w)
    # the name as the launcher writes it: blackletter, and the II in Roman
    # capitals as in the logo, since the blackletter's I reads as J today
    def parts(pt):
        return [("ReSettlered ", ImageFont.truetype(str(font_path), pt)),
                ("II", ImageFont.truetype(str(NUMERAL_FONT), round(pt * 54 / 58)))]
    width = sum(font.getlength(text) for text, font in parts(100))
    name = parts(round(100 * 0.82 * w / width))
    height = (max(font.getbbox(text, anchor="ls")[3] for text, font in name)
              - min(font.getbbox(text, anchor="ls")[1] for text, font in name))
    gap = round(0.04 * h)
    # logo and name together a little above the middle, where the eye
    # takes the middle to be
    y = round((h - (size + gap + height)) * 0.42)
    img.alpha_composite(draw(font_path, size), (round((w - size) / 2), y))
    gold_text(img, name, w / 2, y + size + gap, max(1, round(1.5 * px)))
    return img.convert("RGB")


def back_image(w, h):
    """the dark stone behind the launcher's first pages, at the same grain
    for every size"""
    return mottled(w, h, 9.0 * w / BACK_SIZES[0][0], STONE, 41).convert("RGB")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--font", type=Path,
                    default=CHECKOUT / "third_party/unifrakturcook/UnifrakturCook-Bold.ttf")
    ap.add_argument("--out", type=Path, default=CHECKOUT / "assets")
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    logo = draw(args.font, LOGO_SIZE)
    logo.save(args.out / "logo.png", optimize=True)
    icons = {size: draw(args.font, size) for size in ICON_SIZES}
    for size, img in icons.items():
        img.save(args.out / f"icon-{size}.png", optimize=True)
    icons[256].save(args.out / "icon.ico", sizes=[(s, s) for s in ICON_SIZES],
                    append_images=[icons[s] for s in ICON_SIZES if s != 256])
    logo.save(args.out / "icon.icns",
              append_images=[draw(args.font, 512)] + [icons[s] for s in (256, 128, 64, 32, 16)])
    for w, h in SIDE_SIZES:
        side_image(args.font, w, h).save(args.out / f"installer-side-{w}.png", optimize=True)
    for size in SMALL_SIZES:
        draw(args.font, size).save(args.out / f"installer-small-{size}.png", optimize=True)
    for w, h in BACK_SIZES:
        back_image(w, h).save(args.out / f"installer-back-{w}.png", optimize=True)
    print(f"logo.png, {len(ICON_SIZES)} icons, icon.ico, icon.icns and the installer's pictures in {args.out}")


if __name__ == "__main__":
    main()
