#!/bin/sh
# FINGERPAINT for the VIBE FM: the native checks (test/host_test.c says what they ask), with the address and undefined
# sanitizers under them. Needs a C compiler and a VIBE FM SDK (its C is linked in).
#
#   sh test/host_test.sh <vibe-fm-sdk>
# SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
set -e
SDK="$(cd "${1:?usage: sh test/host_test.sh <vibe-fm-sdk>}" && pwd)"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/fingerpaint-host-test"
${CC:-cc} -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer \
    -I"$SDK/sdk/include" -I"$SDK/sdk/src" -I"$HERE" -o "$OUT" "$HERE/test/host_test.c" \
    "$HERE/main.c" "$HERE/fp_view.c" "$HERE/fp_pad.c" "$SDK/sdk/src/vibe_sdk.c" "$SDK/sdk/src/vibe_font.c" -lm
for c in "rate 48000 128" "rate 44100 127" "rate 96000 256" "rate 192000 255" "rate 352800 128" "rate 384000 256" \
         "rate 768000 256" "rate 8000 1" "nan" "sysex" "midiout 256 7" "midiout 256 2" "midiout 128 5"; do
    ASAN_OPTIONS=detect_leaks=0 "$OUT" $c
done
echo "host_test: all passed"
