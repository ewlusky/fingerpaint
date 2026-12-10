# Third-party code in FINGERPAINT's VIBE edition

- `dr_flac.h`: David Reid's FLAC decoder, dr_libs commit dfbebc36e7a17a0f9511798c1bd77d96f0e74413 (v0.13.x), public domain or
  MIT No Attribution (its own text at the end of the file). Unchanged. fp_pack.c builds it with no stdio, no SIMD, no Ogg,
  and memory from its own arena; `freestanding/` holds the three libc headers it names.
