#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""FINGERPAINT, FM-1 edition: how loud each of the thirty sounds is under the same touch, and the levels that even
them out (fpm_engine.c's sounds: the LV(vibe, fm1) at the end of each row; the VIBE edition keeps its own).

    python3 fm1/test/levels.py            the table: each sound's loudness and how far it is off its target
    python3 fm1/test/levels.py --fit      the same, and what to multiply each sound's FM-1 level by to reach it

The touch: one note in each of three octaves (C3, C4, C5 as played; a bass sounds an octave under), struck at 100
of 127, pressed to 0.72, held a second and let go; a kit: its first eight drums, one after another. The measure:
the loudest 400 ms of it, K-weighted (ITU-R BS.1770's curve), at the output with the FM-1's own DRIVE and SPACE, the
three notes' mean. A pluck and a pad are then as loud at their loudest, which is how they sit beside each other."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check  # noqa: E402

TARGET, KIT_OVER, touch, want = check.LV_TARGET, check.LV_KIT_OVER, check.lv_touch, check.lv_want


def table():
    return [(nm,) + touch(nm) for nm in check.NAMES]


if __name__ == "__main__":
    check.build()
    rows = table()
    med = float(np.median([r[1] for r in rows]))
    print("%-14s %8s %7s %6s" % ("sound", "LUFS", "off", "peak"))
    for nm, l, pk in rows:
        print("%-14s %8.1f %+7.1f %6.2f" % (nm, l, l - want(nm), pk))
    ls = [r[1] for r in rows]
    print("the middle %.1f LUFS, the quietest %.1f, the loudest %.1f (%.1f LU apart)" % (med, min(ls), max(ls), max(ls) - min(ls)))
    if "--fit" in sys.argv:
        print("to the target %.1f LUFS (a kit %.1f over it), a sound's FM-1 level times:" % (TARGET, KIT_OVER))
        for nm, l, pk in rows:
            print("  %-14s x %.3f" % (nm, 10 ** ((want(nm) - l) / 20.0)))
