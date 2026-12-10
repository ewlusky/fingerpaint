#!/bin/sh
# pad/fingerpaint-grid.bin -> fm1/app/fpm_grid_bin.h (the bytes both editions upload). CHECK=1: fail if out of date.
set -e
here=$(cd "$(dirname "$0")" && pwd); bin=$here/fingerpaint-grid.bin; out=$here/../fm1/app/fpm_grid_bin.h
tmp=$(mktemp)
{
  echo "/* FINGERPAINT GRID, compiled (pad/FingerpaintGrid.littlefoot with ROLI's compiler, pad/lfc): made by pad/bin2h.sh */"
  echo "#define FGRID_BIN_N $(wc -c < "$bin" | tr -d ' ')"
  echo "static const unsigned char FGRID_BIN[FGRID_BIN_N] = {"
  od -An -v -tu1 "$bin" | awk '{ s = "  "; for (i = 1; i <= NF; i++) s = s $i ","; print s }'
  echo "};"
} > "$tmp"
if [ "${CHECK:-0}" = 1 ]; then cmp -s "$tmp" "$out" && echo "fpm_grid_bin.h is up to date" || { echo "fpm_grid_bin.h is out of date (sh pad/bin2h.sh)"; rm -f "$tmp"; exit 1; }; rm -f "$tmp"
else mv "$tmp" "$out"; fi
