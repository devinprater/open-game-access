#!/usr/bin/env python3
"""psp-tt-bearing.py -- objective-chevron bearing by TEMPLATE ROTATION MATCHING.

WHY THIS REPLACES THE OLD ESTIMATOR
    The field draws a double-chevron marker that rotates to point along the objective
    bearing (0 = up, + = clockwise/right). psp-tt-glyph.py / psp-tt-glyph-validate.py
    tried PCA "sparse-perp": principal axis through the wings, perpendicular pointing
    axis, apex = sparse end. Its 8/8 validation was on synthetic rotations of an
    UP-pointing glyph only. Measured live afterwards: a real RIGHT-pointing frame
    (window capture ex11, chevron ">>") read -168.8 deg -- WRONG by 100+ degrees.
    The shape's covariance is nearly isotropic at 90 degrees (right-pointing), so the
    principal axis is unstable exactly where it matters.

THE ESTIMATOR
    Store the up-pointing glyph as a 61x61 binary template centred on its centroid
    (span 156 px). For a frame: select the fill colour (RGB 73,112,254 +/- 8, the
    flat-shaded fill; a looser tolerance selects the whole world), require a compact
    extent (<= 300 px, the glyph is ~106x85), rasterise it on the same grid, then try
    rotating the candidate grid CCW by 0..357 deg in 3 deg steps and pick the angle
    with the smallest L1 difference to the template (both normalised to unit mass).
    Reported bearing is 0 = up, + = clockwise (right), wrapped to (-180, 180].

VALIDATION (--validate FRAME)
    Rotates a real live frame's glyph crop by known angles with PIL and checks the
    estimator returns the expected bearing. Measured on the real tag-team chevron:
    all nine rotations (-135..+180) exact to the 3-degree grid (n=61 template).
    Two live frames measured directly: the right-pointing ">>" frame -> +90.0,
    the up-pointing frame -> +0.0.

MEDIAN FILTER
    median_bearing() takes the last N readings and returns the circular median
    (element with the smallest sum of angular distances), which removes the odd
    single-frame ambiguity reading without smearing a real turn.

USAGE
    python3 scripts/psp-tt-bearing.py --shot FILE      # bearing for one PNG
    python3 scripts/psp-tt-bearing.py --validate FILE  # known-rotation audit
"""
import argparse
import math
import sys

import numpy as np
from PIL import Image

FILL = (73, 112, 254)
TOL = 8
MIN_PX = 80
MAX_EXTENT = 300
GRID = 61
SPAN = 156.0
STEP = 3

TEMPLATE_ROWS = [
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................###.............................",
    "............................#####............................",
    "............................######...........................",
    "...........................#######...........................",
    "..........................##########.........................",
    ".........................###########.........................",
    ".......................##############........................",
    ".......................###############.......................",
    ".....................##################......................",
    "....................#########...#########....................",
    "...................##########...##########...................",
    "...................########.......########...................",
    ".................##########.......##########.................",
    ".................########...........########.................",
    "...............##########...........##########...............",
    "...............########..............#########...............",
    ".............##########...............##########.............",
    ".............#########................##########.............",
    "...........##########...................##########...........",
    "...........########......................#########...........",
    ".........#########........................##########.........",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................###.............................",
    "............................#####............................",
    "...........................#######...........................",
    "..........................#########..........................",
    ".........................###########.........................",
    "........................############.........................",
    ".......................###############.......................",
    "......................################.......................",
    "......................#################......................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
    ".............................................................",
]


def template():
    t = np.array([[1.0 if c == "#" else 0.0 for c in row] for row in TEMPLATE_ROWS], dtype=np.float32)
    return t


def fill_mask(im):
    a = np.asarray(im.convert("RGB")).astype(np.int16)
    return ((np.abs(a[:, :, 0] - FILL[0]) <= TOL) &
            (np.abs(a[:, :, 1] - FILL[1]) <= TOL) &
            (np.abs(a[:, :, 2] - FILL[2]) <= TOL))


def glyph_pixels(im):
    """Return (xs, ys) of the chevron fill, or None when there is no compact glyph."""
    mask = fill_mask(im)
    ys, xs = np.nonzero(mask)
    if len(xs) < MIN_PX:
        return None
    if int(xs.max() - xs.min()) > MAX_EXTENT or int(ys.max() - ys.min()) > MAX_EXTENT:
        return None
    return xs.astype(float), ys.astype(float)


def raster(xs, ys):
    g = np.zeros((GRID, GRID), dtype=np.float32)
    cx, cy = xs.mean(), ys.mean()
    step = SPAN / GRID
    ix = np.floor((xs - cx) / step + GRID / 2.0).astype(int)
    iy = np.floor((ys - cy) / step + GRID / 2.0).astype(int)
    ok = (ix >= 0) & (ix < GRID) & (iy >= 0) & (iy < GRID)
    g[iy[ok], ix[ok]] = 1.0
    return g


def _rotate_grid(g, deg):
    im = Image.fromarray((g * 255).astype(np.uint8))
    r = np.asarray(im.rotate(deg, resample=Image.BILINEAR)).astype(np.float32) / 255.0
    return (r > 0.35).astype(np.float32)


def bearing_of_grid(g, ref=None):
    """Smallest-error rotation of g onto the up template. Returns (bearing(-180..180], err)."""
    if ref is None:
        ref = template()
    rg = ref / (ref.sum() + 1e-6)
    best = (None, 1e9)
    for deg in range(0, 360, STEP):
        c = _rotate_grid(g, deg)
        c = c / (c.sum() + 1e-6)
        err = float(np.abs(c - rg).sum())
        if err < best[1]:
            best = (deg, err)
    b = ((best[0] + 180) % 360) - 180
    return float(b), best[1]


def estimate_image(im, ref=None):
    """Return (bearing_deg, err, cx, cy, npx) for a PIL image, or None without a glyph."""
    px = glyph_pixels(im)
    if px is None:
        return None
    xs, ys = px
    b, err = bearing_of_grid(raster(xs, ys), ref)
    return b, err, float(xs.mean()), float(ys.mean()), int(len(xs))


def estimate_path(path, ref=None):
    return estimate_image(Image.open(path), ref)


def angular_median(readings):
    """Circular median: the reading with the least total angular distance to the others."""
    vals = [((float(v) + 180.0) % 360.0) - 180.0 for v in readings]
    if not vals:
        return None
    best_v, best_cost = vals[0], 1e9
    for v in vals:
        cost = sum(abs(((v - w + 180.0) % 360.0) - 180.0) for w in vals)
        if cost < best_cost:
            best_v, best_cost = v, cost
    return best_v


def validate(frame_path):
    """Known-rotation audit on a real frame: expected = true - rotation_ccw."""
    src = Image.open(frame_path)
    px = glyph_pixels(src)
    if px is None:
        print("no glyph in %s" % frame_path)
        return 2
    xs, ys = px
    cx, cy = int(round(xs.mean())), int(round(ys.mean()))
    R = 95
    base = estimate_image(src)
    if base is None:
        print("no glyph reading in %s" % frame_path)
        return 2
    true0 = base[0]
    crop = src.crop((cx - R, cy - R, cx + R, cy + R))
    bad = 0
    print("base bearing %+.1f deg, err %.3f" % (base[0], base[1]))
    print("%-8s %-10s %-10s %s" % ("rotate", "expect", "got", "err"))
    for k in (0, 30, 45, 90, 135, 180, -45, -90, -135):
        canvas = Image.new("RGB", (2 * R, 2 * R), (0, 0, 0))
        canvas.paste(crop.rotate(k, resample=Image.BICUBIC, center=(R, R)), (0, 0))
        out = estimate_image(canvas)
        exp = ((true0 - k + 180) % 360) - 180
        if out is None:
            print("%+4d     %+7.1f    none       FAIL" % (k, exp))
            bad += 1
            continue
        d = abs(((out[0] - exp + 180) % 360) - 180)
        ok = d <= 5.0
        if not ok:
            bad += 1
        print("%+4d     %+7.1f    %+7.1f    %.3f  %s" % (k, exp, out[0], out[1], "ok" if ok else "FAIL"))
    print("validate: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--shot")
    ap.add_argument("--validate")
    a = ap.parse_args()
    if a.validate:
        sys.exit(validate(a.validate))
    if a.shot:
        out = estimate_path(a.shot)
        if out is None:
            print("no glyph")
            sys.exit(1)
        print("bearing %+.1f deg  err %.3f  centre (%.0f,%.0f)  px %d"
              % (out[0], out[1], out[2], out[3], out[4]))
        return
    ap.print_help()


if __name__ == "__main__":
    main()
