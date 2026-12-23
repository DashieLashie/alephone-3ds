#!/usr/bin/env python3
"""UX1 U1 gate 2 (docs/3ds/CITRO3D_DESIGN.md section 7, "U1 - deeper sky"): the sky's horizontal disparity between the
two eyes' captures.

    python3 -I scripts/3ds/tests/sky-disparity.py LEFT.png RIGHT.png --crop X0,Y0,X1,Y1 [--range N | --dmin A --dmax B] [--expect D] [--tol T]

LEFT and RIGHT are the two eyes' top-screen captures of one frame (400x240 PNG, `screen-perf-L<n>-top.png` and
`screen-perf-L<n>-top-right.png` of a stereo run). The crop is a rectangle of pure sky (inside the view, away from the
sky's edges, the weapon, the crosshair and the overlay text; x1 and y1 exclusive). For every integer shift d in
[-range, range] the script takes the sum of absolute differences (all three channels) between the left crop and the right
image's crop moved by d columns; the minimum is the disparity: a feature at column x in the left eye is at x + d in the
right eye (the right eye is shifted right, the left one left, so a sky behind the screen has d = +2 * s * P > 0). A parabola
through the minimum and its two neighbours gives a sub-pixel estimate (the captures are whole pixels; the designed value
need not be).

With --expect D the exit status is 0 when |estimate - D| <= T (default 1.0 px), else 1. Needs PIL and numpy.
"""
import argparse
import sys

try:
    import numpy as np
    from PIL import Image
except ImportError as e:  # pragma: no cover
    sys.exit("sky-disparity: needs PIL and numpy (%s)" % e)


def load(path):
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.int32)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("left")
    ap.add_argument("right")
    ap.add_argument("--crop", required=True, help="X0,Y0,X1,Y1 (X1, Y1 exclusive)")
    ap.add_argument("--range", type=int, default=30, help="search d in [-N, N] (default 30)")
    ap.add_argument("--dmin", type=int, default=None, help="search d from this value (default -range): a crop near the left edge")
    ap.add_argument("--dmax", type=int, default=None, help="search d up to this value (default range)")
    ap.add_argument("--expect", type=float, default=None, help="designed disparity in pixels")
    ap.add_argument("--tol", type=float, default=1.0, help="allowed |estimate - expect| (default 1.0)")
    ap.add_argument("--quiet", action="store_true", help="print the one result line only")
    a = ap.parse_args()
    x0, y0, x1, y1 = (int(v) for v in a.crop.split(","))
    L, R = load(a.left), load(a.right)
    if L.shape != R.shape:
        sys.exit("sky-disparity: the captures differ in size: %s vs %s" % (L.shape, R.shape))
    h, w, _ = L.shape
    if not (0 <= x0 < x1 <= w and 0 <= y0 < y1 <= h):
        sys.exit("sky-disparity: the crop %s is outside the %dx%d image" % (a.crop, w, h))
    dmin = -a.range if a.dmin is None else a.dmin
    dmax = a.range if a.dmax is None else a.dmax
    if x0 + dmin < 0 or x1 + dmax > w:
        sys.exit("sky-disparity: the crop plus the search range leaves the image (x %d..%d)" % (x0 + dmin, x1 + dmax))
    ref = L[y0:y1, x0:x1]
    sad = {}
    for d in range(dmin, dmax + 1):
        sad[d] = int(np.abs(R[y0:y1, x0 + d:x1 + d] - ref).sum())
    best = min(sad, key=lambda d: (sad[d], abs(d)))
    est = float(best)
    if dmin < best < dmax:
        s0, s1, s2 = sad[best - 1], sad[best], sad[best + 1]
        den = s0 - 2 * s1 + s2
        if den > 0:
            est = best + 0.5 * (s0 - s2) / den
    # unique: no other minimum. Every shift at least 3 columns away from the best one scores clearly worse (1.5x), so the
    # answer is not one of several equally good matches (a flat or repeating crop has none).
    far = [sad[d] for d in sad if abs(d - best) >= 3]
    uniq = bool(far) and min(far) > 1.5 * sad[best] + 1000
    if not a.quiet:
        print("crop %s (%dx%d px), search d in [%d, %d]" % (a.crop, x1 - x0, y1 - y0, dmin, dmax))
        print("SAD at d = %s" % ", ".join("%d:%d" % (d, sad[d]) for d in range(best - 3, best + 4) if d in sad))
    print("disparity %.2f px (integer minimum %d, SAD %d, sky_unique=%d)" % (est, best, sad[best], 1 if uniq else 0))
    if a.expect is not None:
        ok = abs(est - a.expect) <= a.tol and uniq
        print("expect %.2f +- %.2f: %s" % (a.expect, a.tol, "PASS" if ok else "FAIL"))
        return 0 if ok else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
