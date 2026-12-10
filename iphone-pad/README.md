# iPhone Pad

Turns an iPhone into an MPE pad for FINGERPAINT, or for anything else that speaks MPE. Every finger gets its own MIDI
channel (2 to 16) with pitch bend for glide, CC74 for slide and channel pressure, and the 5 x 5 grid is laid out like a
Lightpad's (C3 up, five semitones a row), so FINGERPAINT reads it as its pad.

The iPhone has no pressure sensor (no 3D Touch since the iPhone 11), so the page gets pressure two ways:

- **Finger size**: Safari reports how big each touch is. It moves in a few coarse steps, so the page smooths it. For
  the strike it waits 20 ms and takes the biggest size the touch reaches by then: a hard tap flattens the finger sooner.
- **The tilt stand**: the phone lies on a hinge at its top edge and a block of soft foam at its bottom. Pressing tips it
  a few degrees and the phone's own motion sensors measure the tilt: smooth pressure, shared out between the fingers by
  where they press. The same sensors feel the bump of each tap, which gives the strike (velocity).
- **The pivot stand** (two axes): one point under the top middle of the phone (a ball or a rubber bump) and a foam
  spring under each bottom corner. Now a press tips the phone and also rolls it towards the side it is on, so the page
  gets two sums, enough to give two fingers each their own pressure (one finger on each side, or two in one column).
  With three or more fingers it shares out the rest as the hinge stand does.
- **Screen force**, where there is one: an Apple Pencil on an iPad, or an iPhone with 3D Touch (6s to XS), reports
  real force to Safari, and Auto then takes pressure and strike from it (a finger on an iPad has none and falls back
  to its size). The iPhone 18 Pro Max reports none.

Safari has no Web MIDI, so a small bridge on the PC serves the page over the home Wi-Fi and plays what it sends into
the FM-1 on USB and into a virtual MIDI port called **iPhone Pad** (for the VIBE Playground, a DAW or anything else).
Round trip on a home network is a few milliseconds.

## Start

1. On the PC, double-click **Start iPhone Pad.cmd**. The first time it fetches its parts (npm install). A status page
   opens with two QR codes. Keep the black window open while you play.
2. First time only: double-click **Allow iPhone Pad through the firewall.cmd** and say yes. It adds one Windows Firewall
   rule (TCP 8080 and 8443, private networks only) so the iPhone can reach the bridge.
3. On the iPhone (same Wi-Fi as the PC), point the Camera at QR code 1.
   - **Open the plain pad** plays straight away, with finger size as the pressure.
   - For the motion sensors (tilt pressure, strike, screen kept awake) Safari wants a secure page. Once: tap
     **Download the certificate profile**, Allow; then Settings, **Profile Downloaded**, Install; then Settings,
     General, About, **Certificate Trust Settings**, turn on **iPhone Pad local CA**. After that QR code 2 (or the
     **Open the secure pad** button) opens the pad with everything. Share, **Add to Home Screen** gives a full-screen
     pad. The certificate can only vouch for private network addresses and local names, so it is no use to anyone on
     the internet; remove it any time under Settings, General, VPN and Device Management.
4. Tap **Turn on motion** on the pad and allow it.
5. Plug the FM-1 (FINGERPAINT) into the PC by USB: the bridge finds it within 3 seconds and sends to it. In the VIBE
   Playground or a DAW, pick **iPhone Pad** as the MIDI input.

## Playing

- **☰** opens the settings: layout (5 x 5 like the Lightpad, 5 x 8 tall, 4 x 4 drums from C2), key and scale (only
  the lights; every pad plays its note, as on the Lightpad), where the pressure and the strike come from, glide, slide
  (whole pad, as the Lightpad's default, or from where the finger landed), MPE or one channel, bend range (48 by
  default), and whether the phone makes its own sound (by default only when the PC is not connected).
- **− / +** shift the octave.
- **Calibrate the stand** (in ☰, one minute, on the stand): hands off, four light taps, four hard taps, one firm press.
  It sets the light and firm finger sizes, how far a full press tips the phone, the soft and hard strike and the
  stand's ring frequency. Until then the numbers are guesses. On the pivot stand (pick it under "Phone sits on" first)
  the firm press is on the bottom right pad, which also measures how far a press rolls the phone.
- **Sensors** shows what the phone measures: touch radius and the steps it comes in, the motion rate, tilt, turn and
  bump, live.
- **Record sensors to the PC** writes everything (touches, motion at 60 Hz, each note's strike reading) to
  `logs/*.jsonl` next to the bridge, for tuning.
- If the phone locks, Safari goes to the background or the Wi-Fi drops, the bridge lets go of every held note after
  2.5 seconds.
- An iPhone follows at most five fingers at once. A sixth makes iOS cancel every touch (all notes stop); an iPad
  follows more.

## What goes out

At connect: MPE Configuration Message (lower zone, 15 member channels) and pitch bend range 48 on channels 2 to 16
(FINGERPAINT learns its bend range from it). For each finger, on the channel it was given: pitch bend, CC74 and
channel pressure first, then the note on; while it moves, bend (one pad across = one semitone, a small dead zone keeps
a rolling finger in tune), CC74 and pressure, at most every 6 ms; at lift, pressure 0 and the note off. With 15 fingers
down the oldest gives its channel up. In one-channel mode everything is on channel 1, pressure as poly aftertouch.

## The bridge

`node bridge.mjs --help` lists the options: other ports, more MIDI outputs (`--out loopMIDI`, `--out all`), no virtual
port, a dry run that prints the MIDI instead (`--dry`), a dump of every message with its time (`--dump file`).

- Pages: `http://<PC>:8080/setup` (setup and the plain pad), `https://<PC>:8443/` (the secure pad). The status page
  (`http://localhost:8080/`) and the key that lets a page in are only shown on the PC itself; the key reaches the
  iPhone through the QR code.
- `state/` holds the key, the local certificate authority and the server certificate (made on the first start, the
  server certificate again whenever the PC's addresses change). Keep it out of git; delete it to start over (the
  iPhone then needs the new profile).
- The virtual port comes from `vport/vport.cs`, compiled on the first start with the C# compiler that comes with
  Windows, using the teVirtualMIDI driver that loopMIDI installs.
- A port another program holds (a Chrome tab with the FM-1 web installer, say) shows as busy and is tried again every
  3 seconds.

## Test

`node test/e2e.mjs` starts the bridge as a dry run and plays touches and fake motion into the page in headless
Chromium (it needs Playwright, which playing does not), then checks the MIDI: the MPE setup, the order of bend, slide
and pressure before each note, glide, slide, pressure from finger size and from tilt, two fingers' own pressures on
the pivot stand, pressure and strike from screen force, strike from the stand's swing and from how big the touch gets
in its first frames, two fingers on two channels, held notes let go when the page goes away.

MIT licence, as FINGERPAINT.
