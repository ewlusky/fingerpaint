FINGERPAINT is a synth for your fingers that loops what they do: every touch is kept with its pressure, slide and
glide. Made for the ROLI Lightpad Block M and any MPE controller; plain keys, the mouse and a touch screen work too.
All sounds are synthesized by the firmware: no samples.

## Files

| File | What |
|---|---|
| `fingerpaint.wasm` | The VIBE FM firmware 1.2.0. In the Playground (play.thefirmwarehub.com): load this file. |
| `fingerpaint.zip` | The same firmware with its manifest (fingerpaint.json) and icon, as the SDK packs it. |
| `fingerpaint-fm1-1.2.fwsc` | The FM-1 firmware 1.2 (identity FM-1_953010200). Install from https://evanlusky.com/fm1/native/ |
| `fingerpaint-vibe-1.2.0-demo.mp3` | What PLAY plays when nothing is recorded yet (34 s, rendered by the firmware). |
| `fingerpaint-1.2.0-screens.png` | The stage during the demo: drums, a field, the lead, all four loops. |

## Try it in ten seconds

Load `fingerpaint.wasm` in the Playground and press PLAY. With nothing recorded it plays a 24-second demo built of
real loops: drums, a GROWL BASS that swells with pressure, a field of GLASS HARP that drifts on, a SYNC HERO lead
that glides and gets its vibrato late. Play a note and the loops are yours to layer on. HOME shows what every
control does right now.

## New in 1.2

- PLAY with nothing recorded plays the demo above (the hub's "demo" press finds it).
- A FIELD listens to the order you play in and plays on in that style (the shared dicebox "ear").
- In a DAW (VIBE FM VST): follows the tempo, lays the first loop on the DAW's bars, starts, stops and jumps with
  the DAW's transport. Measured in the plugin: loops land within 1 ms of the DAW's beat.
- HOME's help fits the screen: one control a row, two pages.
- FM-1 1.2: the same engine (the field's ear, 142 bench sound checks).

## Checked

- vibe-check passes; 15 scripted scenarios pass (demo, takes, loops, field, dice, MOTION, pad, DAW, edge cases).
- Live Playground (Chrome, headless): boots, the demo plays from the transport's PLAY and from Space, about
  -19 dBFS RMS, no console errors.
- VIBE FM VST 0.9.1 (Linux CLAP, headless host): 44.1, 48 and 96 kHz, blocks 64 to 1024: silent until played,
  notes sound, no errors; with a DAW transport at 97 BPM the loop holds its two bars and follows start and stop.

## SHA-256

    f83bd90e7dbbc68a370c1a65264dcdcfd95383a89f5d02de51c0b0b47a8502ed  fingerpaint.wasm
    8a7fb0e9bed6eafb64c6952b0748600547a462bc88b76bb2c67856dcc66318ea  fingerpaint.zip
    0e37e38ea9d5b2fce34fc0dc2485e5410832da10f74e4115d72750f6de8b0fcd  fingerpaint-fm1-1.2.fwsc
    605e5c22b9bdae0fb1dd30dec0a6db18831c24ec1dba95129d5f20bfabb63700  fingerpaint-vibe-1.2.0-demo.mp3
    405ccd98aed443e1c725f4229607967c337a224394376d0c432cc2bae5a4ef5c  fingerpaint-1.2.0-screens.png

MIT licence. Source: https://github.com/ewlusky/fingerpaint
