# FINGERPAINT

An expressive MPE synth and loop station for **VIBE FM**, built with the VIBE FM SDK.

FINGERPAINT is made for a pressure pad. Every finger is its own voice: how hard it lands, how hard it presses, where it
glides, how it slides and how it leaves all shape the sound. Whatever you play can be kept as a loop that replays
**every move**, not only the notes, and you can stack layers on top like on a loop pedal, in four parts (keys, bass,
lead, drums). Sixteen punch-in effects mangle the lot, and in FX PAD the pad turns into four XY effects while the
keys play.

It was written around the **ROLI Lightpad Block M**: when the MIDI out reaches the pad, FINGERPAINT sets it up itself
(MPE, its sensitivities, the grid, key and scale on screen) in ROLI's own BLOCKS SysEx, and the pad's side button picks
the next part. Any MPE controller works, and so do plain keys, the mouse and a touch screen: the stage plays like a
Lightpad too.

*All sounds are synthesized by the firmware. No samples ship with it.*

![The stage while a demo plays itself in: a finger glides over the grid, two loops and a field run](media/stage-lead.png)

Watch: [media/fingerpaint-in-60-seconds.mp4](media/fingerpaint-in-60-seconds.mp4) (60 s, sound and picture
straight from 1.9.3, played with the mouse, no pad: the three demos playing themselves in, the FX PAD's zones (a filter
swept, the beat in slices), then one note sung into IN 1 and the loop singing it, and a layer played on the picture; the
voice is made up for the video).

Listen: [media/fingerpaint-demo.mp3](media/fingerpaint-demo.mp3) (60 s, played by a script the way the pad plays:
a drum loop, a bass loop, a field of GLASS HARP left to drift, a SYNC HERO lead that glides from note to note and
gets its vibrato late, then the effects and the dice).

**New in 1.8.0: FX PAD**, a sixth way to play (F1). The keys play and the pad, or the stage with the mouse, is four
XY effects, as on ROLI Studio's effects screen: a finger in a zone brings its effect in, where it is sets two of the
effect's controls and how hard it presses the third, and a double tap latches it. A filter, a repeat, a dub echo and a
room to start, eight to choose from: see [FX PAD](#fx-pad-four-xy-effects-f1). 1.7.2 made a LIVE take as loud as the
built-in sounds. What changed in every version is in [Version history](#version-history) at the end.

**On one page:** every control, page and touch is in [cheatsheet.md](cheatsheet.md).

**On the FM-1 itself:** [fm1/](fm1/) is FINGERPAINT as a firmware of its own for the M-VAVE FM-1, with the pad linked
by Bluetooth MIDI or USB (ten voices since its 1.5, the FM-1's panel and screen; see [fm1/README.md](fm1/README.md)). Both editions
play the same sound engine, `fm1/app/fpm_engine.c`: this one builds it with twenty voices and longer lines.

## Try it

1. Open [FINGERPAINT in the web player](https://play.thefirmwarehub.com/?fw=fingerpaint-vibe) in Chrome or Edge. It
   is in the player's own list, and the link opens it loaded and running. (For a build of your own, choose **Load
   your own .wasm …** at the end of that list, or drop the file onto the device.)
2. Press **MIDI** in the top bar and allow MIDI. Leave **Channel: all**, or the pad's fingers (channels 2 to 16) are
   filtered away.
3. Set **View** in the top bar to **Stage** for the big view. Touch the pad.

In a DAW: drop `fingerpaint.zip` onto the VIBE FM VST window and give the track an MPE input. FINGERPAINT follows the DAW
(4/4): before there is a loop its tempo is the DAW's, a first loop begins on the bar you press REC in and is 1, 2, 4
or 8 whole bars long, and starting, stopping, looping or moving the DAW takes the loops along, so they land where the
song is. (Measured in VIBE FM VST 0.9.1 at 97 BPM: every hit within 1 ms of the DAW's beat, pass after pass.) The demo
on PLAY waits until the DAW is stopped. A MIDI clock into the VIBE or the web player leads the same way, and so does a
modular's clock on CLK IN (below).

## The first minute

**No pad, or just curious? Press PLAY first** (the transport's ▶, the space bar in the web player, or the pink button on
the display and on the stage). With nothing recorded yet, FINGERPAINT plays itself in, a part at a time, in about 24
seconds: a drum loop, a bass whose notes swell with pressure, five notes painted into a FIELD that plays on and drifts,
a SYNC HERO lead that glides in and gets its vibrato late. Everything it plays is kept as real loops, so when it says
YOUR TURN (or as soon as you press REC, STOP or CLEAR, or play a note once the first loop is there; a note in the first
four seconds goes along and is kept with the drums) they are yours: hold the VIBE's pads 1 to 16 to punch effects in,
add layers, mute, clear with SHIFT + STOP twice. The demo sets the four parts' sounds, their knobs and their levels.

**There are three.** The button that says DEMO 2, beside the stage's tempo and at the top right of the display, or **SHIFT +
PLAY**, plays the next one in the place of the one before:

1. **FIRST TOUCH** (120 a minute): the one above.
2. **LONG GLIDES** (80): four fingers that never lift and bend each its own way from chord to chord, a slow kit with a held
   pad that rolls, a bass, and a lead that is one finger from its first note to its last.
3. **TWO STEP** (132): a small kit with its kick off the beat, an FM bass, an organ cut short, a voice whose vowel the
   finger's slide turns, and then the punch-in effects as a hand plays them, a stutter, a crush, a climb and a tape stop.

As soon as something of yours is recorded or painted beside a demo's loops, the button is gone and SHIFT + PLAY leaves them
alone; after SHIFT + STOP twice, PLAY plays the next one. After a demo the panel at the stage's bottom right says what to try,
until you have.

1. **Touch the pad.** Part 1 plays GLASS KEYS. Press harder, glide sideways, slide up and down. The **TOUCH** page
   (third key right of ENTER) shows the five things the pad tells: strike, press, glide, slide, lift.
2. **REC**, play a phrase, **REC** again. That is the first loop. It sets the length and the tempo (top right).
3. **A** turns to the next part: 2 is SUB PRESS (a bass, pressure opens it), 3 is SAW HERO (a lead), 4 is KIT 808
   (the pad's bottom left square is the kick). **REC** on each to give it a loop. **B** changes a part's sound.
4. **REC** on a part that plays adds a **layer**. Hold REC a second to take the last layer off again.
5. **Hold a pad of the VIBE (1 to 16)** to punch an effect in. Let go and it snaps back. Double tap to latch it.
6. **F1** changes who plays what: **PAINT** turns the keys into loop buttons and effects while the pad plays;
   **SHAPE** lets the keys play while one finger on the pad bends and swells them; **SHAPE FX** turns the pad's
   squares into the sixteen effects, pressure being how deep; **FIELD** keeps what you play painted, and it plays on.
7. **SHIFT** shows every page's second row of knobs: on PLAY the part's **DICE**, on SOUND its **MOTION**.

No pad at hand? Click and drag on the stage's grid: sideways glides, up and down slides, holding leans in, the mouse
wheel presses harder. The VIBE's keys play too.

## What FINGERPAINT does with the VIBE

| On the VIBE | In FINGERPAINT |
|---|---|
| MIDI in: an MPE pad, any MPE controller, plain keys | every finger is its own voice, shaped by how it strikes, presses, glides, slides and lifts; a ROLI Lightpad on the MIDI out is set up by itself (MPE, its sensitivities, the grid, key and scale) |
| The 480 × 320 touch screen | the page's values, the four parts and their loops; a tab opens, the grid plays, a part's tile is its loop button, a value drags |
| Sixteen pads | the sixteen punch-in effects while held (double tap: latch) |
| The pad, or the stage's grid, in FX PAD (F1) | four XY effects while the keys play: a finger in a zone brings its effect in, where it is sets two of its controls and its press the third; a double tap latches it; K5 twice picks what the zones are |
| The keys | notes, or in PAINT the loop buttons and effects |
| Encoders 1 to 4 and DATA | the four values of the page (SHIFT: its second row); DATA picks the effect F5 punches and walks PACKS |
| The audio input (IN 1) | LIVE: a note you sing or play becomes the selected part's sound, tuned and looped |
| Media: card, stick, folder | PACKS: ROLI NOISE packs and any folder of `.sfz` files, one sound per part |
| The stage (Playground, plugin) | the whole instrument at 960 × 540: the grid plays with the mouse or a finger, the parts, the effects, the FX PAD's four zones, PLAY THE DEMO |
| MIDI out | what sounds, as MPE, the way a Lightpad sends it |
| The DAW or a MIDI clock | the tempo, the bars, start and stop: loops land where the song is |
| CV OUT, GATE OUT | the selected part to a modular: the gate while a note is held, CV its pitch at 1 V an octave with the glide (or the press, or the slide) |
| CLK IN | a modular's clock, or your taps, leads the tempo and the loops |
| VIBE FM Link | an FM-1's keys, pads, knobs and buttons play FINGERPAINT, and its screen shows the parts and their loops |
| A pedal | switch: the selected part's loop button (held: undo); expression: effect depth |
| Any sample rate | 22.05 to 192 kHz in any block size; half the voices on a second core where the host has one |
| HOME | what every control does on this page |

## What the pad does

| Touch | What it is | What it does |
|---|---|---|
| **STRIKE** | how hard a finger lands | loudness and brightness of the note's start |
| **PRESS** | how hard it keeps pressing | swell, vibrato, the bow of a string, a drum roll: every sound has its own answer |
| **GLIDE** | moving sideways | bends the pitch, from pad to pad a semitone |
| **SLIDE** | moving up and down | the filter or the timbre, counted from where the finger landed |
| **LIFT** | how it leaves | a fast lift cuts the note short, a slow one lets it ring out |

The amounts are per part: Press and Slide on the **PLAY** page, Bend (how far a glide bends) on **SOUND**. A loop
keeps all five for every note.

### The pad and the picture agree

With a Lightpad on the MIDI out, FINGERPAINT sets the pad's grid itself: the 4 x 4 for a kit, the 5 x 5 for the rest
(IN KEY or ALL NOTES as **Grid notes** says), and the pad's side button moves to the next part. Without one, the grid on
the display and on the stage is still the pad's own:

| Pad grid | Notes | Good for |
|---|---|---|
| **5 x 5** | from C3 up, five pads a row. **ALL NOTES**: every semitone, the scale lit (how the pad comes). **IN KEY**: only the scale's notes | melodies, chords |
| **4 x 4** | sixteen notes from C2 | the sixteen drums of a kit, the sixteen effects in SHAPE FX |
| **2 x 2** | four notes from C2 | four big drum pads |
| **1 x 1** | one note, C2 | one big pad to lean on: pressure, glide and slide |

An MPE pad FINGERPAINT cannot reach (its MIDI out goes elsewhere, or another kind of pad): change its grid and play a
note or two, and FINGERPAINT works out which grid it is from the notes and from where the fingers land, and says so
("4 x 4 GRID, AS THE PAD PLAYS"). If you set the grid by hand
(**TOUCH**, SHIFT held: **Pad grid**, **Grid notes**) it stays as you set it, also the next time.

A kit always starts in the bottom left corner: kick, rim, snare, clap, and on along the rows. A bass sound sits an
octave under the pad, so the 5 x 5 plays it from C2.

A Lightpad FINGERPAINT set up always shows the screen's key and scale. Another pad, or one it cannot reach: if the lit
pads on screen differ from the pad's own lights, set **Key** and **Scale** (TOUCH page) to what the pad uses. The pad comes in C major; FINGERPAINT starts in C minor pentatonic, which is kinder to a mouse. The notes
you hear are always the pad's.

## The six ways to play (F1)

| Mode | The pad | The keys |
|---|---|---|
| **DUO** | plays the selected part | play too (the selected part, or the one set under SETUP: Keys play) |
| **PAINT** | plays the selected part | **C D E F** = the loop buttons of parts 1 to 4 · **C# D# F# G#** = mute 1 to 4 · **G** = undo · **A and up** = the sixteen effects, held |
| **SHAPE** | one finger shapes what the keys play: sideways bends, pressure swells, up and down brightens | play the notes |
| **SHAPE FX** | its squares are the sixteen effects, from the bottom left; pressure is the depth | play the notes |
| **FIELD** | plays the selected part and paints what it plays into the part's field | play and paint too |
| **FX PAD** | four XY effects, a zone a quarter: a finger brings its zone's effect in, moving and pressing play it (below) | play (as in DUO) |

In PAINT the VIBE's own keys count from their lowest key, whatever octave they are moved to. A keyboard on MIDI counts
by the notes' names, in every octave: C D E F, C# D# F# G# and G as above, **A** = the effect DATA picked, **A#** =
redo, **B** = play / stop.

## FX PAD: four XY effects (F1)

In FX PAD the keys play and the pad is four effects, a zone in each quarter, as on ROLI Studio's effects screen. Put a
finger in a zone and its effect comes in (the filter sweeps in over a tenth of a second, the others at once); move it
and the effect follows, sideways and up and down being two of its controls; press harder and the third goes further.
Let go and the effect is gone, the echo's and the room's tails ringing on. A **double tap** on a zone latches it where
the finger left it, and another double tap lets it go; **SHIFT + F5** (or SHIFT + ENTER, or ALL OFF on the stage) lets
every latched zone and effect go, and STOP lets a latched REPEAT go. A finger on a latched zone moves it, and it stays
latched where that finger leaves it. Two fingers in a zone: the newer leads. Two zones of the same effect: the one
touched last leads.

They start as FILTER (top left), REPEAT (top right), DUB ECHO (bottom left) and SPACE (bottom right). Each zone can be
any of eight:

| Effect | Sideways | Up and down | Press |
|---|---|---|---|
| **FILTER** | left of the middle a low-pass closes to 85 Hz, right of it a high-pass climbs to 12.8 kHz | resonance | drives the filter |
| **REPEAT** | the slice: a beat at the left to a sixteenth of one | its pitch, an octave either way in semitones | chops it shorter |
| **DUB ECHO** | time, a sixteenth to a quarter | feedback | throws more in |
| **SPACE** | the room's size, to a tail of about 20 s | brightness | throws more in |
| **WOBBLE** | speed | depth | flutter |
| **CRUSH** | sample rate | bits, 8 down to 2 | mix |
| **DRIVE** | how hard, at the same loudness | tone, dark at the bottom | cuts the lows before it |
| **GATE** | chops a beat, 1 to 8 | how long each is | how far down between |

- **What a zone is**: **K5** twice opens the FX page's FX PAD tab: encoders 1 to 4 are zones 1 to 4, and its four
  tiles play like the zones. On the stage the `<` `>` in a zone's top corners. In a DAW: the parameters Zone 1 to 4.
- **A Lightpad** FINGERPAINT set up turns into one big pad (a glide of 48 across it, its slide counted from the
  bottom), so it knows where a finger is, and FINGERPAINT GRID shows the four zones in their effects' two colours, a
  finger's trail in its zone's colour; a latched zone pulses, with a white light where it holds. Holding the side
  button still gives the sixteen punch-in effects.
- **Another MPE pad**: the note picks the zone (C, C#, D, D#, and round again), the glide is sideways (12 semitones
  either way across) and the slide up and down.
- **The stage**: drag in a zone; the mouse wheel presses harder; a double-click latches.
- The sixteen punch-in effects still work beside the zones (where both are the same effect, the punch-in wins).

## FIELD, DICE and MOTION

**FIELD.** What you play on the pad or the keys still sounds, and is also painted into the selected part's field: up
to twelve notes, each as heavy as it was struck, and heavier the longer it is held or leaned on. Take your hands away
and the field plays on by itself, a step at a time (**RATE**, 1/4 to 1/32), by dice whether a step sounds and which
note it plays. The field listens to how you played: notes played one after another are a line, and it goes on from
the notes it has just played the way you went on from them, joining your steps in new ways rather than playing the
line back; notes struck together are a chord, and from those it picks by weight, the ones you leaned on most often. Paint fades over **STAY** (1 to 16 bars, or ALWAYS) unless you play it
again. **STOP** lays a field to rest and its paint waits, until PLAY or until you paint on. On the display and the stage
the painted notes glow on their pads, as bright as they are heavy; the one that sounds flares. Before there is a loop the field goes by SETUP's **Tempo**; after, by the loops' clock.
**REC writes the field down**: a layer recorded while it plays gets its notes as they were heard, and the loop plays on
in its place (a first loop over a field is whole bars of its tempo). **F6 CLEAR** twice on a part with a field and a
loop takes the field and leaves the loop; again empties the part. **SHIFT + STOP** twice clears every loop and field.

**DICE** (PLAY page, SHIFT held) belongs to the selected part, and is worked out from a number, never drawn: the same
number gives the same result every time round.

- **Density**: how much of the part plays. Turned down, a loop's soft notes go first, the same ones every round; turn
  it back up and they are all there again. In a field it is the share of steps that sound, the bar's first beat last.
- **Drift**: how far the part wanders. At 0 every round is the same; turned up, some notes take new dice now and
  then, and a change is heard again before the next one comes.
- **Rate** and **Stay**: the field's step and how long its paint lasts.
- **Dice** (FX page, SHIFT held): the part's number, 1 to 99. Another number is another way through the same loop or
  paint; the old number is the old way again.

**MOTION** (SOUND page, SHIFT held), for the selected part:

- **Glide**: every note slides in from the part's last one, in this time (OFF to 600 ms). On the grid the note's dot
  slides from pad to pad.
- **Vibrato**, **Tremolo**: a pitch wobble and a level pulse, in step, that come in after **Delay** (up to 1.2 s), as
  a held note in a chip-game lead.

## The loop station

- Four **parts**, each with its own sound, level, pan and loop. **A** (or ◀ ▶) selects one, **B** changes its sound.
- A part's **loop button** is REC for the selected part, **SHIFT + F1 to F4** for parts 1 to 4, the part's tile on
  the display or on the stage, a pedal switch, or C D E F in PAINT.
- Empty part: press = **record**, press again = **play**. The first loop sets the length. Every other part's loop is as
  long as the first, or 2, 4 or 8 times as long; stop a little early or late and it closes on the bar by itself.
- Playing part: press = a new **layer** on top, press again to end it. Up to eight layers a part.
- **Hold** the loop button a second (or **F2 UNDO**): the last layer comes off. **F3 REDO** brings it back.
- **F4 MUTE** (or SHIFT + REC): the part goes quiet and keeps its place. **F6 CLEAR** twice: the part is empty again.
- **STOP** stops everything, the fields too, and what is latched and holds a sound; **PLAY** starts all of it together.
  A note you hold sounds on over it; **STOP** once more lets every note go, also one whose end never came. **SHIFT + STOP**
  twice clears every loop and field.
- REC and then **STOP** with nothing played leaves no loop; REC twice does, an empty one of that length to play into. PLAY
  from the top of loops with no note in them is the demo, and when every part that has something is muted it says which.
- **A DAW's project keeps what you played**, with the sounds and the knobs: every loop with its layers, the fields' paint,
  what is latched (but for what STOP lets go of). It comes back stopped, and PLAY or the DAW's start goes on with it.
- **After rec** (FX page, SHIFT held): PLAY, or DUB to keep layering until you press again.
- A loop is made of moves, not sound: change a part's sound, tone or octave afterwards and the loop plays with it.
- Layers land where you heard them, also when the sound card is slow (the host's output latency is taken off).

## The punch-in effects

Hold one to punch it in, let go and it is gone. Several at once work. A double tap latches one, another double tap
lets it go; so does **STOP**, a DAW's too, with those that hold a sound or the tape: REPEAT, RISE, DOUBLE, FREEZE and
TAPE STOP (PLAY sets a latched TAPE STOP running as well). The others stay latched for the next PLAY.
**Depth** (FX page, or an expression pedal) says how deep; in SHAPE FX the finger's pressure does,
and pressing on an effect's key or pad takes it deeper. In the effects that repeat or turn the sound around, and in
FREEZE, the left half blends the effect with what plays, the middle is the effect itself, and the right half pushes it:
repeats, REVERSE and HALF lower, DOUBLE higher, FREEZE over what plays. Pressure never bends these four out of tune:
a firm press takes them a whole octave, a lighter one leaves them where DEPTH has them.

| | | | |
|---|---|---|---|
| 1 **REPEAT 1** the last beat, again and again | 2 **REPEAT 1/2** half a beat | 3 **REPEAT 1/4** a quarter | 4 **RISE** a quarter that climbs |
| 5 **REVERSE** backwards | 6 **TAPE STOP** slows to a halt | 7 **HALF** half speed, an octave down | 8 **DOUBLE** double speed, an octave up |
| 9 **WOBBLE** a wobbling tape | 10 **CRUSH** bits and sample rate | 11 **LOWPASS** closes the top | 12 **HIPASS** thins the bottom |
| 13 **GATE** chops in time | 14 **PUMP** ducks on every beat | 15 **ECHO** throws everything into the echo | 16 **FREEZE** holds the room |

They sit on the VIBE's pads 1 to 16, on **F5** (the effect picked with **DATA**; DATA pushed latches it), on the FX
page's F keys, on the stage's tiles, on the keys from A up in PAINT and on the pad's squares in SHAPE FX.
**SHIFT + F5** (or SHIFT + ENTER, or ALL OFF on the stage) lets go of every latched effect at once.

## The sounds

| Keys | Bass | Lead | Pad | Drums |
|---|---|---|---|---|
| GLASS KEYS | SUB PRESS | SAW HERO | SWELL PAD | KIT 808 |
| NYLON | ACID SLIDE | PULSE HERO | TAPE STRINGS | KIT TIGHT |
| MALLETS | FM BASS | BREATH | CHOIR GLASS | KIT GLITCH |
| SQUEEZEBOX | RUBBER BASS | BOWED | SHIMMER | |
| **DRAWBARS** | **GROWL BASS** | **SYNC HERO** | DRONE | |
| **CHIP KEYS** | | **SWARM** | **VOWELS** | |
| **GLASS HARP** | | **CHAOS** | **HIVE** | |
| | | | **EMBERS** | |

Thirty, in five kinds; the SOUND page shows one kind at a time (tap a kind, then a sound; **B** steps through all).
Two oscillators through a filter, FM, a plucked and bowed string and a drum kit make the first twenty. The ten new
ones (bold) come from the FM-1 edition: six wavetables (DRAWBARS, CHIP KEYS, GLASS HARP, GROWL BASS, SYNC HERO,
VOWELS) that PRESS and SLIDE move through, SWARM and HIVE (five sawtooths that pull on each other; pressure pulls them
into one voice), CHAOS and EMBERS (a wave of twelve points that wanders). SQUEEZEBOX, BREATH, BOWED and DRONE are driven
by pressure: no pressure, little sound. SUB PRESS, ACID SLIDE, GROWL BASS and PULSE HERO play one note at a time. In a
kit, pressure after the hit rolls the drum.

## Packs: your own sample packs, NOISE style (VIBE, SDK 13)

The SOUND page's sixth tab, **PACKS** (or K2 on the SOUND page), reads sample packs from a folder at run time: the
VIBE's card or a stick, the folder you give the browser or the plugin. Nothing of a pack is ever built into the
firmware. DATA walks the list, ENTER opens a folder or a pack and loads a sound into the **selected part's own slot**
(PACK 1-4, one per part, so each part can hold a different pack sound). The part plays it at once.

- **ROLI NOISE packs as their zips unpack** (a folder with `<pack>.manifest`): each melodic sound is an Equator preset;
  FINGERPAINT follows the sampler module that is switched on to its sample set (`Equator/Samples/<set>/<set>.sfz`,
  FLAC or WAV) and sets STRIKE, PRESS, GLIDE, SLIDE and LIFT from what the preset wires them to. A kit (`.Multisynth`)
  plays the samples of its `.Multisynth.resources` folder, pad for pad as its patches name them, with velocity layers
  from the file names; a 2 x 2 kit fills the pad in quarters, as NOISE showed it.
- **NOISE's colours**: every sound brings its `.colours`. A melodic sound lights the Lightpad with its two-colour
  gradient (root white, out-of-scale notes dim), a kit lights each pad in its own colour; the list shows them too.
- **Sounds with no samples** (Equator presets that are synth only, kits of synth patches, sets from a library that is
  not in the pack) stay in the list, dimmed, marked SYNTH or NOT HERE.
- **Any other folder of `.sfz` files** works too (SFZ: regions, groups, keys, velocities, loops, offsets, volume,
  tune, transpose; samples FLAC or WAV, 8-32 bits, any rate, mono or stereo).
- **Room**: each slot holds 4 M samples (95 s at 44.1 kHz). A bigger sound is fitted, and the loader says how: one
  velocity layer, then (sustained sounds) half the rate and fewer zones, or (one-shots) shorter samples with a fade.
- **After a restart** each part's pack sound loads again by itself once its card is there (`fingerpaint.packs`
  remembers the pack's folder and the sound's name).
- Loading runs a slice a frame, so the sound never stops while a pack loads; the old sound in that slot stops first.
- **Checked against real packs**: `tools/packs/packcheck.mjs` runs the firmware's own loader over a folder of packs on a
  computer (read only) and loads and plays every sound. Over twenty NOISE packs (272 sounds): all 157 sounds that have
  samples load and sound, 78 of them fitted, the slowest in about 5 s; 92 are synth only and 23 name samples their
  pack doesn't have. Kits' SampIndex is the file's number in all 22 sample kits.

## LIVE: sing or play into IN 1 (VIBE)

The SOUND page's seventh tab, **LIVE** (K2 three times: SOUND, PACKS, LIVE), takes a note from **IN 1** and makes it
the **selected part's sound**. ENTER (or a tap on the tab, or the stage's **LIVE** button) and it listens:

1. It waits for you: the take begins when IN 1 rises well over what the room sounded like (and over -38 dBFS), with
   the 60 ms from just before, so the start of your note is in it. The bar shows IN 1's level and the line it has to
   cross.
2. It stops when you stop (0.6 s under -28 dB of your loudest), at 8 seconds, or on ENTER.
3. It finds the note's pitch (YIN in up to 24 windows across the note; a held note's pitch is the average of the
   windows that agree, so a singer's vibrato swings round the right note) and tunes the take to it: sing an A a little
   flat and the A key plays a true A. When you held one note, it loops a whole number of its periods in
   the steady middle with a cross-fade baked in, so a key held for ten seconds sounds for ten seconds. A phrase that
   moves plays while held; a short hit with no pitch (a clap, a beatbox kick) plays whole however short the tap.
4. The part plays it at once on the pad, the keys, the grid and in its loops, with the part's ATTACK, RELEASE,
   OCTAVE, PRESS, SLIDE and the effects on it, as loud as the built-in leads (its held part is brought to about -20 LUFS
   on a held note, never made louder than it came). The tab shows the take's outline with its loop lit.

DATA on the LIVE tab says what is plugged into IN 1: **MIC** (the start), **LINE** or **GUITAR** (the VIBE's input
stage; the browser and the plugin take what they get). In the browser IN 1 is the microphone or your audio interface:
press **Audio input** at the top (the player asks first, because a laptop's own microphone hears its speakers: use
headphones); until then the tab says **NO INPUT YET**. In the plugin IN 1 is the instrument's sidechain input.

Each part has its own slot (the same four slots as PACKS): a take replaces a pack's sound there and the other way
round. A take is kept in the store (`fingerpaint.live1` to `live4`, up to 8 s at up to 64 kHz) and comes back with
its part after a restart, with no card or folder needed.

## Controls

| Control | Does |
|---|---|
| **Pad (MPE)** | plays, shapes, paints or punches effects, depending on the mode |
| **Keys** | notes, or in PAINT the loop buttons and effects |
| **F1 MODE** | DUO → PAINT → SHAPE → SHAPE FX → FIELD → FX PAD |
| **F2 · F3 · F4 · F6** | undo · redo · mute · clear (press twice) for the selected part |
| **F5 PUNCH** | the picked effect while held (double tap: latch) |
| **SHIFT + F1 to F4** | the loop buttons of parts 1 to 4 (on every page) |
| **SHIFT + F5 · SHIFT + ENTER** | every latched effect off (and every latched FX PAD zone) |
| **REC** | the selected part's loop button. Held 1 s: undo. SHIFT + REC: mute |
| **PLAY · STOP** | all loops from the top · stop. SHIFT + STOP twice: clear every loop and field. SHIFT + PLAY: another demo, as long as nothing of yours is recorded |
| **Pads 1 to 16** | the sixteen effects while held (double tap: latch) |
| **A · B** | select the part · choose its sound |
| **◀ ▶** | previous / next part |
| **Encoders 1 to 4** | the four values on the page (SHIFT: the second row; the header says which). Pushed, or clicked on the web player: the value as it came · again: yours |
| **DATA** | pick the effect for F5. **DATA push / ENTER**: latch it |
| **K1 to K6** | pages PLAY · SOUND · TOUCH · LOOP · FX · SETUP (again: back to PLAY; SOUND: its PACKS tab, then LIVE; FX in FX PAD: its FX PAD tab). **MENU**: SETUP |
| **ENTER on LIVE** | listen for a take from IN 1 into the selected part · again: stop it (or call it off). DATA: MIC · LINE · GUITAR |
| **RETURN · HOME** | back to PLAY · what every control does on this page |
| **Pedal** | switch: the selected part's loop button (hold 1 s: undo) · expression: effect depth |
| **Touch / click on the display** | a tab opens it, the grid plays, a part's tile is its loop button, a value drags, the header's right end changes the mode |

### Pages

Every value is on one knob of one page, and nowhere else. The part's values are the selected part's.

| Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
|---|---|---|---|---|
| **PLAY** | Tone | Press | Slide | Space |
| SHIFT: DICE | Density | Drift | Rate | Stay |
| **SOUND** | Attack | Release | Octave | Bend |
| SHIFT: MOTION | Glide | Vibrato | Delay | Tremolo |
| **TOUCH** | Bend range | Slide (relative / absolute) | Key | Scale |
| SHIFT: GRID | Grid octave | Grid notes | Pad grid | FM-1 screen |
| **LOOP** | Level 1 | Level 2 | Level 3 | Level 4 |
| SHIFT: PAN | Pan 1 | Pan 2 | Pan 3 | Pan 4 |
| **FX** | Depth | Echo | Reverb | Drive |
| SHIFT: MASTER | Volume | After rec | Dice | |
| FX PAD tab (K5 again, in FX PAD) | Zone 1 | Zone 2 | Zone 3 | Zone 4 |
| **SETUP** | Way to play | Keys play | MPE | Tempo (before a loop) |
| SHIFT | Pad feel | MIDI out | CV out | |

The sound is on **B**, the part on **A**, the effect F5 punches on **DATA**. On the FX page F1 to F5 are REPEAT 1/2,
REPEAT 1/4, REVERSE, TAPE STOP and LOWPASS, F6 the picked one.

## The stage

![Three loops and a field: part 1 plays its painted notes on, parts 2 to 4 their loops](media/stage-loops.png)

The stage (960 x 540) is the same instrument, big: the grid with every sounding voice in its part's colour and the
trail of its glide, the selected part's field glowing on its pads, the four parts with their loops, the sixteen
effects, the selected part's DICE and MOTION (lit where they differ from as-played), the mode. Its edge breathes on the
beat. Everything on it is a control you also have on the device:

- the grid: click and drag = one finger (near a square's edge = a harder strike, sideways glide, up and down slide,
  hold = lean in, wheel = press harder; let go while still = it rings on, flick off = it stops short)
- with nothing recorded and nothing played yet, and again after six quiet seconds: **PLAY THE DEMO** (or SPACE); then,
  beside the tempo, **DEMO 2** and **DEMO 3** (or SHIFT + PLAY), as long as nothing of yours is recorded
- a part's tile: its loop button (hold a second: undo, SHIFT + click: mute)
- `<` `>`: the selected part's sound · **LIVE** beside it: the LIVE tab's ENTER (a take from IN 1 into the selected
  part; it shows the level and turns into STOP while it listens or takes)
- an effect's tile: punch it while held · **ALL OFF** (while any effect or zone is latched): SHIFT + F5
- DUO · PAINT · SHAPE · SHAPE FX · FIELD · FX PAD: the mode

In SHAPE the grid turns into the field the pad's finger moves in; in SHAPE FX into the effects' squares; in FX PAD into
the four zones: drag in one, the wheel presses harder, a double-click latches it, `<` `>` in its top corners change
what it is.

![A field: the painted notes glow on their pads and play on](media/stage-field.png)

![SHAPE FX: the pads punch the effects, here REPEAT 1](media/stage-shapefx.png)

![FX PAD: four zones, a finger on FILTER](media/stage-fxpad.png)

## Setting up the pad

A Lightpad Block whose MIDI port the host can send to (the web player sends SysEx to every port that is an input and an
output; the plugin to its MIDI output) is set up by FINGERPAINT, every time it is found, once it has said it is a
Lightpad (ROLI's topology request; a LUMI Keys, a ROLI Piano M or a Seaboard Block is left as it is): MPE on channels 2 to 16, bend
48, slide on controller 74 counted from the touch, PAD FEEL, and the grid, key, scale and octave. SETUP's PAD line says
"Lightpad set up" and what it is set to; "answers nothing" means the pad hears us but will not answer (set it up in
ROLI Dashboard then). Keep ROLI Dashboard, Studio and Connect closed while you play: they set the pad up their own way.
Any other MPE pad, or a Lightpad FINGERPAINT cannot reach:

- **Bend range** (TOUCH page): what a full pitch bend means on your pad. A pad that announces it (RPN 0) sets it itself.
- **Slide** (TOUCH page): RELATIVE counts from where the finger landed, ABSOLUTE from the middle.
- **Pad feel** (SETUP, SHIFT): SOFT, MEDIUM or FIRM, how hard the Lightpad wants to be played (its press and lift
  sensitivities, FINGERPAINT's curve and floor). On the Lightpad a lower press is the more sensitive end, so SOFT sets
  press 40 (MEDIUM 64, about the pad's own; FIRM 100); the strike stays at 127, its widest range.
- **MPE** (SETUP): AUTO takes channel 1 as plain keys and 2 to 16 as fingers (with a Lightpad that answered, channel 1
  too). ALL makes every channel a finger. OFF
  turns MPE off: the pitch wheel, the mod wheel and aftertouch then shape the keys' part.
- **Key, Scale, Grid octave, Pad grid, Grid notes** (TOUCH page): only what the picture shows. The sound is always the
  pad's notes.
- **An iPhone as the pad**: [iphone-pad/](iphone-pad/README.md) turns an iPhone into an MPE pad laid out like the
  Lightpad (finger size, or a foam tilt stand and the phone's motion sensors, for pressure and strike), through a small
  bridge on the PC that plays into the FM-1 on USB and into a virtual MIDI port for the web player.
- The web player turns notes C2 to D#3 on MIDI channel 10 into its own sixteen pads. The pad's ninth finger plays on
  that channel; FINGERPAINT notices and plays it as the note it is.

## MIDI out

**MIDI out** (SETUP, SHIFT) sends what FINGERPAINT plays as MPE (the MIDI standard for one channel a finger):

- **OFF** (as it starts), **ALL PARTS**, **NO DRUMS**, or **THIS PART**, the part selected (record a part a track,
  selecting each in turn).
- Switched on, it first sends the MPE Configuration Message (the lower zone, channels 2 to 16) and a bend range of
  48 semitones on each of those channels, so an MPE synth sets itself up.
- Each note: pitch bend, controller 74 and channel pressure on its own channel, then the note-on with its strike as the
  velocity. While it sounds, bend, slide and press follow it (at most every 4 ms, only what moved). Its note-off
  carries the lift. A mono sound's next note goes on the same channel, on before off, so a synth that glides glides.
- The loops' notes go out as they play back, with every move they were recorded with; so do the demo's and a FIELD's.
- More than 15 notes at once: the oldest gives its channel up. A note lasts as long as its finger (or its loop's),
  also where FINGERPAINT's own sound has already died away; OFF, a mute or STOP ends what it covers at once.
- In the plugin it is the plugin's MIDI output (a DAW track); in the web player the MIDI port chosen as output; on the
  VIBE its USB MIDI and MIDI OUT. A Lightpad on the same port is still set up: the two take turns, neither waits.

## CV OUT and GATE OUT (VIBE)

The VIBE's rear has a **CV OUT** and a **GATE OUT** (3.5 mm, 0 to 5 V). FINGERPAINT plays a modular from them, from
the selected part (encoder A): its fingers and its loop alike, the demo's and a FIELD's notes too.

- **GATE OUT** is 5 V while one of the part's notes is held. A new note while it is high takes it to 0 V for one
  audio block (2.7 ms in blocks of 128 at 48 kHz) so an envelope starts again. A mono sound's finger moving on to its next note (a glide), and a
  note let go while an older one is still held, keep it high.
- **CV OUT** follows the newest of those notes, as a mono synth with last-note priority does: a note let go hands it
  back to the newest one still held. **CV out** (SETUP, SHIFT, encoder 3) says what it carries:
  - **PITCH** (as it starts): the note's pitch, 1 V an octave, 0 V at C2 (the pad's grid starts at C3, 1 V), with the
    glide and the bend the finger gives it, so the modular's oscillator moves as the voice does. A bass part sends
    where it sounds, an octave under what is played. Between notes it holds.
  - **PRESS**: the finger's pressure, 0 to 5 V, back to 0 V when the note is let go: into a VCA or a filter.
  - **SLIDE**: the finger's slide, 0 to 5 V, 2.5 V in the middle (where MIDI OUT's controller 74 is 64). It holds.
  - **OFF**: both jacks at 0 V.
- Another part's notes leave both alone: select the part that should play the modular. MIDI OUT can send the other
  parts at the same time.
- The Playground's rear panel shows both jacks: CV OUT's voltage and the GATE light.

## CLK IN: a modular's clock leads (VIBE)

The VIBE's rear **CLK IN** (3.5 mm) takes a clock: a modular's, a drum machine's sync out, or your taps (the web
player's rear panel has a **Pulse** button for them, and can turn a MIDI clock into pulses). Where no DAW and no MIDI
clock leads, its pulses do, as a DAW would:

- **What a pulse is** it works out by itself: closer than 45 ms apart, a clock of 24 a quarter; closer than 230 ms,
  sixteenths; farther than 270 ms, quarter notes (taps). The first pulse is the first beat of a bar.
- **The tempo** is the straight line through the last pulses (four bars of them), so a pulse that comes a few
  milliseconds early or late hardly moves it. A step of more than 6 % (20 % for taps) starts it anew. The header says
  **CLK 120 BPM**, the stage **BPM · CLK IN**.
- **Before there is a loop** the fields play at its tempo and on its beats (TEMPO waits).
- **A first loop** begins on the bar you press REC in and is 1, 2, 4 or 8 bars of the clock's tempo.
- **The loops are held on the pulses**: where they drift from the clock, they play a little faster or slower until
  they are back, half a second's pull and never more than 3 %, so nothing jumps and no note is cut. A clock that
  wanders is followed pass after pass. A loop laid before the clock came is held too, where it is 1, 2, 4, 8 … of the
  clock's beats long (to 3 %); it is taken where it plays and moved onto the nearest pulse.
- A clock turned **more than 3 % away** from the loops' tempo is not followed: the loops keep theirs (the header says
  **CLK 90 · LOOPS 120** in orange) and are held again when it comes back.
- **PLAY**, and REC from a stop, start the loops where the clock's bars are. STOP stops them; the clock keeps time.
- **No pulse** for a second (or for two and a half of them): everything plays on, the fields at the clock's last tempo
  until TEMPO is turned. Pulses that come again are a new run: the loops are taken where they play.
- The demo plays as it always did (it was made at 120) and is held once it is done, if the clock is near 120.

Measured with the test bench: a loop laid on sixteenths at 120 stays within 1.4 ms of them, and within 0.7 ms after
the clock runs 0.4 % faster; taps and PLAY land exactly on the beat; a clock that jitters 4 ms either way, with a pulse
lost, leaves the hits within 1.7 ms (RMS), 3.6 ms at most.

## With an FM-1

With **VIBE FM Link** an FM-1 is the VIBE's hands: its keys, pads, knobs and buttons play FINGERPAINT, and its screen
shows the four parts and their loops (**FM-1 screen**: PICTURE; KNOBS leaves it to the host). Pad on one USB port,
FM-1 on the other: PAINT is made for that pair, the pad plays and the FM-1's keys run the loops and the effects.

## Build and test

The sound engine is the FM-1 edition's own: `fp_host.c` includes `fm1/app/fpm_engine.c` (with `fpm_engine.h`,
`db_*.h`, `fpm_wt.h`), so those files go into the SDK with the firmware. `build.sh` does that and builds:

```sh
sh build.sh /path/to/vibe-fm-sdk check                # copies this folder and the engine into <sdk>/fingerpaint/,
                                                      # builds build/fingerpaint.wasm + .zip, runs vibe-check (PASSED)
cd /path/to/vibe-fm-sdk
node fingerpaint/test/fptest.mjs build/fingerpaint.wasm fingerpaint/test/s_field.mjs out/   # [rate] [latency] [block]
sh fm1/build.sh check                                 # (in this repository) the FM-1 edition's bench: the engine too
sh test/host_test.sh /path/to/vibe-fm-sdk             # (in this repository) the native checks: a C compiler is enough
```

Zig 0.13 does the compiling (`zig` on the PATH, or `ZIG=/path/to/zig`). The engine's own settings for the VIBE
(twenty voices, 204,800 moves of loop memory, lines long enough for 192 kHz, its output stage) are in `fp_shared.h`.

`test/fptest.mjs` plays scripted touches into the firmware without a browser and writes the sound as a WAV and the
display and stage as PNGs; a scenario's `check()` decides, and the exit code says so. `S.finger()` sends what the pad's
own note grid sends, `S.param()` sets a value by its id. The scenarios: `s_basic` (keys, touches, pages), `s_pad` (the
pad's four grids), `s_loop` and `s_edge` (the loop station), `s_shape` (SHAPE and SHAPE FX), `s_lat` (loop timing,
also with a late output), `s_full` (the loop memory filled to its last move), `s_sounds` (every sound once),
`s_field` (paint, fade, STAY, REC writes it down, clear), `s_dice` (DENSITY and the dice number on a loop),
`s_motion` (the glide's pitch on its way, the vibrato after DELAY), `s_demo` (the demo recording), `s_lightpad` (a
pretend Lightpad on the MIDI out and in: found, set up, the side button, gone and back, CC 64 sustain), `s_stage` (the
stage's strike, lift and DEMO button), `s_notpad` (a ROLI Piano M, serial LKB, answering as a Lightpad would: asked who it is, and given no setting, no API mode and no program; its transpose stays its own; its keys play), `s_grid` (FINGERPAINT GRID: loaded into a pretend Lightpad's memory and running, never saved as its default, a kit's and a melodic part's screens, a quick side-button press the next part, held the sixteen effects with LOWPASS heard on a ringing note, loaded again after an unplug), `s_knobs` (1.3.3's knob jobs: a kit's ATTACK, a dry bass's SPACE, DEPTH pushing REPEAT and REVERSE lower, PUMP's DEPTH, REVERB's room size, a pressed REPEAT in tune, a firm one an octave down, a hard strike not), `s_depth` (an effect stays smooth while its DEPTH moves, as under a pressing finger: REVERSE, HALF, a REPEAT pushed and let go), `s_midiout` (MIDI OUT: every message checked, from the MPE configuration to the
glide's bend, the loops' notes, the four choices, 18 notes on 15 channels, a Lightpad set up beside it), `s_packs`
(a made-up pack in NOISE's layout, `test/packs/TestPack` made by `tools/packs/make_testpack.py`, read through the SDK's
own media host emulator: an Equator preset's set at the right pitch from a FLAC and a looped 24-bit WAV, a synth-only
and a missing set refused, a 4 x 4 kit with its velocity layers and colours, a 2 x 2 kit in quarters, a set four times
too big fitted with a fade at the cut), `s_restore` (the packs back after a restart), `s_live` (LIVE: a made-up
singer on IN 1, `input()` in the scenario: no take on the room's hiss alone, the take into part 1 at 220 Hz with
vibrato, A3 and E4 in tune, E4 held 3 s through the loop with no click, a noise hit into part 2 played whole by a
40 ms tap, no IN 1 said and called off, both takes back after `S.restart()`, the stage's LIVE button into part 4),
`s_live2` (a singer whose vibrato blooms to half a semitone either way: the take tuned to the note sung round, C4 in
tune, a held note as loud as SYNC HERO's on the same part, both the same after a restart),
`s_cv` (CV OUT and GATE OUT, as `S.rear` records them after each block: C4 at 2 V gliding up, a new note's one-block
drop, back to a note still held without one, another part's notes change nothing, a loop's notes, PRESS rising and
back to 0 V, SLIDE, OFF, a kit's hit), `s_clk` (CLK IN: sixteenths at 120, a loop on its bar, held on the pulses
when the clock runs 0.4 % faster, playing on when they stop), `s_clk2` (taps at 100: two bars of them, STOP and PLAY
landing on the clock's bars, taps 20 % slower not followed, back 0.2 s off the old beats and moved onto them),
`s_clk3` (a clock that jitters 4 ms either way and loses a pulse), `s_clk4` (24 a quarter at 128: a FIELD on its
eighths before a loop, then the loop it wrote), `s_fxpad` (FX PAD: a chord on the keys closed down by a finger dragged
in the stage's FILTER zone and back open when it lets go, a double-click latching it, SHIFT + F5 letting go, a plain MPE
pad's note picking a zone, the stage's `>` and the FX PAD tab's encoder changing what a zone is), `s_fxpad_lp` (FX PAD
on a pretend Lightpad: one big pad, a glide of 48, the slide from the bottom, the four zones' screen in FINGERPAINT
GRID, a finger top left, a double tap latching SPACE with its mark, SHIFT + F5), `s_push` (encoders 1 to 4 pushed, as
the hosts send it: the value back and again yours, a double click, a detent that slips with it, the second row, the
grid that follows its part again, A and B nothing, no effect ever punched), `s_help` (the controls' three pages by DATA,
◀ ▶ and a tap, and a tap that presses nothing of the page below), `s_first` (the first visit: PLAY's light breathing before
a browser runs any sound, `held()` in the scenario; PLAY, the display's button, the stage's, K1 and the PLAY tab each
pressed twice in a hurry, and the demo plays; a key in its first loop, one in its second; the buttons gone once it has
sounded), `s_demos` (the second and the third demo, by SHIFT + PLAY and by both buttons: four chords reached by gliding, the
kit in time, each demo's sounds, knobs and mix), `s_demos_theirs` (a take of the player's beside a demo's loops: SHIFT + PLAY
leaves them, and what to try goes away as it is tried), `s_levels` (every sound as loud as the next), `s_keep` (a DAW's
project: two parts' loops, a layer, a field, a latched zone and a latched HIPASS, saved while they play and opened afresh:
silence until PLAY, then every note where it was and as loud; undone, brought back, cleared, and a demo that is not kept),
`s_keep_host` (the same against a DAW's transport, which starts in the middle of another bar), `s_rest` (STOP and a field
without a loop: silence, the paint kept, what wakes it and what does not). `S.lightpad()` is the pretend pad: it takes
setConfig and answers
requestConfig as the real one does (its replies were checked against Evan's pad over USB).

`test/host_test.sh` asks what a `.wasm` cannot answer, since a write past a buffer's end inside a `.wasm`'s memory
stops nothing: it builds the firmware's C with the SDK's C for this computer, under the address and undefined-behaviour
sanitizers, and plays it as a host does (`test/host_test.c`). The demo and held notes at 8 kHz to 768 kHz in blocks of
1 to 256 frames; a host's broken numbers (NaN and infinite velocities, encoder turns and pointer places); SysEx of
every length, ROLI's header on noise; and MIDI OUT switched off and on every few blocks while the demo plays, where the
host must hold exactly the notes FINGERPAINT believes it sent; the second and the third demo from their first step to their
last, a loop left in every part (`demos`); STOP with each of the sixteen effects latched, by the button, by a DAW and with
the plugin's window shut (`stop`): silence, and PLAY is heard; a tap that is over between two blocks, a MIDI note held
while MPE is turned, STOP pressed again, takes with nothing in them and muted parts (`hands`); a DAW's project (`keep`), saved by one firmware and opened by
the next: a loop shorter than the first, five sample rates one after the other, a loop memory that is full, a store that is
full, effects latched as it was saved, a later version's file, and twenty thousand damaged ones; and the pack loader
(`packs`), with a media host of its
own, over the test pack and a pack of broken files (`test/make_brokenpack.py`: cut FLACs, WAV headers that lie, odd
`.sfz` and XML, too many regions and sounds); and LIVE (`live`) at 8 kHz to 768 kHz: a sung note with a NaN and an
infinity in it, taken, its region and loop inside the slot, found at 220 Hz, played; and CLK IN (`clk`) at 8 kHz to
192 kHz: pulses that are no number, infinite, negative or a thousand in one block, then sixteenths at 120 that lead
and hold a loop, a clock 25 % away not followed, 24 a quarter at 400 BPM, taps at 30, and a loop laid before the
clock: not followed by a clock 20 % slower, held by one 0.4 % slower. Every case reads CV OUT and
GATE OUT after each block too: never outside 0 to 5 V, never a broken number, and the rate cases see them move. GitHub runs it, the build, vibe-check and every
scenario on each push (`.github/workflows/vibe-build.yml`).

## Good to know

- The four parts share 204,800 moves. A normal loop uses a few hundred. When the memory is full the take closes by
  itself and the display says so.
- A note's end comes without its speed on this platform, so LIFT is read from the pressure just before the finger left.
- **A DAW's project** (or a preset) in the VIBE FM plugin keeps the loops, the layers, the fields' paint, the latched
  effects and zones, LIVE's takes, and the sounds, levels and settings (these by name, so a later version still finds
  them). It opens on any sample rate, with the first loop where it lay in the song, and nothing sounds before PLAY, the
  DAW's start or a note. Left out are a layer that is still being recorded, what REDO could bring back, a demo that
  is still playing, and a latched effect that holds a sound (it has none to hold yet). A damaged file is not read at all. A web browser never says that it saves: there the loops and the
  knobs begin afresh with every visit.
- Runs at any sample rate from 22.05 to 192 kHz and any block size. Two flows: the sound never waits for the picture;
  half the voices go to a second core where the host has one. Above 192 kHz it plays too: the room is smaller there
  and long echo times halve (the engine's lines are 192 kHz long).
- Nothing clips: a limiter keeps the true peak (the one between the samples too) under -1.5 dB. It sees a peak 1.3 ms
  before it comes, is down by then along a ramp, and gives the level back in 60 ms. DRIVE saturates at the same loudness.
- Every sound is as loud as the next under the same touch, within 0.1 LU; what is plucked or struck, and dies away, sits
  1.5 LU over what is held (`test/s_levels.mjs`).

## Version history

Newest first. The FM-1 edition's own history is in [fm1/README.md](fm1/README.md).

**What is new in 1.9.4** (22 December 2026): the FM-1 edition 1.7.1 (see [fm1/README.md](fm1/README.md), "New in
1.7.1"), which is 1.7 with seven repairs: loops kept with SAVE that did not come back at power-on, a painted field that
PLAY could not stop, and what its own random players found. The VIBE's files are 1.9.3's.

**What is new in 1.9.5:** it opens with the stage. A host that can show the stage (the web player) starts with the big
grid in place of the device; the device is one step away, under **View** in the top bar. Nothing else changed: over the
same presses it gives 1.9.3's samples.

**What is new in 1.9.3:** the quickest tap is heard.

- **A tap on a laptop's trackpad plays.** It lets a key go a millisecond or two after it was pressed. Both fell into the same
  block of sound, so the note was over before its first sample and nothing was heard, on the keys, the stage's grid and the
  display's, and an effect's pad did nothing. What a hand lets go sooner than any finger can (30 ms) now lasts 100 ms, and
  a layer keeps it as it was heard. MIDI and a DAW's notes end exactly where they say.
- **A held MIDI note ends when it is let go, whatever was changed meanwhile.** With MPE turned in SETUP, or a Lightpad come or
  gone while a note was down, its end was sent the wrong way and the note hung, over STOP too.
- **STOP once more lets every note go**, also one whose end never came (a cable pulled out, a DAW that forgot it).
- **PLAY is never a silence that says nothing.** REC and STOP with nothing played left an empty loop, PLAY went round in it,
  and the next take had to fit into it. Now it leaves none; over loops without a note PLAY is the demo; and when every part
  that has something in it is muted, the display says which part and what lets it play.

`test/host_test.sh` asks for all of it (`hands`), and runs its cases side by side now. Two dozen visitors who play at random
are in it too (`test/random_test.c`): they press, hold, turn and drag anything, a DAW and MIDI among it, for twenty seconds,
then let go and press STOP twice. In 1.9.2 a note hung after two visits in three; in 1.9.3 after none of eighty.

**What is new in 1.9.2** (it came out with 1.9.3): STOP is silence whatever is latched, and PLAY is heard.

- **A latched effect that holds a sound lets go at STOP.** With REPEAT, RISE, DOUBLE or FREEZE latched (a quick double tap
  on a pad is enough), or the FX PAD's REPEAT, the piece it had caught went on after STOP, for ever, as loud as before. Now
  STOP lets go of them, whoever says it: the button, a DAW, also with the plugin's window shut. The display says which one
  went. A filter, CRUSH, GATE and the rest stay latched for the next PLAY, and an effect a hand holds is the hand's.
- **PLAY sets a latched TAPE STOP running.** The tape stood, and whatever was started then was not heard. STOP lets go of it
  too.
- **A project saved with one of these latched is heard when it is opened.** It came back with the effect on, which at PLAY
  caught the silence before the first note and held that.
- An effect no longer stays on when a MIDI keyboard and the VIBE's own keys hold the same note in PAINT.

Found by a program that plays at random: hundreds of sessions with everything at once, then STOP, and a check that nothing
sounds. `test/host_test.sh` asks for each effect now.

**What is new in 1.9.1** (it came out with 1.9.3): a DAW's project keeps what you played, and STOP is silence.

- **Loops, layers, fields and latched effects come back with the project.** It kept the sounds, the knobs and LIVE's
  takes, and what was played with them was gone when the song was opened again. Now all of it is there, stopped, to be
  played, layered on, undone and cleared as before; also when the project opens at another sample rate, and against
  the DAW's bars every note falls on the beat it had.
- **STOP stops a field that plays with no loop, too.** It went on until its paint had faded, with STAY at ALWAYS for ever,
  also after the DAW had stopped; and a field that was quiet began by itself when the last loop was cleared. Now the paint
  waits, and PLAY, the DAW's start or a painted note goes on with it.

**What is new in 1.9.0** (it came out with 1.9.3): three demos, and every sound as loud as the next.

- **Two more demos.** LONG GLIDES is what a pad with glide can do and a keyboard cannot: chords that bend, each finger its own
  way, and a lead that never lifts. TWO STEP is quick and dry, with a voice that speaks and the punch-in effects played by
  hand. A button beside the tempo, or SHIFT + PLAY, plays the next one, as long as nothing of yours is recorded.
- **After a demo it says what to try:** drag on the grid, hold an effect, record a line, each until you have done it.
- **Every sound as loud as the next.** Under the same touch GLASS KEYS was 9 LU louder than SWARM, and changing a part's sound
  changed the mix. Now all thirty are within 0.1 LU, with plucks and kits 1.5 LU over what is held. The FM-1 edition has it
  so since its 1.6.
- **2 dB louder in all,** as loud as the other Vibes. The limiter looks 1.3 ms ahead for it, so a kick no longer bends when
  it hits the ceiling.
- A demo begins with the parts' knobs as they came, so what you turned before does not change it.

**What is new in 1.8.4** (released 22 December 2026, with everything under 1.8.3): the demo has its drums.

- **Every drum of the demo at its own time.** What PLAY played first was half a beat: the kick alone for most of the
  loop, then the snares, the clap and fifteen hats all but at once, twice as loud as anything after them, and the loop
  it leaves went on like that. The score is written an instrument at a time and was played down the page, so whatever
  came after the kicks waited for the last of them. It was so in every version since the demo came (1.2); now the steps
  are played by their time, and `test/s_autodemo.mjs` asks for each hat and each snare.
- The 60-second video is made again with it. Nothing else sounds or plays differently.

**What is new in 1.8.3** (22 December 2026, on evanlusky.com only): the VIBE edition's first minute, and the FM-1 edition 1.7 (see
[fm1/README.md](fm1/README.md), "New in 1.7"): the kit plays a fill into the next section, and its room holds a chord
pressed hard and the whole of a tail. On the VIBE nothing sounds different, the demo included; what is new there is for
whoever opens it for the first time:

- **PLAY THE DEMO on the display too.** The Playground opens on the device, where a small line in the corner said that
  PLAY plays a demo, and the brightest key, K1, says PLAY and only opened the page that was open. Now the stage's big
  button is on the display as well until something has sounded, K1 and the lit PLAY tab start the demo too as long as
  it is there, and PLAY's light breathes, also before the first click, when a browser still holds the sound back.
- **A double click is one press.** The second click hit the pad under the stage's button, or PLAY again, and took the
  demo over before its first beat: silence. For 0.6 s it is nothing now; STOP always stops.
- **A note in the demo's first four seconds goes along with it**, and is kept with its drums. It took the demo over
  before there was a loop to keep, and that was silence too. From the first loop on a note takes over, as ever.
- **The stage's button stays out of a player's way.** With nothing recorded it came back in every pause, in the middle of
  the grid, and the next note there was the demo, with its sounds in all four parts. Now it waits for six quiet seconds.

**What is new in 1.8.2** (four fixes; nothing else sounds or plays differently):

- **A push on encoders 1 to 4 resets the knob, and a second push brings your value back.** The web player sends a push
  for a click on a knob since December 2026, the iPad page for a tap, and the VIBE's own encoders are buttons. FINGERPAINT did
  not take them, so the host played pads 1 to 4 for them: a click on a knob punched an effect in, and a double click
  latched it on the whole mix.
- **A tap on the controls (HOME) turns their page.** It pressed what the page below has in that place, MUTE and CLEAR too.
  And all three pages can be opened: DATA and ◀ ▶ changed between the first two only, so the FX PAD's row on the third
  could not be read.
- **Only a Lightpad is set up.** ROLI's other devices answer the same
  SysEx as a Lightpad and keep what they are sent in their own memory: a LUMI Keys or a ROLI Piano M took FINGERPAINT's
  key, mode, octave, scale and sensitivities as its own (and our program into its memory), and kept them after
  FINGERPAINT was gone. Now FINGERPAINT first asks the device who it is (ROLI's topology request: a question, nothing on
  it changes) and sets it up only when the block on the cable says it is a Lightpad (its serial starts LPB or LPM).
  Anything else is left exactly as it is, plays as a keyboard, and SETUP's PAD line says "a ROLI device, not a Lightpad".
  The same fix is in the FM-1 edition 1.6.
- **The room does not cut off what it is given.** Eight hard fingers with SPACE and REVERB up, or the FX PAD's SPACE
  pressed hard, asked its lines for up to ten times full level where they held four, and the room rang with what was cut
  off. Its lines are floats now. At playing levels the difference is under a 16-bit file's own noise.

**What is new in 1.8.1** (released 16 December 2026): the FM-1 edition 1.6 (see [fm1/README.md](fm1/README.md),
"New in 1.6"), and that edition as an `.rfm1` file for host apps. The VIBE's files are 1.8.0's.

**What is new in 1.8.0**: **FX PAD**, a sixth way to play (F1), from ROLI Studio's effects screen: while the keys play,
the pad (or the stage's grid, with the mouse) is four XY effects, a zone a quarter. A finger brings its zone's effect
in, sideways and up and down are two of its controls and its press the third; a double tap latches it, SHIFT + F5 lets
go. Eight effects to put in the zones: FILTER, REPEAT, DUB ECHO, SPACE (the four it starts with), WOBBLE, CRUSH, DRIVE,
GATE (K5 twice, the stage's `<` `>`, or the DAW's Zone 1 to 4). A Lightpad set up by FINGERPAINT shows the zones in
their colours (FINGERPAINT GRID, program 5). See [FX PAD](#fx-pad-four-xy-effects-f1). And a string's voice that has
been let go now ends once its sound has died away, not only when its envelope has, so held chords of BOWED or DRONE
give their voices back sooner (nothing you can hear changes). Without FX PAD it sounds as 1.7.2.

**What is new in 1.7.2**: two LIVE fixes. A take is no longer peak-normalised into the part: a sung note fills its
samples far more than a pluck does, so it played about 6 LU over the built-in leads; now its held part is brought to a
built-in lead's level (a held sung G4: -20.0 LUFS against SYNC HERO's -20.1; 1.7.0: -13.7). And a held note's pitch is
the average of up to 24 windows instead of the median of 8, so a singer's vibrato no longer drags the take sharp or flat
(a vibrato of half a semitone that blooms after the onset: 1.7.0 tuned it 0.39 semitone sharp, so the keys played it
flat; now within 0.01). Takes kept from 1.5 to 1.7.1 come back at the new level. Everything else sounds as 1.7.1.

**What is new in 1.7.1** (released 13 December 2026): the FM-1 edition 1.4 (see [fm1/README.md](fm1/README.md)); the
VIBE's files are 1.7.0's.

**What is new in 1.7.0** (released 11 December 2026): **CLK IN**. A modular's clock (or your taps) on the VIBE's rear CLK IN now leads
FINGERPAINT as a DAW does: before there is a loop the fields play at its tempo and on its beats, a first loop begins on
the bar you press REC in and is 1, 2, 4 or 8 bars of it, and from then on the loops are held on its pulses, gently
(never more than 3 % faster or slower, so nothing jumps and no note is cut): a clock that wanders a little is followed,
pass after pass. PLAY starts the loops where the clock's bars are. Sixteenths, quarter-note taps and a clock of 24 a
quarter are told apart by themselves. With no pulses the sound is the same as 1.6.0's. See
[CLK IN](#clk-in-a-modulars-clock-leads-vibe).

**What is new in 1.6.0** (released 11 December 2026): **CV OUT and GATE OUT**. FINGERPAINT plays a modular from the VIBE's rear jacks: GATE
OUT opens while a note of the selected part is held (its loop's notes too), and CV OUT follows its newest note's pitch,
1 V an octave, with the glide and the bend your finger gives it, so a slide on the pad is a slide on the oscillator.
**CV out** (SETUP, SHIFT, encoder 3) can send the finger's press or its slide instead. The sound is the same as
1.5.1's. See [CV OUT and GATE OUT](#cv-out-and-gate-out-vibe).

**What is new in 1.5.1** (released 11 December 2026): the kits are balanced drum by drum, so the crash no longer drowns the kick and the snare
and clap sit up in the mix (each drum within about 1 LU of where a drum machine puts it, the kick unchanged); and a
Lightpad's colours follow KEY and SCALE as you change them.

**What is new in 1.5.0** (released 11 December 2026): **LIVE**. Sing, whistle or play one note into IN 1 and FINGERPAINT turns it into the
selected part's sound: every key, every pad and grid square, and every loop that part already has, plays your note
at its own pitch, with pressure, slide and glide on it. It hears where your note begins, stops when you stop, finds
its pitch and, when you held one note, loops it so a held key holds it. The take is kept: after a restart it is
still there. On the SOUND page it is the seventh tab, **LIVE** (K2 three times), and on the stage the **LIVE** button
beside the sound. See [LIVE](#live-sing-or-play-into-in-1-vibe).

**What is new in 1.4.0** (released 10 December 2026): your own sample packs, FINGERPAINT's own program on the
Lightpad, a PAD FEEL that runs the right way, and every knob with a job.

- **PACKS** (the SOUND page's sixth tab, or K2 there) plays **SFZ instruments and ROLI NOISE packs from your own
  folder**: the VIBE's card or a stick, or the folder you give the browser or the plugin. Each part has its own slot, so
  four parts can hold four pack sounds. NOISE packs come with NOISE's layout and colours: melodic sounds with their
  STRIKE, PRESS, GLIDE, SLIDE and LIFT wiring, kits pad for pad with their velocity layers. Nothing of a pack is built
  into the firmware. See [Packs](#packs-your-own-sample-packs-noise-style-vibe-sdk-13).
- **The Lightpad runs FINGERPAINT GRID**, FINGERPAINT's own program (details under 1.3.3 below): every part has its
  own screen in NOISE's colours, the lightest tap plays at once and glows, and the side button held turns the pad into
  the sixteen effects.
- **PAD FEEL runs the right way.** On the Lightpad a lower press setting is the more sensitive one, so SOFT now sets
  press 40 (it set 127, the least sensitive). Checked on a real pad: medium taps give about four to five times the
  pressure they gave before, so pressure, trails and the sound's answer to pressure come in much sooner.
- Everything in 1.3.2 and 1.3.3 below: every knob does something on every sound, and the fixes from a code review.

**1.3.3**: every knob now does something on every sound. A knob audit (each knob at 0 against 1)
found some that did next to nothing, and each one has a job now. Where they sit in the middle, which is how FINGERPAINT
starts, nothing sounds different, the demo included:

- **SPACE** past the middle also gives the dry sounds an echo and a room of their own: the basses and the kits had
  almost none to turn up.
- **ATTACK** on a kit: left of the middle the hit gets harder (a click, and a deeper pitch drop in the kick and toms);
  right of it the hit gets softer (it fades in, up to 40 ms, like brushes). On every other sound, ATTACK's right half
  now reaches at least 150 ms, also on sounds whose own attack is a click.
- **DEPTH** in the seven effects that ignored it (REPEAT 1, 1/2 and 1/4, REVERSE, HALF, DOUBLE, FREEZE): left of the
  middle the effect is blended with what plays. Right of the middle the effect is pushed further: a repeat, REVERSE
  and HALF go lower (an octave at the far right), DOUBLE higher, and FREEZE sinks what plays under the frozen room.
  Pressing on an effect does not bend the pitch: a press as you play leaves a repeat, REVERSE and HALF in tune, and
  only a firm press, held a moment, drops them (DOUBLE: lifts it) a whole octave, with a quick glide; a hard strike
  that settles does not. FREEZE goes deeper with pressure.
- **DEPTH in PUMP**: left of the middle a light, quick dip on the beat; right of it the full pump, all the way down on
  the beat and back only by the next one.
- **REVERB** (FX page) is the room's size as well as its level: left of the middle a smaller room with a shorter tail,
  right of it a bigger one with a tail about twice as long. SPACE is how much of a part goes into it.
- **The Lightpad runs FINGERPAINT's own program** (FINGERPAINT GRID, `pad/`), loaded into its memory every time it
  links, the way ROLI's NOISE app drove it: never saved as the pad's default and never its firmware, so unplugged it is
  ROLI's own again. Every part has its own screen: a kit's pads each a colour, a melodic part in a two-colour gradient
  by note with the root white and the notes outside the scale dim, as NOISE colours them. A new part sweeps across the
  pad. The lightest tap plays at once (at about a quarter, as NOISE) and glows; light touches count for more (a feather tap
  carries no strength at all, the pad's own reading, so it never waits for one). The side button
  is FINGERPAINT's: a quick press is the next part, as before; held, the pad is the sixteen effects (a square each,
  harder = deeper) while what you play rings on, and letting go plays again. A pad that will not take the program
  works as in 1.3.

The room's fit at very high host rates (1.3.2) now lives in the shared engine itself, so the FM-1 edition has it too.
Up to 192 kHz, and on the FM-1, the room is laid out exactly as before.

**1.3.2** changes no sound: all the test scenarios give the same samples as
1.3.1. It is what a code review and hours of random playing under memory checkers found. A host running at
352.8 or 384 kHz made the room write past its memory (its eight lines are now laid out to fit at any rate), and one
note whose velocity arrived as "not a number" from a host silenced FINGERPAINT until it was loaded again (every value
a host sends is now made a number on the way in). `test/host_test.sh` checks both, and GitHub builds and tests the
VIBE edition on every push (the `vibe-build` workflow).

**What is new in 1.3.1: MIDI OUT.** SETUP, SHIFT, encoder 2. What sounds goes out as MPE, the way a Lightpad sends
it: each note on a channel of its own (2 to 16), its glide as pitch bend (48 semitones), its slide as controller 74,
its press as channel pressure, its lift as the note-off's velocity. The loops' notes and the demo's too, so a DAW track
records a whole performance and any MPE synth can play it (in the plugin it is the plugin's MIDI output). ALL PARTS,
NO DRUMS, or THIS PART (the one selected: a part a track). A note lasts as long as its finger, also where
FINGERPAINT's own sound has died away first. See [MIDI out](#midi-out).

**What is new in 1.3 (the Lightpad overhaul, after a first real playtest on the pad):**

- **It sets the pad up.** A Lightpad keeps whatever an app last gave it (Evan's was on one MIDI channel: no glide, no
  pressure). FINGERPAINT asks for it in ROLI's BLOCKS SysEx and, once it answers, sets MPE on channels 2 to 16, bend 48,
  slide counted from the touch, **PAD FEEL** (SETUP, SHIFT: SOFT lets the lightest touch through), and the grid, key,
  scale and octave the screen shows, so the pad's own lights agree. It reads them back; SETUP says how the pad stands.
  A kit gets the 4 x 4, the rest the 5 x 5, as ROLI's NOISE lays them out. The pad's **side button** is the next part.
  In the web player and the plugin this needs nothing more than the pad's MIDI port: the SysEx goes out to it.
- **The 1.3 engine** (shared with the FM-1 edition): light touches are heard (the lightest about 12 dB under the
  hardest, not 23), leaning in swells every melodic sound by 9 dB or more, every sound answers all five touches, and
  the sixteen effects follow pressure from the effect's own depth upward.
- **Sustain:** CC 64 from any controller keeps what you let go ringing until it comes up.
- **A pad left on one channel still expresses:** its slide reaches the keys' part as well as its bend and pressure.
- **The stage plays like a Lightpad:** a square struck near its edge is harder than in its middle, held it leans in,
  let go while still it rings on and flicked off it stops short. With nothing recorded a big **PLAY THE DEMO** button
  sits on the grid (or press SPACE).
- **Level:** 4 dB lower than 1.2.1, and the output limiter now watches the true peak (between the samples, as
  ITU-R BS.1770 measures it): nothing passes -1 dBTP, also in an MP3.

**What is new in 1.1:** FIELD, the fifth way to play (what you play stays painted and plays on by itself); DICE
(DENSITY, DRIFT and a dice number for every part); MOTION (a glide between notes and a vibrato and tremolo that come
late, as in a chip-game lead); thirty sounds instead of twenty; every value on exactly one knob. Settings saved by
1.0 are taken over.

**1.2.1:** with nothing recorded, the display and the stage say that PLAY plays the demo, and the web player's panel
leads with it; a cheat sheet for the web player (`cheatsheet.html`); a
[60-second video](https://evanlusky.com/fm1/vibes/fingerpaint/demo.mp4) rendered from the firmware itself.

**What is new in 1.2:** PLAY with nothing recorded plays a 24-second demo built of real loops (play a note and the
loops are yours to layer on; STOP or CLEAR ends it); a FIELD now listens to the order you play in and plays on in that style; in a
DAW it follows the tempo, lays loops on the DAW's bars and starts, stops and jumps with it; HOME's help fits on two
pages.

## Licence

MIT, © 2026 Evan (ewlusky). See [LICENSE](LICENSE).

FLAC decoding: [dr_flac](https://github.com/mackron/dr_libs) by David Reid (public domain or MIT No Attribution, in
`third_party/`). `test/media-host.mjs` is the VIBE FM SDK's own (Apache-2.0, Sven Trogus).

Built with the VIBE FM SDK. VIBE FM is a trademark of its owner. ROLI and Lightpad are trademarks of their owner; this
firmware is an independent project and is not affiliated with or endorsed by them.
