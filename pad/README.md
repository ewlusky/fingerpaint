# FINGERPAINT GRID: our Lightpad program

The program FINGERPAINT puts into the Lightpad Block's memory when it links, the way ROLI's NOISE app did: RAM only, so the
pad goes back to its own program when FINGERPAINT lets go (endAPIMode) or the pad is unplugged. Nothing here saves a
program as the pad's default or touches its firmware.

- **Plays** like ROLI's Note Grid (ROLI's open NoteGridBase, ISC): 5x5 melodic grid, 4x4 / 2x2 / 1x1 drum grids, MPE with
  every finger on its own channel, pitch bend for glide, CC 74 for slide, channel pressure, release velocity for lift.
- **Light touches count:** strike, pressure and lift go through a curve (1 - (1 - v)^(1 + curve)), and the strike has a floor
  (25 %, as NOISE's lightest tap), so a 5 % tap plays at velocity 31 (ROLI's straight line: 6). The host sets both ('SENS').
- **Soft landings** (version 4): the Lightpad reports a finger that lands softly before any pressure, with a strike of
  about 0, so a soft tap plays at the floor (on Evan's pad 104 of 168 strikes, runs 2 and 3, 12-10). 'SOFT W,B' can make
  such a touch wait up to W ms and take its strike from the most pressure it reached by then. It is OFF by default:
  pad run 4 (12-10, 116 taps) showed a feather tap has no pressure to wait for (z 0 through 12 of 14 taps, at press 40
  and 127), and the pad sends moves only every ~20-30 ms, so a 12 ms wait made those notes a median 27 ms late. A soft
  landing plays at once at the floor, and pressure that comes later is MPE pressure.
- **Looks** like NOISE: the host paints every pad (a pack's colours, a screen's own layout) with a look per pad (gradient,
  solid, outline, pulsing, blinking, dark), a whole screen written straight into the program's heap in one packet as
  NOISE did, touches leave trails that glow even on the lightest tap ('GLOW'), and a new
  screen sweeps across the pad ('SCRN').
- **Side button** reports to the host (CC 102 on the master channel and a 'BTN' event) instead of changing the grid,
  once the host sends 'BTNM' 0.

The host's messages are listed at the top of [FingerpaintGrid.littlefoot](FingerpaintGrid.littlefoot).

| file | what |
|---|---|
| FingerpaintGrid.littlefoot | the program |
| fingerpaint-grid.bin | compiled with ROLI's own compiler (5,804 B + heap, 6,388 of the pad's 7,200 B); `bin2h.sh` makes fm1/app/fpm_grid_bin.h from it |
| lfc/ | lfc: ROLI's compiler and VM from roli_blocks_basics (212ba4e) + JUCE 7.0.12 juce_core; `sh pad/lfc/build.sh` builds it and the .bin |
| test.sh | checks in ROLI's VM (light-tap curve, MPE messages, PING/PONG, side button, looks) and the uploader against a pretend pad |
| host/lpgrid.mjs | PC tool (Node + @julusian/midi): upload, set up, listen to everything the pad sends, put the settings back |
| host/lpproto.mjs | the BLOCKS protocol pieces (byte-exact against packets captured from real blocks) |
| ../fm1/app/fpm_grid.c | the firmwares' loader (both editions): upload on link, screens, the side button; bench: fm1/test/gridtest.c |

    sh pad/lfc/build.sh && LFC=/tmp/fp-lfc/lfc sh pad/test.sh
    node pad/host/lpgrid.mjs run pad/fingerpaint-grid.bin --seconds 120 --screens --log pad.jsonl
