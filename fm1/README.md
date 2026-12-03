# FINGERPAINT, FM-1 edition

FINGERPAINT as a firmware of its own for the M-VAVE FM-1: the MPE synth and loop pedal runs inside the FM-1, with
no computer and no VIBE FM. An MPE pad links to the FM-1 by Bluetooth MIDI or on its USB port, the FM-1's keys play
too, and the two can share the work in four ways. It is a separate build from the FINGERPAINT Vibe in this repository:
the same sounds and the same rules for the loops, cut to the FM-1's memory (8 voices at once instead of 20).

![FINGERPAINT on the FM-1's screen: two parts loop, two fingers play a third, an effect is held](docs/screen.png)

**Status: 0.9, not yet tried on a real FM-1.** It is tested in fm1-base's host simulator (five scripts press the
buttons and keys and send the pad's MIDI: 235 checks, and a picture of the screen at every step) and its package is
built on GitHub. Three things only an FM-1 can tell: how much of
the chip's time eight voices and the effects take, whether the pad pairs over Bluetooth, and whether it shows up on
the USB port behind a powered hub. Installing any firmware on an FM-1 is at your own risk; the way back is under
"Getting back".

It was written around the **ROLI Lightpad Block M**: the picture on the screen follows the pad's own 5 x 5 grid and its
small 4 x 4, 2 x 2 and one-pad grids. Any MPE controller works, and so does a plain MIDI keyboard.

## Linking the pad

Three ways, the first one with no cable at all:

1. **Bluetooth MIDI.** Switch the pad on, with nothing else connected to it. On the FM-1 press **GLO** (the PAD LINK
   page): the pad appears in the list. **SELECT** picks it, **SAVE** links it. The FM-1 remembers the pad and looks
   for it by itself for a minute at every power-on and after the link is lost (SETUP: AUTO LINK). **SAVE** on the
   linked pad lets it go.
2. **USB, behind a powered hub.** On the PAD LINK page turn **KNOB 1** to the right: the USB port becomes a host
   (USB PORT: A PAD). The FM-1 gives the port no power, so the pad needs a powered hub or a powered adapter between
   them. While the port hosts a pad the FM-1 is not a USB device: no computer sees it, and nothing can be installed
   over USB until the knob is turned back to COMPUTER. Press **SAVE** on the main page to keep the choice.
3. **Through a computer.** Plug both into a computer and route the pad's MIDI output to the FM-1's USB MIDI input
   ("FINGERPAINT FM-1"), all sixteen channels, in any MIDI router or DAW.

Nothing has to be set for a Lightpad Block M as it comes: MPE, a finger a channel on channels 2 to 16, a pitch bend
range of 48. MIDI channel 1 is taken for a keyboard. SETUP changes that (MPE: AUTO, EVERY CHANNEL, OFF; BEND RANGE).

## The first minute

1. **Touch the pad.** Part 1 plays GLASS KEYS. Press harder, glide sideways, slide up and down: the dot on the
   picture grows, moves and gets its spark.
2. **REC**, play a phrase, **REC** again. That is the first loop. It sets the length and the tempo.
3. **ENV** is part 2 (SUB PRESS, a bass: pressure opens it), **LFO** part 3 (SAW HERO, a lead), **EDIT** part 4
   (KIT 808: the pad's bottom left square is the kick). **REC** on each gives it a loop. **PRESETS** changes the
   selected part's sound (twenty of them).
4. **REC** on a part that plays adds a **layer**. Hold REC a second to take the last layer off; **SEQ** brings it
   back.
5. **Hold FX and press a white key** to punch an effect in. Let go and it snaps back. A double tap latches it.
6. **ARP** changes who plays what: see "Four ways to play".

## Four ways to play

| | The pad | The FM-1's keys |
| --- | --- | --- |
| **DUO** | plays the selected part | play it too (SETUP: KEYS PLAY can give them a part of their own) |
| **PAINT** | plays the selected part | are the loop pedal (black keys) and the sixteen effects (white keys) |
| **SHAPE** | one finger presses, bends and brightens the notes of the keys | play the notes |
| **SHAPE FX** | its squares punch the sixteen effects in, pressure being how deep | play the notes |

## The panel

| | |
| --- | --- |
| Keys | Play the selected part (a kit: the lowest key is its first drum). They feel velocity and pressure: leaning on a held key presses harder. **OCT-** and **OCT+** move them by octaves. |
| SEL, ENV, LFO, EDIT | Parts 1 to 4. With **FX** held: mute the part, or bring it back. |
| REC | The selected part's loop button. Empty: record, and REC again closes the loop. Playing: a new layer, and REC again lays it. Held a second: the last layer comes off. **FX + REC**: the part is empty again. |
| PLAY | Every loop from its top, or stop. **FX + PLAY**, twice: every part is empty again. |
| SEQ | The layer taken off comes back. |
| FX held | The keys are the loop pedal and the effects, as in PAINT (below). Tapped alone: the latched effects let go. |
| ARP | The way to play: DUO, PAINT, SHAPE, SHAPE FX. |
| SELECT | The part. On a list page: the row. |
| PRESETS | The selected part's sound. |
| KNOB 1 to 4 | The four values at the foot of the screen. **HOME** or **ALGORITHM** turns to the next page of them. |
| GLO | PAD LINK, then SETUP, then back. **HOME** goes back at once. |
| SAVE | Keeps the settings (it is lit while something has changed). On PAD LINK: links the picked pad, or lets the linked one go. |
| MASTER | The volume. |

The knobs' pages:

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| PLAY (the selected part) | TONE | SPACE (its share of echo and reverb) | PRESS (how much pressure does) | SLIDE (how much slide does) |
| SOUND (the selected part) | ATTACK | RELEASE | GLIDE (how far a glide bends) | PAN |
| MIX | PART 1 (its level) | PART 2 | PART 3 | PART 4 |
| FX | DEPTH (of the punch-in effects) | ECHO | REVERB | DRIVE |

The keys as the loop pedal (PAINT, or while FX is held):

- **The sixteen white keys**, left to right, are the effects: REPEAT 1, REPEAT 1/2, REPEAT 1/4, RISE, REVERSE,
  TAPE STOP, HALF, DOUBLE, WOBBLE, CRUSH, LOWPASS, HIPASS, GATE, PUMP, ECHO, FREEZE. Held: on. A double tap: latched,
  and another double tap lets it go.
- **The eleven black keys**, left to right: the loop buttons of parts 1 to 4 (each works as REC does), the mutes of
  parts 1 to 4, take a layer off, bring it back, play or stop.

The lights follow: a part's button is lit when it is selected, REC while a take runs, PLAY while the loops run, SAVE
while a change is unsaved. On the keys as a pedal, an effect that is on, a loop that plays (blinking while it records)
and a muted part are lit.

## The screen

The pad's picture is on the left: its grid with the scale lit (a kit: its sixteen drums; SHAPE FX: the effects), a
dot for every note that sounds, as big as it is pressed, moved by its glide, in its part's colour, and the paint it
leaves. The four parts are beside it: sound, what the loop does (EMPTY, REC, LOOP x3, LAYER 4, MUTED), where the
loop is, how loud the part is. Under them the four knobs, then two lines: the effects that are on, the tempo and the
keys' octave; the pad's link and how much of the chip's time the sound takes. When the chip runs out of time the
firmware plays fewer voices at once (MAX 6) and gives them back when there is room.

A screen reader ([fm1-reader](https://github.com/charlesvestal/fm1-reader)) hears the pages, the knobs and the
messages.

## SETUP

GLO twice. SELECT picks a row, any knob changes it, SAVE keeps it.

| Row | |
| --- | --- |
| WAY TO PLAY | as ARP |
| KEYS PLAY | THE SELECTED PART, or always PART 1 to 4 |
| KEY PRESSURE | OFF: a key plays as hard as it was struck, and stays there |
| AFTER THE FIRST PASS | PLAY, or NEXT LAYER: the take goes straight on into a second layer |
| MPE | AUTO (channel 1 a keyboard, 2 to 16 the pad), EVERY CHANNEL (channel 1 a finger too), OFF (all a keyboard) |
| BEND RANGE | AUTO (48, or what the pad says), 2, 12, 24, 48, 96 semitones |
| SLIDE | FROM THE TOUCH (where the finger landed), or FROM THE MIDDLE of the pad |
| PAD GRID | AS THE PAD (the picture follows what the pad plays), or one of the five grids set by hand |
| KEY, SCALE, GRID OCTAVE | the scale the 5 x 5 grid is laid out in: set them as on the pad |
| KEY VELOCITY, KEY PRESSURE FEEL | how the FM-1's own keys answer, -5 to +5 |
| BLUETOOTH | OFF switches the radio off |
| AUTO LINK | the pad linked last is looked for at power-on |
| USB PORT | COMPUTER, or A PAD (a host: see "Linking the pad") |
| VERSION | |

## Install

The package is `fingerpaint-fm1-<version>.fwsc`, built by this repository's `fm1-build` workflow (its run's
artifact, and a release once there is one). It installs like any FM-1 firmware: with a web installer for `.fwsc`
files in Chrome or Edge, or with M-VAVE's own updater. Its identity is `FM-1_953`.

## Getting back

- Any other firmware installs over FINGERPAINT the same way: the updater is fm1-base's and answers while FINGERPAINT
  runs, as long as the USB port is the computer's (PAD LINK, KNOB 1 to the left).
- If the FM-1 does not start twice in a row it comes up in **SAFE MODE**: no sound, only the updater. Install any
  firmware from there.
- **REC held at power-on** is the chip's own update mode, whatever the firmware does.

## Build

`fm1/build.sh host` builds the app for fm1-base's host simulator (a C compiler, Python 3 with Pillow) and runs the
scripts in `fm1/app/tests/`: the log, the screenshots and the recordings land in `fm1/out/host/`. The last picture of
`5_card.txt` is `fm1/docs/screen.png`, the picture above.

`fm1/build.sh` builds the package, `fm1/out/fingerpaint-fm1-<version>.fwsc`. It fetches fm1-base at a pinned commit
(and the felucca-bsp commit fm1-base pins) into `fm1/work/` and runs fm1-base's own build, which needs JieLi's Linux
toolchain and three files of JieLi's AC79 SDK: fm1-base's `tools/setup_toolchain.sh` fetches them, each checked
against a pinned hash. `.github/workflows/fm1-build.yml` does all of it on GitHub on every push that touches `fm1/`.

The sources: `fm1/app/fpm_engine.c` (the sound engine: voices, loops, effects; floats only, no maths library),
`fpm_play.c` (the player: what a finger, a key and a loop button mean in each way to play) and `app.c` (the panel,
the screen, the pad's link). The first two know no hardware and build anywhere.

## Licence and credits

FINGERPAINT's files are MIT (see [LICENSE](../LICENSE)), copyright Evan (ewlusky). The firmware is built on
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and
[felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita (both MPL-2.0), with fm1-base's own Bluetooth
stack by Henri David (used under MPL-2.0); a package also carries JieLi's boot files, as every FM-1 firmware does. All sounds are synthesized by the
firmware. No samples ship with it.

ROLI and Lightpad are trademarks of their owner, M-VAVE and FM-1 of theirs; this project is not affiliated with or
endorsed by either.
