#!/usr/bin/env python3
"""Marathon 1 HUD: per-element diff of two 640x480 captures (docs/3ds/M1_HUD.md, gate 1).

Compares a capture of the native HUD (surface-*-hud.bmp, the HUD_Buffer) with the Lua HUD reference
(surface-*-main.bmp of the Lua run, from the input script 33-m1-hud-capture.txt), element by element over
M1's interface rects (Scripts/Marathon.mml). The view (rect 20) is left out; "panel" is everything else.
A pixel differs when any channel differs by more than TOL (the two surfaces have different pixel formats).

usage: m1-hud-diff.py NATIVE REFERENCE [--tol N] [--heatmap OUT.png]
"""
import argparse
import sys

from PIL import Image, ImageChops

VIEW = (176, 23, 624, 295)          # terminal screen / view, excluded
ELEMENTS = [                         # name, (left, top, right, bottom), note
    ("oxygen bar", (88, 147, 104, 259), ""),
    ("shield bar", (136, 147, 152, 259), ""),
    ("respawn indicator", (88, 290, 152, 293), ""),
    ("motion sensor", (29, 314, 152, 437), "blips move between runs"),
    ("inventory", (217, 366, 398, 454), ""),
    ("weapon display", (398, 366, 620, 454), ""),
    ("blinker", (595, 0, 622, 24), "not drawn natively (not in the strip); the Lua's blinks"),
]


def stats(diff, box, tol, mask=None):
    region = diff.crop(box)
    px = list(region.getdata())
    mpx = list(mask.crop(box).getdata()) if mask else None
    n = bad = 0
    worst = 0
    for i, p in enumerate(px):
        if mpx is not None and not mpx[i]:
            continue
        n += 1
        m = max(p)
        worst = max(worst, m)
        if m > tol:
            bad += 1
    return n, bad, worst


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("native")
    ap.add_argument("reference")
    ap.add_argument("--tol", type=int, default=24)
    ap.add_argument("--heatmap")
    a = ap.parse_args()

    nat = Image.open(a.native).convert("RGB")
    ref = Image.open(a.reference).convert("RGB")
    for name, im in (("native", nat), ("reference", ref)):
        if im.size != (640, 480):
            sys.exit(f"{name}: {im.size}, expected 640x480")
    diff = ImageChops.difference(nat, ref)

    # "panel": everything but the view and the elements
    mask = Image.new("L", (640, 480), 255)
    for box in [VIEW] + [e[1] for e in ELEMENTS]:
        mask.paste(0, box)

    print(f"{'element':20s} {'pixels':>7s} {'differ':>7s} {'%':>7s} {'max':>4s}  note")
    rows = [("panel (rest)", (0, 0, 640, 480), "", mask)] + [(n, b, note, None) for n, b, note in ELEMENTS]
    for name, box, note, m in rows:
        n, bad, worst = stats(diff, box, a.tol, m)
        pct = 100.0 * bad / n if n else 0.0
        print(f"{name:20s} {n:7d} {bad:7d} {pct:6.2f}% {worst:4d}  {note}")

    if a.heatmap:
        heat = diff.convert("L").point(lambda v: 255 if v > a.tol else (60 if v else 0))
        out = Image.merge("RGB", (heat, Image.new("L", heat.size, 0), Image.new("L", heat.size, 0)))
        out = Image.blend(nat, out, 0.6)
        out.paste(nat.crop(VIEW).point(lambda v: v // 4), VIEW[:2])
        out.save(a.heatmap)
        print(f"heatmap: {a.heatmap} (red: differs by more than {a.tol})")


if __name__ == "__main__":
    main()
