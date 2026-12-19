#!/usr/bin/env python3
"""
mkartwork.py - build the pico-bootLoader menu tiles of pico-system18.

    tools/capture_footage.sh ~/roms/arcade ~/tmp/system18_footage
    tools/mkartwork.py --footage ~/tmp/system18_footage --bootloader ../pico-bootLoader/emu/assets

writes DIR/themes/0/system18.png (640x480) and DIR/themes/1/system18.png
(320x240). Run the bootloader's tools/png2raw.py on the two PNGs afterwards to
build their .444/.555 caches. The screensaver image built into the firmware,
DefaultSS*.c, is made by tools/mkdefaultss.py.

The ROM sets are not part of this project, so neither are pictures of the
games: they are taken from your own ROM sets by the host harness
(tools/capture_footage.sh), then laid out here. The footage folder holds two
kinds of 320x240 PPM frames (the canvas, the picture in its middle) for six
games each, title-<game>.ppm and play-<game>.ppm.

The tiles follow the two themes of pico-bootLoader, with the geometry of its
tools/make_category_art.py, as a collage of some of the ten games:

    theme 0   640x480: flat saturated ground, a huge ghosted silhouette (a
              throwing star), a boxed badge on the left with six title
              screens, two by three, the wordmark and a rule
    theme 1   320x240: six slanted panels of play, three over three, each
              a game's whole picture at half size, white wordmark across
              the middle

Requires numpy and ffmpeg (with librsvg). From pico-system16's
tools/mkartwork.py (from pico-tmnt's, pico-rastan's, pico-ddragon's and
pico-salamander's, derived from pico-1943's).
"""

import argparse
import base64
import os
import subprocess
import sys
import tempfile

import numpy as np

# the games, in the order of the badge (left to right, top to bottom)
GAMES = ("mwalk", "shdancer", "astorm", "ddcrew", "lghost", "cltchitr")
WORDMARK = "SYSTEM 18"
# the rows of the canvas that hold the 320x224 picture
PIC_Y0, PIC_H = 8, 224


def load_footage(footage, name):
    path = os.path.join(footage, name + ".ppm")
    if not os.path.exists(path):
        sys.exit("%s not found - see tools/capture_footage.sh" % path)
    with open(path, "rb") as f:
        data = f.read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    if (w, h) != (320, 240):
        sys.exit("%s: expected a 320x240 picture" % path)
    return np.frombuffer(parts[3][:w * h * 3], np.uint8).reshape(h, w, 3)


def write_png(path, img):
    h, w, _ = img.shape
    with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as f:
        f.write(b"P6\n%d %d\n255\n" % (w, h))
        f.write(img.tobytes())
        ppm = f.name
    try:
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", ppm, path], check=True)
    finally:
        os.unlink(ppm)


def png_data_uri(img):
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "a.png")
        write_png(path, img)
        with open(path, "rb") as f:
            return "data:image/png;base64," + base64.b64encode(f.read()).decode("ascii")


def rasterise(svg, out_png):
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "tile.svg")
        with open(path, "w") as f:
            f.write(svg)
        subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", path, "-frames:v", "1", "-update", "1",
                        "-pix_fmt", "rgb24", "-compression_level", "9", out_png], check=True)


def decode_png(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         check=True, capture_output=True).stdout
    probe = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                            "stream=width,height", "-of", "csv=p=0", path],
                           check=True, capture_output=True, text=True).stdout.strip().split(",")
    w, h = int(probe[0]), int(probe[1])
    return np.frombuffer(raw, np.uint8).reshape(h, w, 3)


# ---------------------------------------------------------------------------
# Theme 0, geometry from pico-bootLoader's tools/make_category_art.py
# ---------------------------------------------------------------------------
T0_W, T0_H = 640, 480
T0_GROUND, T0_TINT = "#6b1d4f", "#822c63"
BADGE_X, BADGE_Y, BADGE_W, BADGE_H = 2, 186, 90, 108
BADGE_FRAME = 8
RULE_Y, RULE_TH = 229, 2
DASH_X0, DASH_X1 = 94, 108
TEXT_X, TEXT_BASELINE, TEXT_SIZE = 114, 246, 45

# The ghosted silhouette: Shadow Dancer's throwing star, four blades in a
# 100x100 box. `knock` is punched back out of it in the ground colour: the hole
# in its middle.
SHIP_HULL = (
    '<path d="M50 0 C53 18 57 30 63 37 C70 43 82 47 100 50 C82 53 70 57 63 63 C57 70 53 82 50 100 '
    'C47 82 43 70 37 63 C30 57 18 53 0 50 C18 47 30 43 37 37 C43 30 47 18 50 0 Z"/>'
)
SHIP_KNOCK = '<circle cx="50" cy="50" r="6"/>'
WATERMARK = (500, 300, 340, 16)  # centre x, centre y, box size, rotation

# The badge: six title screens, two by three, on black. The badge
# picture's size is the aspect of the badge's inside, 74x92; each title is
# cut to fill its cell, around the middle of the picture.
BADGE_ART_W, BADGE_ART_H = 224, 278
BADGE_COLS, BADGE_ROWS, BADGE_GAP = 2, 3, 4
BADGE_GROUND = "#000000"


def shrink(img, f):
    """Area-average img by the factor f (<= 1)."""
    h, w, _ = img.shape
    oh, ow = max(1, int(round(h * f))), max(1, int(round(w * f)))
    ys = (np.arange(oh + 1) * h / oh).astype(int)
    xs = (np.arange(ow + 1) * w / ow).astype(int)
    out = np.zeros((oh, ow, 3), np.uint8)
    for j in range(oh):
        band = img[ys[j]:max(ys[j + 1], ys[j] + 1)].astype(np.float64).mean(axis=0)
        for i in range(ow):
            out[j, i] = band[xs[i]:max(xs[i + 1], xs[i] + 1)].mean(axis=0).round()
    return out


def fill_cell(pic, cw, ch):
    """pic scaled to cover cw x ch and cut to it around its middle."""
    h, w, _ = pic.shape
    f = max(cw / w, ch / h)
    img = shrink(pic, f)
    y0 = (img.shape[0] - ch) // 2
    x0 = (img.shape[1] - cw) // 2
    return img[y0:y0 + ch, x0:x0 + cw]


def badge_art(footage):
    art = np.zeros((BADGE_ART_H, BADGE_ART_W, 3), np.uint8)
    cw = (BADGE_ART_W - (BADGE_COLS - 1) * BADGE_GAP) // BADGE_COLS
    ch = (BADGE_ART_H - (BADGE_ROWS - 1) * BADGE_GAP) // BADGE_ROWS
    for k, game in enumerate(GAMES):
        r, c = divmod(k, BADGE_COLS)
        pic = load_footage(footage, "title-" + game)[PIC_Y0:PIC_Y0 + PIC_H]
        x, y = c * (cw + BADGE_GAP), r * (ch + BADGE_GAP)
        art[y:y + ch, x:x + cw] = fill_cell(pic, cw, ch)
    return art


def theme0_svg(rule_x0, badge=None):
    cx, cy, size, rot = WATERMARK
    s = size / 100.0
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
        f'width="{T0_W}" height="{T0_H}">',
        f'<rect width="{T0_W}" height="{T0_H}" fill="{T0_GROUND}"/>',
        f'<g transform="rotate({rot} {cx} {cy}) translate({cx - size / 2},{cy - size / 2}) scale({s:.5f})">'
        f'<g fill="{T0_TINT}" color="{T0_TINT}">{SHIP_HULL}</g>'
        f'<g fill="{T0_GROUND}" color="{T0_GROUND}">{SHIP_KNOCK}</g></g>',
    ]
    if rule_x0 is None:
        # measuring pass: the wordmark alone
        parts.append(
            f'<rect width="{T0_W}" height="{T0_H}" fill="#000"/>'
            f'<text x="{TEXT_X}" y="{TEXT_BASELINE}" font-family="Liberation Sans" font-weight="bold" '
            f'font-size="{TEXT_SIZE}" letter-spacing="2" fill="#ffffff">{WORDMARK}</text></svg>')
        return "".join(parts)

    ix, iy = BADGE_X + BADGE_FRAME, BADGE_Y + BADGE_FRAME
    iw, ih = BADGE_W - 2 * BADGE_FRAME, BADGE_H - 2 * BADGE_FRAME
    parts.append(
        f'<rect x="{BADGE_X}" y="{BADGE_Y}" width="{BADGE_W}" height="{BADGE_H}" fill="#ffffff"/>'
        f'<rect x="{ix}" y="{iy}" width="{iw}" height="{ih}" fill="{BADGE_GROUND}"/>'
        f'<svg x="{ix}" y="{iy}" width="{iw}" height="{ih}" viewBox="0 0 {BADGE_ART_W} {BADGE_ART_H}" '
        f'preserveAspectRatio="xMidYMid slice"><image xlink:href="{png_data_uri(badge)}" '
        f'width="{BADGE_ART_W}" height="{BADGE_ART_H}"/></svg>')
    parts.append(
        f'<rect x="{DASH_X0}" y="{RULE_Y}" width="{DASH_X1 - DASH_X0}" height="{RULE_TH}" fill="#ffffff"/>'
        f'<text x="{TEXT_X}" y="{TEXT_BASELINE}" font-family="Liberation Sans" font-weight="bold" '
        f'font-size="{TEXT_SIZE}" letter-spacing="2" fill="#ffffff">{WORDMARK}</text>'
        f'<rect x="{rule_x0}" y="{RULE_Y}" width="{637 - rule_x0}" height="{RULE_TH}" fill="#ffffff"/>')
    parts.append("</svg>")
    return "".join(parts)


def theme0_tile(out_png, footage):
    # measure the wordmark's ink, then start the rule 12px after it
    with tempfile.TemporaryDirectory() as d:
        probe = os.path.join(d, "m.png")
        rasterise(theme0_svg(None), probe)
        ink = (decode_png(probe) > 128).any(axis=2)
        cols = np.where(ink.any(axis=0))[0]
        rule_x0 = int(cols.max()) + 12
    rasterise(theme0_svg(rule_x0, badge_art(footage)), out_png)


# ---------------------------------------------------------------------------
# Theme 1: panels 8.5 degrees off vertical, 2px black seams; here two rows of
# three, the slanted seams running through both
# ---------------------------------------------------------------------------
T1_W, T1_H = 320, 240
ROW_H = T1_H // 2
# the two slanted seams: x at the top and at the bottom of the tile
SEAMS = ((120, 84), (236, 200))


def seam_x(k, y):
    top, bottom = SEAMS[k]
    return top + (bottom - top) * y / T1_H


def panel(col, row):
    """The polygon of the panel in column col (0-2) and row row (0-1)."""
    ya, yb = row * ROW_H, (row + 1) * ROW_H
    xs = lambda y: [0] + [seam_x(k, y) for k in range(2)] + [T1_W]
    a, b = xs(ya), xs(yb)
    return [(a[col], ya), (a[col + 1], ya), (b[col + 1], yb), (b[col], yb)]


# the panels, left to right, top row first: the game, and the x in its
# 320-pixel picture to put in the middle of the panel
PANELS = (
    ("shdancer", 120), ("mwalk", 235), ("ddcrew", 170),
    ("astorm", 140), ("lghost", 130), ("wwallyj", 170),
)
T1_TEXT_Y, T1_TEXT_SIZE, T1_STROKE = 132, 33, "#101820"


def theme1_tile(out_png, footage):
    scale = ROW_H / PIC_H
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
        f'width="{T1_W}" height="{T1_H}"><defs>',
    ]
    shapes = []
    for k in range(6):
        row, col = divmod(k, 3)
        pts = panel(col, row)
        shapes.append(pts)
        parts.append(f'<clipPath id="p{k}"><polygon points="'
                     + " ".join(f"{x:.2f},{y}" for x, y in pts) + '"/></clipPath>')
    parts.append(f'</defs><rect width="{T1_W}" height="{T1_H}" fill="#000"/>')
    for k, (game, focus) in enumerate(PANELS):
        pts = shapes[k]
        cx = sum(x for x, _ in pts) / 4
        y0 = pts[0][1]
        pic = load_footage(footage, "play-" + game)[PIC_Y0:PIC_Y0 + PIC_H]
        w = 320 * scale
        x = min(max(cx - focus * scale, max(x for x, _ in pts) - w), min(x for x, _ in pts))
        parts.append(f'<g clip-path="url(#p{k})"><image xlink:href="{png_data_uri(pic)}" x="{x:.2f}" '
                     f'y="{y0}" width="{w:.2f}" height="{ROW_H}" preserveAspectRatio="none"/></g>')
    seams = "".join(f"M{top} 0L{bottom} {T1_H}" for top, bottom in SEAMS)
    parts.append(f'<g stroke="#000" stroke-width="2" fill="none"><path d="{seams}M0 {ROW_H}H{T1_W}"/></g>')
    parts.append(
        f'<text x="{T1_W // 2}" y="{T1_TEXT_Y}" text-anchor="middle" font-family="Liberation Sans Narrow" '
        f'font-weight="bold" font-style="italic" font-size="{T1_TEXT_SIZE}" letter-spacing="1" '
        f'fill="#ffffff" stroke="{T1_STROKE}" stroke-width="3" paint-order="stroke fill">{WORDMARK}</text>')
    parts.append("</svg>")
    rasterise("".join(parts), out_png)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--footage", metavar="DIR", required=True, help="frames from tools/capture_footage.sh")
    ap.add_argument("--bootloader", metavar="DIR", required=True, help="pico-bootLoader emu/assets directory")
    args = ap.parse_args()

    for theme, make in (("0", theme0_tile), ("1", theme1_tile)):
        path = os.path.join(args.bootloader, "themes", theme, "system18.png")
        make(path, args.footage)
        print("wrote", path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
