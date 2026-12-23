#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""FINGERPAINT, FM-1 edition: the engine and the player on the bench. No FM-1, no toolchain, no fm1-base: a C compiler
and Python 3 with numpy. It builds fm1/test/fphost.c, plays scripts through it and listens to what came out.

    python3 fm1/test/check.py            every check, a line each; the exit code says whether all passed
    python3 fm1/test/check.py v09 field  only the checks whose name holds one of these words
    python3 fm1/test/check.py --ref      write ref13.json, the levels the v09 check holds the build to, from this build
    python3 fm1/test/check.py --v09 OLD  write v09.json from OLD, a fphost built from version 0.9's engine (before 1.3)

What it holds the build to:
  v09      everything version 0.9 could do (its twenty sounds under a key and a finger, loops, layers, the effects,
           undo, redo, stop, play) sounds as 1.3 plays it, window by window against fm1/test/ref13.json
  lightpad touches shaped as a linked ROLI Lightpad sends them: the lightest touch is heard, leaning in swells, slide
           brightens, glide is a semitone a pad, a slow lift rings, single-channel mode still expresses, the grids are the
           pad's, the side button steps the parts, SUSTAIN holds
  pad      fpm_pad.c's settings messages byte for byte, the link's handshake, the side button (fm1/test/padtest.c)
  grid     FINGERPAINT GRID (our Lightpad program) loaded into a pretend pad byte for byte, over USB- and Bluetooth-sized
           packets and with packets lost; it answers; screens go into its heap; the side button (fm1/test/gridtest.c)
  fx       each of the sixteen effects clearly heard over a loop and live at the default DEPTH; pressing goes deeper
  fxk      (1.6) every effect's own three settings (KNOB 1 to 3 while it is held): where they start nothing moves, each
           is clearly heard, an effect's are its alone, a press deepens only what is under it, KNOB 4 locks
  sounds   the ten new sounds are in tune, as loud as the old ones, end when let go, and answer to PRESS and SLIDE the
           way the manual says
  density  DENSITY thins a loop from the soft notes up, the same notes every round, each lower setting out of the one
           above, and all of them back at 100; a layer recorded under a DENSITY plays in full there
  drift    DRIFT 0 repeats; above it rounds differ, a change is held, the same dice give the same music, 0 is as before
  ear      a line painted note after note: the field steps as the player stepped, and not just back
  macros   (1.6) each sound's three named macros: each heard all the way up, under full level, 0 as made, what some
           do by name, a turn moves a ringing note, another sound leaves it ringing, WANDER moves them by the dice
  levels   (1.6) one touch is as loud on every sound (the loudest 400 ms, K-weighted), a kit 1.5 LU over
  arcade   (1.6) KIT ARCADE, the sampled kit: each square its sample at its rate, as loud as KIT 808's drum there, the
           glide its pitch, SLIDE down shorter and darker, a hard press rolls, KICK, SNAP and GRIT
  sections (1.6) the loops' four sections: one asked for while the loops play comes on the bar line, from its top, as a
           copy of the one left that takes no loop memory until it is played into; kept and loaded they come back to
           the frame, loops in A alone in 1.4's format; and the kept bytes changed at random 4000 times, under the
           compiler's address and undefined-behaviour checkers, are refused or load and play inside their memory
  room     (1.7) the room's 16-bit lines cut nothing off, however loud what goes in (eight hard keys with SPACE and
           REVERB up, the FX PAD's SPACE thrown in), and a soft note's tail falls evenly to 110 dB under full level
           and then ends
  fill     (1.7) a fill: asked for while a kit plays a loop, that kit plays one of seven figures from there to the next
           bar line in place of its loop, on the loop's own beat and in its swing, louder as it goes, a crash on the
           "one", the other parts playing on; a section asked for brings one; called off, the loop is back
  play     (1.7.1) PLAY while the first loop is being recorded closes it (no phrase in it), over loops with no note in
           them it is the phrase; STOP is silence whatever effect is locked, and PLAY after it is heard; a finger down
           while the pad is being linked does not hang; with no loop PLAY stops a painted field and starts it from
           its phrase's top, and over a first loop of one bar PLAY begins the phrase at its top every time
  short    (1.7.1) a loop that goes into the first one twice (made over a field): kept and loaded it is back and plays
           where it did, its layer taken off comes back, and a fill by a bar line leaves the "one" to its own kick
  hands    (1.7.1) 120 players who press, turn and slide anything for 20 seconds, then stop (fm1/test/randomtest.c)
  field    paint plays on the beat and from the painted notes only, repeats, thins to the note, turns with the dice
           number, fades in STAY's time, follows a loop's clock, stops and starts with the loops, is written into a
           layer as it was heard, makes a first loop whole bars, and FX + REC takes the field first and the loop second
"""
import json
import os
import re
import subprocess
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, "..", "app")
OUT = os.path.join(HERE, "..", "out", "check")
SR = 44100
FP_SUB = 32                                     # the engine's step inside a block (fpm_engine.h)
HOST = os.path.join(OUT, "fphost")
fails = []
ran = 0


def ok(cond, name, detail=""):
    global ran
    ran += 1
    if cond:
        print("ok    %s" % name)
    else:
        print("FAIL  %s  %s" % (name, detail))
        fails.append(name)


def build():
    os.makedirs(OUT, exist_ok=True)
    cc = os.environ.get("CC", "cc")
    cmd = [cc, "-O2", "-Wall", "-Wextra", "-Wno-misleading-indentation", "-Wno-unused-parameter", "-DFP_TEST_TRACE",
           "-o", HOST, os.path.join(HERE, "fphost.c"), os.path.join(APP, "fpm_engine.c"), os.path.join(APP, "fpm_play.c")]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit("check.py: the bench did not build:\n" + r.stdout + r.stderr)
    if r.stderr.strip():
        print(r.stderr)
    return r.stderr.strip() == ""


def sound_names():
    src = open(os.path.join(APP, "fpm_engine.c")).read()
    return re.findall(r'^  \{ "([A-Z0-9 ]+)",\s+K_', src, re.M)


NAMES = sound_names()
V09 = ["GLASS KEYS", "NYLON", "MALLETS", "SQUEEZEBOX", "SUB PRESS", "ACID SLIDE", "FM BASS", "RUBBER BASS", "SAW HERO",
       "PULSE HERO", "BREATH", "BOWED", "SWELL PAD", "TAPE STRINGS", "CHOIR GLASS", "SHIMMER", "DRONE", "KIT 808",
       "KIT TIGHT", "KIT GLITCH"]
NEW = ["DRAWBARS", "CHIP KEYS", "GLASS HARP", "GROWL BASS", "SYNC HERO", "SWARM", "CHAOS", "VOWELS", "HIVE", "EMBERS"]


def ix(name, names=None):
    return (names or NAMES).index(name)


def run(script, name="x", host=None):
    """-> (the sound as floats, frames x 2; the trace's lines)"""
    if isinstance(script, (list, tuple)):
        script = "\n".join(script)
    p = os.path.join(OUT, name)
    open(p + ".txt", "w").write(script + "\n")
    subprocess.run([host or HOST, p + ".txt", "-o", p + ".wav", "-t", p + ".trace", "-q"], check=True)
    with wave.open(p + ".wav") as w:
        a = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2).astype(np.float64) / 32768
    return a, open(p + ".trace").read().splitlines()


def run_f32(script, name="x", host=None):
    """-> the sound as the engine gave it, 32-bit floats, frames x 2 (what a 16-bit file cannot hold: a tail's end)"""
    if isinstance(script, (list, tuple)):
        script = "\n".join(script)
    p = os.path.join(OUT, name)
    open(p + ".txt", "w").write(script + "\n")
    subprocess.run([host or HOST, p + ".txt", "-f", p + ".f32", "-q"], check=True)
    return np.fromfile(p + ".f32", "<f4").reshape(-1, 2).astype(np.float64)


def notes(tr, kind, part=None):
    """the notes of one kind that started (L a loop's, F a field's, T a touch's): (frame, note, strike)"""
    o = []
    for l in tr:
        f = l.split()
        if f[0] == "on" and f[5] == kind and (part is None or int(f[2]) == part):
            o.append((int(f[1]), int(f[3]), float(f[4])))
    return o


def marks(tr):
    return {l.split()[2]: int(l.split()[1]) for l in tr if l.startswith("mark ")}


def lines(tr, what):
    return [l.split() for l in tr if l.startswith(what + " ")]


def rms(x):
    return float(np.sqrt(np.mean(x ** 2))) if len(x) else 0.0


def db(v):
    return 20 * np.log10(max(v, 1e-9))


def pitch(x, lo=40, hi=1200):
    x = x - x.mean()
    n = len(x)
    f = np.fft.rfft(x * np.hanning(n), 4 * n)
    ac = np.fft.irfft(np.abs(f) ** 2)[:n]
    a, b = int(SR / hi), int(SR / lo)
    i = a + int(np.argmax(ac[a:b]))
    best = ac[i]
    for j in range(a + 1, i):                # the first peak nearly as high as the best (or it reads an octave low)
        if ac[j] > 0.92 * best and ac[j] >= ac[j - 1] and ac[j] >= ac[j + 1]:
            i = j
            break
    y0, y1, y2 = ac[i - 1], ac[i], ac[i + 1]
    d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) if (y0 - 2 * y1 + y2) != 0 else 0
    return SR / (i + d)


def centroid(x):
    s = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return float((s * f).sum() / max(s.sum(), 1e-12))


def wobble(x, w=882):
    env = np.array([rms(x[i:i + w]) for i in range(0, len(x) - w, w)])
    return float(env.std() / max(env.mean(), 1e-9))


def finger(note, strike=100, press=None, slide=None, ch=1):
    o = []
    if slide is not None:
        o.append("midi %d 74 %d" % (0xB0 + ch, slide))
    o.append("midi %d %d %d" % (0x90 + ch, note, strike))
    if press is not None:
        o.append("midi %d %d 0" % (0xD0 + ch, press))
    return o


def lift(note, ch=1):
    return ["midi %d %d 64" % (0x80 + ch, note)]


# ---------------------------------------------------------------------------------------------- version 0.9 ----
def v09_script(names):
    i = lambda n: ix(n, names)
    o = ["set sound0 %d" % i("GLASS KEYS"), "set sound1 %d" % i("SUB PRESS"), "set sound2 %d" % i("SAW HERO"),
         "set sound3 %d" % i("KIT 808")]
    for n in V09:                             # every sound: a key that leans in, then a finger that glides and slides
        o += ["set sound0 %d" % i(n), "wait 20", "key 7 100", "wait 150", "kpress 7 60", "wait 150", "kpress 7 127",
              "wait 200", "key 7 0", "wait 500", "midi 0xB1 74 64", "midi 0x91 55 90", "wait 60", "midi 0xD1 80 0",
              "wait 60", "midi 0xE1 0 72", "wait 80", "midi 0xB1 74 100", "wait 80", "midi 0xD1 127 0", "wait 100",
              "midi 0x81 55 40", "wait 500"]
    # loops: part 3 from the keys, a layer on it, part 4's drums from the pad, four effects, a layer off and back,
    # stop and play
    o += ["set sound0 %d" % i("GLASS KEYS"), "tap PART3", "wait 30", "tap REC", "wait 30", "key 7 90", "wait 200",
          "key 7 0", "wait 100", "key 11 110", "wait 250", "key 11 0", "wait 150", "key 14 70", "wait 200", "key 14 0",
          "wait 100", "tap REC", "wait 1200",
          "tap REC", "wait 100", "key 19 100", "wait 300", "kpress 19 100", "wait 200", "key 19 0", "wait 400",
          "tap REC", "wait 1100",
          "tap PART4", "wait 20", "tap REC", "wait 10", "midi 0x92 36 120", "wait 100", "midi 0x82 36 0", "wait 420",
          "midi 0x92 38 100", "wait 100", "midi 0x82 38 0", "wait 420", "tap REC", "wait 2500",
          "btn FX 1", "wait 20", "key 2 100", "wait 600", "key 2 0", "wait 100", "key 9 100", "wait 500", "key 9 0",
          "wait 100", "key 16 100", "wait 500", "key 16 0", "wait 50", "key 24 100", "wait 600", "key 24 0", "btn FX 0",
          "wait 1500",
          "btn REC 1", "wait 1200", "btn REC 0", "wait 800", "tap REDO", "wait 1000", "tap PLAY", "wait 600",
          "tap PLAY", "wait 2000"]
    return o


def prints(a, w=4096):
    """a recording as a list: the level of every window of each side, in tenths of a dB (-900 = silence)"""
    n = len(a) // w
    e = (a[:n * w] ** 2).reshape(n, w, 2).mean(axis=1)
    return np.maximum(-900, np.round(100 * np.log10(np.maximum(e, 1e-12)))).astype(int)


REF = os.path.join(HERE, "ref13.json")


def check_v09():
    """version 0.9's script (its twenty sounds under a key and a finger, loops, layers, effects, undo, redo, stop, play)
    against the levels 1.3 played it at. Until 1.3 it was held to 0.9's own engine (v09.json, in the history); 1.3 changed
    every level on purpose (the strike curve, the press bloom, the settling, PUMP and ECHO), so 1.3 is the reference now:
    a change that moves a window by more than 0.2 dB is a change to say, and then write the reference again (--ref).
    1.6 said one: the thirty sounds' levels were evened (check_levels), each window moved by its sound's change (GLASS
    KEYS 7.9 dB down, MALLETS, CHOIR GLASS and SHIMMER about 4, the rest within 2), and the reference was written again."""
    ref = json.load(open(REF))
    a, _ = run(v09_script(NAMES), "v09")
    got = prints(a)
    want = np.array(ref["levels"]).reshape(-1, 2)
    ok(len(a) == ref["frames"] and got.shape == want.shape, "v09: as long as it was", "%d frames, was %d" % (len(a), ref["frames"]))
    if got.shape == want.shape:
        loud = np.maximum(got, want) > -700
        diff = np.abs(got - want)
        worst = int(diff[loud].max()) if loud.any() else 0
        ok(worst <= 2, "v09: 0.9's sounds, loops and effects as 1.3 plays them", "a window is %.1f dB off" % (worst / 10))


def write_ref():
    a, _ = run(v09_script(NAMES), "v09ref")
    json.dump({"what": "FINGERPAINT FM-1 (1.3's engine, 1.6's levels) playing check.py's v09 script: the level of every 4096 frames of each side, "
                       "in tenths of a dB", "frames": len(a), "levels": prints(a).reshape(-1).tolist()},
              open(REF, "w"), separators=(",", ":"))
    print("ref13.json: %d frames" % len(a))


def write_v09(old_host):
    names = V09                                # (version 0.9 numbered its sounds in this order)
    order = ["GLASS KEYS", "NYLON", "MALLETS", "SQUEEZEBOX", "SUB PRESS", "ACID SLIDE", "FM BASS", "RUBBER BASS",
             "SAW HERO", "PULSE HERO", "BREATH", "BOWED", "SWELL PAD", "TAPE STRINGS", "CHOIR GLASS", "SHIMMER", "DRONE",
             "KIT 808", "KIT TIGHT", "KIT GLITCH"]
    os.makedirs(OUT, exist_ok=True)
    a, _ = run(v09_script(order), "v09old", host=old_host)
    json.dump({"what": "version 0.9's engine playing check.py's v09 script: the level of every 4096 frames of each "
                       "side, in tenths of a dB", "frames": len(a), "levels": prints(a).reshape(-1).tolist()},
              open(os.path.join(HERE, "v09.json"), "w"), separators=(",", ":"))
    print("v09.json: %d frames" % len(a))
    return names


# ------------------------------------------------------------------------------------------------ the sounds ----
def one(name, press, slide=0.0, note=60, hold=2.0):
    s = ["set sound0 %d" % ix(name), "set slide_abs 1", "wait 50"] + finger(note, 100, int(press * 127), int(64 + slide * 63)) \
        + ["wait %d" % int(hold * 1000)] + lift(note) + ["wait 2500"]
    a, _ = run(s, "snd")
    m = a.mean(axis=1)
    return m, m[int(0.8 * SR):int((hold - 0.1) * SR)], a


def check_sounds():
    ok(len(NAMES) == 31 and all(n in NAMES for n in V09 + NEW), "sounds: thirty-one, the twenty of 0.9 among them", str(len(NAMES)))
    old = []
    for n in V09[:17]:
        _, seg, _ = one(n, 0.72)
        old.append(db(rms(seg)))
    mid = float(np.median([v for v in old if v > -30]))  # (the held ones: NYLON and RUBBER BASS have died away by then)
    for n in NEW:
        m, seg, a = one(n, 0.72)
        lvl, p = db(rms(seg)), pitch(seg)
        cents = (1200 * np.log2(p / 261.63)) % 1200         # (a bass, or a sound with an octave below, reads octaves down)
        cents = min(cents, 1200 - cents)
        struck = n == "GLASS HARP"
        ok(cents < 25, "sounds: %s is in tune" % n, "%.0f cents" % cents)
        ok(mid - 4 <= lvl <= mid + 4 or (struck and mid - 8 <= lvl <= mid + 4), "sounds: %s is as loud as the others" % n,
           "%.1f dB (the old ones: %.1f to %.1f)" % (lvl, min(old), max(old)))
        ok(np.abs(a).max() < 0.95 and np.isfinite(a).all(), "sounds: %s stays under full level" % n, "%.2f" % np.abs(a).max())
        ok(db(rms(m[-int(0.3 * SR):])) < -34, "sounds: %s ends when it is let go" % n, "%.1f dB two seconds later" % db(rms(m[-int(0.3 * SR):])))
    # SWARM: PRESS pulls the five into one voice, SLIDE up frees them, down locks them
    w = {}
    for key, pr, sl in (("soft", 0.3, 0), ("mid", 0.72, 0), ("hard", 1.0, 0), ("down", 0.72, -1), ("up", 0.72, 1)):
        _, seg, _ = one("SWARM", pr, sl)
        w[key] = (wobble(seg), db(rms(seg)))
    ok(w["hard"][0] < 0.7 * w["soft"][0] and w["hard"][1] > w["soft"][1] + 1.5, "sounds: SWARM comes together under PRESS", str(w))
    ok(w["down"][0] < 0.7 * w["up"][0], "sounds: SWARM spreads with SLIDE", str(w))
    for n in ("CHAOS", "EMBERS"):
        _, s0, _ = one(n, 0.05)
        _, s1, _ = one(n, 1.0)
        ok(centroid(s1) > 1.25 * centroid(s0), "sounds: %s gets rougher under PRESS" % n, "%.0f Hz, %.0f Hz" % (centroid(s0), centroid(s1)))
    for n in ("VOWELS", "SYNC HERO", "GROWL BASS", "DRAWBARS", "CHIP KEYS"):
        cs = []
        for pr, sl in ((0.05, 0), (1.0, 0), (0.5, -1), (0.5, 1)):
            _, seg, _ = one(n, pr, sl)
            cs.append(centroid(seg))
        moved = max(max(cs[0], cs[1]) / min(cs[0], cs[1]), max(cs[2], cs[3]) / min(cs[2], cs[3]))
        ok(moved > 1.15, "sounds: %s moves through its table under the finger" % n, " ".join("%.0f" % c for c in cs))
    r = subprocess.run([sys.executable, os.path.join(HERE, "..", "tools", "wt_make.py"), "--check"], capture_output=True, text=True)
    ok(r.returncode == 0, "sounds: fpm_wt.h is what tools/wt_make.py writes", (r.stdout + r.stderr).strip()[-200:])


# ------------------------------------------------------------------------------------- DENSITY and DRIFT ----
STRIKES = [127, 40, 90, 60, 110, 30, 80, 50, 120, 45, 95, 65, 105, 35, 85, 55]


def loop16(extra, before=()):
    o = ["set sound0 %d" % ix("GLASS KEYS")] + list(before) + ["tap PART1", "wait 30", "tap REC", "wait 5"]
    for i, v in enumerate(STRIKES):
        o += ["key %d %d" % (2 + (i * 5) % 20, v), "wait 60", "key %d 0" % (2 + (i * 5) % 20), "wait 65"]
    return o + ["tap REC", "mark closed"] + list(extra)


def rounds(sets, name, before=()):
    """the loop of sixteen notes, with a setting changed just before some rounds -> {round: {(place, note): strike}}"""
    a, tr = run(loop16(["wait 9000", "print st"], before), name + "0")
    L = int(lines(tr, "st")[-1][5])
    ex, t = [], 0.0
    for r, cmd in sets:
        at = r * L / 44.1 - 20
        ex += ["wait %.2f" % (at - t), cmd]
        t = at
    ex += ["wait %.2f" % ((max(r for r, _ in sets) + 3) * L / 44.1 - t)]
    a, tr = run(loop16(ex, before), name)
    t0 = marks(tr)["closed"]
    R = {}
    for f, n, v in notes(tr, "L"):
        if f >= t0:
            R.setdefault((f - t0) // L, {})[((f - t0) % L, n)] = round(v, 3)
    return R, a


def check_density():
    R, _ = rounds([(2, "set density0 0.5"), (5, "set density0 0.25"), (8, "set density0 0.75"), (10, "set density0 1"), (12, "set density0 0")], "dens")
    full, half, quarter, three = R[0], R[3], R[6], R[9]
    ok(len(full) == 16 and R[1] == full, "density: at 100 every note, every round")
    ok(6 <= len(half) <= 10 and 2 <= len(quarter) <= 6 and 11 <= len(three) <= 15, "density: 50, 25 and 75 leave about that share", "%d %d %d of 16" % (len(half), len(quarter), len(three)))
    ok(set(quarter) <= set(half) <= set(three) <= set(full), "density: each lower setting is out of the one above")
    ok(R[3] == R[4] and R[6] == R[7], "density: the same notes every round")
    gone = [v for k, v in full.items() if k not in half]
    ok(np.mean(list(half.values())) > np.mean(gone) + 0.1 and max(full.values()) in quarter.values(), "density: the soft notes go first", "%.2f stay, %.2f go" % (np.mean(list(half.values())), np.mean(gone)))
    ok(R[10] == full and R[11] == full, "density: back at 100 all of them are back, as they were")
    ok(12 not in R and 13 not in R, "density: at 0 the loop is silent")
    R, _ = rounds([(2, "set density0 0.25"), (4, "set density0 1")], "dens2", before=["set density0 0.5"])
    ok(len(R[0]) == 16 and len(R[1]) == 16, "density: a layer recorded at 50 plays in full at 50", "%d" % len(R[0]))
    ok(4 <= len(R[3]) <= 12 and R[4] == R[0], "density: and thins below it, and is whole again above", "%d" % len(R[3]))


def check_drift():
    for dr, hold in ((0.2, 4), (0.5, 2), (1.0, 1)):
        sets = [(2, "set density0 0.5"), (4, "set drift0 %g" % dr), (16, "set drift0 0")]
        R, a = rounds(sets, "drift")
        R2, a2 = rounds(sets, "drift2")
        ok(R == R2 and np.array_equal(a, a2), "drift %g: the same dice, the same music" % dr)
        base = R[3]
        seq = [R.get(i, {}) for i in range(4, 16)]
        changes = sum(1 for i in range(1, len(seq)) if seq[i] != seq[i - 1])
        ok(any(s != base for s in seq), "drift %g: rounds differ from the loop at rest" % dr)
        ok(changes <= len(seq) // hold + 1 and (hold == 1 or any(seq[i] == seq[i - 1] for i in range(1, len(seq)))), "drift %g: a change is heard %d times before the next" % (dr, hold), "%d changes in %d rounds" % (changes, len(seq)))
        ok(all(k in R[0] for s in seq for k in s), "drift %g: only notes that were played" % dr)
        ok(R[17] == base and R[18] == base, "drift %g: at 0 it is the loop again" % dr)
        worst = max(abs(v / R[0][k] - 1) for s in seq for k, v in s.items())
        ok(worst <= 0.6 * dr + 0.02, "drift %g: a strike moves by no more than DRIFT allows" % dr, "%.2f" % worst)
    R, _ = rounds([(2, "set drift0 1"), (8, "set drift0 0")], "drift3")
    ok(all(len(R[i]) == 16 for i in range(2, 8)) and R[3] != R[0] and R[9] == R[0], "drift: at DENSITY 100 no note is lost, and 0 is the loop again")


# -------------------------------------------------------------------------------------------------- FIELD ----
PAINT = ["key 2 110", "key 7 80", "key 11 50", "wait 300", "key 2 0", "key 7 0", "key 11 0"]
PAINTED = {55, 60, 64}
BEAT = SR * 60 / 120


def field_pre(more=()):
    return ["set sound0 %d" % ix("GLASS KEYS"), "set mode 4", "set stay0 5"] + list(more) + ["tap PART1", "wait 30"]


def fx_tap(b):
    return ["btn FX 1", "wait 20", "tap %s" % b, "wait 20", "btn FX 0"]


def by_step(f, step, t0=0):
    return {int(round((fr - t0) / step)): (n, round(v, 2)) for fr, n, v in f}


def check_field():
    step = BEAT / 2
    # by itself: on the tempo's eighths, from the painted notes, the same two bars again and again
    a, tr = run(field_pre() + PAINT + ["mark painted", "wait 16s", "print field 0"], "f1")
    f = notes(tr, "F")
    ok(len(f) >= 60 and {n for _, n, _ in f} == PAINTED, "field: plays on, the painted notes and no others", "%d notes: %s" % (len(f), sorted({n for _, n, _ in f})))
    ok(sorted(n for _, n, _ in notes(tr, "T")) == sorted(PAINTED), "field: the keys that paint are heard as they are played")
    off = max(abs((x[0] - f[0][0]) / step - round((x[0] - f[0][0]) / step)) * step for x in f)
    ok(off <= 33, "field: every note on its step", "%.0f frames off" % off)
    s = by_step(f, step)
    P = {}
    for k, v in s.items():
        P.setdefault(k // 16, {})[k % 16] = v
    whole = [P[i] for i in sorted(P) if len(P[i]) == 16]
    ok(len(whole) >= 3 and all(p == whole[1] for p in whole[1:]), "field: at DRIFT 0 the phrase of two bars repeats")
    hist = [sum(1 for _, n, _ in f if n == k) for k in (55, 60, 64)]
    fl = lines(tr, "field")[-1]
    ok(fl[8] == "3" and hist[0] > hist[2], "field: the harder a note was painted the more it is played", str(hist))
    ok(max(v for _, _, v in f) <= 0.8 and min(v for _, _, v in f) >= 0.05, "field: its notes are struck in a player's range")

    # DENSITY: the share of the steps, to the note; nested; back
    sc = field_pre() + PAINT + ["wait 4s", "mark d50", "set density0 0.5", "wait 8s", "mark d25", "set density0 0.25", "wait 8s", "mark d100", "set density0 1", "wait 8s"]
    a, tr = run(sc, "f2")
    m, s = marks(tr), by_step(notes(tr, "F"), step)

    def ph(lo, hi):
        return {k % 16: v for k, v in s.items() if lo <= k * step < hi}
    full, half, quarter, back = ph(0, m["d50"]), ph(m["d50"] + 4 * step, m["d25"]), ph(m["d25"] + 4 * step, m["d100"]), ph(m["d100"] + step, 1e12)
    ok(len(full) == 16 and len(half) == 8 and len(quarter) == 4, "field: DENSITY 50 is half the steps, 25 a quarter", "%d %d %d" % (len(full), len(half), len(quarter)))
    ok(set(quarter) <= set(half) and all(half[k][0] == full[k][0] for k in half), "field: a thinner phrase is out of the fuller one, note for note")
    ok(sum(1 for k in quarter if k % 2 == 0) >= 3, "field: the beats are the last to go", str(sorted(quarter)))
    ok(back == full, "field: back at 100 the phrase is whole again")

    # DRIFT
    for dr, hold in ((0.3, 4), (1.0, 1)):
        sc = field_pre(["set density0 0.6"]) + PAINT + ["wait 8s", "set drift0 %g" % dr, "wait 64s", "set drift0 0", "wait 12s"]
        a, tr = run(sc, "f3")
        a2, tr2 = run(sc, "f3b")
        P = {}
        for k, v in by_step(notes(tr, "F"), step).items():
            P.setdefault(k // 16, {})[k % 16] = v
        seq = [P[i] for i in range(3, 18)]
        changes = sum(1 for i in range(1, len(seq)) if seq[i] != seq[i - 1])
        ok(tr == tr2 and np.array_equal(a, a2), "field drift %g: the same dice, the same music" % dr)
        ok(changes >= 2 and changes <= len(seq) // hold + 1, "field drift %g: the phrase changes, and a change is heard %d times" % (dr, hold), "%d changes in %d phrases" % (changes, len(seq)))
        ok(P[max(P) - 1] == P[1], "field drift %g: at 0 it is the first phrase again" % dr)

    # the dice number
    sc = field_pre(["set density0 0.6"]) + PAINT + ["wait 8s", "mark n7", "set dice0 7", "wait 8s", "mark n1", "set dice0 1", "wait 8s"]
    a, tr = run(sc, "f4")
    m, s = marks(tr), by_step(notes(tr, "F"), step)
    one_, seven, again = ph(4 * step, m["n7"]), ph(m["n7"] + step, m["n1"]), ph(m["n1"] + step, 1e12)
    ok(one_ != seven and again == one_, "field: another dice number is another phrase, the first number the first phrase again")

    # STAY
    for stay, bars in ((0, 1), (2, 4)):
        a, tr = run(["set sound0 %d" % ix("GLASS KEYS"), "set mode 4", "set stay0 %d" % stay, "tap PART1", "wait 30"] + PAINT + ["mark let", "wait 30s", "print field 0"], "f5")
        last = max(x[0] for x in notes(tr, "F"))
        got = (last - marks(tr)["let"]) / (4 * BEAT)
        ok(0.6 * bars <= got <= 1.2 * bars and lines(tr, "field")[-1][8] == "0", "field: STAY %d BAR%s, and the paint is gone after about that" % (bars, "" if bars == 1 else "S"), "%.2f bars" % got)

    # RATE
    for rate, spb in ((0, 1), (2, 3), (3, 4), (5, 8)):
        a, tr = run(["set sound0 %d" % ix("GLASS KEYS"), "set mode 4", "set stay0 5", "set rate0 %d" % rate, "tap PART1", "wait 30"] + PAINT + ["wait 8s"], "f6")
        gap = float(np.median(np.diff([x[0] for x in notes(tr, "F")])))
        ok(abs(gap - BEAT / spb) <= 33, "field: RATE %d is %d step%s a beat" % (rate, spb, "" if spb == 1 else "s"), "%.0f frames" % gap)

    # TEMPO, while there is no loop
    a, tr = run(["set tempo 90"] + field_pre() + PAINT + ["wait 8s"], "f7")
    gap = float(np.median(np.diff([x[0] for x in notes(tr, "F")])))
    ok(abs(gap - SR * 60 / 90 / 2) <= 33, "field: with no loop it plays at the TEMPO", "%.0f frames" % gap)

    # beside a loop: on the loop's clock, a phrase of two rounds; it stops and starts with the loops
    G = "set sound0 %d" % ix("GLASS KEYS")
    loop2 = [G, "set sound1 %d" % ix("SUB PRESS"), "set stay0 5", "tap PART2", "wait 30", "tap REC", "wait 3", "key 5 100", "wait 200", "key 5 0", "wait 1797", "tap REC", "mark closed", "wait 500", "set mode 4", "tap PART1", "wait 20"]
    a, tr = run(loop2 + PAINT + ["wait 12s", "print st", "mark stop", "tap PLAY", "wait 3s", "mark play", "tap PLAY", "wait 5s"], "f8")
    m = marks(tr)
    ln = int(lines(tr, "st")[-1][5])
    L, f = notes(tr, "L", 1), notes(tr, "F", 0)
    st8 = ln / 8
    ok(ln > 0 and int(lines(tr, "st")[-1][7]) == 4, "field: (the loop beside it is four beats)", str(ln))
    before = [x for x in f if x[0] < m["stop"]]
    spread = {round(((x[0] - L[0][0]) / st8) % 1, 2) for x in before}
    ok(len(before) > 30 and len(spread) == 1, "field: beside a loop its steps are the loop's eighths", str(spread))
    P = {}
    for x in before:
        k = int(round((x[0] - L[0][0]) / st8))
        P.setdefault(k // 16, {})[k % 16] = x[1]
    whole = [P[i] for i in sorted(P) if len(P[i]) == 16]
    ok(len(whole) >= 2 and whole[0] == whole[-1], "field: its phrase is two rounds of a four-beat loop")
    ok(not [x for x in f if m["stop"] + 600 < x[0] < m["play"]], "field: PLAY stops it with the loops")
    f2, L2 = [x for x in f if x[0] > m["play"]], [x for x in L if x[0] > m["play"]]
    ok(len(f2) > 10 and round(((f2[0][0] - L2[0][0]) / st8) % 1, 2) in spread, "field: and starts it with them, on their beat again")

    # mute; a first loop over a field is whole bars and holds the field's notes as they were heard; the field is spent
    sc = field_pre(["set density0 0.6"]) + PAINT + ["wait 4s", "mark mute"] + fx_tap("PART1") + ["wait 3s", "mark unmute"] + fx_tap("PART1") \
        + ["wait 4s", "mark rec", "tap REC", "wait 7700", "mark recend", "tap REC", "wait 13s", "print st", "print field 0", "mark end"]
    a, tr = run(sc, "f9")
    m, f, L = marks(tr), notes(tr, "F"), notes(tr, "L")
    ok(not [x for x in f if m["mute"] + 2000 < x[0] < m["unmute"]] and [x for x in f if m["unmute"] < x[0] < m["rec"]], "field: a muted part's field is quiet, and comes back")
    st = lines(tr, "st")[-1]
    ok(int(st[5]) == int(round(16 * BEAT)) and st[7] == "16", "field: a first loop recorded over it is whole bars of its tempo", " ".join(st[4:10]))
    rec = [x for x in f if x[0] >= m["rec"]]
    ln = int(st[5])
    r0 = [x for x in L if L[0][0] <= x[0] < L[0][0] + ln - 64] if L else []
    same = len(r0) == len(rec) and all(a_[1] == b_[1] and a_[0] - b_[0] == ln and abs(a_[2] - b_[2]) < 0.01 for a_, b_ in zip(r0, rec))
    ok(len(rec) >= 15 and same, "field: the layer has the notes the field played, where it played them", "%d and %d" % (len(r0), len(rec)))
    ok(lines(tr, "field")[-1][8] == "0" and not [x for x in f if x[0] > L[0][0]], "field: and the loop plays on in its place")

    # beside a loop: REC on the field's part writes it down next to the loop; new paint plays over it; FX + REC takes
    # the field first and the loop second
    sc = loop2[:2] + ["set density0 0.7"] + loop2[2:] + PAINT + ["wait 5200", "mark rec", "tap REC", "wait 3900", "mark recend", "tap REC", "wait 9s", "print st", "print field 0", "mark again"] \
        + PAINT + ["wait 4s", "print field 0", "mark c1"] + fx_tap("REC") + ["wait 2s", "print st", "print field 0", "mark c2"] + fx_tap("REC") + ["wait 2s", "print st"]
    a, tr = run(sc, "f10")
    m, f, L, sts, fls = marks(tr), notes(tr, "F", 0), notes(tr, "L", 0), lines(tr, "st"), lines(tr, "field")
    ln = int(sts[0][12])
    ok(ln == 2 * int(sts[0][5]) and fls[0][8] == "0", "field: written down beside a loop it is as long as two of its rounds, and spent", str(ln))
    rec = [x for x in f if m["rec"] <= x[0] < m["again"]]
    r0 = [x for x in L if L[0][0] <= x[0] < L[0][0] + ln] if L else []
    ok(len(rec) >= 6 and [(x[0] - ln, x[1]) for x in r0] == [(x[0], x[1]) for x in rec], "field: note for note, on the same steps", "%d and %d" % (len(r0), len(rec)))
    ok(fls[1][8] == "3" and len([x for x in f if m["again"] < x[0] < m["c1"]]) >= 6, "field: new paint plays over the part's loop")
    ok(fls[2][8] == "0" and sts[1][11] == "2" and [x for x in L if m["c1"] + 3000 < x[0] < m["c2"]], "field: FX + REC takes the field, the loop stays")
    ok(sts[2][11] == "0" and not [x for x in L if x[0] > m["c2"] + 3000], "field: FX + REC again clears the part")


# ------------------------------------------------------------------------------------------------- MOTION ----
# ---------------------------------------------------------------------------------------------------- EAR ----
LINE = [7, 9, 11, 14, 11, 9, 7]                     # C D E G E D C, one key after another
LINE_NOTES = [53 + k for k in LINE]


def paint_line(keys, gap=220, vel=100):
    sc = []
    for k in keys:
        sc += ["key %d %d" % (k, vel), "wait %d" % (gap - 60), "key %d 0" % k, "wait 60"]
    return sc


def steps_of(seq):
    """the two-note steps of a line played round and round"""
    return {(seq[i], seq[(i + 1) % len(seq)]) for i in range(len(seq))}


def check_ear():
    # a line painted one note after another: the field goes on the way the player went (dicebox's ear); the same
    # notes struck together have no order and are picked by weight, as before
    a, tr = run(field_pre() + paint_line(LINE) + ["mark painted", "wait 16s"], "e1")
    m = marks(tr)
    f = [n for fr, n, _ in notes(tr, "F") if fr > m["painted"]]
    mine = steps_of(LINE_NOTES)
    share = sum(1 for i in range(len(f) - 1) if (f[i], f[i + 1]) in mine) / max(1, len(f) - 1)
    chord = []
    for k in sorted(set(LINE)):
        chord.append("key %d 100" % k)
    a2, tr2 = run(field_pre() + chord + ["wait 300"] + ["key %d 0" % k for k in sorted(set(LINE))] + ["mark painted", "wait 16s"], "e2")
    m2 = marks(tr2)
    f2 = [n for fr, n, _ in notes(tr2, "F") if fr > m2["painted"]]
    share2 = sum(1 for i in range(len(f2) - 1) if (f2[i], f2[i + 1]) in mine) / max(1, len(f2) - 1)
    ok(len(f) >= 60 and share >= 0.9, "ear: a line painted note after note, the field steps as the player stepped", "%.0f%% of %d steps" % (share * 100, len(f) - 1))
    ok(share2 <= 0.7, "ear: the same notes struck at once are picked by weight, in no order", "%.0f%% of its steps are the line's" % (share2 * 100))
    ok(len(set(f)) == 4, "ear: every painted note is played", str(sorted(set(f))))
    # it is not the line played back: it joins the player's steps in new ways
    runs = {tuple(f[i:i + 5]) for i in range(len(f) - 4)}
    played = {tuple((LINE_NOTES * 3)[i:i + 5]) for i in range(len(LINE_NOTES))}
    new = len(runs - played)
    ok(new >= 3, "ear: and it is not the line played back: five-note runs of its own", "%d of %d runs are new" % (new, len(runs)))
    # DRIFT 0: the same phrase every time round; the same paint and dice: the same music
    step = BEAT / 2
    s = by_step([x for x in notes(tr, "F") if x[0] > m["painted"]], step)
    P = {}
    for k, v in s.items():
        P.setdefault(k // 16, {})[k % 16] = v
    whole = [P[i] for i in sorted(P) if len(P[i]) == 16]
    ok(len(whole) >= 3 and all(p == whole[1] for p in whole[1:]), "ear: at DRIFT 0 the phrase of two bars repeats")
    a3, tr3 = run(field_pre() + paint_line(LINE) + ["mark painted", "wait 16s"], "e3")
    ok(np.array_equal(a, a3), "ear: the same line painted again, the same music")
    # a field cleared and painted again forgets the old line
    sc = field_pre() + paint_line(LINE) + ["wait 2s"] + fx_tap("REC") + ["wait 500"] + paint_line([14, 7, 2]) + ["mark again", "wait 8s"]
    a4, tr4 = run(sc, "e4")
    f4 = [n for fr, n, _ in notes(tr4, "F") if fr > marks(tr4)["again"]]
    ok(f4 and set(f4) <= {67, 60, 55}, "ear: FX + REC clears the line with the paint", str(sorted(set(f4))))


def check_motion():
    """GLIDE: a note slides in from the part's last one; VIBRATO and TREMOLO come in after DELAY"""
    sq = ix("SQUEEZEBOX")                    # held, poly, no glide or vibrato of its own
    hz = 440 * 2 ** ((67 - 69) / 12)

    def two(extra):
        s = ["set sound0 %d" % sq] + extra + ["wait 50"] + finger(60) + ["wait 500"] + lift(60) + ["wait 1500", "mark b"] \
            + finger(67) + ["wait 2500"] + lift(67) + ["wait 300"]
        a, tr = run(s, "motion")
        b = [int(l.split()[1]) for l in tr if l.startswith("on")][1]
        return a.mean(axis=1), b

    def win(m, b, t0, t1):
        return m[b + int(t0 * SR):b + int(t1 * SR)]

    def cents(f):
        return 1200 * np.log2(f / hz)

    def pitch(x):                            # (near the note: its octaves are no answer here)
        return globals()["pitch"](x, hz * 0.6, hz * 1.5)

    m, b = two([])
    ok(abs(cents(pitch(win(m, b, 0.01, 0.07)))) < 10, "motion: GLIDE 0, a note starts on its pitch", "%.1f c" % cents(pitch(win(m, b, 0.01, 0.07))))
    m, b = two(["set porta0 0.5"])
    e, l = cents(pitch(win(m, b, 0.01, 0.07))), cents(pitch(win(m, b, 0.7, 0.8)))
    ok(e < -150 and abs(l) < 8, "motion: GLIDE 50, a note slides in from the part's last one, a second and a half later too",
       "%.0f c, then %.1f c" % (e, l))
    st = [cents(pitch(win(m, b, t, t + 0.05))) for t in np.arange(0.0, 0.6, 0.05)]
    # (up to the note, every step higher; there, within a few cents of it: two detuned saws beat, and the pitch read off
    # them wanders by a cent or two)
    k = next((i for i, c in enumerate(st) if abs(c) < 5), len(st))
    ok(k < len(st) and all(st[i + 1] >= st[i] - 3 for i in range(k)) and all(abs(c) < 6 for c in st[k:]),
       "motion: and it slides one way, no overshoot", " ".join("%.0f" % c for c in st))

    m, b = two(["set vib0 0.7", "set vdelay0 0.5"])
    pre = [cents(pitch(win(m, b, t, t + 0.05))) for t in np.arange(0.1, 0.55, 0.05)]
    post = [cents(pitch(win(m, b, t, t + 0.04))) for t in np.arange(1.0, 2.2, 0.03)]
    ok(max(abs(c) for c in pre) < 6, "motion: VIBRATO waits for DELAY (0.6 s)", "%.1f c" % max(abs(c) for c in pre))
    ok(max(post) - min(post) > 50, "motion: then it sways", "%.0f c either way" % ((max(post) - min(post)) / 2))
    m, b = two(["set vib0 0.7", "set vdelay0 0"])
    early = [cents(pitch(win(m, b, t, t + 0.04))) for t in np.arange(0.3, 1.2, 0.03)]
    ok(max(early) - min(early) > 50, "motion: DELAY 0, it sways almost at once", "%.0f c" % ((max(early) - min(early)) / 2))

    m2, b2 = two([])                         # (the sound's own beating, for comparison)
    r0, r1 = wobble(win(m2, b2, 0.08, 0.34), 441), wobble(win(m2, b2, 0.9, 2.2), 441)
    m, b = two(["set trem0 0.8", "set vdelay0 0.3"])
    w0, w1 = wobble(win(m, b, 0.08, 0.34), 441), wobble(win(m, b, 0.9, 2.2), 441)
    ok(w0 < r0 * 1.15 + 0.01 and w1 > r1 * 2.0, "motion: TREMOLO waits for DELAY, then the level pulses",
       "%.3f then %.3f (without it %.3f, %.3f)" % (w0, w1, r0, r1))
    lv = [rms(win(m, b, t, t + 0.02)) for t in np.arange(0.9, 2.2, 0.02)]
    ok(min(lv) < 0.45 * max(lv), "motion: TREMOLO 80 dips the level deep", "%.2f" % (min(lv) / max(lv)))


# ------------------------------------------------------------------------------------- adversarial QA ----
def held_after(tr):
    """the notes still sounding at the last 'print voices' (a loop's or not)"""
    return int(lines(tr, "voices")[-1][2])


def check_qa():
    pad = "set sound0 %d" % ix("SWELL PAD")                  # (a sound that holds as long as the note does)
    # MPE changed in SETUP while a note is held: the note-off comes the other way (pad <-> keyboard), the note must end
    _, tr = run([pad, "wait 50"] + finger(60, 100, 80) + ["wait 300", "set mpe 2", "wait 30"] + lift(60) + ["wait 4s", "print voices"], "qa_mpe1")
    ok(held_after(tr) == 0, "qa: a pad's note held while MPE goes OFF ends when the finger lifts", " ".join(lines(tr, "voices")[-1]))
    _, tr = run([pad, "wait 50", "midi 0x90 62 100", "wait 300", "set mpe 1", "wait 30", "midi 0x80 62 0", "wait 4s", "print voices"], "qa_mpe2")
    ok(held_after(tr) == 0, "qa: a keyboard's note held while MPE goes EVERY CHANNEL ends when the key comes up", " ".join(lines(tr, "voices")[-1]))

    # ALL NOTES OFF (CC 123, a DAW's stop, on any channel) lets held notes go; the field and the latched effects stay
    sc = field_pre() + PAINT + ["wait 200", "btn FX 1", "key 0 100", "wait 30", "key 0 0", "wait 30", "key 0 100", "wait 30",
                                "key 0 0", "btn FX 0", "wait 100"] + finger(67, 100, 80) + ["wait 200", "midi 0xB1 123 0",
                                "wait 4s", "print field 0", "print voices", "print fx"] + finger(69, 100, 80) + ["wait 300"]
    _, tr = run(sc, "qa_cc123")
    fl = lines(tr, "field")[-1]
    live = [v for v in " ".join(lines(tr, "voices")[-1]).split("|")[1:] if v.split()[2] == "0"]
    fx = lines(tr, "fx")[-1]
    ok(int(fl[8]) >= 3 and not live, "qa: ALL NOTES OFF ends a held finger but keeps the field", " ".join(fl[:9]))
    ok(int(fx[5], 16) & 1, "qa: and keeps the latched effect", " ".join(fx))

    # SHAPE: the pad bends the keys' notes while a layer is written, and the way to play changes before the finger
    # lifts: the layer must play back as it was played (its note starts unbent every round, not with the last bend)
    sc = ["set sound0 %d" % ix("SAW HERO"), "set bend 4", "tap PART1", "wait 50", "tap REC", "key 7 100", "wait 1500",
          "key 7 0", "tap REC", "wait 200", "set mode 2", "wait 50", "tap REC", "key 2 100", "wait 300"] + finger(60, 100, 100) \
        + ["midi 0xE1 0x55 0x42", "wait 400", "set mode 0", "wait 50", "key 2 0"] + lift(60) + ["wait 300", "tap REC", "mark go"] \
        + ["wait 25", "print voices"] * 120
    _, tr = run(sc, "qa_goff")
    starts = [int(l[1]) for l in lines(tr, "on") if l[3] == "55" and l[5] == "L"]
    first = []
    for v in lines(tr, "voices"):
        t = int(v[1])
        if any(0 < t - s0 < 4000 for s0 in starts):
            first += [float(x.split()[3]) for x in " ".join(v).split("|")[1:] if x.split()[1] == "55" and x.split()[2] == "1"]
    ok(len(starts) >= 2 and first and max(abs(x - 55.0) for x in first) < 0.05,
       "qa: a SHAPE layer cut by a change of the way to play starts unbent every round", str(first[:4]))

    # a first loop over a field waits for its bar; its field is taken (FX + REC) and another part's first loop, of a
    # free length, sets the length before the bar is up: the waiting one must fit that length, not drift against it
    sc = field_pre() + PAINT + ["wait 300", "tap REC", "wait 1000", "tap REC"] + fx_tap("REC") + ["tap PART2", "tap REC",
         "wait 450", "tap REC", "wait 3s", "print st"]
    _, tr = run(sc, "qa_lens")
    st = lines(tr, "st")[-1]
    m, l0, l1 = int(st[5]), int(st[12]), int(st[18])
    ok(m > 0 and l0 > 0 and l1 > 0 and l0 % m == 0 and l1 % m == 0, "qa: two first loops recorded at once share one length", " ".join(st[4:]))

    # the keys and the loop buttons are read in the 1 kHz tick (app_tick), not in the main loop that waits a screen's
    # frame (~77 ms on the FM-1) between looks; the player's queue has one writer at a time: the tick, or the main loop
    # with the tick locked out (fa_post). The simulator's main loop never waits, so this is checked in the source
    src = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), open(os.path.join(APP, "app.c")).read(), flags=re.S)
    fn, where = None, {}
    for ln in src.split("\n"):
        d = re.match(r"(?:static\s+)?[A-Za-z_][\w\s\*]*?\b(\w+)\s*\([^;]*$", ln)
        if d and not ln.startswith((" ", "#", "}")):
            fn = d.group(1)
        for call in ("fpp_post", "touch_poll", "touch_keys", "plat_buttons"):
            if call + "(" in ln:
                where.setdefault(call, set()).add(fn)
    tick = "#define APP_TICK" in open(os.path.join(APP, "app.h")).read()
    ok(tick and where.get("fpp_post") == {"app_tick", "fa_post"} and where.get("touch_poll") == {"app_tick"}
       and where.get("touch_keys") == {"app_tick"}, "qa: the keys and the loop buttons are read in the tick; the main loop posts locked", str(where))


# ------------------------------------------------------------------------------------------------ the Lightpad ----
# Touches shaped as a ROLI Lightpad that FINGERPAINT set up sends them (fpm_pad.c): a finger a channel from 2, glide 48
# semitones, the slide measured from where the finger landed (64 there, a pad's height about 56 steps), and at every
# touch the bend, the slide and the pressure first, then the note. The targets are those of the overhaul's plan (7.1).
LP = ["set pad_link 1", "set slide_rel 1", "set slide_abs 0"]
MORPH = ("CHIP KEYS", "SYNC HERO", "VOWELS", "CHAOS", "EMBERS", "GLASS KEYS")   # (slide moves through waves, not only brighter)


def lp_touch(ch, note, vel, press, cc=64, bend=8192, how="pad"):
    return ["%s %d %d %d" % (how, 0xE0 + ch, bend & 127, bend >> 7), "%s %d 74 %d" % (how, 0xB0 + ch, cc),
            "%s %d %d 0" % (how, 0xD0 + ch, press), "%s %d %d %d" % (how, 0x90 + ch, note, vel)]


def lp_snd(name, extra=()):
    return ["set sound0 %d" % ix(name), "sel 0", "set space0 0"] + LP + list(extra) + ["wait 50"]


def lp_level(a, t0, t1):
    return db(rms(a.mean(axis=1)[int(t0 * SR):int(t1 * SR)]))


def lp_strike(name, ch=1):
    out, n = [], 36 if name.startswith("KIT") else 60          # (a kit: its kick, in the 4 x 4's corner)
    for vel, pr in ((20, 8), (127, 70)):
        a, _ = run(lp_snd(name) + lp_touch(ch, n, vel, pr) + ["wait 400", "pad %d %d 64" % (0x80 + ch, n), "wait 600"], "lp_s")
        out.append(lp_level(a, 0.08, 0.40))
    return out[1] - out[0]


def lp_bloom(name, ch=1, how="pad"):
    out = []
    for top in (8, 127):                      # leaning in against not: the same soft touch, at the same moment
        s = lp_snd(name) + lp_touch(ch, 60, 30, 8, how=how)
        s += ["wait 20\n%s %d %d 0" % (how, 0xD0 + ch, 8 + (top - 8) * (i + 1) // 40) for i in range(40)]
        s += ["wait 300", "%s %d 60 64" % (how, 0x80 + ch), "wait 500"]
        a, _ = run(s, "lp_b")
        out.append(lp_level(a, 0.95, 1.15))
    return out[1] - out[0]


def bands(x):
    sp = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2
    f = np.fft.rfftfreq(len(x), 1 / SR)
    e = np.array([10 * np.log10(sp[(f >= lo) & (f < lo * 1.26)].sum() + 1e-12) for lo in 100 * 1.26 ** np.arange(18)])
    return e - e.max()


def lp_slide(name, ch=1, how="pad", steps=56):
    """slide over a pad's height: (how far the brightness moved, in octaves; how far the spectrum moved, dB a band)"""
    s = lp_snd(name) + lp_touch(ch, 60, 80, 40, how=how) + ["wait 500"]
    s += ["wait 20\n%s %d 74 %d" % (how, 0xB0 + ch, 64 + steps * (i + 1) // 15) for i in range(15)]
    s += ["wait 500", "%s %d 60 64" % (how, 0x80 + ch), "wait 300"]
    a, _ = run(s, "lp_l")
    m = a.mean(axis=1)
    x0, x1 = m[int(0.3 * SR):int(0.5 * SR)], m[int(0.9 * SR):int(1.1 * SR)]
    b0, b1 = bands(x0), bands(x1)
    k = (b0 > -50) | (b1 > -50)
    return float(np.log2(max(centroid(x1), 1) / max(centroid(x0), 1))), float(np.abs(b0 - b1)[k].mean())


def lp_glide(name, ch=1, how="pad"):
    """a finger that lands on note 57 and moves one pad to the right: the pitch the engine plays then, in semitones"""
    b = 8192 + round(8192 / 48)
    s = lp_snd(name) + lp_touch(ch, 57, 80, 40, how=how) + ["wait 300", "print voices", "%s %d %d %d" % (how, 0xE0 + ch, b & 127, b >> 7),
                                                             "wait 300", "print voices", "%s %d 57 64" % (how, 0x80 + ch), "wait 100"]
    _, tr = run(s, "lp_g")
    p = [float(" ".join(v).split("|")[1].split()[3]) for v in lines(tr, "voices") if "|" in " ".join(v)]
    return p[1] - p[0] if len(p) == 2 else 0.0


def lp_lift(name, ch=1):
    """how long it rings after the finger leaves fast (127), and slowly (8)"""
    out = []
    for lv in (127, 8):
        a, _ = run(lp_snd(name) + lp_touch(ch, 60, 90, 50) + ["wait 600", "pad %d 60 %d" % (0x80 + ch, lv), "wait 3000"], "lp_r")
        m = a.mean(axis=1)
        ref, w, t = rms(m[int(0.4 * SR):int(0.6 * SR)]), 441, 3.0
        for i in range(int(0.65 * SR), len(m) - w, w):
            if rms(m[i:i + w]) < ref * 0.0316:
                t = i / SR - 0.65
                break
        out.append(t)
    return out


def check_lightpad():
    mel = [n for n in NAMES if not n.startswith("KIT")]
    r = {n: lp_strike(n) for n in NAMES}
    w = max(r, key=r.get)
    ok(r[w] <= 12, "lightpad: the lightest touch (20) is at most 12 dB under the hardest, every sound", "%s %.1f dB" % (w, r[w]))
    r = {n: lp_bloom(n) for n in mel}
    w = min(r, key=r.get)
    ok(r[w] >= 9, "lightpad: leaning in swells a soft note by 9 dB or more, every melodic sound", "%s %.1f dB" % (w, r[w]))
    r = {n: lp_slide(n) for n in mel}
    bad = [n for n in mel if not (r[n][0] >= 1.0 or (n in MORPH and r[n][1] >= 6))]
    ok(not bad, "lightpad: slide over a pad brightens by an octave (a wave sound: changes its wave), every melodic sound",
       " ".join("%s %.2f oct %.1f dB" % (n, r[n][0], r[n][1]) for n in bad))
    r = {n: lp_glide(n) for n in mel}
    w = max(r, key=lambda n: abs(r[n] - 1))
    ok(abs(r[w] - 1) <= 0.05, "lightpad: glide across a pad is a semitone within 5 cents, every melodic sound", "%s %.0f cents" % (w, 100 * r[w]))
    r = {n: lp_lift(n) for n in mel}
    bad = [n for n in mel if r[n][1] < 2 * r[n][0]]
    ok(not bad, "lightpad: a slow lift rings at least twice as long as a fast one, every melodic sound",
       " ".join("%s %.2f/%.2f s" % (n, r[n][0], r[n][1]) for n in bad))
    # a drum held and flicked off is choked; tapped, it rings (the kick of KIT 808: note 36)
    rings = []
    for hold, lv in ((600, 127), (600, 8), (60, 127)):
        a, _ = run(lp_snd("KIT 808") + lp_touch(1, 36, 110, 30) + ["wait %d" % hold, "pad 0x81 36 %d" % lv, "wait 1200"], "lp_d")
        rings.append(lp_level(a, hold / 1000 + 0.25, hold / 1000 + 0.45))
    ok(rings[0] < rings[1] - 12 and rings[2] > rings[0] + 12, "lightpad: a held drum flicked off is choked, a tap rings",
       "flicked %.1f, slow %.1f, tapped %.1f dB" % tuple(rings))
    # a pad left in single-channel mode (every finger on channel 1) still glides, swells and slides
    g, bl, sl = lp_glide("SAW HERO", 0), lp_bloom("SAW HERO", 0), lp_slide("SAW HERO", 0)
    ok(abs(g - 1) <= 0.05 and bl >= 9 and sl[0] >= 1, "lightpad: a pad in single-channel mode still glides, swells and slides",
       "glide %.0f cents, swell %.1f dB, slide %.2f oct" % (100 * g, bl, sl[0]))
    # the grid: the kit part 4 x 4 from C1 (36) in the bottom left, four a row, as the pad lays its drums; a melodic part
    # 5 x 5 from the key's C3, a semitone to the right, five up (or the scale only, when PAD NOTES says so)
    _, tr = run(["set sound0 %d" % ix("KIT 808"), "set sound1 %d" % ix("GLASS KEYS"), "set key 2", "set scale 1",
                 "set grid_oct 0"] + LP + ["sel 0", "wait 20", "print grid 0", "sel 1", "wait 20", "print grid 1",
                 "set pad_notes 1", "wait 20", "print grid 1"], "lp_grid")
    gl = [" ".join(l) for l in lines(tr, "grid")]
    want_kit = list(range(36, 52))
    want_all = [50 + c + 5 * r for r in range(5) for c in range(5)]
    def grid_of(l):
        h, n = l.split("|")
        return [int(x) for x in h.split()[3:4] + h.split()[5:9]], [int(x) for x in n.split()]
    k, kn = grid_of(gl[0]); m, mn = grid_of(gl[1]); h, hn = grid_of(gl[2])
    ok(k == [4, 4, 0, 0, 0] and kn == want_kit, "lightpad: the kit is the pad's 4 x 4, 36 in the bottom left, four a row", gl[0])
    ok(m == [5, 5, 0, 2, 0] and mn == want_all, "lightpad: a melodic part is the pad's 5 x 5 from the key's C3, five a row", gl[1])
    ok(h[:3] == [5, 5, 1] and all(fpp_in_scale_ok(n, 2) for n in hn) and hn[0] == 50, "lightpad: PAD NOTES lays out the scale only (the pad's hide mode)", gl[2])
    # each of the sixteen squares plays its own drum
    s = ["set sound0 %d" % ix("KIT 808")] + LP + ["sel 0", "wait 20"]
    for i in range(16):
        s += lp_touch(1, 36 + i, 100, 20) + ["wait 60", "pad 0x81 %d 64" % (36 + i), "wait 60"]
    _, tr = run(s, "lp_16")
    got = [n for _, n, _ in notes(tr, "T", 0)]
    ok(got == want_kit, "lightpad: each of the 4 x 4's squares plays its own drum", str(got))
    # the side button: the next part, round and round, and the grid follows (the kit 4 x 4, the rest 5 x 5)
    s = ["set sound0 %d" % ix("GLASS KEYS"), "set sound1 %d" % ix("SUB PRESS"), "set sound2 %d" % ix("SAW HERO"),
         "set sound3 %d" % ix("KIT 808")] + LP + ["sel 0", "wait 20"]
    for i in range(5):
        s += lp_touch(1, 60, 100, 20) + ["wait 50", "pad 0x81 60 64", "print grid %d" % ((i) & 3), "side", "wait 50"]
    _, tr = run(s, "lp_side")
    parts = [p for _, p in [(l.split()[1], int(l.split()[2])) for l in tr if l.startswith("on ")]]
    grids = [int(l[3]) for l in lines(tr, "grid")]
    ok(parts == [0, 1, 2, 3, 0] and grids == [5, 5, 5, 4, 5], "lightpad: the side button goes to the next part, the grid with it",
       "parts %s grids %s" % (parts, grids))
    # ARP held: notes ring on after the finger lets go, until ARP comes up
    a, _ = run(lp_snd("SAW HERO") + ["sustain 1"] + lp_touch(1, 60, 100, 60) + ["wait 300", "pad 0x81 60 100", "wait 700",
               "sustain 0", "wait 1000"], "lp_sus")
    on, off = lp_level(a, 0.75, 0.95), lp_level(a, 1.85, 2.0)
    ok(on > -35 and off < on - 30, "lightpad: under SUSTAIN a note rings on after the finger, and ends when it comes up",
       "%.1f dB held, %.1f dB after" % (on, off))


def fpp_in_scale_ok(note, key, iv=(0, 2, 3, 5, 7, 8, 10)):   # (scale 1: minor)
    return (note - key) % 12 in iv


def check_pad():
    """fpm_pad.c: the ROLI settings messages byte for byte against ones captured from ROLI's own software, the link's
    handshake, the reading back, the side button (fm1/test/padtest.c)"""
    exe = os.path.join(OUT, "padtest")
    cc = os.environ.get("CC", "cc")
    r = subprocess.run([cc, "-std=c99", "-O2", "-Wall", "-Wextra", "-o", exe, os.path.join(HERE, "padtest.c"),
                        os.path.join(APP, "fpm_pad.c")], capture_output=True, text=True)
    ok(r.returncode == 0 and not r.stderr.strip(), "pad: the pad's code builds without a warning", r.stderr[:300])
    if r.returncode:
        return
    r = subprocess.run([exe], capture_output=True, text=True)
    for ln in r.stdout.splitlines():
        if ln.startswith(("ok ", "FAIL ")):
            name = ln.split(None, 1)[1].strip()
            ok(ln.startswith("ok "), name if name.startswith("pad:") else "pad: " + name)
    ok(r.returncode == 0, "pad: every check of padtest passed", r.stdout[-300:])


def check_grid():
    """fpm_grid.c: FINGERPAINT GRID loaded into a pretend Lightpad's memory byte for byte, over USB-sized and
    Bluetooth-sized packets, with packets lost; it answers PING; screens go into its heap; the side button
    (fm1/test/gridtest.c)"""
    exe = os.path.join(OUT, "gridtest")
    cc = os.environ.get("CC", "cc")
    r = subprocess.run([cc, "-std=c99", "-O2", "-Wall", "-Wextra", "-o", exe, os.path.join(HERE, "gridtest.c"),
                        os.path.join(APP, "fpm_pad.c"), os.path.join(APP, "fpm_grid.c")], capture_output=True, text=True)
    ok(r.returncode == 0 and not r.stderr.strip(), "grid: the pad program's loader builds without a warning", r.stderr[:300])
    if r.returncode:
        return
    r = subprocess.run([exe], capture_output=True, text=True)
    for ln in r.stdout.splitlines():
        if ln.startswith(("ok ", "FAIL ")):
            ok(ln.startswith("ok "), ln.split(None, 1)[1].strip())
    ok(r.returncode == 0, "grid: every check of gridtest passed", r.stdout[-300:])


# ------------------------------------------------------------------------------------------------ the effects ----
# Each of the sixteen punch-in effects, held on its key (FX + a white key) at the default DEPTH, over a loop and while
# the pad plays live: the moment must differ clearly from the same moment without it, frame by frame in its spectrum
# or its level (the 90th percentile of the frames' difference: a pump or a gate is in some frames, not all).
FX_KEYS = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26]
FX_NAMES = ["REPEAT 1", "REPEAT 1/2", "REPEAT 1/4", "RISE", "REVERSE", "TAPE STOP", "HALF", "DOUBLE", "WOBBLE", "CRUSH",
            "LOWPASS", "HIPASS", "GATE", "PUMP", "ECHO", "FREEZE"]
FX_HEARD = 6.5      # dB apart. 7 until 1.6: GLASS KEYS, the sound the live cases play, is 7.9 dB lower since the sounds'
                    # levels were evened, the output's DRIVE adds less to it, and the two gentlest moved under 7 with
                    # nothing of their own changed (ECHO 7.3 to 6.8, the FX PAD's FILTER 7.2 to 6.7). The FX PAD's DRIVE
                    # leans on the level it is given: 16.2 to 7.2 on GLASS KEYS, as it already was on the quieter sounds.


def fx_base():
    return ["set sound0 %d" % ix("KIT 808"), "set sound1 %d" % ix("GROWL BASS"), "set sound2 %d" % ix("GLASS KEYS"),
            "set tempo 120"] + LP + ["wait 50"]


def fx_hold(fx, press=None):
    if fx is None:
        return ["wait 1500"]
    o = ["btn FX 1", "key %d 100" % FX_KEYS[fx]] + (["kpress %d %d" % (FX_KEYS[fx], press)] if press is not None else [])
    return o + ["wait 1500", "key %d 0" % FX_KEYS[fx], "btn FX 0"]


def fx_loop(fx, press=None):
    s = fx_base() + ["sel 0", "wait 20", "tap REC", "wait 10"]
    for st in range(32):                     # two bars of kick, snare and hats, as fingers on the kit's 4 x 4
        hits = [42] + ([36] if st % 8 == 0 else []) + ([38] if st % 8 == 4 else [])
        s += ["pad %d %d 100" % (0x91 + i, n) for i, n in enumerate(hits)] + ["wait 60"]
        s += ["pad %d %d 64" % (0x81 + i, n) for i, n in enumerate(hits)] + ["wait 65"]
    return s + ["tap REC", "wait 2000", "mark fx"] + fx_hold(fx, press) + ["wait 1000"]


def fx_live(fx, press=None):
    s = fx_base() + ["sel 2", "wait 20", "pad 0xE1 0 64", "pad 0xB1 74 64", "pad 0xD1 60 0", "pad 0x91 60 90",
                     "pad 0x92 64 90", "pad 0x93 67 90", "wait 1500", "mark fx"]
    if fx is not None:
        s += ["btn FX 1", "key %d 100" % FX_KEYS[fx]] + (["kpress %d %d" % (FX_KEYS[fx], press)] if press is not None else [])
    for _ in range(12):
        s += ["pad 0x94 72 100", "wait 60", "pad 0x84 72 64", "wait 65"]
    if fx is not None:
        s += ["key %d 0" % FX_KEYS[fx], "btn FX 0"]
    return s + ["pad 0x81 60 64", "pad 0x82 64 64", "pad 0x83 67 64", "wait 800"]


def fx_apart(a, b, t0, t1):
    """how far apart two recordings are from t0 to t1: the 90th percentile of the frames' difference, in their
    spectrum (dB a sixth of an octave) or in their level (dB, 10 ms frames), whichever is larger"""
    x, y = a.mean(axis=1)[int(t0 * SR):int(t1 * SR)], b.mean(axis=1)[int(t0 * SR):int(t1 * SR)]
    w = 2048
    f = np.fft.rfftfreq(w, 1 / SR)
    def spec(z):
        o = []
        for i in range(len(z) // w):
            sp = np.abs(np.fft.rfft(z[i * w:(i + 1) * w] * np.hanning(w))) ** 2
            o.append([10 * np.log10(sp[(f >= lo) & (f < lo * 1.122)].sum() + 1e-10) for lo in 60 * 1.122 ** np.arange(48)])
        return np.maximum(np.array(o), -70)
    sd = float(np.percentile(np.abs(spec(x) - spec(y)).mean(1), 90))
    n = len(x) // 441
    env = lambda z: np.maximum(-60, 20 * np.log10(np.sqrt((z[:n * 441].reshape(n, 441) ** 2).mean(1)) + 1e-9))
    return max(sd, float(np.percentile(np.abs(env(x) - env(y)), 90)))


def check_fx():
    for name, fn in (("over a loop", fx_loop), ("while the pad plays", fx_live)):
        a0, tr0 = run(fn(None), "fx0")
        t = marks(tr0)["fx"] / SR
        r = []
        for i in range(16):
            a, _ = run(fn(i), "fx1")
            r.append(fx_apart(a, a0, t + 0.1, t + 1.4))
        w = int(np.argmin(r))
        ok(r[w] >= FX_HEARD, "fx: each of the sixteen effects is clearly heard %s at the default DEPTH" % name, "%s %.1f dB" % (FX_NAMES[w], r[w]))
    # pressing on the effect's key takes it deeper than DEPTH (LOWPASS: the cutoff further down)
    a0, tr0 = run(fx_live(10), "fx0")
    a1, _ = run(fx_live(10, 127), "fx1")
    t = marks(tr0)["fx"] / SR
    d = fx_apart(a1, a0, t + 0.1, t + 1.4)
    ok(d >= 3 and lp_level(a1, t + 0.2, t + 1.4) < lp_level(a0, t + 0.2, t + 1.4), "fx: pressing on an effect's key takes it deeper", "%.1f dB" % d)


# ---- (1.6) every effect's own settings: KNOB 1 to 3 while it is held (its DEPTH and two more), KNOB 4 its lock
FXK_NAMES = [("CHOP", "LENGTH")] * 3 + [("TOP", "LENGTH"), ("CHOP", "LENGTH"), ("START", "BRAKE"), ("CHOP", "LENGTH"), ("CHOP", "LENGTH"),
             ("FLUTTER", "SPEED"), ("BIT CUT", "RATE CUT"), ("RESO", "SWEEP"), ("RESO", "SWEEP"), ("CHOPS", "LENGTH"),
             ("EVERY", "SHIFT"), ("TIME", "REPEATS"), ("HOLD", "SMEAR")]
FXK_DEF = [(50, 0, 0)] * 3 + [(50, 50, 0), (50, 0, 0), (50, 0, 50), (50, 0, 0), (50, 0, 0), (50, 15, 50), (50, 50, 50), (50, 25, 0),
           (50, 25, 0), (50, 3, 50), (50, 1, 0), (50, 2, 50), (50, 100, 0)]      # where each starts, as its knob has it
FXK_TOP = {(f, 3): 4 for f in (0, 1, 2, 3, 4, 6, 7)}                              # a knob with places: its last (the rest: 100)
FXK_TOP.update({(12, 2): 5, (13, 2): 3, (14, 2): 3})
FXK_HEARD = 3.0     # dB apart, one end of a setting against the other, while the effect is held or in the second after


def fxk(fn, fx, sets=(), press=None):
    s = fn(fx, press)
    i = s.index("mark fx")
    return s[:i] + ["fxk %d %d %d" % (f, k, v) for f, k, v in sets] + s[i:]


def check_fxk():
    for name, fn in (("over a loop", fx_loop), ("while the pad plays", fx_live)):
        worst, same, sound = (99.0, ""), True, True
        for fx in range(16):
            a0, tr0 = run(fn(fx), "fk0")
            t = marks(tr0)["fx"] / SR
            a1, _ = run(fxk(fn, fx, [(fx, k + 1, v) for k, v in enumerate(FXK_DEF[fx])]), "fk1")
            same = same and len(a0) == len(a1) and np.array_equal(a0, a1)
            for k in (2, 3):
                lo, _ = run(fxk(fn, fx, [(fx, k, 0)]), "fk2")
                hi, _ = run(fxk(fn, fx, [(fx, k, FXK_TOP.get((fx, k), 100))]), "fk3")
                sound = sound and all(np.isfinite(z).all() and np.abs(z).max() <= 1.0 for z in (lo, hi))
                d = max(fx_apart(lo, hi, t + 0.1, t + 1.4), fx_apart(lo, hi, t + 1.5, t + 2.4))
                if d < worst[0]:
                    worst = (d, "%s's %s" % (FX_NAMES[fx], FXK_NAMES[fx][k - 2]))
        ok(same, "fxk: with every effect's settings where they start, each effect is as it was %s, to the sample" % name)
        ok(worst[0] >= FXK_HEARD, "fxk: each effect's second and third setting is clearly heard %s, one end against the other" % name, "%s %.1f dB" % (worst[1], worst[0]))
        ok(sound, "fxk: at their ends the sound stays a sound %s (finite, within the ends)" % name)
    # an effect's DEPTH is its alone: LOWPASS's turned up leaves HIPASS as it was, and takes LOWPASS's cutoff down
    h0, tr0 = run(fx_live(11), "fk0")
    h1, _ = run(fxk(fx_live, 11, [(10, 1, 95), (10, 2, 80), (10, 3, 60)]), "fk1")
    ok(len(h0) == len(h1) and np.array_equal(h0, h1), "fxk: LOWPASS's settings turned, HIPASS is as it was, to the sample")
    l0, tr0 = run(fx_live(10), "fk0")
    l1, _ = run(fxk(fx_live, 10, [(10, 1, 95)]), "fk1")
    t = marks(tr0)["fx"] / SR
    ok(lp_level(l1, t + 0.2, t + 1.4) < lp_level(l0, t + 0.2, t + 1.4) - 3, "fxk: LOWPASS's own DEPTH at 95 takes its cutoff further down",
       "%.1f dB under" % (lp_level(l0, t + 0.2, t + 1.4) - lp_level(l1, t + 0.2, t + 1.4)))
    # the FX page's DEPTH is all sixteen at once (the bench's "set fx_depth", as the app has it)
    d1, _ = run(["set fx_depth 0.95"] + fx_live(10), "fk2")
    ok(len(d1) == len(l1) and np.array_equal(d1, l1), "fxk: the FX page's DEPTH at 95 is LOWPASS's own DEPTH at 95, to the sample")
    # a press deepens what is under it and nothing else: LOWPASS locked, GATE's key pressed hard is GATE with its DEPTH
    # at 100 and no press, LOWPASS where it was (before 1.6 the press took every effect that was on deeper)
    lock = ["btn FX 1", "key %d 100" % FX_KEYS[10], "wait 30", "lock 10 1", "wait 30", "key %d 0" % FX_KEYS[10], "wait 400", "print fx"]
    def locked(more, sets=()):
        s = fx_live(None)
        i = s.index("mark fx")
        return s[:i] + ["fxk %d %d %d" % x for x in sets] + lock + ["mark fx"] + more + s[i + 1:]
    gate = lambda p: ["key %d 100" % FX_KEYS[12]] + (["kpress %d %d" % (FX_KEYS[12], p)] if p else []) + ["wait 20", "print fx", "wait 1000", "key %d 0" % FX_KEYS[12], "wait 100", "print fx", "btn FX 0"]
    p1, tr1 = run(locked(gate(127)), "fk0")
    p0, _ = run(locked(gate(0), [(12, 1, 100)]), "fk1")
    fxl = [l for l in lines(tr1, "fx")]
    ok(len(fxl) == 3 and fxl[0][3] == "400" and fxl[0][5] == "400" and fxl[0][9] == "0", "fxk: KNOB 4 to the right locks the held effect on; its key let go, it stays (and no press is on it)", " ".join(fxl[0]) if fxl else "")
    ok(len(fxl) == 3 and fxl[1][3] == "1400" and fxl[1][7] == "12" and fxl[1][9] == "1000" and fxl[2][3] == "400" and fxl[2][7] == "-1",
       "fxk: the knobs are the effect held last, and nobody's when none is held", " | ".join(" ".join(l) for l in fxl[1:]))
    ok(len(p0) == len(p1) and np.abs(p0 - p1).max() < 2.5 / 32768, "fxk: a hard press on GATE's key deepens GATE alone: the locked LOWPASS stays at its own DEPTH",
       "%.6f apart" % (np.abs(p0 - p1).max() if len(p0) == len(p1) else -1))
    # KNOB 4 to the left: the effect lets go with its key
    u, tru = run(fx_base() + ["btn FX 1", "key %d 100" % FX_KEYS[10], "wait 30", "lock 10 1", "wait 30", "lock 10 0", "wait 30", "print fx",
                              "key %d 0" % FX_KEYS[10], "wait 30", "print fx", "btn FX 0", "wait 100"], "fk2")
    fxl = lines(tru, "fx")
    ok(len(fxl) == 2 and fxl[0][3] == "400" and fxl[0][5] == "0" and fxl[1][3] == "0", "fxk: KNOB 4 to the left lets it go when its key does", " | ".join(" ".join(l) for l in fxl))
    # TAPE STOP's START: let go, the tape runs up again (the sound is back low and slow, then as it plays); at 0 at once
    s0, tr0 = run(fx_loop(5), "fk0")
    s1, _ = run(fxk(fx_loop, 5, [(5, 2, 100)]), "fk1")
    t = marks(tr0)["fx"] / SR
    r0, r1 = rms(s0.mean(axis=1)[int((t + 1.52) * SR):int((t + 1.8) * SR)]), rms(s1.mean(axis=1)[int((t + 1.52) * SR):int((t + 1.8) * SR)])
    e0, e1 = s0[int((t + 2.34) * SR):int((t + 2.48) * SR)], s1[int((t + 2.34) * SR):int((t + 2.48) * SR)]   # (it takes 0.8 s at 100)
    ok(r1 < 0.5 * r0 and len(e0) and np.array_equal(e0, e1), "fxk: TAPE STOP's START brings the sound back up from standing still, and then it is as it plays",
       "%.1f dB under at first" % (20 * np.log10(r0 / max(r1, 1e-9))))


# ---- the FX PAD (1.5): four XY zones, each one of eight kinds; here the engine's own (the player's mode: check_fxpad)
XY_NAMES = ["FILTER", "REPEAT", "DUB ECHO", "SPACE", "WOBBLE", "CRUSH", "DRIVE", "GATE"]
XY_AT = [(0.25, 0.3, 0.2), (0.5, 0.5, 0.3), (0.5, 0.6, 0.6), (0.7, 0.5, 0.6), (0.5, 0.6, 0.5), (0.6, 0.7, 0.5),
         (0.8, 0.6, 0.3), (0.6, 0.3, 0.6)]       # a place each kind is plainly heard at, a finger's light press


def xy_on(kind, at=None, zone=0, hold=1500, then=("wait 1000",), lift=True):
    x, y, z = at or XY_AT[kind]
    o = ["set xy%d %d" % (zone, kind), "xy %d %.3f %.3f %.3f" % (zone, x, y, z), "wait %d" % hold]
    return o + (["xyoff %d" % zone] if lift else []) + list(then)


def xy_loop(kind=None, at=None, **kw):
    s = fx_loop(None)[:-3] + ["mark fx"]           # (the two bars of kit, then the zone)
    return s + (xy_on(kind, at, **kw) if kind is not None else ["wait 1500", "wait 1000"])


def xy_live(kind=None, at=None, **kw):
    s = fx_base() + ["sel 2", "wait 20", "pad 0xE1 0 64", "pad 0xB1 74 64", "pad 0xD1 60 0", "pad 0x91 60 90",
                     "pad 0x92 64 90", "pad 0x93 67 90", "wait 1500", "mark fx"]
    return s + (xy_on(kind, at, **kw) if kind is not None else ["wait 1500", "wait 1000"])


def period_corr(x, lag):
    """how alike the sound is to itself a lag later"""
    a, b = x[:-lag], x[lag:]
    return float(np.dot(a, b) / (np.sqrt(np.dot(a, a) * np.dot(b, b)) + 1e-12))


def check_xy():
    # untouched, the FX PAD changes nothing, whatever its zones are: to the sample
    a0, tr0 = run(["set xy0 5", "set xy1 6", "set xy2 7", "set xy3 4"] + xy_loop(None), "xy0")
    b0, _ = run(fx_loop(None), "xyb")
    n = min(len(a0), len(b0))
    ok(np.array_equal(a0[:n], b0[:n]), "xy: with no zone touched the sound is as it was, to the sample")
    for name, fn in (("over a loop", xy_loop), ("while the pad plays", xy_live)):
        base, trb = run(fn(None), "xy0")
        tb = marks(trb)["fx"] / SR
        r = []
        for k in range(8):
            a, _ = run(fn(k), "xy1")
            ok(np.isfinite(a).all() and np.abs(a).max() <= 1.0, "xy: %s %s stays a sound (finite, within the ends)" % (XY_NAMES[k], name))
            r.append(fx_apart(a, base, tb + 0.15, tb + 1.4))
        w = int(np.argmin(r))
        ok(r[w] >= FX_HEARD, "xy: each of the eight kinds is clearly heard %s at a light press" % name, "%s %.1f dB" % (XY_NAMES[w], r[w]))
    # lift: the inserts are gone at once, the echo and the room ring on (and are gone within a few seconds more)
    for k, rings in ((0, False), (4, False), (5, False), (6, False), (7, False), (1, False), (2, True), (3, True)):
        a, tr = run(xy_loop(k, then=("wait 3000",)), "xy1")
        base, _ = run(xy_loop(None, then=()) + ["wait 3000"], "xy0")
        t = marks(tr)["fx"] / SR
        after = fx_apart(a, base, t + 1.5 + 0.12, t + 1.5 + 0.9)
        if rings:
            ok(after >= 3, "xy: %s rings on after the finger lifts" % XY_NAMES[k], "%.1f dB" % after)
        else:
            ok(after < 1.5, "xy: %s is gone as the finger lifts" % XY_NAMES[k], "%.1f dB" % after)
    for k, secs in ((2, 9.5), (3, 6.0)):
        a, tr = run(xy_loop(k, then=("wait %d" % int(secs * 1000 + 1500),)), "xy1")
        base, _ = run(xy_loop(None) + ["wait %d" % int(secs * 1000 + 1500)], "xy0")
        t = marks(tr)["fx"] / SR + 1.5 + secs
        d = fx_apart(a, base, t, t + 1.0)
        ok(d < 1.5, "xy: %s has rung out %.1f s after the lift" % (XY_NAMES[k], secs), "%.1f dB" % d)
    # latched: it stays where the finger left it
    a, tr = run(xy_loop(0, lift=False, then=("xylatch 0", "wait 2000")), "xy1")
    base, _ = run(xy_loop(None) + ["wait 2000"], "xy0")
    t = marks(tr)["fx"] / SR
    d = fx_apart(a, base, t + 2.0, t + 3.3)
    ok(d >= 7, "xy: a latched zone stays on after the finger's lift", "%.1f dB" % d)
    # Z: pressing takes FILTER deeper (its drive) and chops REPEAT shorter
    a1, tr = run(xy_live(0, (0.25, 0.3, 0.0)), "xy1")
    a2, _ = run(xy_live(0, (0.25, 0.3, 1.0)), "xy2")
    t = marks(tr)["fx"] / SR
    d = fx_apart(a1, a2, t + 0.15, t + 1.4)
    ok(d >= 2, "xy: pressing on FILTER drives it", "%.1f dB" % d)
    a1, tr = run(xy_live(1, (0.5, 0.5, 0.0)), "xy1")
    a2, _ = run(xy_live(1, (0.5, 0.5, 1.0)), "xy2")
    t = marks(tr)["fx"] / SR
    l1, l2 = rms(a1[int((t + 0.3) * SR):int((t + 1.4) * SR)]), rms(a2[int((t + 0.3) * SR):int((t + 1.4) * SR)])
    ok(db(l2) < db(l1) - 3, "xy: pressing on REPEAT chops it shorter", "%.1f vs %.1f dB" % (db(l2), db(l1)))
    # REPEAT: X is the slice, a beat at the left, a sixteenth of one at the right (the first loop's beat)
    for x, sh, nm in ((0.05, 0, "a beat"), (0.95, 4, "a sixteenth of a beat")):
        sc = xy_loop(1, (x, 0.5, 0.0))
        sc.insert(sc.index("mark fx"), "print st")
        a, tr = run(sc, "xy1")
        st = lines(tr, "st")[0]
        lag = int(int(st[5]) / int(st[7])) >> sh
        t = marks(tr)["fx"] / SR
        m = a.mean(axis=1)[int((t + 0.5) * SR):int((t + 1.45) * SR)]
        c = period_corr(m, lag)
        ok(c > 0.98, "xy: REPEAT at X %.2f repeats %s" % (x, nm), "corr %.3f at %d frames" % (c, lag))
    # REPEAT: Y is its pitch: the top an octave up, the bottom an octave down
    a1, tr = run(xy_live(1, (0.3, 0.5, 0.0)), "xy1")
    t = marks(tr)["fx"] / SR
    c1 = centroid(a1.mean(axis=1)[int((t + 0.3) * SR):int((t + 1.4) * SR)])
    a2, _ = run(xy_live(1, (0.3, 1.0, 0.0)), "xy2")
    c2 = centroid(a2.mean(axis=1)[int((t + 0.3) * SR):int((t + 1.4) * SR)])
    a3, _ = run(xy_live(1, (0.3, 0.0, 0.0)), "xy3")
    c3 = centroid(a3.mean(axis=1)[int((t + 0.3) * SR):int((t + 1.4) * SR)])
    ok(c2 > 1.5 * c1 and c3 < 0.7 * c1, "xy: REPEAT's Y takes it up and down an octave", "%.0f / %.0f / %.0f Hz" % (c3, c1, c2))
    # FILTER: X low-passes on the left, high-passes on the right, the middle open
    cs = []
    for x in (0.1, 0.5, 0.9):
        a, tr = run(xy_live(0, (x, 0.3, 0.0)), "xy1")
        t = marks(tr)["fx"] / SR
        cs.append(centroid(a.mean(axis=1)[int((t + 0.3) * SR):int((t + 1.4) * SR)]))
    a, tr = run(xy_live(None), "xy0")
    t = marks(tr)["fx"] / SR
    c0 = centroid(a.mean(axis=1)[int((t + 0.3) * SR):int((t + 1.4) * SR)])
    ok(cs[0] < 0.6 * c0 < cs[2] and abs(cs[1] - c0) < 0.15 * c0, "xy: FILTER's X: low-pass at the left, open in the middle, high-pass at the right",
       "%.0f / %.0f / %.0f Hz, untouched %.0f" % (cs[0], cs[1], cs[2], c0))
    # two zones of one kind: the newer touch leads
    s = xy_live(None)[:-2] + ["set xy0 0", "set xy1 0", "xy 0 0.08 0.3 0.0", "wait 400", "xy 1 0.95 0.3 0.0", "wait 1100",
                              "xyoff 1", "xyoff 0", "wait 1000"]
    a, tr = run(s, "xy1")
    t = marks(tr)["fx"] / SR
    c_lo = centroid(a.mean(axis=1)[int((t + 0.1) * SR):int((t + 0.38) * SR)])
    c_hi = centroid(a.mean(axis=1)[int((t + 0.6) * SR):int((t + 1.4) * SR)])
    ok(c_hi > 3 * c_lo, "xy: two zones of one kind, the newer touch leads", "%.0f then %.0f Hz" % (c_lo, c_hi))


# ---- the FX PAD as a way to play: the Lightpad (1 x 1, set up by FINGERPAINT) says where a finger is
def xy_touch(ch, u, v, press=60, vel=90, note=36, first=True):
    """a finger at u, v (0..1 on the whole pad, left to right, bottom to top) on MIDI channel ch (1..15), as the pad's
    1 x 1 grid sends it: its glide (+-12 of 48 semitones across), its slide (0..127 bottom to top), its pressure"""
    b = int(8192 + (u - 0.5) * 4096)
    b = max(0, min(16383, b))
    o = ["pad 0x%X %d %d" % (0xE0 + ch, b & 127, b >> 7), "pad 0x%X 74 %d" % (0xB0 + ch, int(round(v * 127))),
         "pad 0x%X %d 0" % (0xD0 + ch, press)]
    return o + (["pad 0x%X %d %d" % (0x90 + ch, note, vel)] if first else [])


def xy_lift(ch, note=36):
    return ["pad 0x%X %d 64" % (0x80 + ch, note)]


def xy_state(tr):
    """the last 'print xy' line: per zone (kind, on, x, y, z, level)"""
    f = lines(tr, "xy")[-1]
    o, i = [], 3
    for _ in range(4):
        o.append((int(f[i]), int(f[i + 1]), float(f[i + 2]), float(f[i + 3]), float(f[i + 4]), float(f[i + 5])))
        i += 7
    return o


def check_fxpad():
    pre = fx_base() + ["set mode 5", "set pad_link 1", "wait 30"]
    # a finger in each quarter brings in that zone; where it is in the zone is its X and Y
    for (u, v), z in (((0.1, 0.9), 0), ((0.9, 0.9), 1), ((0.2, 0.2), 2), ((0.75, 0.25), 3)):
        xl, yl = u * 15, round(v * 127) / 127 * 15          # (in lights: four squares of 7, a line between them)
        zx = min(1, max(0, (xl - 8) / 7 if z & 1 else xl / 7))
        zy = min(1, max(0, yl / 7 if z & 2 else (yl - 8) / 7))
        _, tr = run(pre + xy_touch(1, u, v) + ["wait 40", "print xy"], "xp1")
        st = xy_state(tr)
        on = [q[1] for q in st]
        ok(on == [1 if i == z else 0 for i in range(4)] and abs(st[z][2] - zx) < 0.03 and abs(st[z][3] - zy) < 0.03,
           "fxpad: a finger at %.2f, %.2f is zone %d at %.2f, %.2f" % (u, v, z + 1, zx, zy), str(st[z]))
    # it stays in its zone as it moves: across the middle it holds at the edge
    _, tr = run(pre + xy_touch(1, 0.2, 0.8) + ["wait 20"] + xy_touch(1, 0.9, 0.1, first=False) + ["wait 20", "print xy"], "xp1")
    st = xy_state(tr)
    ok(st[0][1] == 1 and st[0][2] == 1.0 and st[0][3] == 0.0 and all(q[1] == 0 for q in st[1:]),
       "fxpad: a finger stays in the zone it landed in", str(st[0]))
    # its pressure is Z; it lets go as it lifts
    _, tr = run(pre + xy_touch(1, 0.2, 0.8, press=100) + ["wait 20", "print xy"] + xy_lift(1) + ["wait 20", "print xy"], "xp1")
    a, b = xy_state_n(tr, 0), xy_state_n(tr, 1)
    ok(abs(a[0][4] - 100 / 127) < 0.01 and b[0][1] == 0, "fxpad: Z is the pressure, and the zone goes as the finger lifts")
    # a double tap latches: it stays as hard as it was pressed; again, and it lets go; FX alone lets every latch go
    tap = xy_touch(2, 0.8, 0.2, press=90) + ["wait 60"] + xy_lift(2) + ["wait 80"]
    sc = pre + tap + xy_touch(2, 0.85, 0.15, press=90) + ["wait 60"] + xy_touch(2, 0.85, 0.15, press=10, first=False) + ["wait 10"] + xy_lift(2) + ["wait 50", "print xy"]
    _, tr = run(sc, "xp1")
    st = xy_state(tr)
    ok(st[3][1] == 2 and st[3][4] > 0.5, "fxpad: a double tap latches a zone (it stays, pressed as it was)", str(st[3]))
    _, tr = run(sc + ["wait 400"] + tap + xy_touch(2, 0.8, 0.2) + ["wait 60"] + xy_lift(2) + ["wait 50", "print xy"], "xp1")
    ok(xy_state(tr)[3][1] == 0, "fxpad: a double tap again lets the zone go")
    _, tr = run(sc + ["wait 100", "btn FX 1", "wait 50", "btn FX 0", "wait 20", "print xy"], "xp1")
    ok(xy_state(tr)[3][1] == 0, "fxpad: FX alone lets a latched zone go")
    # two fingers in one zone: the newer leads; it lifts, the older leads again
    sc = pre + xy_touch(1, 0.1, 0.9) + ["wait 30"] + xy_touch(2, 0.4, 0.6) + ["wait 30", "print xy"] + xy_lift(2) + ["wait 30", "print xy"]
    _, tr = run(sc, "xp1")
    a, b = xy_state_n(tr, 0), xy_state_n(tr, 1)
    ok(a[0][1] == 1 and abs(a[0][2] - 0.857) < 0.03 and b[0][1] == 1 and abs(b[0][2] - 0.214) < 0.03,
       "fxpad: two fingers in a zone, the newer leads, then the older again", "%s %s" % (a[0], b[0]))
    # the keys play while the pad is the zones
    _, tr = run(pre + ["sel 2", "wait 20", "key 12 100", "wait 100", "print voices", "key 12 0"], "xp1")
    ok(len(notes(tr, "T")) >= 1, "fxpad: the keys play")
    # the pad: one big pad (1 x 1) in FX PAD, the 4 x 4 of effects while its side button is held
    _, tr = run(pre + ["print grid 0", "midi 0 0 0"], "xp1")
    g = lines(tr, "grid")[-1]
    ok(int(g[3]) == 1 and int(g[5]) == 1, "fxpad: the pad is one big pad", " ".join(g[:8]))
    # another MPE controller: its note picks the zone, its glide and slide are X and Y
    sc = fx_base() + ["set mode 5", "set pad_link 0", "set mpe 1", "wait 30", "pad 0xE3 0 64", "pad 0xB3 74 100", "pad 0xD3 50 0",
                      "pad 0x93 61 90", "wait 30", "print xy"]
    _, tr = run(sc, "xp1")
    st = xy_state(tr)
    ok(st[1][1] == 1 and abs(st[1][2] - 0.5) < 0.02 and abs(st[1][3] - 100 / 127) < 0.02, "fxpad: another MPE controller's note picks the zone", str(st[1]))
    # and it sounds: the default zones over the kit loop, each heard
    base, trb = run(fx_loop(None), "xp0")
    t = marks(trb)["fx"] / SR
    r = []
    for z, (u, v) in enumerate(((0.08, 0.7), (0.6, 0.85), (0.3, 0.3), (0.8, 0.3))):
        s = fx_loop(None)[:-3] + ["set mode 5", "set pad_link 1", "mark fx"] + xy_touch(3, u, v, press=50) + ["wait 1500"] + xy_lift(3) + ["wait 1000"]
        a, _ = run(s, "xp1")
        r.append(fx_apart(a, base, t + 0.15, t + 1.4))
    w = int(np.argmin(r))
    ok(r[w] >= 7, "fxpad: the four zones as they come (filter, repeat, dub echo, space) are each heard", "zone %d %.1f dB" % (w + 1, r[w]))


def xy_state_n(tr, n):
    f = lines(tr, "xy")[n]
    o, i = [], 3
    for _ in range(4):
        o.append((int(f[i]), int(f[i + 1]), float(f[i + 2]), float(f[i + 3]), float(f[i + 4]), float(f[i + 5])))
        i += 7
    return o


# ------------------------------------------------------------------------- Smart Chords and the arp (1.6) ----
# fpm_mods.h: ROLI Studio's two note modules as AFTERGLOW plays them. The key C; the keys from key 7 = C4 (60).
MD = ["set sound0 %d" % ix("GLASS KEYS"), "set key 0", "set scale 1", "set voicing0 0"]
Q16 = SR * 60 / 120 / 4                                  # a sixteenth at 120 (the tempo with no loop)


def chord_at(tr, t0=None):
    """the touches' notes that started at the first start (from t0 on): a set"""
    on = [(int(l[1]), int(l[3])) for l in lines(tr, "on") if l[5] == "T" and (t0 is None or int(l[1]) >= t0)]
    return sorted(n for f, n in on if f == on[0][0]) if on else []


def chord_of(sets, keys, name, vel=100):
    sc = MD + list(sets)
    for k in keys:
        sc += ["mark k%d" % k, "key %d %d" % (k, vel), "wait 300", "key %d 0" % k, "wait 1500"]
    _, tr = run(sc, name)
    mk = marks(tr)
    return [chord_at(tr, mk["k%d" % k]) for k in keys], tr


def offgrid(fs, top, q):
    """the furthest of frames fs from a grid of q from top"""
    return max((abs(((f - top) % q + q / 2) % q - q / 2) for f in fs), default=0)


def check_mods():
    # SMART: the key's own chord on every note, stacked in thirds from the scale; outside the key a dominant
    c, _ = chord_of(["set chord0 1", "set csize0 1"], (7, 9, 8, 10, 12), "md_smart")
    ok(c == [[60, 63, 67], [62, 65, 68], [61, 65, 68], [63, 67, 70], [65, 68, 72]],
       "mods: SMART in C minor: Cm, Ddim, C# (outside: a dominant's triad), Eb, Fm", str(c))
    c, _ = chord_of(["set scale 0", "set chord0 1", "set csize0 2"], (7, 9, 11, 14, 18), "md_major")
    ok(c == [[60, 64, 67, 71], [62, 65, 69, 72], [64, 67, 71, 74], [67, 71, 74, 77], [71, 74, 77, 81]],
       "mods: SMART sevenths in C major: Cmaj7 Dm7 Em7 G7 Bm7b5", str(c))
    c, _ = chord_of(["set scale 7", "set chord0 1", "set csize0 1"], (7, 10, 12), "md_penta")
    ok(c == [[60, 63, 67], [63, 67, 70], [65, 68, 72]], "mods: PENTA MIN takes its chords from C minor", str(c))
    c, _ = chord_of(["set scale 9", "set chord0 1", "set csize0 1"], (8,), "md_chrom")
    ok(c == [[61, 65, 68]], "mods: CHROMATIC: a major shape on every note", str(c))
    c, _ = chord_of(["set chord0 8", "set csize0 1"], (7,), "md_sus4")
    ok(c == [[60, 65, 67]], "mods: a shape on every note (SUS4)", str(c))
    c, _ = chord_of(["set chord0 1", "set csize0 0"], (7,), "md_fifth")
    c2, _ = chord_of(["set chord0 1", "set csize0 4"], (7,), "md_eleventh")
    ok(c == [[60, 67]] and c2 == [[60, 63, 67, 70, 74, 77]], "mods: SIZE: a fifth, an eleventh (Cm11)", str(c + c2))
    c, _ = chord_of(["set chord0 1", "set csize0 5"], (7,), "md_dyn_soft", vel=30)
    c2, _ = chord_of(["set chord0 1", "set csize0 5"], (7,), "md_dyn_hard", vel=125)
    ok(len(c[0]) == 3 and len(c2[0]) == 5, "mods: DYNAMIC: a triad struck soft, a ninth struck hard", str(c + c2))
    c, _ = chord_of(["set chord0 1", "set csize0 1", "set voicing0 2"], (7,), "md_bass")
    ok(c == [[48, 60, 63, 67]], "mods: BASS: the root an octave under the chord", str(c))
    c, _ = chord_of(["set chord0 1", "set csize0 1", "set voicing0 1"], (7, 12, 14), "md_smooth")
    ok(c == [[60, 63, 67], [60, 65, 68], [62, 67, 70]], "mods: SMOOTH: Cm, then Fm and Gm in the inversions nearest it", str(c))
    # STRUM: 120 ms between two notes at 100, up from the lowest; down from the highest
    for st, name in ((100, "up"), (-100, "down")):
        _, tr = run(MD + ["set chord0 1", "set csize0 2", "set strum0 %d" % st, "mark k", "key 7 100", "wait 800", "key 7 0", "wait 1s"], "md_strum_" + name)
        on = [(int(l[1]), int(l[3])) for l in lines(tr, "on") if l[5] == "T"]
        gap = SR * 0.12
        order = [n for f, n in on]
        ok(len(on) == 4 and order == sorted(order, reverse=st < 0) and all(abs(on[j][0] - on[0][0] - j * gap) <= FP_SUB for j in range(4)),
           "mods: STRUM %s: 120 ms between two notes, %s" % (name.upper(), "the lowest first" if st > 0 else "the highest first"), str(on))
    # a kit plays no chords; a sound of one voice its root alone
    c, _ = chord_of(["set sound0 %d" % ix("KIT 808"), "set chord0 1"], (7,), "md_kit")
    c2, _ = chord_of(["set sound0 %d" % ix("SUB PRESS"), "set chord0 1"], (7,), "md_mono")
    ok(len(c[0]) == 1 and len(c2[0]) == 1, "mods: a kit plays no chord, a sound of one voice its root", str(c + c2))

    # the arp: BASIC 16THS, two keys: up and down, a sixteenth apart, the first at the touch (nothing else in time)
    _, tr = run(MD + ["set arp0 1", "wait 100", "mark k", "key 7 100", "key 11 100", "wait 2s", "key 7 0", "key 11 0", "wait 1s"], "md_arp")
    t0 = marks(tr)["k"]
    on = [(int(l[1]), int(l[3])) for l in lines(tr, "on") if l[5] == "T"]
    fs = [f for f, n in on]
    ok(on and on[0][0] == t0 and offgrid(fs, t0, Q16) <= FP_SUB and len(on) in (15, 16, 17)
       and [n for f, n in on[:4]] in ([60, 64, 60, 64], [64, 60, 64, 60]),
       "mods: the arp: the held notes up and down, a sixteenth apart, the first at once", str(on[:6]))
    ok(all(f < t0 + SR * 2 + 2 * 256 for f in fs), "mods: the arp stops when the keys come up", str(fs[-2:]))
    # UP over a triad and two octaves
    _, tr = run(MD + ["set arp0 1", "set chord0 1", "set pattern0 1", "set octaves0 2", "wait 100", "key 7 100", "wait 1400", "key 7 0", "wait 1s"], "md_arp_up")
    ns = [int(l[3]) for l in lines(tr, "on") if l[5] == "T"]
    ok(ns[:8] == [60, 63, 67, 72, 75, 79, 60, 63], "mods: the arp UP over a chord's notes, two octaves", str(ns[:8]))
    # 2 PART 16THS and 3 PART LINEAR: layers whose hits add up to every step fill each sixteenth once
    for pre, name, low, high in ((3, "2 PART 16THS", 4, 0), (7, "3 PART LINEAR", 3, 3)):
        _, tr = run(MD + ["set arp0 %d" % pre, "wait 100", "mark k", "key 7 100", "wait 4s", "key 7 0", "wait 1s"], "md_arp_p%d" % pre)
        t0 = marks(tr)["k"]
        on = [(int(l[1]), int(l[3])) for l in lines(tr, "on") if l[5] == "T" and int(l[1]) < t0 + 2 * 16 * Q16 - 100]
        steps = sorted(set(int((f - t0) / Q16 + 0.5) for f, n in on))
        lo = sum(1 for f, n in on if n == 48) // 2
        hi = sum(1 for f, n in on if n == 72) // 2
        ok(len(on) == 32 and steps == list(range(32)) and offgrid([f for f, n in on], t0, Q16) <= FP_SUB and lo == low and hi == high,
           "mods: %s: one note a sixteenth, %d a bar an octave down, %d up" % (name, low, high), "%d notes, %d low %d high" % (len(on), lo, hi))
    # SUSTAIN latches it: the key's notes play on after it comes up; a new key once all are up takes their place
    _, tr = run(MD + ["set arp0 1", "sustain 1", "wait 50", "key 7 100", "wait 300", "key 7 0", "mark up", "wait 1s",
                      "key 9 100", "wait 300", "key 9 0", "mark new", "wait 1s", "sustain 0", "mark off", "wait 1s"], "md_latch")
    mk = marks(tr)
    on = [(int(l[1]), int(l[3])) for l in lines(tr, "on") if l[5] == "T"]
    after_up = [n for f, n in on if mk["up"] + 0.3 * SR < f < mk["new"] - 0.4 * SR]
    after_new = [n for f, n in on if mk["new"] + 0.3 * SR < f < mk["off"]]
    ok(after_up and set(after_up) == {60} and after_new and set(after_new) == {62} and not [f for f, n in on if f > mk["off"] + 512],
       "mods: SUSTAIN latches the arp; a new key takes the latched one's place; SUSTAIN up stops it", str((set(after_up), set(after_new))))

    # on the loops' beat: a loop of four beats laid first, then the arp: its notes on the loop's sixteenths
    _, tr = run(MD + ["wait 100", "mark top", "tap REC", "key 0 100", "wait 300", "key 0 0", "wait 1700", "tap REC", "wait 1300",
                      "set arp0 1", "mark k", "key 7 100", "wait 3s", "key 7 0", "wait 500", "print st"], "md_arp_loop")
    mk = marks(tr)
    st = lines(tr, "st")[-1]
    M, beats = int(st[5]), int(st[7])
    fs = [int(l[1]) for l in lines(tr, "on") if l[5] == "T" and int(l[1]) > mk["k"]]
    q = M / beats / 4
    ok(M > 0 and len(fs) > 10 and offgrid(fs, mk["top"], q) <= FP_SUB + 2,
       "mods: an arp joins the loops' beat", "M %d beats %d off %.0f" % (M, beats, offgrid(fs, mk["top"], q)))

    # REC while an arp plays: it waits for the bar; the loop is whole bars, its top on the bar line, the arp's notes in it
    # where they were played (the one on the bar line too), every round
    _, tr = run(MD + ["set arp0 1", "wait 100", "mark k", "key 7 100", "key 11 100", "wait 600", "mark rec", "tap REC",
                      "wait 1600", "wait 4000", "mark close", "tap REC", "wait 200", "key 7 0", "key 11 0", "wait 6s", "print st"], "md_arp_rec")
    mk = marks(tr)
    st = lines(tr, "st")[-1]
    M = int(st[5])
    top = mk["k"] + 4 * 4 * Q16                      # (the bar after the one REC came in)
    live = [int(l[1]) for l in lines(tr, "on") if l[5] == "T"]
    looped = [(int(l[1]), int(l[3])) for l in lines(tr, "on") if l[5] == "L"]
    fs = [f for f, n in looped]
    first = min((f for f in live if f >= top - 300), default=-1)
    ok(M == 2 * 4 * 4 * Q16 and abs(first - top) <= FP_SUB, "mods: REC under the arp waits for the bar: two bars, the top on the line",
       "M %d, first note after REC at %+d" % (M, first - top))
    # (closed after the next bar line: what came after it is the loop's top again, not laid twice; the last sixteenth
    # before the line falls a step early, and is the top's own. A note starts on a block's 32-frame step: the arp's
    # on the one its sixteenth falls in, the loop's on the one its note falls in again: two steps at most)
    near = min((abs(f - top - 2 * M) for f in fs), default=-1)
    twice = sum(1 for a, b in zip(fs, fs[1:]) if b - a < Q16 / 2)
    ok(len(fs) >= 40 and offgrid(fs, top, Q16) < 2 * FP_SUB and 0 <= near <= FP_SUB and not twice,
       "mods: the loop plays the arp's notes on its sixteenths, each once, the bar line's too",
       "%d notes, %d twice, top's %d off" % (len(fs), twice, near))
    # an arp laid over a loop, held round it twice: its notes go in where they fell (not earlier by the ear's lag, as a
    # finger's), each once
    _, tr = run(MD + ["wait 100", "mark top", "tap REC", "key 0 100", "wait 300", "key 0 0", "wait 1700", "tap REC", "wait 300",
                      "set arp0 1", "key 7 100", "wait 200", "tap REC", "wait 4500", "tap REC", "key 7 0", "mark close", "wait 4s", "print st"], "md_arp_dub")
    mk = marks(tr)
    st = lines(tr, "st")[-1]
    M, beats = int(st[5]), int(st[7])
    q = M / beats / 4
    fs = [int(l[1]) for l in lines(tr, "on") if l[5] == "L" and int(l[3]) == 60 and int(l[1]) > mk["close"]]
    twice = sum(1 for a, b in zip(fs, fs[1:]) if b - a < q / 2)
    ok(M > 0 and len(fs) >= 28 and offgrid(fs, mk["top"], q) < 2 * FP_SUB and not twice,
       "mods: an arp laid over a loop goes in on its sixteenths, each once", "%d notes, %d twice, off %.0f" % (len(fs), twice, offgrid(fs, mk["top"], q)))
    # the loops stop under the arp: it plays on in their beat
    _, tr = run(MD + ["wait 100", "mark top", "tap REC", "key 0 100", "wait 300", "key 0 0", "wait 1700", "tap REC", "wait 900",
                      "set arp0 1", "key 7 100", "wait 1500", "mark stop", "tap PLAY", "wait 2s", "key 7 0", "wait 500", "print st"], "md_arp_stop")
    mk = marks(tr)
    st = lines(tr, "st")[-1]
    M, beats = int(st[5]), int(st[7])
    fs = [int(l[1]) for l in lines(tr, "on") if l[5] == "T" and int(l[1]) > mk["stop"] + 600]
    ok(M > 0 and int(st[3]) == 0 and len(fs) > 8 and offgrid(fs, mk["top"], M / beats / 4) <= FP_SUB + 2,
       "mods: the loops stopped, the arp plays on in their beat", "off %.0f" % offgrid(fs, mk["top"], M / beats / 4))


# ------------------------------------------------------------------------------------------ (1.6) the macros ----
def mac_play(name, sets=(), tap=False, tag="mac"):
    """a held note (or a light tap), a kit's eight hits, with settings first -> the sound, frames x 2"""
    s = ["set sound0 %d" % ix(name), "set slide_abs 1"] + list(sets) + ["wait 50"]
    if "KIT" in name:
        for nt in (36, 38, 39, 37, 36, 40, 42, 46):
            s += ["midi 145 %d 100" % nt, "wait 300", "midi 129 %d 64" % nt, "wait 200"]
        s.append("wait 1500")
    elif tap:
        s += finger(60, 90, int(0.2 * 127), 64) + ["wait 400"] + lift(60) + ["wait 2000"]
    else:
        s += finger(60, 100, int(0.72 * 127), 64) + ["wait 1500"] + lift(60) + ["wait 1500"]
    return run(s, tag)[0]


def mac_heard(a0, a1, kit, tap):
    """how far apart two takes are, window by window, in dB: level, the spectrum (its mean and its most), the beating"""
    m0, m1 = a0.mean(axis=1), a1.mean(axis=1)
    if kit:
        ws = [(0.05 + 0.5 * i, 0.5 + 0.5 * i) for i in range(8)]
    elif tap:
        ws = [(0.05, 0.12), (0.12, 0.45), (0.45, 1.2), (1.2, 2.4)]
    else:
        ws = [(0.05, 0.12), (0.12, 0.4), (0.4, 1.5), (1.6, 2.4)]
    best = 0.0
    for t0, t1 in ws:
        w0, w1 = m0[int(t0 * SR):int(t1 * SR)], m1[int(t0 * SR):int(t1 * SR)]
        r0, r1 = rms(w0), rms(w1)
        if max(r0, r1) < 1e-4:
            continue
        b0, b1 = bands(w0) + db(r0), bands(w1) + db(r1)
        keep = (b0 > db(max(r0, r1)) - 40) | (b1 > db(max(r0, r1)) - 40)
        d = np.abs(b1 - b0)[keep]
        wb = 0.0
        if len(w0) > 0.3 * SR:
            wb = abs(20 * np.log10(max(wobble(w1, 441), 0.005) / max(wobble(w0, 441), 0.005)))
        best = max(best, abs(db(r1) - db(r0)), float(d.mean()) if len(d) else 0, float(d.max()) * 0.4 if len(d) else 0, wb * 0.5)
    return best


def band_db(x, lo, hi):
    sp = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return 10 * np.log10(sp[(f >= lo) & (f < hi)].sum() + 1e-12)


def jump(x):
    return float(np.abs(np.diff(x)).max()) if len(x) > 1 else 0.0


def check_macros():
    _, tr = run(["print macros"], "mac_names")
    ms = [l.split(" ", 2)[2].split("|") for l in tr if l.startswith("macros ")]
    ok(len(ms) == 31 and [m[0] for m in ms] == NAMES and all(len(m) == 4 and all(0 < len(x) <= 8 for x in m[1:])
                                                             and len(set(m[1:])) == 3 for m in ms),
       "macros: every sound has three, each named (8 letters at most), none twice", str(ms[:2]))
    ok(all(m[1:] == ["KICK", "SNAP", "GRIT"] for m in ms if "KIT" in m[0]), "macros: a kit's three are KICK, SNAP and GRIT")
    # each one, all the way up, against the sound as it was made: a held note and a light tap (a kit: its eight hits)
    weak, loud = [], []
    for m in ms:
        name, kit = m[0], "KIT" in m[0]
        base = {t: mac_play(name, tap=t) for t in ((False,) if kit else (False, True))}
        for k in range(3):
            best = max(mac_heard(a0, mac_play(name, ["set mac%s0 1" % "abc"[k]], tap=t), kit, t) for t, a0 in base.items())
            if best < 2.0:
                weak.append("%s %s %.1f" % (name, m[1 + k], best))
        a3 = mac_play(name, ["set maca0 1", "set macb0 1", "set macc0 1"])
        if not (np.isfinite(a3).all() and np.abs(a3).max() < 0.95):
            loud.append("%s %.2f" % (name, np.abs(a3).max()))
    ok(not weak, "macros: each of the ninety is heard all the way up (2 dB or more: level, spectrum or beating)", " ".join(weak))
    ok(not loud, "macros: a sound with all three all the way up stays under full level", " ".join(loud))
    # 0 is the sound as it was made, to the sample
    same = all(np.array_equal(mac_play(n), mac_play(n, ["set maca0 0", "set macb0 0", "set macc0 0", "set mwander0 0"]))
               for n in ("GLASS KEYS", "SWARM", "KIT 808"))
    ok(same, "macros: at 0 (and WANDER at 0) a sound is as it was made, to the sample")
    # what some of them do, the way their names say
    a0, a1 = mac_play("GLASS KEYS"), mac_play("GLASS KEYS", ["set macc0 1"])
    w = slice(int(1.2 * SR), int(1.5 * SR))
    ok(db(rms(a1[w])) > db(rms(a0[w])) + 6, "macros: GLASS KEYS' SUSTAIN holds a note up",
       "%.1f dB, %.1f dB" % (db(rms(a0[w])), db(rms(a1[w]))))
    a0, a1 = mac_play("PULSE HERO"), mac_play("PULSE HERO", ["set macc0 1"])
    w = slice(int(0.5 * SR), int(1.4 * SR))
    lo0, lo1 = band_db(a0[w].mean(axis=1), 110, 155), band_db(a1[w].mean(axis=1), 110, 155)
    ok(lo1 > lo0 + 10, "macros: PULSE HERO's SUB puts an octave under the note", "%.1f dB, %.1f dB" % (lo0, lo1))
    a0, a1 = mac_play("RUBBER BASS", tap=True), mac_play("RUBBER BASS", ["set macb0 1"], tap=True)
    w = slice(int(0.45 * SR), int(1.2 * SR))
    ok(db(rms(a1[w])) < db(rms(a0[w])) - 5, "macros: RUBBER BASS's MUTE stops a note sooner",
       "%.1f dB, %.1f dB" % (db(rms(a0[w])), db(rms(a1[w]))))
    a0, a1 = mac_play("KIT 808"), mac_play("KIT 808", ["set maca0 1"])
    w = slice(int(0.25 * SR), int(0.5 * SR))
    ok(db(rms(a1[w])) > db(rms(a0[w])) + 3, "macros: KICK makes the kick ring longer",
       "%.1f dB, %.1f dB" % (db(rms(a0[w])), db(rms(a1[w]))))
    w = slice(int(0.55 * SR), int(0.75 * SR))                  # (the second hit, the snare: its noise, over the kick's boom)
    hi = lambda a: band_db(a[w].mean(axis=1), 2000, 8000)
    h0, hk, hs = hi(a0), hi(a1), hi(mac_play("KIT 808", ["set macb0 1"]))
    ok(abs(hk - h0) < 1.5 and hs > h0 + 2, "macros: SNAP is the snare's, KICK leaves it be", "%.1f %.1f %.1f dB" % (h0, hk, hs))
    w = slice(int(0.05 * SR), int(0.45 * SR))
    c0, c1 = centroid(a0[w].mean(axis=1)), centroid(mac_play("KIT 808", ["set macc0 1"])[w].mean(axis=1))
    ok(c1 > 1.5 * c0, "macros: GRIT roughens the kit", "%.0f Hz, %.0f Hz" % (c0, c1))
    # a macro turned moves the note that rings; another sound leaves it ringing as it was, without a click
    held = ["set sound0 %d" % ix("SAW HERO"), "set slide_abs 1", "wait 50"] + finger(60, 100, 90, 64) + ["wait 800"]
    a0, _ = run(held + ["wait 800"] + lift(60) + ["wait 500"], "mac_turn0")
    a1, _ = run(held + ["set macb0 1", "wait 800"] + lift(60) + ["wait 500"], "mac_turn1")
    pre, post = slice(int(0.3 * SR), int(0.8 * SR)), slice(int(1.0 * SR), int(1.5 * SR))
    ok(np.array_equal(a0[pre], a1[pre]) and mac_heard(a0[post], a1[post], True, False) > 2,
       "macros: turned while a note rings, the note follows")
    held = ["set sound0 %d" % ix("GLASS KEYS"), "set maca0 1", "set slide_abs 1", "wait 50"] + finger(60, 100, 90, 64) + ["wait 600"]
    a0, _ = run(held + ["wait 800"] + lift(60) + ["wait 800"], "mac_swap0")
    a1, _ = run(held + ["set sound0 %d" % ix("SAW HERO"), "set maca0 0", "wait 800"] + lift(60) + ["wait 800"], "mac_swap1")
    a2, _ = run(held + ["set sound0 %d" % ix("SAW HERO"), "set maca0 0", "wait 5", "set sound0 %d" % ix("NYLON"), "wait 800"]
                + lift(60) + ["wait 800"], "mac_swap2")
    w, sw = slice(int(0.75 * SR), int(1.35 * SR)), slice(int(0.55 * SR), int(0.8 * SR))
    j0 = jump(a0[sw].mean(axis=1))
    ok(abs(db(rms(a1[w])) - db(rms(a0[w]))) < 3 and jump(a1[sw].mean(axis=1)) < 1.5 * j0 + 0.01,
       "macros: another sound for the part: its ringing note goes on as it was", "%.1f dB, %.1f dB" % (db(rms(a0[w])), db(rms(a1[w]))))
    ok(np.isfinite(a2).all() and jump(a2[sw].mean(axis=1)) < 1.5 * j0 + 0.02 and rms(a2[w]) > 0.3 * rms(a0[w]),
       "macros: two sounds in a row over a ringing note: it goes on, as the sound was made")
    # WANDER: the three move about by themselves, a move every two beats, the dice's own way; the same dice, the same way
    long = ["set sound0 %d" % ix("DRAWBARS"), "set slide_abs 1", "set tempo 120", "set maca0 0.5", "set macb0 0.5", "set macc0 0.5"]
    def cents(sets, tag):
        a, _ = run(long + sets + ["wait 50"] + finger(60, 100, 90, 64) + ["wait 8000"] + lift(60) + ["wait 300"], tag)
        m = a.mean(axis=1)
        return a, [centroid(m[int((0.5 + i) * SR):int((1.0 + i) * SR)]) for i in range(7)]
    a0, c0 = cents([], "mac_wd0")
    a1, c1 = cents(["set mwander0 1"], "mac_wd1")
    a2, _ = cents(["set mwander0 1"], "mac_wd2")
    a3, _ = cents(["set mwander0 1", "set dice0 7"], "mac_wd3")
    sp0, sp1 = np.std(c0) / np.mean(c0), np.std(c1) / np.mean(c1)
    ok(sp1 > 3 * sp0 + 0.05, "macros: WANDER moves the sound about by itself (DRAWBARS' BARS)", "%.3f, %.3f" % (sp0, sp1))
    ok(np.array_equal(a1, a2) and not np.array_equal(a1, a3), "macros: WANDER goes the same way with the same dice, another way with others")


def run_stems(script, name="stems", take=True):
    """-> (the sound, frames x 2; the stems, frames x 6: parts 1 to 4, the effects' return left and right)"""
    p = os.path.join(OUT, name)
    a = run((["stems %s.st.wav" % p] if take else []) + list(script), name)[0]
    if not take:
        return a, None
    with wave.open(p + ".st.wav") as w:
        st = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()).astype(np.float64) / 32768
    return a, st


def check_stems():
    """(1.6) the stems: each part on a line of its own and the effects' return, for a computer that records them"""
    G = 4.0                                             # 1 / FP_STEM_G: the lines are 12 dB under the output
    soft = lambda n: ["midi 144 %d 34" % n]
    # a phrase on every part in turn, DRIVE at 0, played softly and turned down in MIX: the output is then the mix
    # itself (its last stage rounds a loud sound off, and less than a thousandth of one this quiet)
    low = ["set level%d 0.2" % i for i in range(4)]
    base = ["set sound0 %d" % ix("GLASS KEYS"), "set sound1 %d" % ix("FM BASS"), "set sound2 %d" % ix("SAW HERO"),
            "set sound3 %d" % ix("KIT 808"), "set drive 0"] + low + ["wait 50"]
    scr = list(base)
    for part, nt in ((0, 60), (1, 36), (2, 67), (3, 38)):
        scr += ["sel %d" % part, "wait 20"] + soft(nt) + ["wait 250", "midi 128 %d 64" % nt, "wait 750"]
    a, st = run_stems(scr, "stems_parts")
    a_off, _ = run_stems(scr, "stems_off", take=False)
    ok(a.shape == a_off.shape and np.array_equal(a, a_off), "stems: the output is the same, bit for bit, with the stems taken or not")
    ok(st.shape[1] == 6 and st.shape[0] == a.shape[0], "stems: six lines, a frame for each of the output's", str(st.shape))
    sec = int(44100 * 1.02)
    t0 = int(44100 * 0.05)
    alone = True
    detail = []
    for part in range(4):
        w = st[t0 + part * sec: t0 + part * sec + int(0.25 * 44100)]
        pk = np.abs(w).max(axis=0)
        detail.append(" ".join("%.4f" % v for v in pk[:4]))
        if not (pk[part] > 0.004 and all(pk[o] < 0.02 * pk[part] for o in range(4) if o != part)):   # (a tail still rings)
            alone = False
    ok(alone, "stems: a part sounds on its own line and on no other part's", " | ".join(detail))
    mid = a.mean(axis=1)
    back = G * (st[:, :4].sum(axis=1) + st[:, 4:].mean(axis=1))
    err = np.abs(mid - back).max()
    ok(np.abs(mid).max() > 0.02 and err < 0.0015, "stems: the four parts and the effects' return add up to the output",
       "the output's peak %.4f, the most they are apart %.5f" % (np.abs(mid).max(), err))
    ok(np.abs(st[:, 4:]).max() > 0.002, "stems: the echo and the room are on the effects' lines", "%.5f" % np.abs(st[:, 4:]).max())

    # dry: SPACE at 0 and the returns down, a sound with no chorus: nothing on the effects' lines, the part's is the output
    dry = ["set sound0 %d" % ix("FM BASS"), "set drive 0", "set space0 0", "set echo 0", "set reverb 0"] + low + ["wait 50"]
    dry += soft(40) + ["wait 400", "midi 128 40 64", "wait 600"]
    a, st = run_stems(dry, "stems_dry")
    mid = a.mean(axis=1)
    ok(np.abs(st[:, 4:]).max() == 0.0 and np.abs(mid - G * st[:, 0]).max() < 0.0008 and np.abs(mid).max() > 0.02,
       "stems: with no effects the part's line is the output, and the effects' lines are silent",
       "effects %.5f, apart %.5f, peak %.4f" % (np.abs(st[:, 4:]).max(), np.abs(mid - G * st[:, 0]).max(), np.abs(mid).max()))

    # more notes than voices: a voice taken for a new note fades on its part's line as it does in the mix (no step)
    steal = ["set sound0 %d" % ix("SWELL PAD"), "set drive 0", "set release0 0.9"] + low + ["wait 50"]
    for i in range(16):
        steal += ["midi 144 %d 30" % (48 + i * 2), "wait 60", "midi 128 %d 64" % (48 + i * 2)]
    steal += ["wait 800"]
    a, st = run_stems(steal, "stems_steal")
    mid = a.mean(axis=1)
    back = G * (st[:, :4].sum(axis=1) + st[:, 4:].mean(axis=1))
    ok(np.abs(mid - back).max() < 0.0015 and np.abs(mid).max() > 0.02, "stems: a voice taken for a new note leaves no step on its line",
       "apart %.5f, peak %.4f" % (np.abs(mid - back).max(), np.abs(mid).max()))

    # MIX and mute are the line's too
    lv = ["set sound0 %d" % ix("FM BASS"), "set space0 0", "wait 50"] + soft(40) + ["wait 300", "midi 128 40 64", "wait 300"]
    p_full = np.abs(run_stems(lv, "stems_lv1")[1][:, 0]).max()
    p_half = np.abs(run_stems(["set level0 0.4"] + lv, "stems_lv2")[1][:, 0]).max()
    ok(p_full > 0.004 and p_half < 0.8 * p_full, "stems: a part turned down in MIX is turned down on its line", "%.4f %.4f" % (p_full, p_half))

    # room: eight hard notes of the loudest sounds stay under the line's full scale
    top = 0.0
    for nm in ("SYNC HERO", "KIT GLITCH", "RUBBER BASS"):
        hard = ["set sound0 %d" % ix(nm), "wait 50"]
        for nt in ((36, 38, 39, 37, 40, 42, 46, 41) if "KIT" in nm else (48, 52, 55, 60, 64, 67, 72, 76)):
            hard += ["midi 144 %d 127" % nt, "midi 208 127 0"]
        hard += ["wait 1200"]
        top = max(top, np.abs(run_stems(hard, "stems_hard")[1]).max())
    ok(0.5 < top < 0.98, "stems: eight hard notes of the loudest sounds do not clip a line", "%.3f" % top)
    # (1.7) the effects' lines are rounded off, not cut off: eight notes of SWELL PAD pressed as hard as a pad can, SPACE
    # and REVERB all the way up, ask those lines for up to 1.9 times their full scale. Cut off at the ends that was
    # 5,700 samples flat in three seconds; rounded off from three quarters of full scale a line never gets to its end.
    # A part's line is as it was
    big = ["set sound0 %d" % ix("SWELL PAD"), "set reverb 1", "set space0 1", "wait 200"]
    big += ["midi 144 %d 127" % n for n in (36, 43, 48, 52, 55, 60, 64, 67)] + ["midi 208 127 0", "wait 3000"]
    st = run_stems(big, "stems_big")[1]
    fx = np.abs(st[:, 4:])
    ok(0.9 < fx.max() < 0.97 and np.abs(st[:, 0]).max() < 0.9, "stems: the effects' lines are rounded off under hard chords in a long room, not cut off",
       "the effects' lines peak at %.3f of full scale, the part's at %.2f" % (fx.max(), np.abs(st[:, 0]).max()))


# ------------------------------------------------------------------------------------------- the sounds' levels ----
# 1.6: one touch is as loud on every sound. The touch: one note in each of three octaves (C3, C4, C5 as played; a bass
# sounds an octave under), struck at 100 of 127, pressed to 0.72, held a second and let go; a kit: its first eight
# drums, one after another. The measure: the loudest 400 ms of it, K-weighted (ITU-R BS.1770's curve), at the output
# with a little DRIVE (0.15) and the sound's own SPACE, the three notes' mean. A pluck and a pad are then as loud at
# their loudest, which is how they sit beside each other. (fm1/test/levels.py prints the table and fits the levels.)
LV_TARGET = -14.7                               # LUFS: the loudest 400 ms of one note (the middle of 1.5's sounds)
LV_KIT_OVER = 1.5                               # LU: a kit sits this much over a pitched sound (as 1.5's kits did, about)
LV_PRESS = 91                                   # of 127: 0.72, the touch the other checks hold a note with


def kweight(freqs):
    """|H(f)|^2 of BS.1770's two filters (the shelf and the high-pass), as analogue prototypes: no rate to redo"""
    def biquad(f0, q, gain_db, kind):
        s = 1j * freqs / f0
        if kind == "shelf":
            a = 10 ** (gain_db / 40.0)
            return a * (a * s * s + np.sqrt(a) / q * s + 1) / (s * s + np.sqrt(a) / q * s + a)
        return s * s / (s * s + s / q + 1)
    return np.abs(biquad(1681.97, 0.7071752, 3.99984, "shelf") * biquad(38.1355, 0.500327, 0, "hp")) ** 2


def momentary(a, win=0.4, hop=0.1):
    """the loudness of each 400 ms of a (frames x 2), LUFS"""
    n, h = int(win * SR), int(hop * SR)
    k = kweight(np.fft.rfftfreq(n, 1.0 / SR))
    out = []
    for i in range(0, a.shape[0] - n + 1, h):
        p = 0.0
        for c in range(a.shape[1]):
            sp = np.abs(np.fft.rfft(a[i:i + n, c])) ** 2
            sp[1:-1] *= 2.0
            p += (sp * k).sum() / (n * n)
        out.append(-0.691 + 10 * np.log10(p + 1e-12))
    return np.array(out)


def lv_touch(name, sets=()):
    """-> the loudness of the sound under the touch (LUFS), the output's peak"""
    kit = "KIT" in name
    louds, pk = [], 0.0
    for nt in ((36,) if kit else (48, 60, 72)):
        s = ["set sound0 %d" % ix(name), "set slide_abs 1", "set drive 0.15"] + list(sets) + ["wait 50"]
        if kit:
            for d in range(8):
                s += ["midi 144 %d 100" % (36 + d), "wait 250", "midi 128 %d 64" % (36 + d), "wait 150"]
            s += ["wait 800"]
        else:
            s += finger(nt, 100, LV_PRESS, 64) + ["wait 1000"] + lift(nt) + ["wait 1200"]
        a = run(s, "lv")[0]
        louds.append(momentary(a).max())
        pk = max(pk, np.abs(a).max())
    return float(np.mean(louds)), float(pk)


def lv_want(name):
    return LV_TARGET + (LV_KIT_OVER if "KIT" in name else 0.0)


def check_levels():
    rows = [(nm,) + lv_touch(nm) for nm in NAMES]
    ok(len(rows) == 31, "levels: thirty-one sounds", "%d" % len(rows))
    off = sorted(((abs(l - lv_want(nm)), nm, l) for nm, l, _ in rows), reverse=True)
    ok(off[0][0] <= 0.3, "levels: one touch is as loud on every sound (a kit %.1f LU over): within 0.3 LU" % LV_KIT_OVER,
       ", ".join("%s %.1f" % (nm, l) for d, nm, l in off[:3]))
    pk = max(rows, key=lambda r: r[2])
    ok(pk[2] < 0.9, "levels: that touch leaves the output room", "%s %.2f" % (pk[0], pk[2]))
    # the level is the sound's own: the part's MIX level and the strike still move it
    a = lv_touch("GLASS KEYS")[0]
    b = lv_touch("GLASS KEYS", ["set level0 0.4"])[0]
    ok(4.5 < a - b < 7.5, "levels: MIX's level still sets a part against the others", "%.1f LU for half the level" % (a - b))


# -------------------------------------------------------------------------------------------- the sampled kit ----
# 1.6: KIT ARCADE, sixteen 8-bit samples on the squares the other kits have their drums on (fpm_kit_smp.h), played as
# a console's DAC played them. What a finger and the knobs do to the other kits they do to it.
def arc_table():
    src = open(os.path.join(APP, "fpm_kit_smp.h")).read()
    rows = re.findall(r'\{ "([A-Z0-9 ]+)", KS_\d+, (\d+), (\d+), (-?\d+), ([0-9.]+)f \}', src)
    return [(nm, int(n), int(rate), int(semis), float(g)) for nm, n, rate, semis, g in rows]


def arc_hit(d, sets=(), touch=None, tail=900, kit="KIT ARCADE"):
    """one drum of the kit, dry and with no DRIVE -> the sound (one side)"""
    s = ["set sound0 %d" % ix(kit), "set slide_abs 1", "set drive 0", "set space0 0"] + list(sets) + ["wait 50"]
    s += (touch or ["midi 144 %d 100" % (36 + d), "wait 60", "midi 128 %d 64" % (36 + d)]) + ["wait %d" % tail]
    return run(s, "arc")[0].mean(axis=1)


def arc_len(x, db=-40.0):
    """how long a hit lasts: from its first frame to the last one within db of its peak, in s"""
    e = np.abs(x)
    on = np.nonzero(e > e.max() * 10 ** (db / 20.0))[0]
    return (on[-1] - on[0]) / SR if len(on) else 0.0


def arc_loud(kit, d):
    s = ["set sound0 %d" % ix(kit), "set slide_abs 1", "set drive 0.15", "set space0 0", "wait 50"]
    for _ in range(3):
        s += ["midi 144 %d 100" % (36 + d), "wait 300", "midi 128 %d 64" % (36 + d), "wait 300"]
    return float(momentary(run(s + ["wait 500"], "arc")[0]).max())


def check_arcade():
    tb = arc_table()
    ok(len(tb) == 16 and len({t[0] for t in tb}) == 16, "arcade: sixteen drums, each with its own name", str([t[0] for t in tb]))
    # each square plays its sample, at its rate: as long as the sample is
    bad = []
    for d, (nm, n, rate, semis, g) in enumerate(tb):
        x = arc_hit(d)
        want = n / rate / 2 ** (semis / 12.0)
        got = arc_len(x, -46)
        if not (np.abs(x).max() > 0.05 and 0.6 * want <= got <= want + 0.02):
            bad.append("%s %.3f s (its sample %.3f s), peak %.2f" % (nm, got, want, np.abs(x).max()))
    ok(not bad, "arcade: each square plays its sample, at its rate", "; ".join(bad))
    # the kit's mix is KIT 808's: each drum as loud as the drum on its square there
    off = [(abs(arc_loud("KIT ARCADE", d) - arc_loud("KIT 808", d)), tb[d][0]) for d in range(16)]
    ok(max(off)[0] <= 1.0, "arcade: each drum as loud as KIT 808's on the same square (within 1 LU)", "%s %.1f LU" % (max(off)[1], max(off)[0]))
    # the finger: a glide up is a higher, shorter hit; SLIDE down a shorter and darker one
    snare = 36 + 2
    base = arc_hit(2)
    up = arc_hit(2, touch=["midi 0xE1 127 127", "midi 0x91 %d 100" % snare, "wait 60", "midi 0x81 %d 64" % snare])
    ok(arc_len(up) < 0.8 * arc_len(base) and centroid(up) > 1.15 * centroid(base), "arcade: a finger that glides up plays the drum higher and shorter",
       "%.3f s %.0f Hz, was %.3f s %.0f Hz" % (arc_len(up), centroid(up), arc_len(base), centroid(base)))
    low = arc_hit(2, touch=finger(snare, 100, None, 0) + ["wait 60"] + lift(snare))
    ok(arc_len(low, -30) < 0.7 * arc_len(base, -30) and centroid(low) < 0.9 * centroid(base), "arcade: SLIDE down makes the drum shorter and darker",
       "%.3f s %.0f Hz, was %.3f s %.0f Hz" % (arc_len(low, -30), centroid(low), arc_len(base, -30), centroid(base)))
    # held down hard after the hit, it rolls
    roll = arc_hit(2, sets=["set tempo 120"], touch=finger(snare, 100, 120, 64) + ["wait 1000"] + lift(snare), tail=600)
    e = np.array([np.abs(roll[i:i + 441]).max() for i in range(0, len(roll) - 441, 441)])
    hits = int(np.sum((e[:-1] > 0.3 * e.max()) & (e[1:] > 1.3 * e[:-1])))        # (the level jumps back up while it still rings)
    ok(hits >= 8, "arcade: a hard press after the hit rolls the drum", "%d more hits in a second" % hits)
    # the macros: KICK the kick lower and longer, SNAP the snare harder, GRIT fewer steps
    k0, k1 = arc_hit(0), arc_hit(0, sets=["set maca0 1"])
    ok(arc_len(k1) > 1.2 * arc_len(k0) and centroid(k1) < 0.9 * centroid(k0), "arcade: KICK makes the kick lower and longer",
       "%.3f s %.0f Hz, was %.3f s %.0f Hz" % (arc_len(k1), centroid(k1), arc_len(k0), centroid(k0)))
    s1 = arc_hit(2, sets=["set macb0 1"])
    ok(20 * np.log10(rms(s1) / rms(base)) > 2.0 and centroid(s1) > centroid(base), "arcade: SNAP makes the snare harder",
       "%.1f dB, %.0f Hz from %.0f" % (20 * np.log10(rms(s1) / rms(base)), centroid(s1), centroid(base)))
    g1 = arc_hit(2, sets=["set macc0 1"])
    steps = lambda z: len(np.unique(np.round(z[np.abs(z) > 1e-4] * 32768)))
    ok(steps(g1) < 0.3 * steps(base), "arcade: GRIT plays it at a lower rate with fewer steps", "%d levels, was %d" % (steps(g1), steps(base)))
    # two hits of a sampled drum are the same hit (no noise is drawn for it)
    two = arc_hit(2, touch=["midi 144 %d 100" % snare, "wait 10k", "midi 128 %d 64" % snare, "wait 128k", "midi 144 %d 100" % snare, "wait 10k",
                            "midi 128 %d 64" % snare], tail=740)        # (138 blocks apart: the same place in a block)
    n1 = int(np.argmax(np.abs(two) > 1e-4)); half = 138 * 256
    a, b = two[n1:n1 + 6000], two[n1 + half:n1 + half + 6000]
    ok(len(b) == 6000 and np.abs(a - b).max() < 2.5 / 32768, "arcade: two hits of a drum are the same hit, to the sample", "%.6f apart" % (np.abs(a - b).max() if len(b) == 6000 else -1))


# ---- (1.6) sections: four sets of the loops, a switch on the bar line, a copy that takes no memory, kept with the loops ----
SEC_X, SEC_Y, SEC_Z = 60, 64, 67                     # (keys 7, 11 and 14 of part 1)


def sec_base(more=()):
    """a loop of two bars (4.8 s: eight beats at 100) on part 1: a note at its top and one just after its second bar line"""
    return ["set sound0 %d" % ix("GLASS KEYS"), "set echo 0", "set reverb 0", "tap PART1", "wait 30", "tap REC", "wait 5",
            "key 7 100", "wait 100", "key 7 0", "wait 2400", "key 11 100", "wait 100", "key 11 0", "wait 2190", "tap REC",
            "mark closed", "wait 50", "print st"] + list(more)


def sec_loop_notes(tr, frm=0, to=1 << 62):
    return [(f, n) for f, n, _ in notes(tr, "L", 0) if frm <= f < to]


SEC_POOL = []                                        # (every look at the loop memory's count: 1 = right)


def sec_line(tr, i):
    f = lines(tr, "sec")[i]
    SEC_POOL.extend(int(x[11]) for x in lines(tr, "sec"))
    return {"at": int(f[1]), "on": int(f[3]), "next": int(f[5]), "has": int(f[7]), "free": int(f[9]), "own": int(f[13])}


def build_san():
    """the bench with the address and undefined-behaviour checkers (the kept loops' bytes changed at random: nothing may
    reach outside its memory)"""
    cc = os.environ.get("CC", "cc")
    host = HOST + "_san"
    cmd = [cc, "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-DFP_TEST_TRACE", "-o", host,
           os.path.join(HERE, "fphost.c"), os.path.join(APP, "fpm_engine.c"), os.path.join(APP, "fpm_play.c")]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return host if r.returncode == 0 else None


def check_sections():
    # a section asked for while the loops play comes on the next bar line, from its top, as a copy of the one left
    _, tr = run(sec_base(["wait 600", "print sec", "section 1", "wait 20", "print sec", "mark asked", "wait 2500", "print sec",
                          "wait 5200", "print st"]), "sec0")
    st = lines(tr, "st")[0]
    M, beats = int(st[5]), int(st[7])
    touch = [f for f, n, _ in notes(tr, "T", 0)]
    L = sec_loop_notes(tr)
    asked = marks(tr)["asked"]
    first = L[0][0]                                  # the top note's first time round (the loop's second round)
    after = [(f - first, n) for f, n in L if f > asked]
    ok(beats == 8 and abs(M - 4.8 * SR) < 2000, "sections: the bench's loop is two bars, eight beats", "%d frames, %d beats" % (M, beats))
    s0, s1, s2 = sec_line(tr, 0), sec_line(tr, 1), sec_line(tr, 2)
    ok((s0["on"], s0["next"], s0["has"]) == (0, -1, 1) and (s1["on"], s1["next"]) == (0, 1) and (s2["on"], s2["next"], s2["has"]) == (1, -1, 3),
       "sections: asked for while the loops play, B waits, and then is the loops", "%s %s %s" % (s0, s1, s2))
    ok(len(after) >= 3 and after[0][1] == SEC_X and abs(after[0][0] - M / 2) <= 32,
       "sections: it comes on the bar line, from its top (the top's note half a loop after A's, not the second bar's)",
       "%s, half a loop is %d" % (after[:3], M // 2))
    ok(len(after) >= 3 and after[1][1] == SEC_Y and abs(after[1][0] - after[0][0] - (touch[1] - touch[0])) <= 320 and after[2][1] == SEC_X
       and abs(after[2][0] - after[0][0] - M) <= 32, "sections: and plays on as the loop it was copied from, round after round", "%s" % (after[:4],))
    ok(s2["free"] == s0["free"], "sections: the copy takes no loop memory", "%d before, %d after" % (s0["free"], s2["free"]))
    ok(int(lines(tr, "st")[1][11]) == 2 and int(lines(tr, "st")[1][13]) == 1, "sections: B's part plays, with A's one layer")

    # a layer played into B is B's alone: A is as it was, and B has taken one piece of loop memory for its own
    dub = ["wait 600", "section 1", "wait 2500", "print sec", "tap REC", "wait 30", "key 14 100", "wait 100", "key 14 0", "wait 4800", "tap REC",
           "wait 100", "print sec", "print st", "mark dubbed", "wait 5000", "section 0", "mark toa", "wait 4900", "mark ina", "wait 9700",
           "print sec", "print st", "section 1", "mark tob", "wait 4900", "mark inb", "wait 9700", "print sec"]
    _, tr = run(sec_base(dub), "sec1")
    m = marks(tr)
    inb0 = {n for f, n in sec_loop_notes(tr, m["dubbed"], m["toa"])}
    ina = {n for f, n in sec_loop_notes(tr, m["ina"], m["tob"])}
    inb = {n for f, n in sec_loop_notes(tr, m["inb"])}
    s0, s1, s2 = sec_line(tr, 0), sec_line(tr, 1), sec_line(tr, 2)
    ok(inb0 == {SEC_X, SEC_Y, SEC_Z} and ina == {SEC_X, SEC_Y} and inb == {SEC_X, SEC_Y, SEC_Z},
       "sections: a layer played into B is B's alone, and is there when B comes back", "B %s, A %s, B %s" % (sorted(inb0), sorted(ina), sorted(inb)))
    ok(s1["free"] == s0["free"] - 64 and s2["free"] == s1["free"], "sections: B takes a piece of loop memory when it is played into, not before",
       "%d, then %d" % (s0["free"], s1["free"]))
    ok(int(lines(tr, "st")[1][13]) == 2 and int(lines(tr, "st")[2][13]) == 1 and (s2["on"], s2["has"]) == (0, 3), "sections: B has two layers, A its one")

    # stopped, a section is the loops at once; and a first loop still being recorded closes when a section is asked for
    _, tr = run(sec_base(["tap PLAY", "wait 100", "section 2", "wait 20", "print sec", "print st", "tap PLAY", "wait 300", "print st"]), "sec2")
    s0 = sec_line(tr, 0)
    ok((s0["on"], s0["next"], s0["has"]) == (2, -1, 5) and int(lines(tr, "st")[1][3]) == 0 and int(lines(tr, "st")[2][3]) == 1,
       "sections: with the loops stopped a section is the loops at once, and PLAY plays it", "%s" % s0)
    _, tr = run(["set sound0 %d" % ix("GLASS KEYS"), "tap PART1", "wait 30", "tap REC", "wait 5", "key 7 100", "wait 100", "key 7 0", "wait 1500",
                 "section 3", "mark asked", "wait 20", "print sec", "print st", "wait 4000"], "sec3")
    s0, st = sec_line(tr, 0), lines(tr, "st")[0]
    L = sec_loop_notes(tr)
    ok((s0["on"], s0["has"]) == (3, 9) and int(st[5]) > 60000 and int(st[11]) == 2 and len(L) >= 2 and abs(L[0][0] - marks(tr)["asked"]) < 1200
       and abs(L[1][0] - L[0][0] - int(st[5])) <= 32,
       "sections: a first loop being recorded closes where a section is asked for, and the section plays it from its top", "%s %s %s" % (s0, st[5], L[:2]))

    # a layer being played when the section goes is laid in the section left (the one gone to copies it with the rest)
    _, tr = run(sec_base(["wait 300", "tap REC", "wait 30", "key 14 100", "wait 100", "key 14 0", "wait 200", "section 1", "wait 2500", "print st",
                          "section 0", "wait 2500", "print st"]), "sec4")
    ok(int(lines(tr, "st")[1][13]) == 2 and int(lines(tr, "st")[2][13]) == 2 and int(lines(tr, "st")[1][11]) == 2,
       "sections: a layer being played is laid when its section goes, at the bar line")

    # kept and loaded again: every section's loops as they were, the shared pieces shared again; A alone is 1.4's format
    def heard(sections):
        o = []
        for s in sections:
            o += ["section %d" % s, "wait 20", "mark p%d" % s, "tap PLAY", "wait 4900", "tap PLAY", "wait 300", "mark q%d" % s]
        return o
    made = ["wait 600", "section 1", "wait 2500", "tap REC", "wait 30", "key 14 100", "wait 100", "key 14 0", "wait 4800", "tap REC", "wait 2500",
            "section 2", "wait 2500", "tap PLAY", "wait 300", "print sec"]
    def rounds_of(tr, secs):
        m = marks(tr)
        return [[(f - m["p%d" % s], n) for f, n in sec_loop_notes(tr, m["p%d" % s], m["q%d" % s])] for s in secs]
    _, t0 = run(sec_base(made + heard([0, 1, 2])), "sec5")
    _, t1 = run(sec_base(made + ["keep", "wait 20", "print sec", "print st"] + heard([0, 1, 2])), "sec6")
    k = lines(t1, "keep")[0]
    r0, r1 = rounds_of(t0, [0, 1, 2]), rounds_of(t1, [0, 1, 2])
    a, b = sec_line(t1, 0), sec_line(t1, 1)
    ok(k[5] == "2" and k[7] == "1" and k[9] == "1" and (b["on"], b["has"], b["free"]) == (a["on"], a["has"], a["free"]) and lines(t1, "st")[1][3] == "0",
       "sections: kept and loaded, the sections are there again, stopped, in the section that was on, in the memory they took", "%s, %s, %s" % (k, a, b))
    ok(r0 == r1 and len(r0[0]) == 3 and len(r0[1]) == 4 and len(r0[2]) == 4, "sections: and each plays as it did, to the frame", "%s / %s" % (r0, r1))
    ok(int(k[11]) >> 16 & 0xFC == 0 and int(k[11]) & 0xFFFF == 0x111 and int(k[11]) >> 16 & 3 == 2,
       "sections: with no section emptied the header is the one 1.6-dev6 wrote and reads (parts, the section that was on, nothing else)", "%#x" % int(k[11]))
    _, t2 = run(sec_base(["tap PLAY", "wait 300", "keep", "wait 20", "print sec"]), "sec7")
    k = lines(t2, "keep")[0]
    ok(k[5] == "1" and k[7] == "1" and k[9] == "1" and int(k[3]) == 16 + 20 + 20 + 16 + 8 * int(lines(t2, "st")[0][14]),
       "sections: loops in A alone are kept in 1.4's format (a header, the part's record, layer, lap and touches)", "%s" % k)

    # a section that was emptied stays empty: it is a copy only the first time it is gone to (REC held a second takes
    # B's one layer off). Its piece of loop memory is A's alone again, and A plays on as it was
    off = ["wait 600", "section 1", "wait 2500", "print sec", "btn REC 1", "wait 1100", "btn REC 0", "wait 100", "print sec", "print st",
           "section 0", "wait 5000", "print sec", "mark toa", "wait 4900", "section 1", "mark tob", "wait 4900", "mark inb", "print sec", "print st",
           "wait 9700", "mark endb", "section 0", "wait 4900", "mark ina", "wait 9700", "print sec"]
    _, tr = run(sec_base(off), "sec10")
    m = marks(tr)
    s0, s1, s2, s3, s4 = (sec_line(tr, i) for i in range(5))
    inb = sec_loop_notes(tr, m["inb"], m["endb"])
    ina = {n for f, n in sec_loop_notes(tr, m["ina"])}
    ok((s0["on"], s0["has"], s0["own"]) == (1, 3, 3) and (s1["on"], s1["has"], s1["own"]) == (1, 1, 3) and int(lines(tr, "st")[1][5]) == M,
       "sections: B's one layer taken off, B is empty, still B's own, and the first loop's length stays", "%s %s" % (s0, s1))
    ok((s3["on"], s3["has"]) == (1, 1) and not inb and int(lines(tr, "st")[2][13]) == 0 and int(lines(tr, "st")[2][3]) == 1,
       "sections: gone back to, an emptied section stays empty (it was a copy only the first time), and the clock runs on",
       "%s, %d notes in B" % (s3, len(inb)))
    ok(ina == {SEC_X, SEC_Y} and (s4["on"], s4["has"], s4["free"]) == (0, 1, s0["free"]), "sections: and A comes back as it was, in the memory it had",
       "%s %s" % (sorted(ina), s4))
    # kept and loaded, it is still empty and still its own (the second format says which sections are); a section
    # never gone to is a copy the first time, as before; and FX + PLAY twice forgets it all
    kept = ["wait 600", "section 1", "wait 2500", "btn REC 1", "wait 1100", "btn REC 0", "wait 100", "section 0", "wait 2500", "tap PLAY", "wait 300",
            "print sec", "keep", "wait 20", "print sec", "section 1", "wait 20", "print sec", "tap PLAY", "mark p", "wait 4900", "tap PLAY", "wait 300",
            "mark q", "section 0", "wait 20", "section 2", "wait 20", "print sec",
            "btn FX 1", "tap PLAY", "wait 30", "tap PLAY", "btn FX 0", "wait 50", "print sec"]
    _, tr = run(sec_base(kept), "sec11")
    k = lines(tr, "keep")[0]
    a, b, c, d, e = (sec_line(tr, i) for i in range(5))
    m = marks(tr)
    ok(k[5] == "2" and k[7] == "1" and k[9] == "1" and (b["on"], b["has"], b["own"], b["free"]) == (a["on"], a["has"], a["own"], a["free"]) == (0, 1, 3, a["free"])
       and int(k[11]) >> 18 & 15 == 2 and int(k[11]) & 0xFFFF == 1,
       "sections: an emptied section is kept as emptied (the second format, its bit in the header), and loaded it is that again", "%s, %s, %s" % (k, a, b))
    ok((c["on"], c["has"]) == (1, 1) and not sec_loop_notes(tr, m["p"], m["q"]), "sections: so after a restart it is still empty when gone to", "%s" % c)
    ok((d["on"], d["has"], d["own"]) == (2, 5, 7), "sections: a section never gone to is still a copy the first time (C, from A)", "%s" % d)
    ok((e["on"], e["has"], e["own"], e["free"]) == (0, 0, 0, 9600), "sections: FX + PLAY twice forgets which sections were their own", "%s" % e)

    # every loop gone (FX + PLAY twice): all the loop memory is free again, and it is A
    _, tr = run(sec_base(made + ["btn FX 1", "tap PLAY", "wait 30", "tap PLAY", "btn FX 0", "wait 50", "print sec", "print st"]), "sec8")
    s0 = sec_line(tr, 1)
    ok((s0["on"], s0["has"], s0["free"]) == (0, 0, 9600) and int(lines(tr, "st")[1][5]) == 0, "sections: FX + PLAY twice empties every section, and all the loop memory is free", "%s" % s0)

    # the kept bytes changed at random, 4000 times, under the address and undefined-behaviour checkers: what the check
    # lets through loads and plays, nothing reaches outside its memory, and no piece of loop memory is lost
    san = build_san()
    if san is None:
        ok(False, "sections: the bench builds with the address checker")
    else:
        fz = made + ["print sec", "keepfuzz 4000 20261217", "print sec", "btn FX 1", "tap PLAY", "wait 30", "tap PLAY", "btn FX 0", "wait 50", "print sec"]
        p = os.path.join(OUT, "sec9")
        open(p + ".txt", "w").write("\n".join(sec_base(fz)) + "\n")
        r = subprocess.run([san, p + ".txt", "-o", p + ".wav", "-t", p + ".trace", "-q"], capture_output=True, text=True)
        tr = open(p + ".trace").read().splitlines() if os.path.exists(p + ".trace") else []
        fzl = lines(tr, "keepfuzz")
        ok(r.returncode == 0 and len(fzl) == 1, "sections: 4000 kept images changed at random are refused or load and play, inside their memory",
           (r.stderr or "")[-400:])
        if r.returncode == 0 and len(fzl) == 1:
            a, b, c = sec_line(tr, 1), sec_line(tr, 2), sec_line(tr, 3)
            ok(b["free"] == a["free"] and b["has"] == a["has"] and c["free"] == 9600, "sections: and afterwards no piece of loop memory is lost",
               "%s passed the check; %s %s %s" % (fzl[0][5], a, b, c))
            ok(int(fzl[0][5]) > 100, "sections: (hundreds of the changed images pass the check, so loading and playing them was tried)", fzl[0][5])
    ok(len(SEC_POOL) > 20 and all(x == 1 for x in SEC_POOL), "sections: at every look each piece of loop memory is free or held as often as it is counted",
       "%d of %d" % (sum(SEC_POOL), len(SEC_POOL)))


# ------------------------------------------------------------------------------------------- the room's lines ----
# 1.7: the room keeps its eight lines in 16 bits, and each of the engine's steps now goes in at a scale of its own.
# Before, at one scale, a line held four times full level and no more (eight loud keys with SPACE and REVERB up ask
# for seven, the FX PAD's SPACE for ten) and cut the rest off square inside the loop; and a tail fell off a cliff
# 78 dB under full level.
def room_chord(level, volume, extra=()):
    keys = (36, 43, 48, 52, 55, 60, 64, 67)
    s = ["set sound0 %d" % ix("SWELL PAD"), "set echo 0", "set drive 0", "set reverb 1", "set space0 1",
         "set level0 %g" % level, "set volume %g" % volume, "wait 50"]
    s += ["midi 144 %d 127" % n for n in keys] + ["midi 208 127 0", "wait 1500"] + list(extra) + ["wait 3000"]
    return s + ["midi 128 %d 64" % n for n in keys] + ["xyoff 3", "wait 3000"]


def check_room():
    """(1.7) the room's lines hold what they are given, however loud, and a tail falls evenly to its end"""
    # Loud is quiet, only louder: the same chord with the part four times up in MIX and VOLUME four times down puts
    # the same on the effects' lines (the stems: what the room gives back, before the output's own rounding), if the
    # room's lines cut nothing off on the way
    for what, extra in (("eight hard keys with SPACE and REVERB up", ()),
                        ("and with the FX PAD's SPACE thrown in", ("xy 3 1 0.6 1",))):
        loud, soft = run_stems(room_chord(0.8, 0.1, extra), "room_loud")[1][:, 4:], run_stems(room_chord(0.2, 0.4, extra), "room_soft")[1][:, 4:]
        w = slice(SR, len(loud))
        d = 20 * np.log10(rms(loud[w] - soft[w]) / rms(loud[w]) + 1e-12)
        ok(rms(loud[w]) > 0.02 and np.abs(loud).max() < 0.98 and d < -50, "room: %s, the lines cut nothing off" % what,
           "apart %.1f dB, level %.3f, peak %.3f" % (d, rms(loud[w]), np.abs(loud).max()))
    # a soft note's tail: the 25 dB from 85 under full level to 110 under take what the 20 dB from 55 to 75 took, in
    # proportion (about 15 dB a second; at one scale they were gone in half a second), and then the tail ends
    a = run_f32(["set sound0 %d" % ix("MALLETS"), "set echo 0", "set drive 0", "set reverb 1", "set space0 1", "wait 50",
                 "midi 144 60 25", "wait 120", "midi 128 60 64", "wait 12000"], "room_tail")
    n = SR // 20
    e = 20 * np.log10(np.sqrt((a[:len(a) // n * n] ** 2).reshape(-1, n, 2).mean(axis=(1, 2))) + 1e-15)
    pk = int(np.argmax(e))
    under = lambda db: next((i for i in range(pk, len(e)) if e[i] < db), len(e)) * 0.05
    t55, t75, t85, t110 = under(-55), under(-75), under(-85), under(-110)
    want = 1.25 * (t75 - t55)
    ok(t75 - t55 > 0.8 and 0.8 * want <= t110 - t85 <= 2.0 * want, "room: a soft note's tail falls evenly from 85 dB under full level to 110 under",
       "55 under at %.2f s, 75 at %.2f s, 85 at %.2f s, 110 at %.2f s" % (t55, t75, t85, t110))
    ok(np.abs(a[-SR:]).max() == 0.0, "room: and then the tail ends", "%.2g in the last second" % np.abs(a[-SR:]).max())



# ---- (1.7) the fill ---------------------------------------------------------------------------------------------------
# While the loops play, FX + SEQ (the bench's "fill") has a kit play a fill from there to the next bar line, in place
# of what its loop would have played; a section that is asked for brings one along. The scripts here are timed in
# whole blocks, so a loop is to the frame what its script says: a beat of 104 blocks (26624 frames, 99.4 BPM), a bar
# of 416, a sixteenth of 26, and the first loop's top on block 6.
F_BEAT, F_TOP = 104, 6
F_BAR, F_STEP = 4 * F_BEAT, F_BEAT // 4


def fill_tl(ev):
    """[(block, command)] -> the script; a tap takes two blocks"""
    out, t = [], 0
    for b, cmd in sorted(ev, key=lambda x: x[0]):
        b = int(round(b))
        if b > t:
            out.append("wait %dk" % (b - t))
            t = b
        out.append(cmd)
        if cmd.startswith("tap "):
            t += 2
    return out


def fill_at(bar, step=0.0):
    """the block of a place in the music: bars counted from the first loop's top, steps in sixteenths"""
    return F_TOP + bar * F_BAR + int(round(step * F_STEP))


def fill_band(swing=0.5, s16=None, vel=100, sound="KIT 808", keys=True, early=0, beats=8, pre=()):
    """the first loop, on part 4, a kit: kick on 1 and 3, snare on 2 and 4, hats on the eighths (the off ones at `swing`
    of the beat; with s16 a second hat on the off sixteenths, at s16 of the way between the eighths), each `early`
    blocks before its place from the second beat on. Then, with keys, a loop on part 1: a note on 1 and 3 of each bar.
    -> (the events, the first bar that is all loops)"""
    ev = [(0, "set sound0 %d" % ix("GLASS KEYS")), (0, "set sound3 %d" % ix(sound)), (0, "set echo 0"), (0, "set reverb 0")]
    ev += [(0, c) for c in pre] + [(1, "tap PART4"), (F_TOP, "tap REC")]

    def hit(b, key, v=vel):
        b = F_TOP + b - (early if b > 4 else 0)
        ev.append((b, "key %d %d" % (key, v)))
        ev.append((b + 6, "key %d 0" % key))
    for b in range(beats):
        hit(b * F_BEAT + 1, 0 if b % 2 == 0 else 2)
        hit(b * F_BEAT + 1, 6, 70)
        hit(b * F_BEAT + 1 + round(swing * F_BEAT), 6, 60)
        if s16 is not None:
            hit(b * F_BEAT + 1 + round(swing * s16 * F_BEAT), 8, 50)
            hit(b * F_BEAT + 1 + round((swing + (1 - swing) * s16) * F_BEAT), 8, 50)
    end = F_TOP + beats * F_BEAT
    ev.append((end, "tap REC"))
    bar = beats // 4 if beats >= 4 else 1
    if not keys:
        return ev, bar
    ev += [(end + 3, "tap PART1"), (end + 8, "tap REC")]
    for b in range(0, beats, 2):
        ev += [(end + 12 + b * F_BEAT, "key 7 90"), (end + 30 + b * F_BEAT, "key 7 0")]
    ev += [(end + 8 + beats * F_BEAT, "tap REC"), (end + 14 + beats * F_BEAT, "tap PART4"), (end + 20 + beats * F_BEAT, "print st")]
    return ev, 2 * bar + 1


def fill_figures():
    """the seven figures as the engine has them: [[(drum, sixteen steps)]]"""
    src = open(os.path.join(APP, "fpm_engine.c")).read()
    body = src[src.index("static const fillrow FILLS"):src.index("#define FILL_CRASH")]
    figs = [re.findall(r'\{ (\d+), "([Xxo.]{16})" \}', l) for l in body.splitlines()[1:] if '"' in l]
    return [[(int(d), st) for d, st in f] for f in figs]


def fill_run(ev, name):
    a, st = run_stems(fill_tl(ev), name)
    tr = open(os.path.join(OUT, name + ".trace")).read().splitlines()
    return st, tr


def fill_hits(tr, top=F_TOP * 256):
    """the fill's hits: (bar, step of the bar as a number, drum, strike)"""
    bar = F_BAR * 256
    return [((f - top) // bar, ((f - top) % bar) / (F_STEP * 256.0), n - 36, v) for f, n, v in notes(tr, "I")]


def fill_late(tr, part=3):
    """how far the kit's hits on the beat sit after the first loop's beat, frames (as it was played into the loop)"""
    beat = F_BEAT * 256
    d = [(f - F_TOP * 256 + beat // 2) % beat - beat // 2 for f, n, _ in notes(tr, "T", part)]
    return float(np.mean([x for x in d if abs(x) < beat / 8]))


def fill_loop(tr, part, lo, hi, top=F_TOP * 256):
    """a part's loop notes from bar lo to bar hi: (frames into its bar, note)"""
    bar = F_BAR * 256
    return [((f - top) % bar, n) for f, n, _ in notes(tr, "L", part) if top + lo * bar <= f < top + hi * bar]


def check_fill():
    """(1.7) the fill: the kit's, to the bar line, in the loop's own time, with the band playing on"""
    figs = fill_figures()
    ok(len(figs) == 7 and all(len(f) >= 2 for f in figs), "fill: seven figures", "%d" % len(figs))
    beat, step, bar = F_BEAT * 256, F_STEP * 256, F_BAR * 256

    # asked for a third of the way into a bar: the first figure (the snare's roll) from the next step to the bar line,
    # on the loop's own beat (its hits sit a block or two after the first loop's), and a crash where the "one" is
    ev, b0 = fill_band()
    ask = fill_at(b0 + 1, 5) + 3
    st, tr = fill_run(ev + [(ask, "fill"), (ask + 2, "print fill"), (fill_at(b0 + 2, 1), "print fill"), (fill_at(b0 + 4), "print st")], "fill0")
    H = fill_hits(tr)
    late = fill_late(tr)
    want = sorted((s, d) for d, row in figs[0] for s in range(6, 16) if row[s] != ".")
    got = sorted((int(s), d) for b, s, d, v in H if b == b0 + 1 and d != 13)
    off = max([abs((s - int(s)) * step - late) for b, s, d, v in H if d != 13] + [0])
    ok(got == want and len(want) == 9, "fill: asked for in a bar, the snare's roll plays from the next step to the bar line", "%s, wanted %s" % (got, want))
    ok(off <= 48 and 200 < late < 600, "fill: on the loop's own beat, to the millisecond", "at most %.0f frames off; the loop's hits sit %.0f after the beat" % (off, late))
    crash = [(b, s) for b, s, d, v in H if d == 13]
    ok(len(crash) == 1 and crash[0][0] == b0 + 2 and abs(crash[0][1] * step - late) <= 48, "fill: and the crash lands where the loop's \"one\" is",
       "%s" % crash)
    f0, f1 = lines(tr, "fill")
    ok((int(f0[2]), int(f1[2])) == (4, 0), "fill: it is on until the bar line, and then over", "%s %s" % (f0[2], f1[2]))
    # meanwhile the kit's loop is silent, to an eighth of a beat before the line; the keys' loop plays on; and after
    # the line the kit's loop is back, its "one" too
    gone = [(f, n) for f, n in fill_loop(tr, 3, b0 + 1, b0 + 2) if (ask + 1) * 256 - F_TOP * 256 - (b0 + 1) * bar <= f < bar - beat // 8]
    before = fill_loop(tr, 3, b0 + 1, b0 + 2)
    ok(not gone and len(before) >= 3, "fill: the kit's loop is silent while it plays", "%d of its notes sounded; %d before it" % (len(gone), len(before)))
    ok(fill_loop(tr, 0, b0 + 1, b0 + 2) == fill_loop(tr, 0, b0 - 1, b0) and len(fill_loop(tr, 0, b0 + 1, b0 + 2)) == 2,
       "fill: the other part's loop plays on", "%s" % fill_loop(tr, 0, b0 + 1, b0 + 2))
    ok(fill_loop(tr, 3, b0 + 2, b0 + 3) == fill_loop(tr, 3, b0, b0 + 1) and len(fill_loop(tr, 3, b0 + 2, b0 + 3)) == 12,
       "fill: after the bar line the kit's loop is back, whole", "%d notes" % len(fill_loop(tr, 3, b0 + 2, b0 + 3)))
    # it gets louder as it goes, and ends as hard as the loop's hardest hit (a little over it)
    sn = [v for b, s, d, v in H if d == 2]
    hard = max(v for f, n, v in notes(tr, "L", 3))
    ok(all(sn[i] <= sn[i + 1] + 1e-6 for i in range(len(sn) - 1)) and sn[-1] > 1.8 * sn[0] and 1.0 <= sn[-1] / hard <= 1.12,
       "fill: it gets louder as it goes, and ends a little over the loop's hardest hit", "%s, the loop's hardest %.3f" % (["%.2f" % v for v in sn], hard))
    # heard: the kit's line is busier in the fill's bar than in a bar of the loop, and not out of all proportion
    k = st[:, 3]
    seg = lambda b: k[F_TOP * 256 + b * bar:F_TOP * 256 + (b + 1) * bar]
    lift = db(rms(seg(b0 + 1)) / rms(seg(b0)))
    ok(-1.0 < lift < 6.0 and np.abs(seg(b0 + 1)).max() < 2.0 * np.abs(seg(b0)).max(), "fill: its bar is about as loud as the loop's own (within 6 dB)",
       "%+.1f dB" % lift)

    # the seven figures in turn, each from the bar's second step (asked for just after the kit's "one"), and then the
    # first again; every hit is the figure's
    ev, b0 = fill_band(keys=False)
    asks = [fill_at(b0 + 2 * i) + 4 for i in range(8)]
    more = [(a, "fill") for a in asks] + [(a + 3, "print fill") for a in asks]
    st, tr = fill_run(ev + more + [(fill_at(b0 + 17), "print st")], "fill1")
    which = [int(l[2]) for l in lines(tr, "fill")]
    ok(which == [4 + 4 * (i % 7) for i in range(8)], "fill: the seven figures in turn, and then the first again", "%s" % which)
    H = fill_hits(tr)
    bad = []
    for i in range(8):
        want = sorted((s, d) for d, row in figs[i % 7] for s in range(1, 16) if row[s] != ".")
        got = sorted((int(s), d) for b, s, d, v in H if b == b0 + 2 * i)
        if got != want:
            bad.append((i, got, want))
    land = [(b - b0, int(s)) for b, s, d, v in H if d == 13 and (b - b0) % 2 == 1]
    ok(not bad and land == [(2 * i + 1, 0) for i in range(8)], "fill: each plays its own hits, and each ends in the crash", "%s %s" % (bad[:1], land))

    # asked for in the bar's last sixteenth, its last step gone by (a press meant for the "one", a moment early): the
    # fill is the bar's that begins at the line, the whole figure, its "one" in the place of the loop's; the kit's loop
    # plays to the line, and the crash is on the line after. A step and a half before the line it is still this bar's:
    # the figure's last hit, and the crash
    for name, before in (("half a step", F_STEP // 2), ("two blocks", 2)):
        ev, b0 = fill_band()
        ask = fill_at(b0 + 2) - before
        st, tr = fill_run(ev + [(ask, "fill"), (ask + 1, "print fill"), (fill_at(b0 + 2, 8), "print fill"), (fill_at(b0 + 3, 1), "print fill"),
                                (fill_at(b0 + 5), "print st")], "fill10")
        H = fill_hits(tr)
        want = sorted((s, d) for d, row in figs[0] for s in range(16) if row[s] != ".")
        got = sorted((int(s), d) for b, s, d, v in H if b == b0 + 2 and d != 13)
        stray = [(b, s, d) for b, s, d, v in H if b != b0 + 2 and d != 13]
        crash = [(b, int(s)) for b, s, d, v in H if d == 13]
        f = [int(l[2]) for l in lines(tr, "fill")]
        ok(got == want and not stray and crash == [(b0 + 3, 0)] and f == [4, 4, 0],
           "fill: asked for %s before the bar line, it is the whole of the bar that begins there, and the crash is on the line after" % name,
           "%s, wanted %s; elsewhere %s; crash %s; on %s" % (got, want, stray, crash, f))
        whole = fill_loop(tr, 3, b0 + 1, b0 + 2) == fill_loop(tr, 3, b0 - 1, b0) and len(fill_loop(tr, 3, b0 + 1, b0 + 2)) == 12   # (the loop is two bars)
        inside = [x for x in fill_loop(tr, 3, b0 + 2, b0 + 3) if x[0] < bar - beat // 8]
        ok(whole and not inside and fill_loop(tr, 3, b0 + 3, b0 + 4) == fill_loop(tr, 3, b0 + 1, b0 + 2),
           "fill: the bar before it is the loop's, whole, in the fill's bar the loop is silent, and after it it is back (%s)" % name,
           "the bar before whole: %s; %d of its notes in the fill's bar" % (whole, len(inside)))
    ev, b0 = fill_band()
    ask = fill_at(b0 + 1, 14.5)
    st, tr = fill_run(ev + [(ask, "fill"), (fill_at(b0 + 2, 1), "print fill"), (fill_at(b0 + 4), "print st")], "fill11")
    H = fill_hits(tr)
    ok(sorted((b, int(s), d) for b, s, d, v in H) == [(b0 + 1, 15, 2), (b0 + 2, 0, 13)] and int(lines(tr, "fill")[0][2]) == 0,
       "fill: asked for before the bar's last step, it is still this bar's: that step, and the crash", "%s" % sorted((b, int(s), d) for b, s, d, v in H))
    # with a section the late press is the line's: the section goes there, with the crash and no fill after it; and a
    # fill that waits for the line is called off like any other
    ev, b0 = fill_band()
    ask = fill_at(b0 + 2) - F_STEP // 2
    st, tr = fill_run(ev + [(ask, "section 1"), (fill_at(b0 + 2, 2), "print fill"), (fill_at(b0 + 2, 2), "print sec"), (fill_at(b0 + 4), "print st")], "fill12")
    H = fill_hits(tr)
    ok([(b, int(s), d) for b, s, d, v in H] == [(b0 + 2, 0, 13)] and int(lines(tr, "fill")[0][2]) == 0 and sec_line(tr, 0)["on"] == 1
       and len(fill_loop(tr, 3, b0 + 2, b0 + 3)) == 12,
       "fill: a section asked for that late goes at the line with the crash, and its first bar is the loop's", "%s" % [(b, int(s), d) for b, s, d, v in H])
    ev, b0 = fill_band()
    st, tr = fill_run(ev + [(ask, "fill"), (ask + 4, "section 1"), (fill_at(b0 + 2, 2), "print fill"), (fill_at(b0 + 2, 2), "print sec"),
                            (fill_at(b0 + 4), "print st")], "fill13")
    H = fill_hits(tr)
    ok([(b, int(s), d) for b, s, d, v in H] == [(b0 + 2, 0, 13)] and int(lines(tr, "fill")[0][2]) == 0 and sec_line(tr, 0)["on"] == 1,
       "fill: a fill that waits for the line, and then a section asked for: the crash is the line's, and no fill after it", "%s" % [(b, int(s), d) for b, s, d, v in H])
    ev, b0 = fill_band()
    st, tr = fill_run(ev + [(ask, "fill"), (ask + 4, "fill"), (ask + 6, "print fill"), (fill_at(b0 + 4), "print st")], "fill14")
    ok(not fill_hits(tr) and int(lines(tr, "fill")[0][2]) == 0 and len(fill_loop(tr, 3, b0 + 2, b0 + 3)) == 12,
       "fill: one that waits for the line is called off like any other: no hit, no crash, the loop plays", "%d hits" % len(fill_hits(tr)))

    # by a bar line the "one" sounds once, the loop's or the fill's. A loop's "one" does not sit where its other hits
    # do (a first loop's comes a moment after REC, the rest as they were played): here every hit but the loop's first is
    # three blocks ahead of its place, so on the whole the loop sits before the beat (found on the FM-1: a fill asked for
    # just before the line lost its "one", its time gone by, while the loop's own, a moment after the line, was the fill's
    # to silence). near(): the kit's hits within an eighth of a beat of a line, the loop's (L: its kick and its hat) and
    # the fill's kicks (I)
    def near(tr, b):
        t0 = F_TOP * 256 + b * bar
        return ([f - t0 for f, n, _ in notes(tr, "L", 3) if abs(f - t0) < beat // 8], [f - t0 for f, n, v in notes(tr, "I") if n == 36 and abs(f - t0) < beat // 8])
    for name, odd, before, loops, fills in (("the loop's top, its own \"one\" after the line", 0, F_STEP // 2, 0, 1),
                                            ("a line the loop's \"one\" comes before, asked for before that", 1, F_STEP // 2, 0, 1),
                                            ("a line the loop's \"one\" comes before, asked for after it", 1, 1, 1, 0)):
        ev, b0 = fill_band(keys=False, early=3)
        b1 = b0 + 2 + odd
        st, tr = fill_run(ev + [(fill_at(b1) - before, "fill"), (fill_at(b1, 8), "print fill"), (fill_at(b1 + 3), "print st")], "fill15")
        L, I = near(tr, b1)
        late = fill_late(tr)
        rest = sorted(int(round((f - F_TOP * 256 - b1 * bar) / float(step))) for f, n, v in notes(tr, "I") if n != 36 + 13 and f > F_TOP * 256 + b1 * bar + beat // 8)
        want = sorted(q for d, row in figs[0] for q in range(1, 16) if row[q] != ".")
        ok(late < -200 and (len(L) > 0, len(I)) == (loops > 0, fills) and (not I or abs(I[0] - late) <= 48) and rest == want and int(lines(tr, "fill")[0][2]) == 4,
           "fill: asked for just before %s: one \"one\", and the whole bar after it" % name,
           "the loop sits %.0f frames after the beat; by the line the loop's hits at %s, the fill's kicks at %s; then %s" % (late, L, I, rest))
    # and just after a line: asked for on the line itself or a block after it, the loop's "one" (a block after the line)
    # has not been heard, and the fill plays it; four blocks after, it has, and the fill begins with its next step
    for name, after, loops, fills in (("on the line itself", 0, 0, 1), ("a block after the line", 1, 0, 1), ("four blocks after the line", 4, 1, 0)):
        ev, b0 = fill_band(keys=False)
        st, tr = fill_run(ev + [(fill_at(b0 + 2) + after, "fill"), (fill_at(b0 + 5), "print st")], "fill16")
        L, I = near(tr, b0 + 2)
        crash = [(b, int(s)) for b, s, d, v in fill_hits(tr) if d == 13]
        ok((len(L) > 0, len(I)) == (loops > 0, fills) and crash == [(b0 + 3, 0)], "fill: asked for %s: one \"one\", and the fill is that bar's" % name,
           "by the line the loop's hits at %s, the fill's kicks at %s; crash %s" % (L, I, crash))
    # a loop with nothing on its "one": the fill asked for two blocks after the line still plays its own, at once
    ev = [(0, "set sound3 %d" % ix("KIT 808")), (0, "set echo 0"), (0, "set reverb 0"), (1, "tap PART4"), (F_TOP, "tap REC")]
    for b in range(8):
        ev += [(F_TOP + b * F_BEAT + F_BEAT // 2, "key 6 70"), (F_TOP + b * F_BEAT + F_BEAT // 2 + 6, "key 6 0")]
        if b % 2:
            ev += [(F_TOP + b * F_BEAT + 1, "key 2 100"), (F_TOP + b * F_BEAT + 7, "key 2 0")]
    ev += [(F_TOP + 8 * F_BEAT, "tap REC")]
    st, tr = fill_run(ev + [(fill_at(4) + 2, "fill"), (fill_at(7), "print st")], "fill17")
    L, I = near(tr, 4)
    ok(not L and len(I) == 1 and 2 * 256 <= I[0] <= 3 * 256 + 64, "fill: over a loop with nothing on its \"one\", the fill asked for just after the line plays its own",
       "the fill's kick %s frames after the line" % I)

    # the loop's own swing. A shuffle (the off eighths at two thirds of the beat): the fill's are there too, and its
    # off sixteenths halfway between; swung sixteenths under straight eighths: the fill's sixteenths swing as far
    for name, kw, e8, s16 in (("a shuffle", {"swing": 69.0 / 104}, 69.0 / 104, 0.5), ("swung sixteenths", {"s16": 0.615}, 0.5, 0.615),
                              ("a straight loop", {}, 0.5, 0.5)):
        ev, b0 = fill_band(keys=False, **kw)
        st, tr = fill_run(ev + [(fill_at(b0) + 4, "fill"), (fill_at(b0 + 1) + 4, "fill"), (fill_at(b0 + 2) + 4, "fill"), (fill_at(b0 + 4), "print st")], "fill2")
        H = [(s, d) for b, s, d, v in fill_hits(tr) if d != 13 and b >= b0 + 2]         # (the third figure, stops: hits on every kind of step)
        late = fill_late(tr)
        ph = (0.0, e8 * s16, e8, e8 + (1 - e8) * s16)                                   # where the loop's swing puts a beat's four steps
        err, subs = [], set()
        for s, d in H:
            t = s * step - late                                                          # frames into the bar, against the loop's own beat
            e, j = min((abs(t - (q + ph[j]) * beat), j) for q in range(5) for j in range(4))
            err.append(e)
            subs.add(j)
        ok(len(H) >= 8 and max(err) <= 200 and subs == {0, 1, 2, 3}, "fill: over %s the fill is in the loop's own swing" % name,
           "at most %.0f frames from where the loop's swing puts a step" % max(err + [0]))

    # a section asked for brings its fill: the hits, the crash on the new section's first beat, and the section is on
    ev, b0 = fill_band()
    ask = fill_at(b0 + 1, 8) + 2
    st, tr = fill_run(ev + [(ask, "section 1"), (ask + 3, "print fill"), (ask + 3, "print sec"), (fill_at(b0 + 2, 2), "print fill"),
                            (fill_at(b0 + 2, 2), "print sec"), (fill_at(b0 + 4), "print st")], "fill3")
    H = fill_hits(tr)
    s0, s1 = sec_line(tr, 0), sec_line(tr, 1)
    f0, f1 = [int(l[2]) for l in lines(tr, "fill")]
    ok((s0["on"], s0["next"], s1["on"], s1["next"]) == (0, 1, 1, -1) and (f0, f1) == (4, 0) and len([1 for b, s, d, v in H if b == b0 + 1]) >= 6
       and [(b, d) for b, s, d, v in H if d == 13] == [(b0 + 2, 13)], "sections: one asked for while a kit plays brings a fill, and its crash is the new section's first beat",
       "%s %s, fill %d %d, %d hits" % (s0, s1, f0, f1, len(H)))
    after = fill_loop(tr, 3, b0 + 2, b0 + 3)
    ok(len(after) == 12 and after == fill_loop(tr, 3, b0 - 1, b0), "fill: and the section plays from its top, the kit's loop with it", "%d notes" % len(after))
    # the section called off: its fill is called off too, the kit's loop is back before the line, and no crash
    ev, b0 = fill_band()
    ask = fill_at(b0 + 1, 2)
    st, tr = fill_run(ev + [(ask, "section 1"), (ask + 3, "print fill"), (fill_at(b0 + 1, 8), "section 0"), (fill_at(b0 + 1, 8) + 3, "print fill"),
                            (fill_at(b0 + 3), "print sec")], "fill4")
    H = fill_hits(tr)
    f0, f1 = [int(l[2]) for l in lines(tr, "fill")]
    back = [f for f, n in fill_loop(tr, 3, b0 + 1, b0 + 2) if f > 9 * step]
    ok((f0, f1) == (4, 0) and not [1 for b, s, d, v in H if d == 13 or (b == b0 + 1 and s > 8.5)] and len(back) == 4 and sec_line(tr, 0)["on"] == 0,
       "fill: a section called off takes its fill with it: the kit's loop is back, and no crash", "fill %d %d, %d loop notes after" % (f0, f1, len(back)))
    # the fill alone called off (FX + SEQ again): the section still comes, without one
    ev, b0 = fill_band()
    st, tr = fill_run(ev + [(ask, "section 1"), (fill_at(b0 + 1, 8), "fill"), (fill_at(b0 + 1, 8) + 3, "print fill"), (fill_at(b0 + 2, 2), "print sec")], "fill5")
    H = fill_hits(tr)
    ok(int(lines(tr, "fill")[0][2]) == 0 and sec_line(tr, 0)["on"] == 1 and not [1 for b, s, d, v in H if d == 13 or (b == b0 + 1 and s > 8.5)],
       "fill: called off by itself, the section still comes, with no fill and no crash", "%s" % sec_line(tr, 0))

    # no kit that plays, no fill: another sound on the part, the kit muted, the loops stopped
    for what, pre, more in (("a part that is no kit", ["set sound3 %d" % ix("MALLETS")], []), ("the kit muted", [], ["set mute3 1"]),
                            ("the loops stopped", [], ["tap PLAY"])):
        ev, b0 = fill_band(keys=False)
        ev = [(b, c) for b, c in ev if not c.startswith("set sound3")] + [(0, "set sound3 %d" % ix("KIT 808"))] if not pre else \
             [(b, pre[0] if c.startswith("set sound3") else c) for b, c in ev]
        ask = fill_at(b0 + 1, 2)
        st, tr = fill_run(ev + [(ask - 6, c) for c in more] + [(ask, "fill"), (ask + 3, "print fill"), (fill_at(b0 + 3), "print st")], "fill6")
        ok(int(lines(tr, "fill")[0][2]) == 0 and not notes(tr, "I"), "fill: %s, no fill" % what, "%d hits" % len(notes(tr, "I")))

    # a kit that plays a field and no loop: the fill takes the field's place too, straight, and the field plays on after
    ev = [(0, "set sound0 %d" % ix("GLASS KEYS")), (0, "set sound3 %d" % ix("KIT 808")), (0, "set echo 0"), (0, "set reverb 0"), (0, "set stay3 5"),
          (0, "set rate3 3"), (1, "tap PART1"), (F_TOP, "tap REC")]
    for b in range(0, 8, 2):
        ev += [(F_TOP + 2 + b * F_BEAT, "key 7 90"), (F_TOP + 20 + b * F_BEAT, "key 7 0")]
    end = F_TOP + 8 * F_BEAT
    ev += [(end, "tap REC"), (end + 3, "set mode 4"), (end + 4, "tap PART4"), (end + 10, "key 0 110"), (end + 10, "key 2 90"), (end + 10, "key 6 70"),
           (end + 60, "key 0 0"), (end + 60, "key 2 0"), (end + 60, "key 6 0")]
    ask = fill_at(5, 2) + 3
    st, tr = fill_run(ev + [(ask, "fill"), (ask + 3, "print fill"), (fill_at(8), "print st")], "fill9")
    H = fill_hits(tr)
    F = [((f - F_TOP * 256) // bar, ((f - F_TOP * 256) % bar) / float(step)) for f, n, _ in notes(tr, "F", 3)]
    during = [x for x in F if x[0] == 5 and 2.5 < x[1] < 15.4]
    ok(int(lines(tr, "fill")[0][2]) == 4 and len([1 for b, s, d, v in H if b == 5]) >= 8 and not during and len([1 for x in F if x[0] == 4]) >= 6
       and len([1 for x in F if x[0] == 6]) >= 6 and max(abs(s - round(s)) for b, s, d, v in H) * step <= 48,
       "fill: a kit that plays a field and no loop: the fill has the kit, on the beat, and the field plays on after it",
       "%d of the field's notes in the fill, %d the bar before, %d after" % (len(during), len([1 for x in F if x[0] == 4]), len([1 for x in F if x[0] == 6])))

    # a first loop of two beats is its own bar: the fill is the figure's last two beats
    ev, b0 = fill_band(keys=False, beats=2)
    half = 2 * F_BEAT
    ask = F_TOP + 4 * half + 4
    st, tr = fill_run(ev + [(ask - 30, "print st"), (ask, "fill"), (ask + 3, "print fill"), (F_TOP + 7 * half, "print st")], "fill7")
    H = [((f - F_TOP * 256) // (half * 256), ((f - F_TOP * 256) % (half * 256)) / float(step), n - 36) for f, n, v in notes(tr, "I")]
    want = sorted((s - 8, d) for d, row in figs[0] for s in range(9, 16) if row[s] != ".")
    got = sorted((int(s), d) for b, s, d in H if d != 13)
    ok(int(lines(tr, "st")[0][7]) == 2 and got == want and [(b, d) for b, s, d in H if d == 13] == [(5, 13)],
       "fill: a first loop of two beats is the bar: the figure's last two beats, and the crash on its top", "%s, wanted %s" % (got, want))

    # a kit loop laid over another part's first loop sits where it was played, here well before the beat: the crash
    # comes before the bar line, with the loop's "one", and that "one" is heard after the fill
    ev = [(0, "set sound0 %d" % ix("GLASS KEYS")), (0, "set sound3 %d" % ix("KIT 808")), (0, "set echo 0"), (0, "set reverb 0"), (1, "tap PART1"),
          (F_TOP, "tap REC")]
    for b in range(0, 8, 2):
        ev += [(F_TOP + 2 + b * F_BEAT, "key 7 90"), (F_TOP + 20 + b * F_BEAT, "key 7 0")]
    end = F_TOP + 8 * F_BEAT
    ev += [(end, "tap REC"), (end + 3, "tap PART4"), (end + 30, "tap REC")]
    for b in range(1, 9):                                # (a hit eight blocks, 46 ms, before each beat: the last is the "one")
        ev += [(end + b * F_BEAT - 8, "key %d 100" % (0 if b % 2 == 0 else 2)), (end + b * F_BEAT - 2, "key %d 0" % (0 if b % 2 == 0 else 2))]
    ev += [(end + 30 + 8 * F_BEAT, "tap REC"), (end + 40 + 8 * F_BEAT, "print st")]
    ask = fill_at(5, 2)
    st, tr = fill_run(ev + [(ask, "fill"), (fill_at(8), "print st")], "fill8")
    H = fill_hits(tr)
    kit = [f for f, n, _ in notes(tr, "L", 3)]
    early = float(np.mean([beat - (f - F_TOP * 256) % beat for f in kit]))
    crash = [bar - (s * step) if b == 5 else -1 for b, s, d, v in H if d == 13]
    one = [f for f in kit if abs(f - (F_TOP * 256 + 6 * bar)) < beat // 4]
    ok(len(crash) == 1 and 1500 < early < 4000 and abs(crash[0] - early) <= 64, "fill: over a kit loop played ahead of the beat, the crash comes ahead with it",
       "the loop %.0f frames ahead, the crash %s" % (early, crash))
    ok(len(one) == 1 and one[0] < F_TOP * 256 + 6 * bar, "fill: and the loop's early \"one\" is heard after it", "%s" % one)


# ------------------------------------------------------------------------ a loop shorter than the first (1.7.1) ----
# Over a field (or an arp in time) a first layer is 1, 2, 4 or 8 bars and waits for its end. One that still waits while
# another part's sets the first loop's length keeps its own when that goes into the first a whole number of times
# (rec_finalize): a loop half as long as the first. 1.7 and before refused such loops when they were kept: at the next
# power-on every loop was gone.
def short_base(kit):
    """part 1's first loop over a field: two bars (4 s at 120), with a note in it. While it waits for its end, part 2
    (or, with kit, part 4 with KIT 808) begins and ends a first layer of one bar; its kick comes just after the bar
    line that ends part 1's take. -> the script, up to 3 s after both loops play"""
    sc = field_pre(["set echo 0", "set reverb 0", "set sound3 %d" % ix("KIT 808")]) + paint_line([7, 11, 14]) + ["set mode 0", "wait 40"]
    sc += ["tap REC", "mark top", "wait 100", "key 9 100", "wait 200", "key 9 0", "wait 2900", "tap REC"]
    sc += ["tap PART%d" % (4 if kit else 2), "wait 20", "tap REC", "wait 600", "tap REC", "wait 130"]
    if kit:
        sc += ["key 0 110", "wait 60", "key 0 0", "wait 440", "key 2 100", "wait 60", "key 2 0"]
    else:
        sc += ["key 12 100", "wait 200", "key 12 0"]
    return sc + ["wait 3000", "print st"]


SHORT_A = 53 + 9                                     # the note played into part 1's take (the field's are others)


def short_st(tr, i=-1):
    f = lines(tr, "st")[i]
    return int(f[5]), [int(f[12 + 6 * p]) for p in range(4)], [int(f[13 + 6 * p]) for p in range(4)]   # the first loop, each part's length, its layers


def check_short():
    """(1.7.1) a loop that goes into the first one twice: kept and loaded, taken off and brought back, under a fill"""
    # kept and loaded (SAVE held, and the next power-on), both loops are back, and they play as far apart as before
    for kit in (0, 1):
        part = 3 if kit else 1
        _, tr = run(short_base(kit) + ["wait 6s", "tap PLAY", "wait 200", "mark kept", "keep", "wait 100", "print st", "tap PLAY", "wait 9s", "print st"],
                    "short%d" % kit)
        M, L, T = short_st(tr, 0)
        k = lines(tr, "keep")[0]
        m = marks(tr)
        ok(M == 176400 and L[0] == M and L[part] == M // 2, "short: over a field, a first layer that waits for its bar while a longer one ends keeps its bar (%s)"
           % ("a kit" if kit else "keys"), "first loop %d, the parts %s" % (M, L))
        ok(k[7] == "1" and k[9] == "1" and short_st(tr, 1) == (M, L, T), "short: kept and loaded, both loops are back (%s)" % ("a kit" if kit else "keys"),
           "%s, then %s" % (" ".join(k), short_st(tr, 1)))
        gaps = []
        for lo, hi in ((0, m["kept"]), (m["kept"], 1 << 62)):
            a = [f for f, n, _ in notes(tr, "L", 0) if lo <= f < hi and n == SHORT_A]
            b = [f for f, n, _ in notes(tr, "L", part) if lo <= f < hi and (n == 36 or not kit)]   # (the kit's kick; the keys' one note)
            gaps.append((b[-1] - a[-1]) % (M // 2) if a and b else None)
        ok(None not in gaps and abs(gaps[0] - gaps[1]) <= 2 * FP_SUB and len([1 for f, _, _ in notes(tr, "L", part) if f > m["kept"]]) >= (6 if kit else 3),
           "short: and they play as far apart as before (%s)" % ("a kit" if kit else "keys"), "%s frames apart" % gaps)

    # its one layer taken off (REC held), SEQ brings it back
    _, tr = run(short_base(0) + ["btn REC 1", "wait 1100", "btn REC 0", "wait 200", "print st", "mark off", "wait 4s", "mark back", "tap REDO", "wait 100",
                                 "print st", "wait 7s"], "short_redo")
    m = marks(tr)
    M, L, T = short_st(tr, 0)
    gone, back = short_st(tr, 1), short_st(tr, 2)
    heard = [f for f, _, _ in notes(tr, "L", 1)]
    ok(gone[1][1] == 0 and back == (M, L, T) and not [f for f in heard if m["off"] < f < m["back"]] and len([f for f in heard if f > m["back"]]) >= 3,
       "short: its layer taken off comes back with SEQ", "taken off %s, back %s" % (gone, back))

    # a fill asked for just after a bar line, with the kit's own kick on that line already heard: the fill leaves the
    # "one" to it. The kit's loop is at each of the first loop's two bar lines (1.7 does this too: a lap's round is
    # where its loop is now)
    pre = short_base(1) + ["mark here"]
    _, tr = run(pre, "short_f0")
    m = marks(tr)
    M, L, T = short_st(tr, 0)
    bar, beat = M // 2, M // 8
    kicks = [f for f, n, _ in notes(tr, "L", 3) if n == 36]
    line0 = m["top"] + ((kicks[-1] - m["top"] + bar // 2) // bar) * bar          # the bar line that kick sits by
    late = kicks[-1] - line0
    res = []
    for which in (0, 1):                                 # the first loop's top, and its middle
        n = (m["here"] - m["top"]) // M + 2
        line = m["top"] + n * M + which * bar
        ask = line + late + 3 * 256                      # three blocks after the kit's kick there
        _, tr = run(pre + ["wait %dk" % ((ask - m["here"]) // 256), "fill", "mark asked", "wait 3s", "print fill"], "short_f%d" % (1 + which))
        mm = marks(tr)
        own = [f - line for f, n, _ in notes(tr, "I") if n != 49]
        first = min(own) if own else None
        loop1 = [f - line for f, n, _ in notes(tr, "L", 3) if n == 36 and abs(f - line) < beat // 4]
        res.append((mm["asked"] - line, loop1, first, len(own)))
    ok(all(0 < late < beat // 8 and len(l1) == 1 and l1[0] < a and n >= 2 and first is not None and first > beat // 8 for a, l1, first, n in res),
       "short: a fill asked for just after a bar line leaves the \"one\" to a short kit loop's own kick, at both of the first loop's bar lines",
       "the kick %d frames after its line; asked, the loop's kicks by the line, the fill's first hit, its hits: %s" % (late, res))


# ---------------------------------------------------------------------------------- PLAY, STOP and random hands ----
def part_now(st, p=0):
    """a "st" line's part -> state, events"""
    f = st[11 + 6 * p:]
    return int(f[0]), int(f[3])


def check_play():
    """(1.7.1) PLAY while the first loop is recorded, over loops with no note in them, and what STOP lets go of"""
    glass = ["set sound0 %d" % ix("GLASS KEYS"), "set echo 0", "set reverb 0", "tap PART1", "wait 30"]
    hit = ["key 7 100", "wait 200", "key 7 0"]

    # in a first take PLAY closes it and it plays: before, the phrase began and was recorded
    a, tr = run(glass + ["tap REC", "wait 5"] + hit + ["wait 1300", "mark play", "tap PLAY", "wait 4s", "print st", "mark stop", "tap PLAY",
                         "wait 4s", "print st", "mark end"], "play_take")
    m = marks(tr)
    st, off = lines(tr, "st")
    ok(part_now(st) == (2, int(st[14])) and int(st[14]) > 0 and int(st[3]) == 1 and int(st[5]) > SR and not [f for f, _, _ in notes(tr, "T") if f >= m["play"]]
       and len([1 for f, _, _ in notes(tr, "L") if m["play"] <= f < m["stop"]]) >= 2,
       "play: PLAY in a first take closes it and it plays round, no phrase in it", "%s" % st)
    ok(int(off[3]) == 0 and rms(a[m["end"] - SR // 2:m["end"]]) < 1e-4, "play: and PLAY again stops it")

    # nothing played yet: no loop, no phrase
    _, tr = run(glass + ["tap REC", "wait 1500", "tap PLAY", "wait 2s", "print st"], "play_none")
    st = lines(tr, "st")[0]
    ok(part_now(st) == (0, 0) and int(st[5]) == 0 and not notes(tr, "T"), "play: PLAY in a first take with nothing played leaves no loop", "%s" % st)

    # REC twice with nothing played is a length, and nothing to play: PLAY, stopped, is the phrase
    _, tr = run(glass + ["tap REC", "wait 1500", "tap REC", "wait 500", "tap PLAY", "wait 300", "mark play", "tap PLAY", "wait 3s", "print st"], "play_hollow")
    ok(len([1 for f, _, _ in notes(tr, "T") if f >= marks(tr)["play"]]) > 6, "play: over loops with no note in them PLAY is the phrase, not silence")

    # over a field a take closes on its bar: PLAY before that stops, and the loop is there
    painted = glass + ["set mode 4", "wait 20", "key 7 100", "key 11 100", "wait 200", "key 7 0", "key 11 0", "set mode 0", "wait 20", "tap PART2", "wait 20"]
    _, tr = run(painted + ["tap REC", "wait 5"] + hit + ["wait 900", "tap PLAY", "wait 300", "print st", "tap PLAY", "wait 300", "print st",
                           "tap PLAY", "mark again", "wait 5s", "print st"], "play_field")
    a1, a2, a3 = lines(tr, "st")
    ok(part_now(a1, 1)[0] == 1 and part_now(a2, 1)[0] == 2 and int(a2[3]) == 0 and int(a3[3]) == 1
       and [1 for f, _, _ in notes(tr, "L", 1) if f >= marks(tr)["again"]] and not notes(tr, "T", 0)[2:],
       "play: a take that waits for its bar: PLAY closes it, PLAY again stops, PLAY plays it", "%s / %s" % (a1, a2))

    # (1.7.1) no loop, and a painted field plays by itself: PLAY is its stop (before: the phrase began on top of it, and
    # nothing but clearing the field ended it), it keeps its paint and nothing fades meanwhile, and PLAY has it play on
    # from its phrase's top; a layer or new paint has it play on too
    fld = field_pre(["set echo 0", "set reverb 0"]) + PAINT
    a, tr = run(fld + ["wait 900", "mark stop", "tap PLAY", "wait 9s", "print field 0", "mark play", "tap PLAY", "wait 50",
                       "print field 0", "wait 1750", "mark stop2", "tap PLAY", "wait 2317", "mark play2", "tap PLAY", "wait 1800", "mark end"], "play_rest")
    m = marks(tr)
    f, f1, f2 = notes(tr, "F"), *lines(tr, "field")
    quiet = [x for x in f if m["stop"] + 64 < x[0] < m["play"]] + [x for x in f if m["stop2"] + 64 < x[0] < m["play2"]]
    ok(len([1 for x in f if x[0] < m["stop"]]) >= 2 and not quiet and not notes(tr, "T")[3:] and rms(a[m["play"] - SR // 2:m["play"]]) < 1e-4
       and f1[6] == "-1" and f1[8] == "3" and f2[6] != "-1",
       "play: with no loop PLAY stops a painted field, and no phrase begins", "%d of its notes after STOP, %d notes of hands or the phrase, %.0f dB, %s" % (
           len(quiet), len(notes(tr, "T")), db(rms(a[m["play"] - SR // 2:m["play"]])), " ".join(f1[5:9])))
    _, tr = run(field_pre(["set stay0 0"]) + PAINT + ["wait 100", "tap PLAY", "wait 300", "print field 0", "wait 9s", "print field 0"], "play_rest_stay")
    f0, f1 = lines(tr, "field")
    ok(f0[8] == "3" and f1[6] == "-1" and f1[8:] == f0[8:], "play: a field that rests keeps its paint, and none of it fades (STAY BARS 1)",
       "%s / %s" % (" ".join(f0[5:]), " ".join(f1[5:])))
    g1 = [(round((x[0] - m["play"]) / 64), x[1]) for x in f if m["play"] <= x[0] < m["play"] + int(1.7 * SR)]
    g2 = [(round((x[0] - m["play2"]) / 64), x[1]) for x in f if m["play2"] <= x[0] < m["play2"] + int(1.7 * SR)]
    ok(len(g1) >= 4 and g1 == g2 and g1[0][0] <= 6, "play: and PLAY has it play on, each time from its phrase's top", "%s / %s" % (g1[:6], g2[:6]))
    _, tr = run(fld + ["wait 900", "tap PLAY", "wait 2s", "mark rec", "tap REC", "wait 1900", "print st", "print field 0"], "play_rest_rec")
    st, fl = lines(tr, "st")[0], lines(tr, "field")[0]
    ok(len([1 for x in notes(tr, "F") if x[0] >= marks(tr)["rec"]]) >= 3 and part_now(st)[1] >= 3,
       "play: a layer begun over a field that rests has it play on, and writes it down", "%s / %s" % (st, fl))
    _, tr = run(fld + ["wait 900", "tap PLAY", "wait 2s", "mark paint", "key 9 100", "wait 200", "key 9 0", "wait 1500", "print field 0"], "play_rest_paint")
    ok(len([1 for x in notes(tr, "F") if x[0] >= marks(tr)["paint"]]) >= 3, "play: and so does a note painted into it")

    # (1.7.1) a first loop of one bar: the phrase the dice count in is two of it, and PLAY begins the phrase at its top
    # whenever it comes (before: at its top or its middle, as the loop's count stood)
    sc = fld + ["wait 600", "set mode 0", "wait 20", "tap PART2", "wait 20", "tap REC", "wait 5", "key 4 100", "wait 150", "key 4 0", "wait 1200", "tap REC",
                "wait 3s", "print st"]
    for i, w in enumerate((700, 2700, 1500, 3900)):
        sc += ["tap PLAY", "wait %d" % w, "mark p%d" % i, "tap PLAY", "wait 4200"]
    _, tr = run(sc, "play_top")
    m, f = marks(tr), notes(tr, "F", 0)
    g = [[(round((x[0] - m["p%d" % i]) / 64), x[1]) for x in f if m["p%d" % i] <= x[0] < m["p%d" % i] + 4 * SR] for i in range(4)]
    ok(lines(tr, "st")[0][5] == "88200" and len(g[0]) >= 12 and g[1] == g[0] and g[2] == g[0] and g[3] == g[0],
       "play: over a first loop of one bar PLAY begins the field's phrase of two bars at its top, every time",
       "%s" % [[n for _, n in x[:8]] for x in g])

    # REC that waits for the bar of an arp: PLAY calls it off
    _, tr = run(glass + ["set arp0 1", "key 7 100", "wait 700", "tap REC", "wait 100", "tap PLAY", "wait 3s", "print st", "key 7 0"], "play_wait")
    st = lines(tr, "st")[0]
    ok(part_now(st)[0] == 0 and len([1 for _, n, _ in notes(tr, "T")]) > 10 and len({n for _, n, _ in notes(tr, "T")}) == 1,
       "play: REC that waits for the bar: PLAY calls it off, and no phrase begins", "%s, notes %s" % (st, sorted({n for _, n, _ in notes(tr, "T")})))

    # STOP is silence: a locked effect that holds a sound is let go, the others stay for the next PLAY; the tape runs again
    names = ["REPEAT 1", "REPEAT 1/2", "REPEAT 1/4", "RISE", "REVERSE", "TAPE STOP", "HALF", "DOUBLE", "WOBBLE", "CRUSH", "LOWPASS", "HIPASS",
             "GATE", "PUMP", "ECHO", "FREEZE"]
    holds = (0, 1, 2, 3, 7, 15)
    loop = glass + ["tap REC", "wait 5"] + hit + ["wait 300", "key 11 100", "wait 200", "key 11 0", "wait 300", "tap REC", "wait 700"]
    bad = []
    for i in range(16):
        a, tr = run(loop + ["lock %d 1" % i, "wait 900", "print fx", "mark stop", "tap PLAY", "wait 6s", "print fx", "mark play", "tap PLAY", "wait 2s", "mark end",
                            "print fx"], "play_lock")
        m = marks(tr)
        l = [int(x[5], 16) for x in lines(tr, "fx")]
        want = 0 if i in holds else 1 << i
        tail, heard = db(rms(a[m["play"] - SR // 2:m["play"]])), db(rms(a[m["play"]:m["end"]]))
        if l[0] != 1 << i or l[1] != want or l[2] != (0 if i == 5 else want) or tail > -70 or heard < -45:
            bad.append("%s: locked %s, %.0f dB after STOP, %.0f dB after PLAY" % (names[i], l, tail, heard))
    ok(not bad, "play: STOP is silence with any of the sixteen effects locked, those that hold a sound let go, and PLAY is heard", "; ".join(bad))
    a, tr = run(loop + ["set mode 5", "set xy1 1", "wait 20", "midi 0x91 61 100", "midi 0xD1 100 0", "wait 60", "midi 0x81 61 0", "wait 60", "midi 0x91 61 100",
                        "midi 0xD1 100 0", "wait 300", "midi 0x81 61 0", "wait 900", "print xy", "tap PLAY", "wait 6s", "mark end", "print xy"], "play_xy")
    on = [int(x[11]) for x in lines(tr, "xy")]
    ok(on == [2, 0] and rms(a[marks(tr)["end"] - SR // 2:]) < 1e-4, "play: the FX PAD's latched REPEAT goes with STOP too", "%s" % on)

    # a note ends the way it began: a pad in single-channel mode, a finger down while the FM-1 still asks it who it is
    _, tr = run(["set sound0 %d" % ix("SWELL PAD"), "wait 100", "midi 0x90 60 100", "wait 200", "set pad_link 1", "pad 0x80 60 0", "wait 4s", "print voices",
                 "pad 0x90 62 100", "wait 200", "print voices", "pad 0x80 62 0", "wait 4s", "print voices"], "play_link")
    v = [int(x[2]) for x in lines(tr, "voices")]
    ok(v == [0, 1, 0], "play: a finger down while the pad is being linked: its note ends", "%s" % v)


def check_hands():
    """(1.7.1) players who press, turn and slide anything, then let go and stop: fm1/test/randomtest.c, under the
    compiler's address and undefined-behaviour checkers"""
    cc = os.environ.get("CC", "cc")
    prog = os.path.join(OUT, "randomtest")
    cmd = [cc, "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-DFP_TEST_TRACE", "-o", prog, os.path.join(HERE, "randomtest.c"),
           os.path.join(APP, "fpm_engine.c"), os.path.join(APP, "fpm_play.c"), "-lm"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        ok(False, "hands: the random player builds", r.stderr[-400:])
        return
    four = [subprocess.Popen([prog, str(1 + 30 * k), "30", "20"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for k in range(4)]
    said = [p.communicate()[0] for p in four]
    ok(not any(p.returncode for p in four), "hands: 120 players press anything for 20 s; STOP is silence, no bad number, no hang", "\n".join(said)[-1500:])


CHECKS = [("v09", check_v09), ("sounds", check_sounds), ("density", check_density), ("drift", check_drift), ("field", check_field), ("ear", check_ear), ("motion", check_motion), ("qa", check_qa), ("lightpad", check_lightpad), ("pad", check_pad), ("grid", check_grid), ("fx", check_fx), ("fxk", check_fxk), ("xy", check_xy), ("fxpad", check_fxpad), ("mods", check_mods), ("macros", check_macros), ("stems", check_stems), ("levels", check_levels), ("arcade", check_arcade), ("sections", check_sections), ("room", check_room), ("fill", check_fill), ("short", check_short), ("play", check_play), ("hands", check_hands)]

if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "--v09":
        write_v09(sys.argv[2])
        sys.exit(0)
    clean = build()
    if sys.argv[1:] == ["--ref"]:
        write_ref()
        sys.exit(0)
    want = sys.argv[1:]
    for name, fn in CHECKS:
        if not want or any(w in name for w in want):
            fn()
    if not want:
        ok(clean, "the bench builds without a warning")
    print("check.py: %d checks, %d failed" % (ran, len(fails)))
    sys.exit(1 if fails else 0)
