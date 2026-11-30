#!/usr/bin/env python3
"""Marathon 1 HUD strip mockup (docs/3ds/M1_HUD.md, gate 0).

Cuts the groups of a layout out of a 640x480 capture of M1's panel (surface-*-main.bmp from the
input script 33-m1-hud-capture.txt, or a HUD_Buffer dump), places them in a 640x160 strip, halves it
to 320x80 (2x2 average, as bottom_3ds.cpp's half_blit does) and draws the bottom screen: the strip at
the top, a placeholder for the 320x160 map under it.

A layout is a list of groups: source x, y, w, h in the 640x480 panel and destination x, y in the
640x160 strip. It comes from a C++ header (lines of the form "{ sx, sy, w, h, dx, dy }," inside the
array kM1HudGroups) or from a named built-in variant.

usage: m1-hud-mockup.py CAPTURE OUT_PREFIX [--layout HEADER | --variant NAME]
writes OUT_PREFIX-bottom.png (320x240, the real size) and OUT_PREFIX-bottom-x3.png (enlarged to view).
"""
import argparse
import re
import sys

from PIL import Image, ImageDraw

# Built-in variants for gate 0: (name, groups). Coordinates in the 640x480 panel.
SENSOR = (22, 304, 136, 160)    # the motion sensor and its bezel
BARS = (74, 136, 92, 160)       # oxygen and shield bars, their frame, the respawn indicator
PLAQUE = (232, 304, 374, 48)    # "U.E.S.C. MARATHON"
BOX = (210, 355, 412, 106)      # inventory (left) and weapon display (right)

VARIANTS = {
    # sensor | bars | plaque over the inventory/weapon box
    "plaque": [
        SENSOR + (0, 0),
        BARS + (136, 0),
        PLAQUE + (246, 2),
        BOX + (228, 54),
    ],
    # sensor | bars | the box at the bottom, nothing above it
    "plain": [
        SENSOR + (0, 0),
        BARS + (136, 0),
        BOX + (228, 54),
    ],
}

STRIP_W, STRIP_H = 640, 160
BOTTOM_W, BOTTOM_H = 320, 240


def read_header(path):
    text = open(path, encoding="utf-8").read()
    m = re.search(r"kM1HudGroups\[\][^{]*\{(.*?)\};", text, re.S)
    if not m:
        sys.exit(f"{path}: no kM1HudGroups array")
    groups = [tuple(int(v) for v in g)
              for g in re.findall(r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\}",
                                  m.group(1))]
    if not groups:
        sys.exit(f"{path}: kM1HudGroups is empty")
    return groups


def check(groups):
    for i, (sx, sy, w, h, dx, dy) in enumerate(groups):
        if sx < 0 or sy < 0 or sx + w > 640 or sy + h > 480:
            sys.exit(f"group {i}: source {sx},{sy} {w}x{h} outside the 640x480 panel")
        if dx < 0 or dy < 0 or dx + w > STRIP_W or dy + h > STRIP_H:
            sys.exit(f"group {i}: destination {dx},{dy} {w}x{h} outside the 640x160 strip")
        if (dx | dy | w | h) & 1:
            print(f"note: group {i} has an odd destination or size: halving mixes it with its neighbour")
    for i, a in enumerate(groups):
        for j, b in enumerate(groups[i + 1:], i + 1):
            if a[4] < b[4] + b[2] and b[4] < a[4] + a[2] and a[5] < b[5] + b[3] and b[5] < a[5] + a[3]:
                print(f"note: groups {i} and {j} overlap in the strip (the later one wins)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("capture")
    ap.add_argument("out_prefix")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--layout")
    g.add_argument("--variant", choices=sorted(VARIANTS))
    a = ap.parse_args()

    groups = read_header(a.layout) if a.layout else VARIANTS[a.variant]
    check(groups)

    panel = Image.open(a.capture).convert("RGB")
    if panel.size != (640, 480):
        sys.exit(f"{a.capture}: {panel.size}, expected 640x480")
    strip = Image.new("RGB", (STRIP_W, STRIP_H), (0, 0, 0))
    for sx, sy, w, h, dx, dy in groups:
        strip.paste(panel.crop((sx, sy, sx + w, sy + h)), (dx, dy))
    half = strip.resize((STRIP_W // 2, STRIP_H // 2), Image.BOX)

    bottom = Image.new("RGB", (BOTTOM_W, BOTTOM_H), (0, 0, 0))
    bottom.paste(half, (0, 0))
    d = ImageDraw.Draw(bottom)
    for x in range(0, BOTTOM_W, 20):
        d.line([(x, 80), (x, BOTTOM_H)], fill=(0, 40, 0))
    for y in range(80, BOTTOM_H, 20):
        d.line([(0, y), (BOTTOM_W, y)], fill=(0, 40, 0))
    d.text((BOTTOM_W // 2 - 50, 155), "overhead map 320x160", fill=(0, 160, 0))

    bottom.save(a.out_prefix + "-bottom.png")
    bottom.resize((BOTTOM_W * 3, BOTTOM_H * 3), Image.NEAREST).save(a.out_prefix + "-bottom-x3.png")
    print(f"wrote {a.out_prefix}-bottom.png and -bottom-x3.png ({len(groups)} groups)")


if __name__ == "__main__":
    main()
