#!/bin/sh
# FINGERPAINT GRID checks in ROLI's own VM (lfc sim) and the PC uploader against a pretend pad. Needs lfc (lfc/build.sh).
set -e
pad=$(cd "$(dirname "$0")" && pwd); LFC=${LFC:-${TMPDIR:-/tmp}/fp-lfc/lfc}; bin=$pad/fingerpaint-grid.bin
fail=0; ok() { echo "ok   $1"; }; bad() { echo "FAIL $1"; fail=1; }
out=$($LFC sim "$bin" cfg:20=5 cfg:3=48 cfg:6=74 cfg:12=64 init repaint "touch:0,0.3,0.3,0.05,0.065" "move:0,0.35,0.5,0.1,0.05" \
      "end:0,0.35,0.5,0,0.05" "msg:$((0x50494E47)),7,0" "msg:$((0x42544E4D)),0,0" btn:0 btnup:0)
echo "$out" | grep -q "checksum ok 1" && ok "program checksum" || bad "program checksum"
# a tap at 6.5 % of full strike (just over a soft landing) plays at the floor, pressure 5 % at 23 (ROLI's straight line: 8 and 6)
echo "$out" | grep -q "sendNoteOn(1, 68, 31)" && ok "light tap: strike 0.065 -> velocity 31 (the floor, 25 %, as NOISE)" || bad "light tap velocity"
echo "$out" | grep -q "sendChannelPressure(1, 23)" && ok "light tap: pressure 0.05 -> 23" || bad "light tap pressure"
echo "$out" | grep -q "sendCC(1, 74," && ok "slide CC 74 at the touch" || bad "slide"
echo "$out" | grep -q "sendPitchBend(1, 82" && ok "glide: pitch bend on a move" || bad "glide"
echo "$out" | grep -q "sendNoteOff(1, 68, 23)" && ok "lift: release velocity bent like the strike" || bad "lift"
echo "$out" | grep -q "sendMessageToHost(1347374663, 7, 5)" && ok "PING 7 -> PONG 7, version 5" || bad "PONG"
echo "$out" | grep -q "sendCC(0, 102, 127)" && ok "side button down: CC 102 127 on the master channel" || bad "button CC"
echo "$out" | grep -q "sendMessageToHost(1112821248, 0, 0)" && ok "side button up reported to the host" || bad "button event"
echo "$out" | grep -q "setLocalConfig(20" && bad "BTNM 0: the button still changes the grid" || ok "BTNM 0: the button leaves the grid alone"
# soft landings (the pad says strike ~0 when a finger lands before any pressure): by default (pad run 4) the note plays at
# once at the floor; with SOFT 12,6 it waits up to 12 ms and takes its strike from the most pressure reached by then
# (x 1.25, at most 0.3, then the curve), so soft taps get a range
S=$((0x534F4654))
d=$($LFC sim "$bin" cfg:20=5 init repaint "touch:0,0.3,0.3,0,0.01" | grep NoteOn)
echo "$d" | grep -q "sendNoteOn(1, 68, 31)" && ok "default: a soft landing plays at once, at the floor" || bad "soft default ($d)"
a=$($LFC sim "$bin" cfg:20=5 init repaint "msg:$S,12,6" "touch:0,0.3,0.3,0,0.01" "move:0,0.31,0.3,0.12,0.01" wait:5 "move:0,0.31,0.3,0.13,0.01" wait:8 \
    "move:0,0.32,0.3,0.15,0.01" "end:0,0.32,0.3,0,0.05" | grep -E "^> |Note")
echo "$a" | sed -n '/wait 8/,$p' | grep -q "sendNoteOn(1, 68, 71)" && [ "$(echo "$a" | sed -n '/wait 8/q;p' | grep -c NoteOn)" = 0 ] \
  && ok "soft landing: no note for 12 ms, then strike from pressure 0.15 -> velocity 71" || bad "soft landing wait ($a)"
b=$($LFC sim "$bin" cfg:20=5 init repaint "msg:$S,12,6" "touch:0,0.3,0.3,0,0.01" "move:0,0.3,0.3,0.08,0.01" "end:0,0.3,0.3,0,0.05" | grep Note | tr '\n' ' ')
echo "$b" | grep -q "sendNoteOn(1, 68, 43).*sendNoteOff(1, 68," && ok "soft tap lifted inside the wait: plays (velocity 43), then ends" || bad "soft short tap ($b)"
c=$($LFC sim "$bin" cfg:20=5 init repaint "msg:$S,12,6" "touch:0,0.3,0.3,0,0.01" "move:0,0.3,0.3,0.35,0.01" | grep NoteOn)
echo "$c" | grep -q "sendNoteOn(1, 68, 96)" && ok "soft landing that turns firm at once: no wait, velocity 96" || bad "soft firm ($c)"
d=$($LFC sim "$bin" cfg:20=5 init repaint "msg:$S,12,6" "msg:$S,0,6" "touch:0,0.3,0.3,0,0.01" | grep NoteOn)
echo "$d" | grep -q "sendNoteOn(1, 68, 31)" && ok "SOFT 12 then SOFT 0: a soft landing plays at once again" || bad "SOFT 0 ($d)"
# pad looks: PADC on pad 5, PADF 2 (outline) leaves its middle dark; PADF 5 (dark) dims pad 10
P=$((0x50414443)); F=$((0x50414446))
d=$($LFC sim "$bin" cfg:20=4 init "msg:$P,5,$((0xff00ff00))" "msg:$F,5,2" "msg:$F,10,5" repaint dump | grep -E "^  [0-9A-F]{6} ")
row5=$(echo "$d" | sed -n 6p | awk '{print $5, $6, $7}'); row9=$(echo "$d" | sed -n 9p | awk '{print $9}')
[ "$row5" = "00FF00 000000 00FF00" ] && ok "PADC + PADF outline" || bad "outline look ($row5)"
[ "$row9" = "0D121F" ] && ok "PADF dark" || bad "dark look ($row9)"
# a screen written straight into the heap (NOISE's way): pad 0 red solid, pad 5 green outline, then the redraw count
h=$($LFC sim "$bin" cfg:20=4 init repaint "heap:124=0000FF81" "heap:144=00FF0082" "heap:224=01" repaint dump | grep -E "^  [0-9A-F]{6} ")
[ "$(echo "$h" | sed -n 1p | awk '{print $1}')" = "FF0000" ] && [ "$(echo "$h" | sed -n 6p | awk '{print $5, $6, $7}')" = "00FF00 000000 00FF00" ] \
  && ok "heap screen: colours and looks from one write" || bad "heap screen"
# the FX PAD (version 5): on the 1 x 1 grid with 'XYZ' 1 in heap 220, four zones of 7 x 7, a dark line between them; a
# latched zone's point in white; a finger sends where it is (glide: X, 48 semitones a full bend; slide 0..127: Y)
le() { printf "%08X" "$1" | sed -E 's/(..)(..)(..)(..)/\4\3\2\1/'; }
X="heap:124=$(le $((0x81FFE82C))) heap:128=$(le $((0x81FF4B3C))) heap:132=$(le $((0x834AB3FF))) heap:136=$(le $((0x81F461DD)))"
X="$X heap:148=$(le $((0x8000FF00))) heap:220=$(le $((0x58595A01))) heap:224=01"
x=$($LFC sim "$bin" cfg:20=1 init repaint $X repaint dump | grep -E "^  [0-9A-F]{6} ")
[ "$(echo "$x" | sed -n 1p | awk '{print $1, $8, $9}')" = "9F901B 000000 9F2E25" ] && [ "$(echo "$x" | sed -n 8p | awk '{print $1, $15}')" = "000000 000000" ] \
  && ok "FX PAD: four zones in their colours, a dark line between them" || bad "FX PAD zones ($(echo "$x" | sed -n 1p))"
[ "$(echo "$x" | sed -n 15p | awk '{print $7}')" = "FFFFFF" ] && ok "FX PAD: a latched zone's point (zone 3, right, bottom)" || bad "FX PAD point"
x=$($LFC sim "$bin" cfg:20=1 cfg:3=48 cfg:6=74 cfg:12=64 cfg:7=0 init repaint $X "touch:0,0.4,0.3,0.3,0.5" "move:0,1.6,1.8,0.4,0.5" | grep -E "send")
echo "$x" | grep -q "sendPitchBend(1, 6963)" && echo "$x" | grep -q "sendCC(1, 74, 108)" && echo "$x" | grep -q "sendPitchBend(1, 9420)" \
  && echo "$x" | grep -q "sendCC(1, 74, 13)" && ok "FX PAD: a finger says where it is (X as glide, Y as slide)" || bad "FX PAD touch ($x)"
y=$($LFC sim "$bin" cfg:20=1 init repaint "heap:124=$(le $((0x81FFE82C)))" "heap:224=01" repaint dump | grep -E "^  [0-9A-F]{6} " | sed -n 8p | awk '{print $8}')
[ "$y" != "000000" ] && ok "without 'XYZ': the 1 x 1 grid is one pad, as before" || bad "1 x 1 without XYZ ($y)"
node "$pad/host/lpgrid.mjs" selftest "$bin" | grep "^selftest" | while read -r l; do echo "$l" | grep -q "matches the program" && ok "$l" || { bad "$l"; exit 1; }; done || fail=1
exit $fail
