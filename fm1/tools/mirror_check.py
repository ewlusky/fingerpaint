#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The screen mirror's stream from the host simulator (fm1/app/tests/24_mirror.txt: `mirror out:mirror.syx`), read as
a viewer reads it, with fm1-base's own decoder (its tools/fm1_mirror.py, the copy of web/mirror's).

    mirror_check.py FM1_BASE_DIR OUTDIR      OUTDIR holds mirror.syx and mirror_screen.png; writes mirror_seen.png

What is checked: the stream is the mirror's, every frame of it decodes, and the picture the viewer ends with is
the screenshot's, pixel for pixel. That is the hard case: the simulator's link drops a frame the moment its 4 KB ring
is full (an FM-1 waits up to 150 ms for room first), so during the script's busy stretch hundreds of frames are lost,
and the whole picture arrives only because the app sends it again a piece at a time when the mirror asks (app.c
fa_redo_step). An FM-1's own picture is checked on an FM-1 (fm1-base's tools/fm1_mirror.py saves it as a PNG).
"""
import sys
import zlib
import struct

base, out = sys.argv[1], sys.argv[2]
sys.path.insert(0, base + "/tools")
import fm1_mirror as M  # noqa: E402


def png_rgb(path):
    """a 240 x 240 PNG of 8-bit RGB or RGBA, as the simulator's `shot` writes it: rows of (r, g, b)"""
    d = open(path, "rb").read()
    assert d[:8] == b"\x89PNG\r\n\x1a\n", path
    i, idat, w = 8, b"", 0
    while i < len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8])
        body = d[i + 8:i + 8 + n]
        if t == b"IHDR":
            w, h, depth, kind = struct.unpack(">IIBB", body[:10])
            assert depth == 8 and kind in (2, 6), "an 8-bit RGB or RGBA PNG"
            bpp = 3 if kind == 2 else 4
        elif t == b"IDAT":
            idat += body
        i += 12 + n
    raw, rows, prev = zlib.decompress(idat), [], bytearray(w * bpp)
    for y in range(h):
        f, line = raw[y * (w * bpp + 1)], bytearray(raw[y * (w * bpp + 1) + 1:(y + 1) * (w * bpp + 1)])
        for x in range(len(line)):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append([tuple(line[x * bpp:x * bpp + 3]) for x in range(w)])
        prev = line
    return rows


fails = 0


def ok(c, what):
    global fails
    print(("  ok " if c else "FAIL ") + what)
    fails += not c


scr = M.Screen()
cmds = [scr.frame(p) for p in M.split(open(out + "/mirror.syx", "rb").read())]
ok(M.MR_REQ in cmds, "mirror: the hello came")
ok(scr.frames > 100 and scr.bad == 0, f"mirror: {scr.frames} screen frames, {scr.bad} that do not decode")
ok(M.MR_INPUT in cmds, "mirror: the panel's reports came")
scr.png(out + "/mirror_seen.png")
shot = png_rgb(out + "/mirror_screen.png")


def rgb(v):                              # RGB565 as the decoder's own PNG spreads it
    return ((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31)


def near(a, b):                          # (the screenshot may spread 5 and 6 bits to 8 another way)
    return all(abs(a[i] - b[i]) <= 8 for i in range(3))


diff = sum(1 for y in range(240) for x in range(240) if not near(rgb(scr.px[y * 240 + x]), shot[y][x]))
ok(diff == 0, f"mirror: the picture the viewer has is the screen's ({diff} of 57600 pixels differ)")
sys.exit(1 if fails else 0)
