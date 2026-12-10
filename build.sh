#!/bin/sh
# FINGERPAINT, VIBE edition: puts the firmware's files into a VIBE FM SDK and builds it there.
#   sh build.sh <sdk folder>            ->  <sdk>/fingerpaint/ (this folder's files and the engine), <sdk>/build/fingerpaint.wasm
#   sh build.sh <sdk folder> check      ->  the same, then the SDK's vibe-check
# The sound engine is the FM-1 edition's own, fm1/app/fpm_engine.c: fp_host.c includes it, so it goes along into
# fingerpaint/fm1/app/ (the SDK's build compiles only the folder's top-level .c files). Zig 0.13: `zig` or ZIG=...
# SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SDK="${1:?usage: sh build.sh <VIBE FM SDK folder> [check]}"; SDK="$(cd "$SDK" && pwd)"
[ -f "$SDK/tools/build.sh" ] || { echo "$SDK is not a VIBE FM SDK (no tools/build.sh)"; exit 1; }
D="$SDK/fingerpaint"
if [ "$D" != "$HERE" ]; then
  rm -rf "$D"; mkdir -p "$D/fm1/app" "$D/test"
  cp "$HERE"/*.c "$HERE"/*.h "$HERE/firmware.json" "$HERE/icon.png" "$D/"
  cp "$HERE"/fm1/app/fpm_engine.c "$HERE"/fm1/app/fpm_engine.h "$HERE"/fm1/app/fpm_pad.c "$HERE"/fm1/app/fpm_pad.h "$HERE"/fm1/app/fpm_grid.c "$HERE"/fm1/app/fpm_grid.h "$HERE"/fm1/app/fpm_grid_bin.h "$HERE"/fm1/app/db_*.h "$HERE"/fm1/app/fpm_wt.h "$D/fm1/app/"
  cp "$HERE"/test/*.mjs "$D/test/"
  mkdir -p "$D/third_party" "$D/freestanding"                     # packs (fp_pack.c): dr_flac and the libc headers it names
  cp "$HERE"/third_party/dr_flac.h "$D/third_party/"; cp "$HERE"/freestanding/*.h "$D/freestanding/"
fi
(cd "$SDK" && sh tools/build.sh fingerpaint)
if [ "$2" = "check" ]; then (cd "$SDK" && node tools/vibe-check.mjs build/fingerpaint.wasm); fi   # (its verdict is this script's)
