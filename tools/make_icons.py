"""The two program icons, made from the project's logo (docs/images/logo.png): its fire dragon over a blue II, on a
medallion with the logo's steel rim. The launcher's icon also has a gold play badge. 32 px and smaller show the II
alone, because the dragon turns to mush there.

usage: python tools/make_icons.py          (needs Pillow; writes assets/icons)
"""
import io, struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
S = 1024
C = S // 2
SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]


def ramp(stops, size=S):
    """A top-to-bottom gradient through (position, colour) stops."""
    strip = Image.new("RGB", (1, size))
    for y in range(size):
        t = y / (size - 1)
        for (a, ca), (b, cb) in zip(stops, stops[1:]):
            if a <= t <= b:
                k = (t - a) / (b - a)
                strip.putpixel((0, y), tuple(round(p + (q - p) * k) for p, q in zip(ca, cb)))
                break
    return strip.resize((size, size)).convert("RGBA")


def disc(r):
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).ellipse([C - r, C - r, C + r, C + r], fill=255)
    return m


def numeral(cx, cy, h):
    """Mask of a serifed II, centred on (cx, cy)."""
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    w, bar, serif = h * 1.0, h * 0.24, h * 0.17
    top, bot = cy - h / 2, cy + h / 2
    for x in (cx - w * 0.23, cx + w * 0.23):
        d.rectangle([x - bar / 2, top, x + bar / 2, bot], fill=255)
    for y0, y1, tip in ((top, top + serif, top - serif * 0.5), (bot - serif, bot, bot + serif * 0.5)):
        inner = y1 if tip < y0 else y0
        outer = y0 if tip < y0 else y1
        d.polygon([(cx - w * 0.60, tip), (cx - w * 0.36, outer), (cx + w * 0.36, outer), (cx + w * 0.60, tip),
                   (cx + w * 0.42, inner), (cx - w * 0.42, inner)], fill=255)
    return m


def draw(launcher, small):
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    steel = ramp([(0, (232, 240, 248)), (0.35, (122, 138, 158)), (0.55, (206, 218, 230)), (1, (62, 74, 96))])
    im.paste(steel, (0, 0), disc(500))
    im.paste((8, 12, 28, 255), (0, 0), disc(452 if not small else 430))
    face = ramp([(0, (40, 24, 48)), (0.5, (22, 28, 66)), (1, (12, 18, 44))])
    inner = disc(440 if not small else 415)
    if not small:
        logo = Image.open(ROOT / "docs/images/logo.png").convert("RGBA")
        dragon = logo.crop((372, 0, 742, 300))                  # head, crest and neck, above the lettering
        k = 2.62
        dragon = dragon.resize((round(dragon.width * k), round(dragon.height * k)), Image.LANCZOS)
        fade = Image.new("L", dragon.size, 255)
        for y in range(dragon.height):
            t = max(0.0, min(1.0, (dragon.height * 0.98 - y) / (dragon.height * 0.16)))
            fade.paste(round(255 * t), (0, y, dragon.width, y + 1))
        alpha = Image.composite(dragon.getchannel("A"), Image.new("L", dragon.size, 0), fade)
        dragon.putalpha(alpha)
        face.alpha_composite(dragon, (54, 92))
    im.paste(face, (0, 0), inner)

    mask = numeral(C - (0 if not launcher else 60 if not small else 105), 770 if not small else C, 230 if not small else 560)
    edge = mask.filter(ImageFilter.MaxFilter(41 if not small else 45))
    white = mask.filter(ImageFilter.MaxFilter(17 if not small else 21))
    im.paste((8, 14, 44, 255), (0, 0), edge)
    im.paste((206, 230, 255, 255), (0, 0), white)
    top, bot = (640, 900) if not small else (210, 815)
    im.paste(ramp([(0, (38, 78, 214)), (top / S, (38, 78, 214)), ((top + bot) / 2 / S, (52, 140, 240)),
                   (bot / S, (96, 226, 255)), (1, (96, 226, 255))]), (0, 0), mask)

    if launcher:
        d = ImageDraw.Draw(im)
        r = 178 if not small else 250
        x = y = S - r - 14
        d.ellipse([x - r - 14, y - r - 14, x + r + 14, y + r + 14], fill=(10, 14, 32, 255))
        d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 190, 60, 255))
        q = r / 300
        d.polygon([(x - 100 * q, y - 165 * q), (x - 100 * q, y + 165 * q), (x + 170 * q, y)], fill=(40, 14, 10, 255))
    return im


def ico(path, launcher):
    """An .ico whose sizes are PNGs, each scaled from the drawing meant for it."""
    big, small = draw(launcher, False), draw(launcher, True)
    big.resize((512, 512), Image.LANCZOS).save(path.with_suffix(".png"), optimize=True)
    pngs = []
    for size in SIZES:
        out = io.BytesIO()
        (small if size <= 32 else big).resize((size, size), Image.LANCZOS).save(out, "PNG", optimize=True)
        pngs.append(out.getvalue())
    at = 6 + 16 * len(SIZES)
    head = struct.pack("<HHH", 0, 1, len(SIZES))
    for size, png in zip(SIZES, pngs):
        head += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(png), at)
        at += len(png)
    path.write_bytes(head + b"".join(pngs))


if __name__ == "__main__":
    ico(ROOT / "assets/icons/bof2-game.ico", False)
    ico(ROOT / "assets/icons/bof2-launcher.ico", True)
