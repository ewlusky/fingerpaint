#!/bin/sh
# FINGERPAINT for the VIBE FM: the native checks (test/host_test.c says what they ask, test/random_test.c plays at
# random), with the address and undefined sanitizers under them. Needs a C compiler and a VIBE FM SDK (its C is linked in).
#
#   sh test/host_test.sh <vibe-fm-sdk>
# SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
set -e
SDK="$(cd "${1:?usage: sh test/host_test.sh <vibe-fm-sdk>}" && pwd)"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/fingerpaint-host-test"
build() {                                                   # build OUT FILES: them, the firmware's and the SDK's own C
    o="$1"; shift
    ${CC:-cc} -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer \
        -I"$SDK/sdk/include" -I"$SDK/sdk/src" -I"$HERE" -o "$o" "$@" \
        "$HERE/main.c" "$HERE/fp_view.c" "$HERE/fp_pad.c" "$HERE/fp_pack.c" "$SDK/sdk/src/vibe_sdk.c" "$SDK/sdk/src/vibe_font.c" -lm
}
build "$OUT" "$HERE/test/host_test.c" & one=$!
build "$OUT-random" "$HERE/test/random_test.c" "$HERE/fp_host.c" & two=$!
wait $one; wait $two
# the cases side by side, as many as there are processors (NP=1: one after the other); their lines in order at the end
PK="${TMPDIR:-/tmp}/fingerpaint-host-packs"                 # the test pack and a pack of broken files, through the loader
rm -rf "$PK"; mkdir -p "$PK"; cp -R "$HERE/test/packs/TestPack" "$PK/"
python3 "$HERE/test/make_brokenpack.py" "$PK" "$HERE/test/packs/TestPack/Equator/Samples/Test Lead Set/Test Lead Set-C3-127.flac" > /dev/null
D="$(mktemp -d)"
trap 'rm -rf "$D"' EXIT
export OUT D PK
n=0
for c in "rate 48000 128" "rate 44100 127" "rate 96000 256" "rate 192000 255" "rate 352800 128" "rate 384000 256" \
         "rate 768000 256" "rate 8000 1" "nan" "sysex" "midiout 256 7" "midiout 256 2" "midiout 128 5" \
         "live 48000 128" "live 44100 127" "live 96000 256" "live 192000 64" "live 768000 256" "live 8000 7" \
         "clk 48000 128" "clk 44100 127" "clk 96000 256" "clk 192000 64" "clk 22050 255" "clk 8000 1" \
         "demos 48000 128" "demos 44100 127" "demos 96000 256" \
         "stop 48000 effects" "stop 96000 daw" "stop 44100 hands" "hands 48000" \
         "keep project" "keep rates" "keep full" "keep spoilt" "packs" \
         "random 100 6 20" "random 106 6 20" "random 112 6 20" "random 118 6 20"; do
    n=$((n + 1))
    echo "$n $c"
done | xargs -P "${NP:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)}" -L 1 sh -c '
    n=$(printf %02d "$0")
    [ "$1" = packs ] && set -- packs "$PK"
    P="$OUT"; if [ "$1" = random ]; then P="$OUT-random"; shift; fi
    { ASAN_OPTIONS=detect_leaks=0 "$P" "$@" && : > "$D/$n.ok" || echo "FAILED: ${P##*/} $*"; } > "$D/$n.txt" 2>&1'
cat "$D"/*.txt
[ "$(ls "$D"/*.txt | wc -l)" = 41 ] && [ "$(ls "$D"/*.ok | wc -l)" = 41 ] || { echo "host_test: FAILED"; exit 1; }
echo "host_test: all 41 passed"
