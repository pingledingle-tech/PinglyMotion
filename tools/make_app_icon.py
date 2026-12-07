#!/usr/bin/env python3
"""Draws the program icon, src/icons/pinglymotion.ico.

A white stick figure with a soft glow on a dark, rounded square: a big round
head, arms hanging out from the shoulders with a soft bend, straight legs that
fade a little towards the feet, and a faint blue light at the bottom. The
project owner chose this style on 7 Dec 2026; the easing tiles draw their small
figure the same way (src/easingtiles.cpp, drawFigure).

Each size is drawn on its own, four times bigger, and made smaller, so the
small sizes get thicker lines and keep a clear figure. The 256 px picture is
the first in the file, because the Linux builds take the first one
(.github/workflows/release.yml and latest.yml, "convert ...ico[0]").

Needs Pillow:  python3 tools/make_app_icon.py [--png folder]
"""
import argparse
import io
import os
import struct
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

SIZES = [256, 128, 64, 48, 32, 24, 16]
HERE = os.path.dirname(os.path.abspath(__file__))
ICO = os.path.join(HERE, "..", "src", "icons", "pinglymotion.ico")


def figure_lines(s):
    """The figure in a box of side s: lines (points) and the head (centre, radius)."""
    def p(x, y):
        return (x * s, y * s)
    shoulder, hip = p(0.50, 0.31), p(0.50, 0.60)
    arms = [p(0.29, 0.55), p(0.41, 0.43), shoulder, p(0.59, 0.43), p(0.71, 0.55)]
    legs_left = [hip, p(0.455, 0.87)]
    legs_right = [hip, p(0.545, 0.87)]
    return [[shoulder, hip], arms, legs_left, legs_right], (p(0.50, 0.19), 0.095 * s)


def draw_icon(size):
    scale = 4
    s = size * scale
    # thicker lines the smaller the icon, so a 16 px icon still reads
    line = s * (0.062 if size >= 64 else 0.085 if size >= 32 else 0.11)
    lines, (head, radius) = figure_lines(s)
    if size < 32:
        radius *= 1.12

    # the background: a dark rounded square, a faint blue light at the bottom
    bg = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, s - 1, s - 1], radius=s * 0.18, fill=255)
    base = Image.new("RGBA", (s, s), (6, 7, 10, 255))
    light = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(light).ellipse([-0.2 * s, 0.78 * s, 1.2 * s, 1.35 * s], fill=(24, 42, 78, 255))
    light = light.filter(ImageFilter.GaussianBlur(s * 0.08))
    base = Image.alpha_composite(base, light)
    bg.paste(base, (0, 0), mask)

    # the figure as a white mask
    fig = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(fig)
    w = max(1, int(round(line)))
    for pts in lines:
        d.line(pts, fill=255, width=w, joint="curve")
        for x, y in (pts[0], pts[-1]):
            d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=255)
    hx, hy = head
    d.ellipse([hx - radius, hy - radius, hx + radius, hy + radius], fill=255)

    # the legs fade from white to light grey towards the feet, as in the owner's picture
    shade = Image.new("L", (s, s), 255)
    sd = ImageDraw.Draw(shade)
    top, bottom = int(0.58 * s), int(0.92 * s)
    for y in range(top, s):
        t = min(1.0, (y - top) / max(1, bottom - top))
        sd.line([(0, y), (s, y)], fill=int(255 - 70 * t))

    # the glow: the figure blurred, faint, under the figure
    if size >= 24:
        glow = fig.filter(ImageFilter.GaussianBlur(line * 0.9))
        glow = glow.point(lambda v: int(v * 0.85))
        glow_layer = Image.new("RGBA", (s, s), (255, 255, 255, 0))
        glow_layer.putalpha(ImageChops.multiply(glow, mask))
        bg = Image.alpha_composite(bg, glow_layer)

    white = Image.merge("RGBA", (shade, shade, shade, ImageChops.multiply(fig, mask)))
    out = Image.alpha_composite(bg, white)
    return out.resize((size, size), Image.LANCZOS)


def write_ico(images, path):
    """An .ico with the pictures in the order given (PNG inside each entry)."""
    blobs = []
    for im in images:
        buf = io.BytesIO()
        im.save(buf, format="PNG", optimize=True)
        blobs.append(buf.getvalue())
    head = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    for im, blob in zip(images, blobs):
        w, h = im.size
        entries += struct.pack("<BBBBHHII", w % 256, h % 256, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    with open(path, "wb") as f:
        f.write(head + entries + b"".join(blobs))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--png", help="also write pinglymotion_<size>.png into this folder")
    ap.add_argument("--out", default=ICO, help="the .ico to write (default: src/icons/pinglymotion.ico)")
    args = ap.parse_args()
    images = [draw_icon(n) for n in SIZES]
    write_ico(images, args.out)
    if args.png:
        os.makedirs(args.png, exist_ok=True)
        for n, im in zip(SIZES, images):
            im.save(os.path.join(args.png, "pinglymotion_%d.png" % n))
    print("wrote", os.path.relpath(args.out), "sizes", SIZES)
    return 0


if __name__ == "__main__":
    sys.exit(main())
