# FINGERPAINT

An expressive MPE synth and loop station for **VIBE FM**, built with the VIBE FM SDK.

FINGERPAINT is made for a pressure pad. Every finger is its own voice: how hard it lands, how hard it presses, where it
glides, how it slides and how it leaves all shape the sound. Whatever you play can be kept as a loop that replays
**every move**, not only the notes, and you can stack layers on top like on a loop pedal, in four parts (keys, bass,
lead, drums). Sixteen punch-in effects mangle the lot.

It was written around the **ROLI Lightpad Block M**: it speaks the pad's own layout (its 5 x 5 note grid and the small
4 x 4, 2 x 2 and one-pad grids of its side button), and the picture on screen follows the pad by itself. Any MPE
controller works, and so do plain keys, the mouse and a touch screen.

*All sounds are synthesized by the firmware. No samples ship with it.*

![the stage](media/stage-lead.png)

Listen: [media/fingerpaint-demo.mp3](media/fingerpaint-demo.mp3) (54 s, played by a script the way the pad plays:
four loops, then the effects).

**On the FM-1 itself:** [fm1/](fm1/) is FINGERPAINT as a firmware of its own for the M-VAVE FM-1, with the pad linked
by Bluetooth MIDI or USB. It is a separate build (8 voices, the FM-1's panel and screen), and has things this Vibe
does not have yet: ten more sounds, and dice that thin a loop, let it wander, or play on the notes you painted; see
[fm1/README.md](fm1/README.md).

## Try it

1. Open the web player at <https://play.thefirmwarehub.com/> in Chrome or Edge.
2. **Choose a firmware ▾ → Load your own .wasm …** and pick `fingerpaint.wasm` (or drop the file onto the device).
3. **Power on**, then press **MIDI** in the top bar and allow MIDI. Leave **Channel: all**, or the pad's fingers
   (channels 2 to 16) are filtered away.
4. **Stage** in the top bar opens the big view. Touch the pad.

In a DAW: drop `fingerpaint.zip` onto the VIBE FM VST window and give the track an MPE input.

## The first minute

1. **Touch the pad.** Part 1 plays GLASS KEYS. Press harder, glide sideways, slide up and down. The **TOUCH** page
   (third key right of ENTER) shows the five things the pad tells: strike, press, glide, slide, lift.
2. **REC**, play a phrase, **REC** again. That is the first loop. It sets the length and the tempo (top right).
3. **A** turns to the next part: 2 is SUB PRESS (a bass, pressure opens it), 3 is SAW HERO (a lead), 4 is KIT 808
   (the pad's bottom left square is the kick). **REC** on each to give it a loop. **B** changes a part's sound.
4. **REC** on a part that plays adds a **layer**. Hold REC a second to take the last layer off again.
5. **Hold a pad of the VIBE (1 to 16)** to punch an effect in. Let go and it snaps back. Double tap to latch it.
6. **F1** changes who plays what: **PAINT** turns the keys into loop buttons and effects while the pad plays;
   **SHAPE** lets the keys play while one finger on the pad bends and swells them; **SHAPE FX** turns the pad's
   squares into the sixteen effects, pressure being how deep.

No pad at hand? Click and drag on the stage's grid: sideways glides, up and down slides, holding leans in, the mouse
wheel presses harder. The VIBE's keys play too.

## What the pad does

| Touch | What it is | What it does |
|---|---|---|
| **STRIKE** | how hard a finger lands | loudness and brightness of the note's start |
| **PRESS** | how hard it keeps pressing | swell, vibrato, the bow of a string, a drum roll: every sound has its own answer |
| **GLIDE** | moving sideways | bends the pitch, from pad to pad a semitone |
| **SLIDE** | moving up and down | the filter or the timbre, counted from where the finger landed |
| **LIFT** | how it leaves | a fast lift cuts the note short, a slow one lets it ring out |

The amounts are per part, on the **TOUCH** page (Press, Slide, Glide). A loop keeps all five for every note.

### The picture follows the pad

The grid on the display and on the stage is the pad's own:

| Pad grid | Notes | Good for |
|---|---|---|
| **5 x 5** | from C3 up, five pads a row. **ALL NOTES**: every semitone, the scale lit (how the pad comes). **IN KEY**: only the scale's notes | melodies, chords |
| **4 x 4** | sixteen notes from C2 | the sixteen drums of a kit, the sixteen effects in SHAPE FX |
| **2 x 2** | four notes from C2 | four big drum pads |
| **1 x 1** | one note, C2 | one big pad to lean on: pressure, glide and slide |

Press the pad's side button to change its grid and play a note or two: FINGERPAINT works out which grid it is from the
notes and from where the fingers land, and says so ("4 x 4 GRID, AS THE PAD PLAYS"). If you set the grid by hand
(**SETUP**, SHIFT held: **Pad grid**, **Grid notes**) it stays as you set it.

A kit always starts in the bottom left corner: kick, rim, snare, clap, and on along the rows. A bass sound sits an
octave under the pad, so the 5 x 5 plays it from C2.

If the lit pads on screen differ from the pad's own lights, set **Key** and **Scale** (TOUCH page, SHIFT held) to what
the pad uses. The pad comes in C major; FINGERPAINT starts in C minor pentatonic, which is kinder to a mouse. The notes
you hear are always the pad's.

## The four ways to play (F1)

| Mode | The pad | The keys |
|---|---|---|
| **DUO** | plays the selected part | play too (the selected part, or the one set under SETUP: Keys play) |
| **PAINT** | plays the selected part | **C D E F** = the loop buttons of parts 1 to 4 · **C# D# F# G#** = mute 1 to 4 · **G** = undo · **A and up** = the sixteen effects, held |
| **SHAPE** | one finger shapes what the keys play: sideways bends, pressure swells, up and down brightens | play the notes |
| **SHAPE FX** | its squares are the sixteen effects, from the bottom left; pressure is the depth | play the notes |

## The loop station

- Four **parts**, each with its own sound, level, pan and loop. **A** (or ◀ ▶) selects one, **B** changes its sound.
- A part's **loop button** is REC for the selected part, **SHIFT + F1 to F4** for parts 1 to 4, the part's tile on
  the display or on the stage, a pedal switch, or C D E F in PAINT.
- Empty part: press = **record**, press again = **play**. The first loop sets the length. Every other part's loop is as
  long as the first, or 2, 4 or 8 times as long; stop a little early or late and it closes on the bar by itself.
- Playing part: press = a new **layer** on top, press again to end it. Up to eight layers a part.
- **Hold** the loop button a second (or **F2 UNDO**): the last layer comes off. **F3 REDO** brings it back.
- **F4 MUTE** (or SHIFT + REC): the part goes quiet and keeps its place. **F6 CLEAR** twice: the part is empty again.
- **STOP** stops everything, **PLAY** starts all loops together. **SHIFT + STOP** twice clears every loop.
- **After rec** (FX page, SHIFT held): PLAY, or DUB to keep layering until you press again.
- A loop is made of moves, not sound: change a part's sound, tone or octave afterwards and the loop plays with it.
- Layers land where you heard them, also when the sound card is slow (the host's output latency is taken off).

## The punch-in effects

Hold one to punch it in, let go and it is gone. Several at once work. A double tap latches one, another double tap
lets it go. **Depth** (FX page, or an expression pedal) says how deep; in SHAPE FX the finger's pressure does.

| | | | |
|---|---|---|---|
| 1 **REPEAT 1** the last beat, again and again | 2 **REPEAT 1/2** half a beat | 3 **REPEAT 1/4** a quarter | 4 **RISE** a quarter that climbs |
| 5 **REVERSE** backwards | 6 **TAPE STOP** slows to a halt | 7 **HALF** half speed, an octave down | 8 **DOUBLE** double speed, an octave up |
| 9 **WOBBLE** a wobbling tape | 10 **CRUSH** bits and sample rate | 11 **LOWPASS** closes the top | 12 **HIPASS** thins the bottom |
| 13 **GATE** chops in time | 14 **PUMP** ducks on every beat | 15 **ECHO** throws everything into the echo | 16 **FREEZE** holds the room |

They sit on the VIBE's pads 1 to 16, on **F5** (the effect picked with **DATA**; DATA pushed latches it), on the FX
page's F keys, on the stage's tiles, on the keys from A up in PAINT and on the pad's squares in SHAPE FX.

## The sounds

| Keys | Bass | Lead | Pad | Drums |
|---|---|---|---|---|
| GLASS KEYS | SUB PRESS | SAW HERO | SWELL PAD | KIT 808 |
| NYLON | ACID SLIDE | PULSE HERO | TAPE STRINGS | KIT TIGHT |
| MALLETS | FM BASS | BREATH | CHOIR GLASS | KIT GLITCH |
| SQUEEZEBOX | RUBBER BASS | BOWED | SHIMMER | |
| | | | DRONE | |

Four kinds of voice make them: two oscillators through a filter, FM, a plucked and bowed string, and a drum kit.
SQUEEZEBOX, BREATH, BOWED and DRONE are driven by pressure: no pressure, little sound. SUB PRESS, ACID SLIDE and
PULSE HERO play one note at a time and glide between notes. In a kit, pressure after the hit rolls the drum.

## Controls

| Control | Does |
|---|---|
| **Pad (MPE)** | plays, shapes or punches effects, depending on the mode |
| **Keys** | notes, or in PAINT the loop buttons and effects |
| **F1 MODE** | DUO → PAINT → SHAPE → SHAPE FX |
| **F2 · F3 · F4 · F6** | undo · redo · mute · clear (press twice) for the selected part |
| **F5 PUNCH** | the picked effect while held (double tap: latch) |
| **REC** | the selected part's loop button. Held 1 s: undo. SHIFT + REC: mute |
| **SHIFT + F1 to F4** | the loop buttons of parts 1 to 4 |
| **PLAY · STOP** | all loops from the top · stop. SHIFT + STOP twice: clear everything |
| **Pads 1 to 16** | the sixteen effects while held (double tap: latch) |
| **A · B** | select the part · choose its sound |
| **◀ ▶** | previous / next part |
| **Encoders 1 to 4** | the four values on the page (SHIFT: the second row) |
| **DATA** | pick the effect for F5. **DATA push / ENTER**: latch it |
| **K1 to K6** | pages PLAY · SOUND · TOUCH · LOOP · FX · SETUP (again: back to PLAY). **MENU**: SETUP |
| **RETURN · HOME** | back to PLAY · what every control does on this page |
| **Pedal** | switch: the selected part's loop button (hold 1 s: undo) · expression: effect depth |
| **Touch / click on the display** | a tab opens it, the grid plays, a part's tile is its loop button, a value drags, the header's right end changes the mode |

### Pages

| Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
|---|---|---|---|---|
| **PLAY** | Tone | Press | Slide | Space |
| SHIFT | Glide | Octave | Level | Pan |
| **SOUND** | Tone | Attack | Release | Space |
| SHIFT | Octave | Level | Pan | |
| **TOUCH** | Press | Slide | Glide | Bend range |
| SHIFT | Slide (relative / absolute) | Key | Scale | Grid octave |
| **LOOP** | Level 1 | Level 2 | Level 3 | Level 4 |
| SHIFT | Pan 1 | Pan 2 | Pan 3 | Pan 4 |
| **FX** | the picked effect | Depth | Echo | Reverb |
| SHIFT | Drive | Volume | After rec | |
| **SETUP** | Mode | Surface (express / FX) | Keys play | MPE |
| SHIFT | Pad grid | Grid notes | Scale | FM-1 screen |

On the FX page F1 to F5 are REPEAT 1/2, REPEAT 1/4, REVERSE, TAPE STOP and LOWPASS, F6 the picked one.

## The stage

![four loops](media/stage-loops.png)

The stage (960 x 540) is the same instrument, big: the grid with every sounding voice in its part's colour and the
trail of its glide, the four parts with their loops, the sixteen effects, the mode. Everything on it is a control you
also have on the device:

- the grid: click and drag = one finger (sideways glide, up and down slide, hold = lean in, wheel = press harder)
- a part's tile: its loop button (hold a second: undo, SHIFT + click: mute)
- `<` `>`: the selected part's sound
- an effect's tile: punch it while held
- DUO · PAINT · SHAPE · SHAPE FX: the mode

In SHAPE the grid turns into the field the pad's finger moves in; in SHAPE FX into the effects' squares.

![SHAPE FX](media/stage-shapefx.png)

## Setting up the pad

Nothing has to be set for a Lightpad Block M as it comes: MPE, fifteen channels (2 to 16), a pitch bend range of 48
semitones, slide on controller 74, pressure as channel pressure. If yours is set up differently:

- **Bend range** (TOUCH page): what a full pitch bend means on your pad. A pad that announces it (RPN 0) sets it itself.
- **Slide** (TOUCH page, SHIFT): RELATIVE counts from where the finger landed, ABSOLUTE from the middle.
- **MPE** (SETUP): AUTO takes channel 1 as plain keys and 2 to 16 as fingers. ALL makes every channel a finger. OFF
  turns MPE off: the pitch wheel, the mod wheel and aftertouch then shape the keys' part.
- **Key, Scale, Grid octave, Pad grid, Grid notes**: only what the picture shows. The sound is always the pad's notes.
- The web player turns notes C2 to D#3 on MIDI channel 10 into its own sixteen pads. The pad's ninth finger plays on
  that channel; FINGERPAINT notices and plays it as the note it is.

## With an FM-1

With **VIBE FM Link** an FM-1 is the VIBE's hands: its keys, pads, knobs and buttons play FINGERPAINT, and its screen
shows the four parts and their loops (**FM-1 screen**: PICTURE; KNOBS leaves it to the host). Pad on one USB port,
FM-1 on the other: PAINT is made for that pair, the pad plays and the FM-1's keys run the loops and the effects.

## Build and test

```sh
sh tools/build.sh fingerpaint                         # in the VIBE FM SDK, with this folder beside its examples
node tools/vibe-check.mjs build/fingerpaint.wasm      # ends with PASSED
node fingerpaint/test/fptest.mjs build/fingerpaint.wasm fingerpaint/test/s_pad.mjs out/
```

`test/fptest.mjs` plays scripted touches into the firmware without a browser and writes the sound as a WAV and the
display and stage as PNGs. `S.finger()` in it sends what the pad's own note grid sends. The scenarios: `s_basic` (keys,
touches, pages), `s_pad` (the pad's four grids), `s_loop` and `s_edge` (the loop station), `s_shape` (SHAPE and
SHAPE FX), `s_lat` (loop timing, also with a late output), `s_full` (a part filled to its last move), `s_sounds`
(every sound once), `s_demo` (the demo recording).

## Good to know

- A part holds 60,000 moves. A normal loop uses a few hundred. When a part is full its take closes by itself and the
  display says so.
- A note's end comes without its speed on this platform, so LIFT is read from the pressure just before the finger left.
- Loops are not saved with the project yet; the sounds, levels and settings are.
- Runs at any sample rate and block size. Two flows: the sound never waits for the picture.

## Licence

MIT, © 2026 Evan (ewlusky). See [LICENSE](LICENSE).

Built with the VIBE FM SDK. VIBE FM is a trademark of its owner. ROLI and Lightpad are trademarks of their owner; this
firmware is an independent project and is not affiliated with or endorsed by them.
