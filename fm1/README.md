# FINGERPAINT, FM-1 edition

FINGERPAINT as a firmware of its own for the M-VAVE FM-1: the MPE synth and loop pedal runs inside the FM-1, with no
computer and no VIBE FM. An MPE pad links to the FM-1 by Bluetooth MIDI or on its USB port, the FM-1's keys play too,
and the two can share the work in seven ways. It is a separate build from the FINGERPAINT Vibe in this repository: the
same sounds and the same rules for the loops, cut to the FM-1's memory (10 voices at once instead of 20), and since 1.0
with things of its own: ten sounds that live under the finger, and dice that play a part on for you ("The dice");
since 1.1 the glide and late vibrato of a chip-game lead (MOTION); since 1.2 a field that listens to the order you
play in; since 1.3 it takes charge of a ROLI Lightpad ("New in 1.3"); since 1.4 it keeps your loops and has a voice
for the FM-1's own speaker ("New in 1.4"); since 1.5 the pad can be four XY effects while the keys play ("New in 1.5"); since 1.6 the pad can be the loop
pedal, the loops have four sections, chords and an arpeggiator play from one key, and it sends its parts and its
screen to a computer ("New in 1.6"); since 1.7 the kit plays a fill into the next section, and the room holds what it
is given ("New in 1.7"). 1.7.1 is 1.7 with seven repairs ("New in 1.7.1").

![FINGERPAINT on the FM-1's screen: two parts loop, two fingers play a third, an effect is held](docs/screen.png)

**Status: 1.7.1 is 1.7 with seven repairs** ("New in 1.7.1"; 22 December 2026, in the evening). It ran on a real FM-1 that evening with
its sound at zero, after 1.7 on the same FM-1 for the fault: 1.7 kept a loop of two bars and one of one bar (640 bytes
in the flash) and after a restart brought back neither; 1.7.1, installed over it, brought back both from those same
bytes, and they played, one round every 4.0 s and the other every 2.0 s. The shorter loop's layer came off and came
back with SEQ, SAVE held wrote the same 640 bytes, and after another restart both loops were back again. A painted
field with no loop: PLAY, and the screen said FIELD STOPS, PLAY's light went out, the paint stayed, and after the tail
every sample was zero; PLAY again, FIELD PLAYS, and the first note came 22 ms after the press; REC had it play on and
recorded it. PLAY in a first take closed it and the loop went round with its one note; with REPEAT 1 locked, STOP let
go of it; with TAPE STOP locked, PLAY was heard 178 ms after the press; a fill came to the bar. No crash and no block
of sound late: idle 12 % of the time it has for each block of sound, eight keys and a loop at most 58 %, the two loops
of unequal length at most 61 %. **Not done with 1.7.1: nobody has heard it,** and what a locked effect sounds like
after STOP and PLAY was not recorded there (the punch-in effects are in the main output, silent in such a run: the
bench listens to that). **1.7** (22 December 2026; "New in 1.7") is the release before it. It ran on a real FM-1 three times that day with its
sound at zero, as it grew: the first build in full, then the two late changes (a fill pressed on the "one", the
effects' rounded recording channels), then the release's own package, for the "one" the second run had found missing.
No crash and no block of sound late in any of them: idle 12 % of the time it has for each block of sound, eight keys
and a loop at most 58 % (the same with FREEZE locked), eight notes pressed as hard as a pad presses with SPACE and
REVERB all the way up 61 % (1.6: 60 %). A fill asked for in seven bars running, under eight held keys, a kit loop and
a bass loop, took at most 60 % (64 % while a computer recorded the eight USB channels as well). In those recordings a
fill's hits fell within 3 ms of the kit loop's own sixteenths and the crash within 5 ms of the loop's own kick, the
loop's own notes were gone for the fill and back in the next bar, and the bass played on, its level the same to a
tenth of a dB. FX + SEQ pressed about 65 ms before a bar line gave the whole fill of the bar after it, ten times of
ten, over a loop whose hits sit a hair before the beat and over one whose hits sit 50 ms after it, and each time the
"one" sounded once and was the fill's, where the loop's own "one" sits, the loop's own kick and hat silent. Pressed 45 ms
after a line where the loop's "one" had sounded, the fill began with its second step; pressed 25 ms after a line where
the loop has no hit, it played its own "one" at once; pressed 245 ms before a line, it was the figure's last step and
the crash; with a section, the crash on the line; pressed twice, nothing. Keeping the loops during a fill stalled it
2.1 ms, and after a restart the loops were back and FX + SEQ still filled. The hard chord was sent as MIDI over USB:
on 1.6 the effects' two channels sat at full scale for 3,767 samples in six seconds, on 1.7 for none, the part's own
channel was the same to the sample, and the levels were within 0.3 dB of the bench's. With the FM-1's own keys the
room measured as 1.6's does (a snare's tail within 0.05 dB through its first three seconds, eight held keys of SWELL
PAD at the same level and spectrum), and its tail ended where the bench says it ends. What 1.7 changes inside the room
under the hard chord cannot be told apart in a recording whose effects' channels were at their ends in 1.6: that is
measured on the bench. **Not yet done with 1.7: nobody has heard it on the FM-1, a fill least of all, or played it
there with a Lightpad** (the runs pressed the panel and sent the notes from a computer), the
mirror page has not been opened in a browser with the FM-1 on the cable, and the `.rfm1` has not been tried in the
RemoteFM1 app. **1.6** (16 December 2026) ran there the same way, as its last test build 1.6-dev7 and the test builds
before it on 13 and 16 December: eight keys and a loop at most 58 % with an effect locked, while sections change and
with the screen mirror on, the sections back after a restart, an emptied section still empty, and the mirror's pictures
whole with nothing lost on a busy screen.
**1.5 (the FX PAD, ten voices)** was installed on a real FM-1 on 13 December 2026 (in from FMLOOP 2.2.1 in 1.3
minutes, no crash recorded) and measured there with its sound at zero: idle 10 %, ten held DRONE keys 53 %, the same
with a finger in each of the four zones 62 %, with WOBBLE,
CRUSH, DRIVE and GATE in the zones 64 %, no voice shed and no block late; let go, it is back at idle within 5 s (1.4:
eight DRONE keys 46 %, still 46 % 3 s after). **The Hub's FM-1 card is 1.4**, installed on a real FM-1 on 13 December too (in from FMLOOP
2.1: it starts and runs with no crash recorded). Its kept loops were tried there on 10 December: SAVE held, the FM-1 restarted, and the same
loop came back. Eight held notes on each of the seven heaviest sounds kept all eight voices there (10 December, before
the speaker's voice). 1.3 installs from and back to the other firmwares and M-VAVE's own, and 1.2 was played there for
14 minutes on 7 December: a loop records and plays, an effect punches in, no crash, no dropouts. The speaker's
voice has not yet been heard on the FM-1. Its sound engine and
player are also tested on a bench (`fm1/test/check.py`:
443 checks listen to what they play), the whole firmware in fm1-base's host simulator (twenty-nine scripts press the
buttons and keys and send the pad's MIDI, with a picture of the screen at every step), and its package is built on
GitHub. Three things are still to try with the Lightpad on the hardware: whether the pad pairs over Bluetooth, whether
it shows up on the USB port behind a powered hub, and FINGERPAINT's own program on the pad. Installing any firmware on
an FM-1 is at your own risk; the way back is under "Getting back".

It was written around the **ROLI Lightpad Block M**: the picture on the screen follows the pad's own 5 x 5 grid and its
small 4 x 4, 2 x 2 and one-pad grids. Any MPE controller works, and so does a plain MIDI keyboard.

## New in 1.7.1

Repairs, and nothing else. They are in 1.7 and before.

- **Kept loops that did not come back.** Over a field or an arp a part's first loop waits for the end of its bar, so
  another part can begin a first take of its own meanwhile. When the first then closes at two bars and the other at
  one, the other is a loop half as long as the first loop (or a quarter, an eighth) and plays twice in it. SAVE held
  kept such loops, and the check at power-on refused them, so no loop came back at all. 1.7.1 takes them. What 1.7 or
  an older one kept that way is still in the flash, and 1.7.1 loads it. A layer taken off such a loop and brought back
  with SEQ was dropped; it comes back now.
- **A painted field with no loop had no stop.** PLAY began the phrase on top of it, and only FX + REC, which clears
  the field, ended it. PLAY is now its stop and its start: **FIELD STOPS**, and it is quiet, keeps its paint, and
  nothing of it fades while it rests; **FIELD PLAYS**, and it goes on from its phrase's top (with an arp running: from
  where the arp's bar is). REC has it play on too and writes it down, and so does a note painted into it. PLAY is lit
  while a field plays. With nothing painted and no loop, PLAY is the phrase as before.
- **PLAY begins the dice's phrase at its top.** Over a first loop shorter than two bars, the phrase the dice count in
  is that loop twice, four or eight times. PLAY put the loops at their top and the phrase at its top or somewhere
  in its middle, as the count stood, so a field over a one-bar loop began one way or another from one PLAY to the
  next. It is the top every time now.

The next four were found by a player on the bench who presses, turns and slides anything (`fm1/test/randomtest.c`: of
200 such players, 32 ended with something that went on after STOP; none of 600 does now, and they now leave their
fields painted when they stop):

- **PLAY pressed while the first loop is being recorded** began PLAY's phrase, and its notes went into the loop. Now it
  closes the loop, as REC does, and the loop plays; PLAY again stops it. With nothing played yet there is no loop. Over
  a field or an arp a first loop closes on its bar: PLAY before that stops it. REC that waits for an arp's bar: PLAY
  calls it off.
- **PLAY over loops with no note in them** (REC and REC again, nothing played) went round them in silence. It is the
  phrase now, as with no loop.
- **STOP is silence.** A locked REPEAT, RISE, DOUBLE or FREEZE, and a latched REPEAT on the FX PAD, went on with the
  piece of sound it had caught for as long as it was locked. Stopping lets go of those; the other effects stay locked
  for the next PLAY. TAPE STOP stands, so a PLAY after it was silent: PLAY and REC let the tape run again.
- **A finger that was down while the pad was being linked**, on a pad left in single-channel mode by another app, left
  its note hanging. A note now ends the way it began.

## New in 1.7

**A fill.** While the loops play, **FX + SEQ** has the kit play a fill from where you press to the next bar line, and
the bar line gets a crash. **A section you ask for brings its fill along** (FX + PRESETS, or the pad's section
squares in LOOPS): one turn, and the drums build into B. On the pad in LOOPS the square of the section that is on
asks for a fill by itself.

- **The kit plays it, and the band plays on.** The fill takes the place of what the kit's loop (or its field) would
  have played to the end of the bar. Every other part plays its loop as before. The kit is the selected part's when
  that is a kit that plays (a loop or a field, not muted), else the first part's that is. With no kit that plays there
  is no fill, only the section change, and FX + SEQ says **FILL NEEDS A KIT LOOP**.
- **Seven of them, in turn:** the snare's roll, down the toms, stops, the hats open up, the drums drop out and a kick
  brings them back, claps, and hits with the crash. Each is a bar that gets busier and louder as it goes, played from
  where you ask, so one asked for late in the bar is short. (A first loop of one or two beats is its own bar and gets
  the fill's last beats.)
- **Pressed on the "one", it is that bar's.** A press meant for the "one" comes a moment before it as often as after.
  So a fill asked for in a bar's last sixteenth, when the last of its steps has gone by, is the fill of the bar that
  begins at the line, the whole figure, and the crash is on the line after. (With a section such a press is the
  line's: the section goes there, with the crash.) And pressed by a line, before it or just after, the "one" sounds
  once: the loop's own if you had heard it when you pressed, else the fill's.
- **In your loop's own time.** A loop played by hand does not sit on a grid, so the fill reads the kit's loop when it
  is asked for: how far its hits sit from the first loop's beat (you press REC, and the first hit comes a moment
  after), where its off eighths fall (straight, or up to a shuffle's two thirds of the beat; a loop in three sits on
  the same places), where its off sixteenths fall between straight eighths, and how hard its hardest hit is. The
  fill plays on those places and ends a little harder than that hit. The crash lands where the loop's "one" is.
- **Called off.** FX + SEQ again while a fill plays calls it off, and the kit's loop is back for the rest of the bar;
  a section that waits still comes, without one. A section called off (ask for the one that is on) takes its fill
  with it. STOP ends a fill.
- The screen says **FILL TO THE BAR** and shows FILL in the tempo's place until the bar line. The fill is not written
  into a layer that is being recorded, and it goes to the kit's own line of the stems.

On the bench the seven fills' bars come out 0 to 5 dB louder than a plain bar of the same kit at the same strike (the
hits with the crash the most), on all four kits. On a real FM-1 (22 December 2026, its sound at zero, the eight USB
channels recorded) a fill sat within 3 ms of the kit loop's own sixteenths (the loop's own hits, pressed from a
computer, lay up to 6 ms off them) and the crash within 5 ms of the loop's kick; seven in seven bars under eight held
keys and two loops took at most 60 % of the chip's time, and no block of sound was late. The press on the "one" was
tried there too, about 65 ms before the line over two kinds of loop: the whole fill of the bar after it, with its
"one" once, ten times of ten (a first try had lost that "one", which is how the rule above came to be). **Nobody has
heard a fill yet:** how they sit over real playing is the thing to listen for.

**The room holds what it is given.** The room keeps its eight lines in 16 bits, to fit the FM-1's memory, and until 1.6
at one scale: a line held four times full level and no more, and nothing under an 8192nd of it. Eight hard keys with
SPACE and REVERB all the way up asked a line for seven times full level, and the FX PAD's SPACE thrown in for ten. The
lines cut that off square, inside the room's loop, so the room rang with the cut-off sound for as long as its tail
(on the bench, against the same room with lines that hold anything: what came out was 18 dB apart from it with the
eight keys, 4 dB with the SPACE zone, 11 dB with FREEZE over the chord). And every tail, loud or soft, fell off a
cliff 78 dB under full level: its last second was missing. Now each step of the engine (32 samples) goes into the
lines at a scale of its own, the largest that still holds its loudest value. Nothing is cut off, however loud, and a
tail keeps all 16 bits as it dies: it follows the room with the lines that hold anything down to 108 dB under full
level, and then it ends. Ordinary playing sounds as it did (the checks that hold the build to 1.3's sound, window by
window, pass unchanged). The echo's two lines stay as they were: they are asked for more than they hold only at the
very top (eight hard keys of SWELL PAD with the DUB ECHO zone full: 192 samples in five seconds). The VIBE edition
had the same fault and got lines of floats for it in its 1.8.2. On a real FM-1 (22 December 2026) the room of 1.7
measured as 1.6's at the strength the FM-1's own keys play, which is as it should be: those never ask a line for
more than it held. The chords that did take a pad pressed hard (or its notes sent as MIDI: see the next paragraph for
what that showed).

**The effects' recording channels are rounded off.** Channels 7 and 8 of the USB recording ("The stems", under "New in
1.6") carry what the chorus, the echo and the room add, in 16 bits at a quarter of the mix's level. That is room
enough for everything the FM-1's own keys play (eight held keys of SWELL PAD with SPACE and REVERB all the way up
peak at three quarters of those channels' full scale), and not for a pad pressed as hard as it goes: eight such notes
of SWELL PAD ask them for up to 1.9 times full scale, and until now they were cut off flat there (on the bench: 5,700
samples in three seconds, a crackle in the recording; 14 of the 31 sounds get there). Now those two channels are as
they were up to three quarters of full scale and rounded off over it, nearer to full scale the more they are asked
for and never at it. The parts' channels never get near their ends and are untouched, and what the FM-1 plays is the
same. Tracks made of the channels still add up to the mix wherever the effects' two stay under three quarters. On a
real FM-1 (22 December 2026) that chord, sent as MIDI over USB, left 3,767 samples of channels 7 and 8 at full scale
in six seconds on 1.6 (35 in a row at the most) and none on 1.7, whose highest was 0.4 dB under full scale; channel 3,
the part's own, was the same on both to the sample.

## New in 1.6

**A seventh way to play: LOOPS, the pad as the loop pedal.** ARP round to **LOOPS** (a pad linked), or tap the pad's
side button twice, and the FM-1's keys play while the Lightpad shows the four parts' loops, as ROLI Studio's drum grid
shows its loop slots: a column a part, from the top **LOOP** (the part's loop button: record, play, a new layer; held a
second, the last layer off), **MUTE**, **LAYER OFF**, **LAYER BACK** and the **part** the keys play, and in the fifth
column's top square **PLAY / STOP**, with the four sections **A** to **D** under it (violet: the one that is on lit, one
that comes at the bar line blinking, one with loops dim, one that will start as a copy a bright outline, one you emptied a
dim outline). The squares show what they would do: an empty loop is an outline in its part's
colour, a recording one blinks red, a new layer pulses orange, a playing loop is lit (a gradient while stopped), a
muted part's MUTE is red, LAYER OFF and LAYER BACK light only when there is a layer to take off or put back, and the
part the keys play is the bright one. The FM-1's screen shows the same squares with what each does (a dot, M, -1, +1,
the part's number, PLAY or STOP), a square under a finger framed in white. Holding the side button is still the
sixteen effects, a tap still the next part.

**Sections: four sets of loops, A to D.** The loops you record are section **A**. Hold **FX** and turn **PRESETS**
(or, in LOOPS, press one of the four squares under PLAY / STOP on the pad) and the loops are section **B**, **C** or
**D**: each section has its own loops for the four parts, so a verse, a chorus and a break can sit side by side and you
move between them as you play.

- **It comes on the bar line.** While the loops play, the section you ask for waits for the next bar line of the first
  loop (a first loop of fewer than four beats: its top), and plays from its top there. Beside the tempo the screen
  says **A>B** until then, and the pad's square blinks. Ask for the section that is on and the one that waited is called
  off. With the loops stopped a section is the loops at once, and PLAY plays it.
- **With a fill (1.7).** While a kit plays a loop, it plays a fill up to that bar line and a crash on it ("New in
  1.7"). FX + SEQ before the line calls the fill off, and the section still comes.
- **A new section starts as a copy.** A section that never had a loop starts as a copy of the one you leave, so the
  music goes on: take a part out (FX + REC), play another into it, add a layer. What you change in one section does
  not change the other. A copy takes no loop memory until one of the two is played into, and then only the piece the
  new notes go into.
- **What you leave in a section is what you find there.** It is a copy only that first time. Empty a section (every
  part's loops taken off) and it stays empty: come back to it and the loops fall silent on the bar line, a break, with
  the tempo running on (the screen says **SECTION B EMPTY AT THE BAR**), and what you play into it then is all it
  has. (Found, fixed and tried again on a real FM-1 on 16 December.)
- **One tempo.** The first loop's length is every section's: a loop recorded in any section is as long as the first,
  or 2, 4 or 8 times it. The sounds, the knobs and the mutes belong to the parts, not to a section.
- **What a section change ends.** A layer being recorded is laid when its section goes, at the bar line, and a layer
  taken off can no longer be brought back there (SEQ) once you have left.
- **Kept with the loops.** SAVE held keeps every section's loops, the section that was on and which sections you
  emptied, and the backup file on a computer holds them all. With loops in section A alone and no section emptied,
  the kept bytes are what 1.4 and 1.5 write and read, so going back to an older FINGERPAINT keeps them; otherwise an
  older version reads no loops from them.
- **FX + PLAY twice** empties every section and goes back to A.

Checked on the bench (the switch lands within a millisecond of the bar line; a copy plays as its original, note for
note; a kept set comes back to the frame; 4000 damaged backups are refused or load safely) and in the simulator. Not
yet played on an FM-1.

**Every effect has settings of its own, and a lock.** Hold an effect (FX and its white key, its key alone in PAINT, or
its square on the pad) and the four knobs are that effect's: **KNOB 1 to 3** its three settings, **KNOB 4** its lock. A
turn of KNOB 4 to the right and the effect stays on when you let go (a double tap on its key still does the same); a
turn to the left, or FX tapped alone, and it lets go. KNOB 1 is always the effect's own DEPTH, what the FX page's DEPTH
was to it; the FX page's DEPTH now sets all sixteen at once. The other two are the effect's alone:

| Effect | KNOB 2 | KNOB 3 |
| --- | --- | --- |
| REPEAT 1, 1/2, 1/4, REVERSE, HALF, DOUBLE | **CHOP**: how much of each pass sounds, all of it (0) down to under a third | **LENGTH**: the slice, from the effect's own down to a quarter of it by way of its triplets (REPEAT 1/4: 1/4, 1/6, 1/8, 1/12, 1/16 of the beat) |
| RISE | **TOP**: how high it climbs, one octave to three (two in the middle) | **LENGTH**, as above |
| TAPE STOP | **START**: let go, the tape runs up to speed again, in up to 0.8 s (0: the sound is back at once) | **BRAKE**: how it slows. Left it hangs on, then drops; right it slams and creeps to a stop |
| WOBBLE | **FLUTTER**: the quick shake on top of the drag | **SPEED**: a quarter to four times as fast |
| CRUSH | **BIT CUT**: fewer bits | **RATE CUT**: a lower rate. Each alone, from where DEPTH has both |
| LOWPASS, HIPASS | **RESO**: the resonance, flat at the left to a whistle at the right | **SWEEP**: the filter opens and closes again once a beat, up to three octaves |
| GATE | **CHOPS**: 1, 2, 3, 4, 6 or 8 a beat | **LENGTH**: how long each is |
| PUMP | **EVERY**: it ducks every two beats, every beat, half or quarter of one | **SHIFT**: where the duck falls, from the beat (0) to the off-beat (100) |
| ECHO | **TIME**: 1/4, 1/2, 3/4 or one beat | **REPEATS**: how long the echoes go on. Both are the whole echo's while ECHO is on and for four seconds after |
| FREEZE | **HOLD**: 100 holds for ever; less, and the frozen room dies away (over a few seconds at 50, within about a second at 0) | **SMEAR**: what you play goes on into the frozen room |

Where they start, every effect sounds exactly as it did in 1.5. Pressing harder on an effect's key (or square) still
takes it deeper, from its own DEPTH upward, and now only the effects under a finger: one that is locked on stays at
its own DEPTH while you lean on another. SAVE keeps all of it; settings saved before load with every effect's DEPTH
at the DEPTH you had.

**A picture for each effect.** While an effect sounds, a little picture of it moves in the header with its name, in
time with the music: a REPEAT's slice again and again with the one that plays lit (as many as its LENGTH makes), RISE
climbing, REVERSE running the other way, TAPE STOP's reels winding down, HALF wide and slow, DOUBLE thin and quick,
WOBBLE's line wavering, CRUSH's in steps, the filters' curves, GATE's chops as its own knobs have them, PUMP ducking
on the beat, ECHO's copies going off, FREEZE standing still under frost.

**Smart Chords and the arp, as in ROLI Studio.** Two more pages of the knobs, after FX (HOME or ALGORITHM turns to
them; DICE is still a click of ALGORITHM to the left of PLAY), each for the selected part and kept with SAVE. Every way to play goes through them: a finger on the pad, a key,
a keyboard's note.

- **CHORDS.** KNOB 1 **CHORD**: OFF, **SMART** (every note of the key plays the key's own chord, stacked in thirds from
  the scale; a note outside the key a dominant's; CHROMATIC a major one; a pentatonic key takes its chords from the
  scale it comes from) or one shape on every note: MAJOR, MINOR, DIM, HALF DIM, AUG, SUS2, SUS4. KNOB 2 **SIZE**: a
  FIFTH, a TRIAD, a SEVENTH, a NINTH, an ELEVENTH, or DYNAMIC (a triad struck soft, a seventh, a ninth struck hard).
  KNOB 3 **STRUM**: OFF in the middle; turned right the notes come in from the lowest up, left from the top down, up to
  120 ms apart. KNOB 4 **VOICING**: ROOT, SMOOTH (each chord in the inversion nearest the one before it), ROOT+BASS and
  SMOOTH+BASS (its root an octave under it). The screen names the chord you played last (Cm7, F#dim). A finger's
  pressure, slide and glide move all of its chord's notes.
- **ARP.** KNOB 1 **ARP**: OFF or one of Studio's ten presets (16THS, TRIPLETS, 2PT 16THS, 2PT DOTTED, 2PT LINEAR,
  2PT DESCEND, 3PT LINEAR, MY TRIPLETS, TRIP MARCH, WONKY), each three layers of a Euclidean rhythm: the second an
  octave down, the third an octave up. KNOB 2 **PATTERN**: PRESET (each layer its own), UP, DOWN, UP DOWN, DOWN UP,
  UP UP DOWN, DOWN DOWN UP, AS PLAYED, RANDOM, PERMUTE. KNOB 3 **DENSITY**: at 50 the preset as it was made, down to
  one hit a bar, up to every step. KNOB 4 **OCTAVES**: 1 to 4. The arp plays what you hold, a chord's notes too: on
  the loops' beat when loops play, else from your first touch on. **ARP held** latches it: what you let go of plays on,
  and a new touch once every finger is up takes its place.

With chords and the arp on together, a single finger plays an arpeggiated chord. A kit plays no chords (its arp plays
its drums where they are), and a sound of one voice plays a chord's root alone. **REC with an arp playing and no loop
yet waits for the next bar line** (the screen says REC AT THE BAR; a press just after a line counts for that bar), and
the loop closes on 1, 2, 4 or 8 bars, so it begins on the beat the arp was playing and goes on from there. A loop
records the notes that sound, each where it fell: the arp's notes on its sixteenths (laid over a loop too: they are
not moved earlier by the time your ear hears a finger late, as a finger's are) and each once (a loop closed a little
after its last bar line does not get the top's notes twice).

**Three macros a sound, as in ROLI Studio.** A new page of the knobs, **MACROS**, a click of ALGORITHM (or a tap of
HOME) to the right of PLAY: KNOB 1 to 3 are the selected part's sound's three macros, each named for what it does to
that sound, and KNOB 4 is **WANDER**. A macro at 0 is the sound as it was made; turned up, it moves up to three of the
sound's own values at once, only things no other knob moves (the source, the strike, how a note holds), so TONE, SPACE,
ATTACK, RELEASE, PRESS, SLIDE and MOTION still do what they did. GLASS KEYS has BELL, SHIMMER and SUSTAIN; NYLON STEEL,
RING and BOW; SAW HERO DETUNE, SQUARE and BITE; a kit KICK (a longer, rounder boom), SNAP (the snare's and the clap's
noise, louder and longer) and GRIT (fewer steps and a lower rate). A turn moves the notes that ring too. **WANDER**
moves the three about where they are set, slowly and each its own way, a move every two beats, by the part's dice
(the same dice, the same wander); at 0 they stand still. Each part keeps its own with SAVE; another sound starts its
macros at 0, since they would be other things (WANDER stays). All ninety are listed under "The sounds".

**The side button tapped twice is the next way to play**, as ARP: DUO, PAINT, SHAPE, SHAPE FX, FIELD, FX PAD,
LOOPS. The second tap must come within 0.35 s of the first; the first tap's next part is put back, so the part you
play stays. **And a fix:** holding the side button for the effects and letting go without playing one counted as a tap
when it was held longer than a quarter of a second (the time was sent in a byte and wrapped round), so the part changed
under you. Now only a press under 0.3 s is a tap.

**PLAY with nothing recorded plays a phrase.** Without a pad, or before the first loop, PLAY used to say NO LOOPS. Now
the selected part plays a phrase of its kind (AFTERGLOW's): two bars of eighths at the tempo, in the key and the
scale, round and round until PLAY again. A kit plays a beat, a bass a line, a lead a tune, a pad a chord that swells,
keys a chord and its top note, over the chords I vi IV V. The keys play along, SEL changes who plays it, and REC takes
the part: the phrase stops and the take begins. The part's tile says PHRASE and PLAY is lit while it plays. (1.7.1:
with a field painted and no loop, PLAY is the field's stop and start, and the phrase is for when nothing is painted.)

**Keeping the loops, the sound goes on.** SAVE held stops the loops and writes them into the flash, and every 4 KiB of
flash erased for them held the whole FM-1 still for about 17 ms (measured on an FM-1 in 1.4), cutting whatever still
rang: a held note, an echo's tail. Now each erase runs in windows of about 1 ms with the sound on between them
(fm1-base's sliced erase, first used on a device here; a flash part that will not pause its erase gets the one silent
window, as before). Measured on an FM-1 on 13 and 16 December 2026: the longest stall is 2.1 ms (1.4: 17.5 ms), and
no block of sound is late.

**The pad's colours, tuned for its LEDs.** A Lightpad's green LEDs outshine its red and blue ones, so a colour that mixes
green with red or blue came out greener than on the screen: part 3's yellow as lime, part 2's cyan as mint, the
effects' orange as yellow. Every colour FINGERPAINT paints on the pad now has its green taken down the more it leans to
red or blue, the way ROLI Studio picks its own LED colours (its screen yellow is cd7b16 on the pad, its cyan 4289f7);
white, greys, greens and magentas stay as they are. The screen's colours do not change. The touch trails were already
there (since 1.4, FINGERPAINT GRID lights where the finger is, between the LEDs, brighter as it presses).

**Only a Lightpad is set up.** ROLI's other devices answer the same SysEx as a Lightpad and keep what they are sent in
their own memory: a LUMI Keys or a ROLI Piano M linked to the FM-1 (USB or Bluetooth) took FINGERPAINT's key, mode,
octave, scale and sensitivities as its own and kept them after FINGERPAINT let it go. Now FINGERPAINT first asks the
device who it is (ROLI's topology request: a question, nothing on it changes; again every 2 s while it says it is not a
Lightpad) and sets it up only when the block on the cable says it is one (its serial starts LPB or LPM, as ROLI's own
software checks). Anything else is left exactly as it is and plays as a keyboard; the screen says NOT A LIGHTPAD, LEFT
AS IT IS, and PAD CHECK says "NO: LKB, NOT A PAD". A device that answers nothing (any other MIDI keyboard) is asked six
times, then every 4 s, and gets nothing else. The VIBE edition's source has the same fix, for its next release.

**The stems: every part on a channel of its own.** A computer that records the FM-1 over USB (the FM-1 is an audio
input there, "FINGERPAINT FM-1") now gets eight channels instead of two, at 44.1 kHz and 16 bits:

| Channel | What |
| --- | --- |
| 1, 2 | The output, left and right, as before: everything, at MASTER. |
| 3, 4, 5, 6 | Parts 1, 2, 3 and 4, each alone: its voices at its level in MIX (a muted part is silent), left and right as one, before every effect. |
| 7, 8 | What the effects add, left and right: the chorus, the echo and the room. |

Put 3 to 6 on four tracks and 7 and 8 on a fifth, and the tracks together are the mix, with each part yours to
balance, pan and treat again. The punch-in effects and DRIVE are the output's alone (1 and 2): a REPEAT or a TAPE STOP
is not on the parts' channels. Channels 3 to 8 do not follow MASTER, so a take is at the same level however loud the
FM-1 plays, and they are 12 dB under the output's level: DRIVE rounds a loud chord off, a part's own channel has room
for it instead (eight hard notes of the loudest sound reach 0.89 of its full scale; since 1.7 channels 7 and 8 are
rounded off over three quarters of theirs, "New in 1.7"). The FM-1 does no work for the
stems while no computer records, and what it plays is the same bit for bit either way. The USB recording also keeps
one block more in hand than before (5.8 ms later on the computer): FINGERPAINT's blocks take about half their time,
and the first seconds of a recording could crackle. Tried on an FM-1 on 16 December 2026 with a Windows PC recording
all eight: each part is alone on its channel and no block of sound is late. Not yet tried: a Mac.

**One touch is as loud on every sound.** Under the same touch the thirty sounds were 9 LU apart: GLASS KEYS played
7 LU over the middle of them, SHIMMER, CHOIR GLASS and MALLETS about 4 over, the kits 2, SWARM and DRONE 2 under. Now a
note struck and pressed the same way is as loud on each of them (its loudest 400 ms, measured as broadcast loudness is,
within 0.3 LU; a kit 1.5 LU over the rest, about where the kits were). Turning PRESETS no longer jumps the level, and
where a part sits in the mix is MIX's to set, not the sound's. GLASS KEYS, the first sound you hear, is 8 dB lower than
in 1.5, and the FX PAD's DRIVE bites on it as it does on the other sounds. Loops you kept play their sounds at the new
levels. The VIBE edition keeps its own levels. (`fm1/test/levels.py` prints the table.)

**A fourth kit, sampled: KIT ARCADE.** The last of PRESETS' sounds, after KIT GLITCH: sixteen 8-bit drum samples on the
squares the other kits have their drums on, played as a game console played them. Each is as loud as KIT 808's drum on
the same square, so a loop's beat keeps its balance when the kit changes. The finger and the knobs do what they do on
the other kits (a glide is the pitch, SLIDE down shorter and darker, a hard press rolls, KICK, SNAP and GRIT on the
MACROS page). See "The sounds".

**Your loops and settings, kept on a computer.** Plug the FM-1 into a computer and open the FM-1 companion page
(fm1-base's, on [evanlusky.com/fm1/companion/](https://evanlusky.com/fm1/companion/), in Chrome or Edge) or run
fm1-base's `tools/fm1_companion.py`: FINGERPAINT shows two files there, **loops** (what SAVE held kept, as it is in the
FM-1) and **settings**. Save them to the computer, and put them back later, on this FM-1 or another one: after another
firmware has been on it (installing PIKOVIBE wipes the kept loops), or to go back to a set of loops. A file put back is
written beside the loops kept now, read back and checked whole, and only then counts, so a cable pulled half way or a
file that is not FINGERPAINT's loops leaves the kept loops as they were. The loops come back stopped, as after a
power-on (the screen says LOOPS FROM THE COMPUTER), and PLAY plays them. The FM-1 takes a file only while nothing plays
(stop the loops first); it can be saved from any time.

**The screen and the panel on a computer.** Plug the FM-1 into a computer and open the FM-1 mirror page (fm1-base's,
on [evanlusky.com/fm1/mirror/](https://evanlusky.com/fm1/mirror/), in Chrome or Edge): the screen is there live, as
large as you like, with the panel under it (which buttons and keys are lit, which are held, where the knobs were
turned). Tick **Control** and the panel plays from the computer: click a button or a key and it stays pressed while the
mouse is held, scroll over a knob to turn it. fm1-base's `tools/fm1_mirror.py screen.png` saves a picture of the
screen. The mirror is off until a page asks for it and takes nothing from the sound: the screen's pictures go after
the notes on the USB cable, and when a busy screen has to drop some, FINGERPAINT sends the screen again a piece at a
time, so the page ends with the picture the FM-1 shows. That is checked in the simulator (a script works the panel
while the link drops hundreds of pieces, and the picture the page has at the end is the screen's, pixel for pixel).
On a real FM-1 (16 December 2026, a script in the page's place) three pages arrived whole, nothing was lost through
13 s of a busy screen, the sound's load was the same with the mirror on, and a button pressed from the computer was
taken; the page itself in a browser is still to try there.

**FINGERPAINT without an FM-1: an `.rfm1` file.** [RemoteFM1](https://remotefm1.com) is a free app that runs FM-1
firmwares on an iPad, an iPhone or a Mac, as an instrument of its own or as an AUv3 instrument inside a host such as
AUM, and in a browser at remotefm1.com. `fm1/build.sh rfm1` builds FINGERPAINT for it (the `fm1-build` workflow does it
on every push: `fingerpaint-fm1-<version>.rfm1`, about 450 KB). On an iPad or an iPhone, open the file from Safari's
downloads or from Files and choose RemoteFM1, or use the app's "Add firmware…"; in a browser, drop it on
remotefm1.com. The app has no Bluetooth and no USB port of the FM-1's, so nothing is linked there: send the pad's MIDI
to the app and FINGERPAINT plays it, a finger a channel (MPE) on channels 2 to 16, a plain keyboard on channel 1, and
the PAD LINK page says so. The pad keeps the lights and the grid of its own program there: FINGERPAINT's program for
the pad is only loaded over the FM-1's own link. It is the same engine and the same panel, built from the same sources.
Checked here with the format's own test and by a script that plays it as a host app does (a finger's note sounds at its
pitch, its glide bends that note alone, lifting ends it); not yet tried in the app itself.

Two fixes from the code review of 9 December:

- **PAD CHECK counts the fingers on the pad**, not the notes that ring. With ARP held (SUSTAIN), a finger that landed
  again on a note still ringing was not counted (one low), and a finger whose note had been taken for newer ones stayed
  counted after it lifted (one high, until the pad was let go of).
- **Linking a pad over Bluetooth remembers the pad and nothing else.** It used to save every setting as it stood, so a
  change you had not kept with SAVE was kept anyway. Now the saved settings stay as you last saved them, with the
  pad's name added so it is looked for at the next power-on, and SAVE stays lit for the rest.

## New in 1.5: the FX PAD

**A sixth way to play.** ARP round to **FX PAD** (a pad linked) and the FM-1's keys play while the pad is four XY
effects, a zone in each quarter, as on ROLI Studio's effects screen. A finger in a zone brings its effect in; sideways
and up and down are two of its controls, how hard it presses the third. Let go and it is gone (an echo or a room rings
out). A double tap latches a zone where the finger leaves it, another double tap lets it go, and **FX** tapped alone
lets every latched zone go. They start as FILTER (top left), REPEAT, DUB ECHO and SPACE (bottom right). The knobs turn
to the FX PAD page when it is picked: KNOB 1 to 4 make zones 1 to 4 any of eight effects, FILTER, REPEAT, DUB ECHO,
SPACE, WOBBLE, CRUSH, DRIVE and GATE (what each one's sideways, up and down and press do is in the
[main README](../README.md#fx-pad-four-xy-effects-f1)), and SAVE keeps them. FINGERPAINT asks the Lightpad for one big
pad (a glide of 48 across it, its slide from the bottom) so it knows where a finger is, and FINGERPAINT GRID (program 5)
shows the four zones in their effects' two colours, a finger's trail in its zone's colour, a latched zone pulsing with
a white light where it holds. Holding the side button is still the sixteen effects. The screen shows the four zones,
and the bottom line the zone a finger is on and where (FILTER 10 / 54). Another MPE pad: its note picks the zone (C,
C#, D, D#, and round), its glide sideways and its slide up and down.

**Ten voices instead of eight**, four on the first core and six on the second, and a string's voice that has been let
go ends once its sound has died away (BOWED, DRONE and the other strings kept their voices, unheard, until their
envelopes ended). When the chip runs out of time it still plays fewer voices (MAX on the bottom line) and gives them
back.

Measured on a real FM-1 on 13 December (the status above): ten voices and the four zones' effects at 64 % of the
chip's time at most. Not yet played there with the Lightpad.

## New in 1.4

**Your loops survive a power-off.** Hold **SAVE** (more than half a second): every part's loops, with all their
layers, are kept on the FM-1 together with the settings, and at the next power-on they are back, stopped, until PLAY
plays them. The loops pause for the moment it takes and play on. Two copies are kept, so switching off in the middle
of a save leaves the loops kept before. A tap of SAVE keeps the settings alone, as before; holding SAVE with nothing
recorded forgets the kept loops. The fields are not kept (they are played again from the dice). FMLOOP's saved song
lives elsewhere in the flash, so an FM-1 that has both keeps both. PIKOVIBE's sounds fill that part of the flash:
installing PIKOVIBE wipes the kept loops (as it does FMLOOP's song).

**With no pad linked, the keys get what they can use.** ARP steps between the two ways to play the keys manage
alone, DUO and FIELD. A way that needs the pad (PAINT, SHAPE, SHAPE FX) can still be picked in SETUP: it says
NEEDS A PAD and DUO plays until a pad links or plays, then it is back. SLIDE (PLAY's knob 4) is the slide itself
from the middle, left darker, right brighter, because the keys cannot slide; with a pad it is again how much a
finger's slide does. BEND (SOUND's knob 3) is the reach of a finger's glide, so it is greyed until a pad is there.

**The built-in speaker gets everything.** It plays the left channel only (measured on Evan's FM-1), so with nothing
in the headphone jack the FM-1 sends one channel, the same on both sides: what is panned right, and the echo's right
repeats, are heard too. Headphones in: stereo again. A computer recording over USB with nothing in the jack gets that
one channel as well.

**A voice for the speaker.** With nothing in the jack (and no computer recording over USB) the sound is made for the
speaker, as PIKOVIBE's is: what it cannot play (under about 270 Hz) is left out instead of using up the headroom, half
of its bump at 590 Hz is evened out, and it plays 7 dB louder, with a limiter that acts only near the top of MASTER.
Headphones and USB recordings get the sound as before.

**The newest fm1-base** (13 Dec): a last note-off or Stop coming in through the TRS MIDI jack is no longer lost (a hung
note), and two different firmwares installed one after the other without switching off no longer risk the FM-1
starting in its update mode.

**BOWED and DRONE as loud as the other held sounds.** They were about 5.5 LU louder than every other held sound, so a
chord of them pressed the output's ceiling (measured on Evan's FM-1: eight notes sat flat on the ceiling). Now BOWED
is about 2 LU over the middle of the sounds and DRONE about 1, and an eight-note chord of either has the headroom
the other pads have. (The VIBE edition's two get the same change.)

**The kits balanced.** Every drum was measured on a loudness meter, in all three kits: the CRASH was about 8 LU
louder than the KICK, the SNARE 5 and the CLAP 8 quieter, the toms as loud as the kick. Each drum now has its place
in the kit, as a drum machine's mix: KICK, then SNARE, CLAP and the toms a little under it, the CRASH, CONGA and OPEN
HAT further down, RIM and COWBELL lower, the hats and SHAKER lowest. (The VIBE edition's kits get the same.)

**The Lightpad's colours follow KEY and SCALE.** A KEY or SCALE change recoloured nothing until something else
changed (the part, the sound, the grid); now the pads change colour where they are as soon as the notes under them do.

**The chip's load moved to SETUP** (the bottom line of the main page shows the pad's link only, and MAX 6 when the
chip ran out of time and plays fewer voices). A screen reader hears the load too, on SETUP.

Every knob does something on every sound now. A knob audit (each knob at 0 against 1) found some that did next to
nothing. In the middle, where they start, nothing sounds different.

- **SPACE** past the middle also gives the dry basses and the kits an echo and a room of their own.
- **ATTACK** on a kit: left of the middle a harder hit (a click, a deeper pitch drop), right of it a softer one (it
  fades in, up to 40 ms). On every other sound ATTACK's right half now reaches at least 150 ms.
- **DEPTH** in REPEAT 1, 1/2 and 1/4, REVERSE, HALF, DOUBLE and FREEZE: left of the middle
  the effect is blended with what plays. Right of the middle the effect is pushed: repeats, REVERSE and HALF go lower,
  DOUBLE higher, and FREEZE sinks what plays under the frozen room. PUMP: left a light, quick dip, right the full pump.
  Pressing on an effect's key keeps repeats, REVERSE, HALF and DOUBLE in tune; a firm press takes them a whole octave.
- **REVERB** is the room's size as well as its level: left a smaller room, right a bigger one with a longer tail.
- The room's eight lines are laid out to fit their memory at any sample rate (the VIBE edition found a host rate
  where they did not). At the FM-1's own 44.1 kHz nothing changes.

- **The Lightpad runs FINGERPAINT's own program** (FINGERPAINT GRID, `pad/`), loaded into its memory every time it
  links, the way ROLI's NOISE app drove it: never saved as the pad's default and never its firmware, so unplugged it is
  ROLI's own again. Every part has its own screen: a kit's pads each a colour, a melodic part in a two-colour gradient
  by note with the root white and the notes outside the scale dim, as NOISE colours them. A new part sweeps across the
  pad. The lightest tap plays (at about a quarter, as NOISE) and glows; light touches count for more. The side button
  is FINGERPAINT's: a quick press is the next part, as before; held, the pad is the sixteen effects (a square each,
  harder = deeper) while what you play rings on, and letting go plays again. A pad that will not take the program
  works as in 1.3.

What Evan's playtests with the Lightpad turn up goes into the next version.

## New in 1.3: the Lightpad overhaul

After the first playtest with a real Lightpad (8 December 2026), FINGERPAINT stops hoping the pad is set right and
sets it up itself:

- **Every time the pad links** (Bluetooth or the USB port), FINGERPAINT sends it its settings in ROLI's own SysEx: MPE
  on channels 2 to 16, a bend range of 48, slide measured from where the finger lands, its sensitivities (SETUP: PAD
  FEEL), and FINGERPAINT's key, scale, octave and grid. It reads back what the pad has. The pad's own lights then show
  FINGERPAINT's key and scale, and change when you change them on the FM-1. A pad left in single-channel mode by
  another app still glides, presses and slides.
- **Light touches are heard**: the lightest strike is at most 12 dB under the hardest (it was 23). **Leaning in
  swells** a note by 9 dB or more on every melodic sound, and a held note you do not lean on settles lower so the
  swell has room. Pressure bows every string sound, like an e-bow. **Slide over one pad** brightens a sound by an
  octave or moves its wave. **Glide** is a semitone a pad. A slow **lift** rings, a fast one is short; a drum held and
  flicked off is choked.
- **The grid is the part's own**: the kit part is the pad's 4 x 4 with the kick in the bottom left, the others the 5 x
  5 from the key's C3 (SETUP: PAD NOTES lays out the scale's notes only). The picture and the pad always agree.
- **The pad's side button** goes to the next part, as in NOISE: the pad changes grid and the screen follows. Held,
  the pad's squares are the sixteen effects. Tapped twice (1.6), the next way to play.
- **HOME held** opens PAD CHECK: the pad, whether FINGERPAINT set it up, its mode, grid and slide, and the last touch's
  strike, press, glide, slide and lift as they came in. If a value does not move, the pad does not send it.
- **ARP held** is a sustain pedal: what you let go of rings on until ARP comes up (a tap still changes the way to
  play). **OCT- / OCT+** move the pad's grid with the keys; **FX + OCT** moves the key a semitone (the pad relights);
  both OCT at once go back to the middle.
- **Effects are heard at once**: each starts at the FX page's DEPTH, and pressing harder on its key takes it deeper.
  PUMP and ECHO go deeper than before.

Still to come (1.4): the pad lit in each part's colour by a small program of FINGERPAINT's own on the pad, the side
button's double tap and held control page, and knobs that change only the notes your fingers hold.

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

Nothing has to be set on a ROLI Lightpad: FINGERPAINT sets it up when it links (MPE on channels 2 to 16, a bend range of
48, slide from the touch, its key, scale and grid) and checks what the pad has (HOME held: PAD CHECK). For another pad
or a keyboard, MIDI channel 1 is taken for a keyboard and 2 to 16 are fingers. SETUP changes that (MPE: AUTO, EVERY
CHANNEL, OFF; BEND RANGE), and with a Lightpad linked those settings go to the pad too.

## The first minute

1. **Touch the pad.** Part 1 plays GLASS KEYS. Press harder, glide sideways, slide up and down: the dot on the
   picture grows, moves and gets its spark.
2. **REC**, play a phrase, **REC** again. That is the first loop. It sets the length and the tempo.
3. **ENV** is part 2 (SUB PRESS, a bass: pressure opens it), **LFO** part 3 (SAW HERO, a lead), **EDIT** part 4
   (KIT 808: the pad's bottom left square is the kick). **REC** on each gives it a loop. **PRESETS** changes the
   selected part's sound (thirty-one of them: "The sounds").
4. **REC** on a part that plays adds a **layer**. Hold REC a second to take the last layer off; **SEQ** brings it
   back.
5. **Hold FX and press a white key** to punch an effect in. Let go and it snaps back. A double tap locks it on, and
   while you hold it the four knobs are its own (1.6).
6. **Hold FX and turn PRESETS** for section B (1.6): at the next bar line the loops play on as a copy, yours to change,
   and FX + PRESETS back is section A as you left it. When part 4's kit has a loop it plays a fill up to that bar line
   (1.7), and **FX + SEQ** is a fill by itself.
7. **ARP** changes who plays what: see "Seven ways to play".
8. **ARP until the screen says FIELD**, then play three or four notes and take your hands away: the part goes on
   playing them by itself. That is the dice: see "The dice".

## Seven ways to play

| | The pad | The FM-1's keys |
| --- | --- | --- |
| **DUO** | plays the selected part | play it too (SETUP: KEYS PLAY can give them a part of their own) |
| **PAINT** | plays the selected part | are the loop pedal (black keys) and the sixteen effects (white keys) |
| **SHAPE** | one finger presses, bends and brightens the notes of the keys | play the notes |
| **SHAPE FX** | its squares punch the sixteen effects in, pressure being how deep | play the notes |
| **FIELD** | plays the selected part, and paints what it plays into the part's field | play and paint too |
| **FX PAD** | four XY effects, a zone a quarter: a finger brings its effect in, moving and pressing play it ("New in 1.5") | play the notes |
| **LOOPS** | the loop pedal: a column a part (LOOP, MUTE, LAYER OFF, LAYER BACK, the part), PLAY / STOP top right and the sections A to D under it ("New in 1.6"); the square of the section that is on: a fill (1.7) | play the selected part |

## The dice

Three things play by dice, and all three are worked out from a number, never drawn: the same number gives the same
music every time, so nothing is lost by trying, and everything can be put back.

**The knobs' DICE page** (a click of ALGORITHM to the left of PLAY, or HOME eight times) belongs to the selected part:

- **DENSITY** is how much of the part plays. At 100 a loop plays every note as it was recorded. Turned down, its soft
  notes drop out first, the same ones every time round, and every lower setting is a thinning of the one above it:
  turn it back up and they are all there again. A layer recorded while DENSITY is down plays back as it was heard.
- **DRIFT** is how far the part wanders. At 0 nothing does: every round is the same. Turned up, a share of the notes
  takes new dice from time to time (other notes drop out, strikes change), and a loop's or a field's notes are pressed
  and slid a little as if a hand were on them. A change is heard again before the next one comes, so it sounds meant:
  four times at low settings, twice in the middle; from about 70 up every round is new. Back at 0 it is the part as
  it was.
- **RATE** and **STAY BARS** are the field's (below).

**The dice number.** Every part has one, 1 to 99: hold **FX** and turn **SELECT**. Another number is another way
through the same loop or the same paint; the old number is the old way again. The DICE page shows it at the foot of
the screen.

**FIELD** (the fifth way to play, on ARP). What you play on the pad or the keys still sounds, and is also painted into
the selected part's field: up to twelve notes, each as heavy as it was struck, and heavier the longer it is held or
leaned on. The field plays on by itself, a step at a time:

- **RATE** is the step: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32.
- **DENSITY** is the share of the steps that sound, to the note. The first beat of a bar is the last to go, then the
  other beats, then the eighths between them.
- Which note a step plays: the field listens to how you played. Notes played one after another are a line, and the
  field goes on from the notes it has just played the way you went on from them. It joins your steps in new ways
  rather than playing your line back, and the more of a line you play into it, the more it follows you. Notes struck
  together are a chord with no order: from those it picks by weight, the notes you leaned on coming up most. A note
  you played on a beat comes back on beats more than between them. About one note in five is tied into the next.
- The phrase repeats exactly. It is two bars long before there is a loop, and as long as the first loop after (a
  loop shorter than two bars counts twice or four times). DRIFT lets it change; the dice number picks another phrase.
- **STAY BARS** is how long paint lasts: 1, 2, 4, 8 or 16 bars, or ALWAYS. As a note fades it is played softer and
  less often, so the field follows your hands: play a new chord and the old one thins out. Its notes are framed on the
  pad's picture and lit on the keys.

The field plays in every way to play once it is painted, so you can paint, press ARP, and play over it. A muted part's
field is quiet. Before there is a loop it goes by SETUP's TEMPO; after, by the loops' clock. PLAY stops and starts
it: with the loops, and before there is one by itself (1.7.1: FIELD STOPS, FIELD PLAYS; it keeps its paint while it
rests, and REC or new paint has it play on).

**REC writes the field down.** A layer recorded on a part while its field plays gets the field's notes exactly as they
were heard, beside whatever you play yourself, and the field is spent: the loop plays on in its place, and DENSITY and
DRIFT go on working on it. A first loop recorded over a field is cut to whole bars (1, 2, 4 or 8) of its tempo.

**To get rid of it:** **FX + REC** takes the selected part's field and leaves its loop; FX + REC again empties the
part. DRIFT to 0 stops the wandering, DENSITY to 100 brings every note back.

## The sounds

PRESETS turns through thirty-one, in five groups. Twenty are the Vibe's; the eleven in bold are the FM-1 edition's own.

| Group | |
| --- | --- |
| KEYS | GLASS KEYS, NYLON, MALLETS, SQUEEZEBOX, **DRAWBARS**, **CHIP KEYS**, **GLASS HARP** |
| BASS | SUB PRESS, ACID SLIDE, FM BASS, RUBBER BASS, **GROWL BASS** |
| LEAD | SAW HERO, PULSE HERO, BREATH, BOWED, **SYNC HERO**, **SWARM**, **CHAOS** |
| PAD | SWELL PAD, TAPE STRINGS, CHOIR GLASS, SHIMMER, DRONE, **VOWELS**, **HIVE**, **EMBERS** |
| DRUMS | KIT 808, KIT TIGHT, KIT GLITCH, **KIT ARCADE** |

- **Six wavetable sounds** (DRAWBARS, CHIP KEYS, GLASS HARP, GROWL BASS, SYNC HERO, VOWELS): each is a row of eight
  waves, and the finger moves through the row. PRESS and SLIDE morph the wave: more drawbars, a wider pulse, a harder
  sync sweep, another vowel.
- **SWARM and HIVE** are five sawtooths that pull on each other. Left alone they drift apart into a wide chorus;
  PRESS pulls them into one hard voice, SLIDE up spreads them out of each other's reach, SLIDE down locks them.
  HIVE is the slow, wide one.
- **CHAOS and EMBERS** have no fixed wave at all: twelve points that wander a little every time they come round.
  PRESS makes the wave rougher and brighter, SLIDE lets its pitch waver. EMBERS is the soft one.

- **KIT ARCADE** (1.6) is the one kit that is sampled: sixteen short 8-bit drums, played as a game console's DAC
  played them (each at the rate it was made for, held between its points, a little rounded). They sit on the squares
  the other kits have their drums on: KICK, RIM, SNARE, CLAP, CRACK, TOM LO, HAT, TOM MID, HAT 2, TOM HI, OPEN HAT,
  TAIKO, BELL, CRASH, SHAKER and SCRATCH. The finger does what it does on the other kits: a glide is the drum's pitch
  (glide across the SCRATCH), SLIDE down makes it shorter and darker, a hard press after the hit rolls it, and the
  kit's macros are KICK, SNAP and GRIT.

The wavetables are computed from sums of harmonics by `fm1/tools/wt_make.py`; nothing in them is sampled.

**Each sound's three macros** (1.6, the MACROS page; 0 is the sound as it was made):

| Sound | KNOB 1 | KNOB 2 | KNOB 3 |
| --- | --- | --- | --- |
| GLASS KEYS | BELL | SHIMMER | SUSTAIN |
| NYLON | STEEL | RING | BOW |
| MALLETS | HARD | RING | BODY |
| SQUEEZEBOX | REEDS | OCTAVE | BELLOWS |
| DRAWBARS | BARS | PERC | LESLIE |
| CHIP KEYS | DUTY | BLIP | SUB |
| GLASS HARP | RUB | BEAT | SWELL |
| SUB PRESS | GROWL | SQUARE | PLUCK |
| ACID SLIDE | SQUELCH | ACCENT | DECAY |
| FM BASS | GRIT | PLUCK | SUB |
| RUBBER BASS | SNAP | MUTE | SUB |
| GROWL BASS | GROWL | BITE | SUB |
| SAW HERO | DETUNE | SQUARE | BITE |
| PULSE HERO | WIDTH | OCTAVE | SUB |
| BREATH | AIR | CHIFF | BODY |
| BOWED | BOW | SCRATCH | SORDINO |
| SYNC HERO | SYNC | SWEEP | DETUNE |
| SWARM | SPREAD | PULL | SUB |
| CHAOS | CHAOS | UNREST | SUB |
| SWELL PAD | DETUNE | BLOOM | AIR |
| TAPE STRINGS | ENSEMBLE | CELLOS | HISS |
| CHOIR GLASS | VOICES | GLASS | AIRY |
| SHIMMER | SPARKLE | BEAT | SUSTAIN |
| DRONE | BOW | BUZZ | SUB |
| VOWELS | VOWEL | CHOIR | AIR |
| HIVE | SPREAD | PULL | AIR |
| EMBERS | CRACKLE | UNREST | GLOW |
| KIT 808 | KICK | SNAP | GRIT |
| KIT TIGHT | KICK | SNAP | GRIT |
| KIT GLITCH | KICK | SNAP | GRIT |

## The panel

| | |
| --- | --- |
| Keys | Play the selected part (a kit: the lowest key is its first drum). The twenty from F3 to C5 feel velocity and pressure: leaning on a held key presses harder. The seven of the top row (C#5 to G5) feel velocity only. |
| OCT-, OCT+ | The keys an octave down or up, and the Lightpad's grid with them. **FX + OCT**: the key a semitone down or up. Both at once: back to the middle. |
| SEL, ENV, LFO, EDIT | Parts 1 to 4. With **FX** held: mute the part, or bring it back. |
| REC | The selected part's loop button. Empty: record, and REC again closes the loop. Playing: a new layer, and REC again lays it. Held a second: the last layer comes off. **FX + REC**: the part's field is gone, or, when it has none, the part is empty again. |
| PLAY | Every loop from its top, or stop. While the first loop is being recorded: it closes, and plays (with nothing played yet: there is no loop; 1.7.1). With no loop yet: a painted field stops, and plays again from its phrase's top (1.7.1); with nothing painted the selected part plays a phrase of its kind until PLAY again (1.6). Stopping lets go of a locked effect that holds a piece of sound (1.7.1). **FX + PLAY**, twice: every part is empty again (in every section, 1.6). |
| SEQ | The layer taken off comes back. **FX + SEQ**: a fill, from here to the next bar line, on the kit that plays (1.7); again while it plays: called off. |
| FX held | The keys are the loop pedal and the effects, as in PAINT (below): an effect starts at its own DEPTH, and pressing harder on its key takes it deeper; while one is held, KNOB 1 to 3 are its settings and KNOB 4 its lock (1.6). Tapped alone: the locked effects let go (and the FX PAD's latched zones). |
| ARP | Tapped: the way to play, DUO, PAINT, SHAPE, SHAPE FX, FIELD, FX PAD, LOOPS (no pad linked: DUO and FIELD). Held: sustain, what you let go of rings on until ARP comes up (an arp: latched, 1.6). |
| SELECT | The part. With **FX** held: the selected part's dice number. On a list page: the row. |
| PRESETS | The selected part's sound. With **FX** held: the loops' section, A to D (1.6), with a fill up to its bar line when a kit plays (1.7). |
| KNOB 1 to 4 | The four values at the foot of the screen. **HOME** or **ALGORITHM** turns to the next page of them. While an effect is held: its own three settings and its lock (1.6). |
| HOME held | PAD CHECK: what the pad is, how it is set up, and the last touch's five values. HOME again: back. |
| The pad's side button | The next part (a Lightpad set up by FINGERPAINT). Held: the pad's squares are the sixteen effects. Tapped twice: the next way to play, as ARP (1.6). |
| GLO | PAD LINK, then SETUP, then back. **HOME** goes back at once. |
| SAVE | Tapped: keeps the settings (it is lit while something has changed). Held: keeps the loops too, through a power-off (1.4). On PAD LINK: links the picked pad, or lets the linked one go. |
| MASTER | The volume. |

The knobs' pages:

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| PLAY (the selected part) | TONE | SPACE (its share of echo and reverb) | PRESS (how much pressure does) | SLIDE (how much slide does) |
| MACROS (the selected part, 1.6) | its sound's first macro (named for what it does) | its second | its third | WANDER (the three move about by themselves) |
| SOUND (the selected part) | ATTACK | RELEASE | BEND (how far a finger's sideways glide bends) | PAN |
| MOTION (the selected part) | GLIDE (notes slide into each other, OFF to 600 ms) | VIBRATO (a late one, up to a semitone) | DELAY (until the vibrato and tremolo come, 0 to 1.2 s) | TREMOLO (its depth) |
| MIX | PART 1 (its level) | PART 2 | PART 3 | PART 4 |
| FX | DEPTH (of the punch-in effects: all sixteen at once; each has its own while it is held, 1.6) | ECHO | REVERB | DRIVE |
| an effect held (1.6) | its DEPTH | its second setting | its third | LOCK (right: it stays on; left: it lets go) |
| CHORDS (the selected part, 1.6) | CHORD (OFF, SMART, a shape) | SIZE (FIFTH to ELEVENTH, DYNAMIC) | STRUM (up or down, to 120 ms) | VOICING (ROOT, SMOOTH, + BASS) |
| ARP (the selected part, 1.6) | ARP (OFF, Studio's ten presets) | PATTERN (each layer's order) | DENSITY (50: as made) | OCTAVES (1 to 4) |
| DICE (the selected part) | DENSITY (how much of it plays) | DRIFT (how far it wanders) | RATE (its field's step) | STAY BARS (how long paint lasts) |
| FX PAD (only in FX PAD) | ZONE 1 (top left: its effect) | ZONE 2 (top right) | ZONE 3 (bottom left) | ZONE 4 (bottom right) |

**MOTION** is the chip-game lead: turn GLIDE up and every note of the part slides in from the one before it, in the
time it shows, a chord's notes all from the same place (even played a while later, and on loops and fields too). Turn
VIBRATO up and a held note wobbles in pitch, but only after DELAY, faded in over a quarter of a second; TREMOLO does the
same to its level, in step with the vibrato. Every new note starts clean and waits again. At GLIDE OFF, VIBRATO 0 and
TREMOLO 0 a part sounds as its sound was made (a sound's own glide and vibrato stay; these add to them). Try SAW HERO
or PULSE HERO with GLIDE 40 ms, VIBRATO 30, DELAY 300 ms.

The keys as the loop pedal (PAINT, or while FX is held):

- **The sixteen white keys**, left to right, are the effects: REPEAT 1, REPEAT 1/2, REPEAT 1/4, RISE, REVERSE,
  TAPE STOP, HALF, DOUBLE, WOBBLE, CRUSH, LOWPASS, HIPASS, GATE, PUMP, ECHO, FREEZE. Held: on. A double tap: locked on,
  and another double tap lets it go.
- **The eleven black keys**, left to right: the loop buttons of parts 1 to 4 (each works as REC does), the mutes of
  parts 1 to 4, take a layer off, bring it back, play or stop.

The lights follow: a part's button is lit when it is selected, REC while a take runs, PLAY while the loops run, SAVE
while a change is unsaved. On the keys as a pedal, an effect that is on, a loop that plays (blinking while it records)
and a muted part are lit. On the keys as keys, the notes of the field of the part they play are lit.

## The screen

The pad's picture is on the left: its grid with the scale lit (a kit: its sixteen drums; SHAPE FX: the effects), a
dot for every note that sounds, as big as it is pressed, moved by its glide, in its part's colour, and the paint it
leaves; a frame round every note of a field, as bright as the note is heavy. The four parts are beside it: sound,
what the part does (EMPTY, REC, LOOP x3, LAYER 4, FIELD, LOOP + FIELD, MUTED), where the loop or the field's phrase
is, how loud the part is. Under them the four knobs, then two lines: the effects that are on, the loops' section
(1.6: A to D, A>B while B waits for the bar line), the tempo (1.7: FILL while a fill plays) and the keys' octave; the pad's link (on SETUP also how much of the chip's time the sound takes). When the chip runs out of
time the firmware plays fewer voices at once (MAX 8, say) and gives them back when there is room. In FX PAD the pad's
picture is its four zones, named, each in its effect's colour and brighter as the effect comes in, a white dot where the
finger is (as big as it presses), a latched zone framed in white. While an effect sounds (1.6), the header shows a
moving picture of it and its name where FINGERPAINT stood, and while one is held the knobs' line is its own: its three
settings and LOCK, in orange.

A screen reader ([fm1-reader](https://github.com/charlesvestal/fm1-reader)) hears the pages, the knobs and the
messages.

## SETUP

GLO twice. SELECT picks a row, KNOB 1 changes it, SAVE keeps it.

| Row | |
| --- | --- |
| WAY TO PLAY | as ARP |
| KEYS PLAY | THE SELECTED PART, or always PART 1 to 4 |
| KEY PRESSURE | OFF: a key plays as hard as it was struck, and stays there |
| AFTER THE FIRST PASS | PLAY, or NEXT LAYER: the take goes straight on into a second layer |
| TEMPO BEFORE A LOOP | 75 to 148: what a field goes by until a first loop sets the tempo |
| MPE | AUTO (channel 1 a keyboard, 2 to 16 the pad), EVERY CHANNEL (channel 1 a finger too), OFF (all a keyboard) |
| BEND RANGE | AUTO (48, or what the pad says), 2, 12, 24, 48, 96 semitones |
| SLIDE | FROM THE TOUCH (where the finger landed), or FROM THE MIDDLE of the pad |
| PAD GRID | AS THE PAD (a Lightpad set up by FINGERPAINT: the part's own grid, the kit 4 x 4 and the rest 5 x 5; another pad: the picture follows what it plays), or one of the five grids set by hand (a Lightpad is set to it) |
| KEY, SCALE, GRID OCTAVE | the scale the 5 x 5 grid is laid out in; a linked Lightpad is set to them and lights them |
| PAD FEEL | SOFT, MEDIUM, FIRM: how hard the pad has to be played (FINGERPAINT's strike curve and the pad's own sensitivities) |
| PAD NOTES | ALL, SCALE LIT (every note, the scale's lit, as the pad comes), or SCALE ONLY (the pad's hide mode) |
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

`fm1/build.sh check` builds the sound engine and the player for the bench (`fm1/test/fphost.c`: a C compiler and
Python 3 with numpy, nothing else) and runs `fm1/test/check.py`, which plays scripts through them and listens. (One
group of checks, `sections`, builds the bench a second time with the compiler's address checker, `-fsanitize=address,undefined`,
which gcc and clang bring along.)

`fm1/build.sh host` builds the app for fm1-base's host simulator (a C compiler, Python 3 with Pillow) and runs the
scripts in `fm1/app/tests/`: the log, the screenshots and the recordings land in `fm1/out/host/`. The last picture of
`5_card.txt` is `fm1/docs/screen.png`, the picture above. `24_mirror.txt` records what the screen mirror sends, and
`fm1/tools/mirror_check.py` decodes it as the mirror page does and compares the page's picture with the screen's.

`fm1/build.sh rfm1` builds the `.rfm1` for host apps (see "New in 1.6"): fm1-base's host simulator compiled to
WebAssembly with Emscripten (`emcc` 6.0.10 on the PATH, the version fm1-base's release workflow pins, and node). It
lands in `fm1/out/`, checked against the format by fm1-base's `tests/rfm1_test.mjs` and played with an MPE pad's MIDI by
`fm1/test/rfm1_pad.mjs`.

`fm1/build.sh` builds the package, `fm1/out/fingerpaint-fm1-<version>.fwsc`. It fetches fm1-base at a pinned commit
(and the felucca-bsp commit fm1-base pins) into `fm1/work/` and runs fm1-base's own build, which needs JieLi's Linux
toolchain and three files of JieLi's AC79 SDK: fm1-base's `tools/setup_toolchain.sh` fetches them, each checked
against a pinned hash. `.github/workflows/fm1-build.yml` does all of it on GitHub on every push that touches `fm1/`.

The sources: `fm1/app/fpm_engine.c` (the sound engine: voices, loops, fields, effects; floats only, no maths
library), `fpm_play.c` (the player: what a finger, a key and a loop button mean in each way to play; `fpm_mods.h`,
Smart Chords and the arp, is part of it; each sound's three macros are a table in `fpm_engine.c`) and `app.c` (the
panel, the screen, the pad's link). The first two know no hardware and build anywhere. `db_*.h` are dicebox, the
generative library the three firmwares share (its source and its bench are in `dicebox/` at the top of this
repository; these are copies that `dicebox/check.sh` holds to it): `db_dice.h` the dice (a roll is a pure function of
a seed and of where it is asked, with no state), `db_ear.h` the ear the field listens with. `fpm_wt.h` is the wavetables, written by `fm1/tools/wt_make.py`.

## Licence and credits

FINGERPAINT's files are MIT (see [LICENSE](../LICENSE)), copyright Evan (ewlusky). The firmware is built on
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and
[felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita (both MPL-2.0), with fm1-base's own Bluetooth
stack by Henri David (used under MPL-2.0); a package also carries JieLi's boot files, as every FM-1 firmware does. Thirty of the
thirty-one sounds are synthesized by the firmware. KIT ARCADE (1.6) is sixteen short drum samples, 38 KB in all, the
ones [FMLOOP](https://github.com/ewlusky/megamloop)'s sampled kits play; the VIBE edition has none of them.

The dice owe their ideas to others, and none of their code: sawtooths coupled as Kuramoto's oscillators are in Vald
Labs' Kurare; the wave that wanders is Iannis Xenakis' dynamic stochastic synthesis (GENDYN); a change that repeats
before the next one comes is "legitimising" in Mr-Roboto's fm1-tangram; a density knob that thins and restores, and
chance by step, are in the OXI One and Squarp's Hapax.

ROLI and Lightpad are trademarks of their owner, M-VAVE and FM-1 of theirs; this project is not affiliated with or
endorsed by either.
