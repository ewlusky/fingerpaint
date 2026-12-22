/* FINGERPAINT – the demos: PLAY with nothing recorded, and FINGERPAINT plays itself in, part by part, the way the pad
 * plays (pressure that swells, a slide, a field painted in, fingers that glide), so whoever has no pad hears in the
 * first seconds what the firmware is for. What a demo plays is recorded as real loops: when it is done, or as soon
 * as someone plays a note, presses REC, STOP or CLEAR, they are theirs to punch, layer, mute and clear. 1.9: there are
 * three, one after the other (SHIFT + PLAY, or the button beside the tempo, while the loops are still a demo's own).
 *
 * A score is written an instrument at a time and played by the clock (dm_sort). Until 1.8.4 it was played down the page:
 * the kicks came first, and every snare, clap and hat waited for the last of them.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Included by fp_host.c: it runs in the audio flow, before the control flow's commands of the same block, and hands
 * its touches straight to the engine (fp_send_audio), on slots of its own (FP_DEMO_SLOT..FP_TOUCH-1), which the
 * control flow keeps free while it plays. While it plays the blocks are FP_DEMO_BLOCK frames at most, so a touch
 * lands within 1.5 ms of where it was written. The control flow says which, or none (fpv_demo), the audio flow says
 * where it is (fpv_demo_phase). The parts' sounds and knobs are the control flow's to set (main.c, demo_begin). */

#define DM_FINGERS 6
#define DM_VEL 0.6f                                  /* (the demo's touches softer: what is played over it stands out) */
enum { DS_REC, DS_TOUCH, DS_MOVE, DS_FX, DS_PHASE, DS_END };
enum { DZ_FLAT, DZ_SWELL, DZ_LEAN, DZ_WAVES };       /* the pressure while a finger is down (WAVES: a swell every two beats) */
#define DF_AUTO  1                                   /* a key: no pressure of its own */
#define DF_PAINT 2                                   /* painted into the part's field */
#define DF_VIB   4                                   /* a vibrato of the finger's own, once it rests on a note */
typedef struct { float t; uint8_t kind, part, note, flags, shape; float len, vel, z, dy; } dstep;
/* a finger that is down glides: from where it is to `to` semitones from the note it landed on, in `len` seconds */
#define GL(t, part, note, to, len) { t, DS_MOVE, part, note, 0, 0, len, 0, to, 0 }
/* an effect held, as a hand would hold its pad */
#define FXH(t, fx, len) { t, DS_FX, fx, 0, 0, 0, len, 0, 0, 0 }

/* ---- 1: FIRST TOUCH ---------------------------------------------------------------------------------------------- */
/* 120 a minute: a beat 0.5 s, a sixteenth 0.125 s, two bars 4 s. Part 4 the drums, part 2 the bass, part 1 a field,
   part 3 the lead (indexes 3, 1, 0, 2). Drum notes are the kit's: 36 KICK, 38 SNARE, 39 CLAP, 42 HAT, 46 OPEN HAT. */
#define S16(bar, s) (0.006f + 2.0f * (float)(bar) + 0.125f * (float)(s))
#define DR(bar, s, n, v, l) { S16(bar, s), DS_TOUCH, 3, n, 0, DZ_FLAT, l, v, 0.3f, 0 }
static const dstep DEMO1[] = {
  { 0.0f, DS_PHASE, 0 }, { 0.0f, DS_REC, 3 },
  DR(0, 0, 36, 0.95f, 0.07f), DR(0, 6, 36, 0.95f, 0.07f), DR(0, 8, 36, 0.95f, 0.07f),
  DR(1, 0, 36, 0.95f, 0.07f), DR(1, 6, 36, 0.95f, 0.07f), DR(1, 8, 36, 0.95f, 0.07f), DR(1, 11, 36, 0.9f, 0.07f),
  DR(0, 4, 38, 0.9f, 0.07f), DR(0, 12, 38, 0.9f, 0.07f), DR(1, 4, 38, 0.9f, 0.07f), DR(1, 12, 38, 0.9f, 0.07f), DR(1, 12, 39, 0.7f, 0.07f),
  DR(0, 0, 42, 0.75f, 0.05f), DR(0, 2, 42, 0.45f, 0.05f), DR(0, 4, 42, 0.75f, 0.05f), DR(0, 6, 42, 0.45f, 0.05f),
  DR(0, 8, 42, 0.75f, 0.05f), DR(0, 10, 42, 0.45f, 0.05f), DR(0, 12, 42, 0.75f, 0.05f), DR(0, 14, 42, 0.45f, 0.05f),
  DR(1, 0, 42, 0.75f, 0.05f), DR(1, 2, 42, 0.45f, 0.05f), DR(1, 4, 42, 0.75f, 0.05f), DR(1, 6, 42, 0.45f, 0.05f),
  DR(1, 8, 42, 0.75f, 0.05f), DR(1, 10, 42, 0.45f, 0.05f), DR(1, 12, 42, 0.75f, 0.05f), DR(1, 14, 46, 0.8f, 0.1f),
  /* the bass: pressure swells each note, the last one slides its filter open */
  { 4.0f, DS_REC, 3 }, { 4.0f, DS_PHASE, 1 }, { 4.0f, DS_REC, 1 },
  { 4.006f, DS_TOUCH, 1, 48, 0, DZ_SWELL, 0.8f, 0.8f, 1.0f, 0 },  { 5.0f, DS_TOUCH, 1, 48, 0, DZ_FLAT, 0.3f, 0.8f, 0.6f, 0 },
  { 5.5f, DS_TOUCH, 1, 51, 0, DZ_SWELL, 0.4f, 0.8f, 1.0f, 0 },    { 6.006f, DS_TOUCH, 1, 53, 0, DZ_SWELL, 0.8f, 0.8f, 1.0f, 0 },
  { 7.0f, DS_TOUCH, 1, 55, 0, DZ_FLAT, 0.4f, 0.8f, 0.7f, 0 },     { 7.5f, DS_TOUCH, 1, 58, 0, DZ_SWELL, 0.42f, 0.8f, 1.0f, 0.32f },
  /* a field of five notes painted in, the longer and harder the heavier: it plays on in sixteenths and drifts */
  { 8.0f, DS_REC, 1 }, { 8.0f, DS_PHASE, 2 },
  { 8.3f, DS_TOUCH, 0, 60, DF_PAINT, DZ_LEAN, 0.9f, 0.7f, 0.9f, 0 },  { 8.8f, DS_TOUCH, 0, 63, DF_PAINT, DZ_LEAN, 0.5f, 0.7f, 0.6f, 0 },
  { 9.3f, DS_TOUCH, 0, 67, DF_PAINT, DZ_LEAN, 0.7f, 0.7f, 0.8f, 0 },  { 9.8f, DS_TOUCH, 0, 70, DF_PAINT, DZ_LEAN, 0.4f, 0.7f, 0.5f, 0 },
  { 10.3f, DS_TOUCH, 0, 74, DF_PAINT, DZ_LEAN, 0.5f, 0.7f, 0.7f, 0 },
  /* the lead on the keys: each note glides in from the last, a held one gets its vibrato late */
  { 12.0f, DS_PHASE, 3 }, { 12.0f, DS_REC, 2 },
  { 12.006f, DS_TOUCH, 2, 60, DF_AUTO, DZ_FLAT, 0.42f, 0.85f }, { 12.5f, DS_TOUCH, 2, 63, DF_AUTO, DZ_FLAT, 0.42f, 0.85f },
  { 13.0f, DS_TOUCH, 2, 67, DF_AUTO, DZ_FLAT, 0.95f, 0.85f },   { 14.0f, DS_TOUCH, 2, 70, DF_AUTO, DZ_FLAT, 0.42f, 0.85f },
  { 14.5f, DS_TOUCH, 2, 68, DF_AUTO, DZ_FLAT, 0.42f, 0.85f },   { 15.0f, DS_TOUCH, 2, 67, DF_AUTO, DZ_FLAT, 0.7f, 0.85f },
  { 15.75f, DS_TOUCH, 2, 63, DF_AUTO, DZ_FLAT, 0.22f, 0.85f },
  { 16.0f, DS_REC, 2 },
  /* the second time round the lead answers itself, live (not kept) */
  { 20.0f, DS_TOUCH, 2, 72, DF_AUTO, DZ_FLAT, 0.42f, 0.85f },   { 20.5f, DS_TOUCH, 2, 70, DF_AUTO, DZ_FLAT, 0.42f, 0.85f },
  { 21.0f, DS_TOUCH, 2, 67, DF_AUTO, DZ_FLAT, 1.4f, 0.85f },    { 22.5f, DS_TOUCH, 2, 65, DF_AUTO, DZ_FLAT, 0.42f, 0.85f },
  { 23.6f, DS_PHASE, 4 }, { 23.6f, DS_END },
};

/* ---- 2: LONG GLIDES ---------------------------------------------------------------------------------------------- */
/* 80 a minute: a beat 0.75 s, a bar 3 s, two bars 6 s; the sixteenths swing. Part 1 four fingers that never lift and bend
   each its own way from chord to chord (A flat, E flat, F minor, B flat), part 4 a slow kit with a held pad that
   rolls, part 2 the bass, part 3 one finger that glides from note to note. */
#define T2(b) (0.006f + 0.75f * (float)(b))          /* b: beats from the start */
#define S2(bar, s) (0.006f + 3.0f * (float)(bar) + 0.1875f * (float)(s) + ((s) & 1 ? 0.028f : 0.0f))
#define D2(bar, s, n, v, l) { S2(2 + (bar), s), DS_TOUCH, 3, n, 0, DZ_FLAT, l, v, 0.3f, 0 }
#define B2(b, n, l, z) { T2(16.0f + (b)), DS_TOUCH, 1, n, 0, DZ_SWELL, 0.75f * (l), 0.8f, z, 0 }
#define L2(b) T2(24.0f + (b))
#define E2(b) T2(32.0f + (b))
static const dstep DEMO2[] = {
  { 0.0f, DS_PHASE, 0 }, { 0.0f, DS_REC, 0 },
  { 0.006f, DS_TOUCH, 0, 56, 0, DZ_WAVES, 5.9f, 0.7f, 0.85f, 0 }, { 0.03f, DS_TOUCH, 0, 63, 0, DZ_WAVES, 5.87f, 0.7f, 0.8f, 0 },
  { 0.055f, DS_TOUCH, 0, 67, 0, DZ_WAVES, 5.84f, 0.7f, 0.85f, 0 }, { 0.08f, DS_TOUCH, 0, 72, 0, DZ_WAVES, 5.81f, 0.7f, 0.9f, 0.25f },
  GL(1.30f, 0, 56, -1, 0.30f), GL(1.42f, 0, 72, -2, 0.42f),
  GL(2.80f, 0, 56, -3, 0.30f), GL(2.88f, 0, 67, 1, 0.36f), GL(3.0f, 0, 72, 0, 0.5f),
  GL(4.25f, 0, 56, 2, 0.45f), GL(4.32f, 0, 67, -2, 0.42f), GL(4.4f, 0, 63, -1, 0.36f), GL(4.5f, 0, 72, -2, 0.42f),
  /* the drums */
  { 6.0f, DS_REC, 0 }, { 6.0f, DS_PHASE, 1 }, { 6.0f, DS_REC, 3 },
  D2(0, 0, 36, 1.0f, 0.1f), D2(0, 0, 42, 0.85f, 0.05f), D2(0, 2, 42, 0.55f, 0.05f), D2(0, 4, 38, 0.95f, 0.1f), D2(0, 4, 42, 0.75f, 0.05f),
  D2(0, 6, 42, 0.6f, 0.05f), D2(0, 7, 36, 0.7f, 0.1f), D2(0, 8, 42, 0.85f, 0.05f), D2(0, 10, 36, 0.95f, 0.1f), D2(0, 10, 42, 0.55f, 0.05f),
  D2(0, 11, 44, 0.6f, 0.05f), D2(0, 12, 38, 0.95f, 0.1f), D2(0, 12, 42, 0.75f, 0.05f), D2(0, 14, 46, 0.75f, 0.2f), D2(0, 15, 37, 0.5f, 0.05f),
  D2(1, 0, 36, 1.0f, 0.1f), D2(1, 0, 42, 0.85f, 0.05f), D2(1, 2, 42, 0.55f, 0.05f), D2(1, 3, 36, 0.65f, 0.1f), D2(1, 4, 38, 0.95f, 0.1f),
  D2(1, 4, 42, 0.75f, 0.05f), D2(1, 6, 42, 0.6f, 0.05f), D2(1, 7, 37, 0.5f, 0.05f), D2(1, 8, 42, 0.85f, 0.05f), D2(1, 10, 36, 0.95f, 0.1f),
  { S2(3, 12) - 0.002f, DS_TOUCH, 3, 39, 0, DZ_FLAT, 0.1f, 0.8f, 0.3f, 0 }, D2(1, 12, 38, 0.95f, 0.1f),
  { S2(3, 12), DS_TOUCH, 3, 42, 0, DZ_LEAN, 0.7f, 0.5f, 1.0f, 0.5f },                   /* held, and leant on: it rolls, then twice as fast */
  /* the bass under the chords' lowest finger */
  { 12.0f, DS_REC, 3 }, { 12.0f, DS_PHASE, 2 }, { 12.0f, DS_REC, 1 },
  B2(0, 56, 1.55f, 0.9f), B2(1.78f, 56, 0.2f, 0.5f), B2(2, 55, 1.3f, 0.9f), B2(3.5f, 58, 0.42f, 0.7f),
  B2(4, 53, 1.55f, 0.95f), B2(5.78f, 53, 0.2f, 0.5f), B2(6, 58, 0.95f, 0.9f), B2(7, 60, 0.45f, 0.8f), B2(7.5f, 55, 0.42f, 0.9f),
  /* the lead: one finger lands on E flat, and the rest is glides */
  { 18.0f, DS_REC, 1 }, { 18.0f, DS_PHASE, 3 }, { 18.0f, DS_REC, 2 },
  { L2(0), DS_TOUCH, 2, 75, DF_VIB, DZ_WAVES, 5.75f, 0.85f, 1.0f, 0.2f },
  GL(L2(1.5f), 2, 75, 4, 0.36f), GL(L2(3.2f), 2, 75, 2, 0.16f), GL(L2(3.7f), 2, 75, 0, 0.2f), GL(L2(4.4f), 2, 75, -3, 0.34f),
  GL(L2(5.5f), 2, 75, 0, 0.2f), GL(L2(6.0f), 2, 75, 2, 0.24f), GL(L2(7.0f), 2, 75, -5, 0.36f),
  /* the second time round a finger beside it answers, live (not kept), and the whole mix goes under and comes up */
  { 24.0f, DS_REC, 2 }, { 24.0f, DS_PHASE, 4 },
  { E2(0.5f), DS_TOUCH, 2, 84, DF_VIB, DZ_WAVES, 2.6f, 0.8f, 0.9f, 0 }, GL(E2(2.0f), 2, 84, -2, 0.3f), GL(E2(3.0f), 2, 84, 3, 0.4f),
  FXH(T2(36.0f), 10, 1.45f), FXH(T2(38.0f), 14, 1.4f),
  { E2(6.0f), DS_TOUCH, 2, 82, DF_VIB, DZ_SWELL, 1.4f, 0.8f, 1.0f, 0 }, GL(E2(6.9f), 2, 82, -3, 0.3f),
  { 29.7f, DS_END },
};

/* ---- 3: TWO STEP ------------------------------------------------------------------------------------------------- */
/* 132 a minute: a sixteenth 0.1136 s, a bar 1.8182 s, two bars 3.6364 s; the sixteenths swing. Part 4 a small kit with the
   kick off the beat, part 2 an FM bass, part 1 organ chords cut short, part 3 a voice whose vowel the finger's slide
   turns; then the effects, as a hand plays them. */
#define Q3 (60.0f / 132.0f / 4.0f)
#define S3(bar, s) (0.006f + Q3 * (float)(16 * (bar) + (s)) + ((s) & 1 ? 0.019f : 0.0f))
#define D3(bar, s, n, v) { S3(bar, s), DS_TOUCH, 3, n, 0, DZ_FLAT, 0.05f, v, 0.3f, 0 }
#define B3(bar, s, n, l, v) { S3(2 + (bar), s), DS_TOUCH, 1, n, 0, DZ_SWELL, Q3 * (l), v, 0.8f, 0 }
#define C3(bar, s, n, l) { S3(4 + (bar), s), DS_TOUCH, 0, n, 0, DZ_FLAT, Q3 * (l), 0.8f, 0.5f, 0 }
#define V3(bar, s, n, l, dy) { S3(6 + (bar), s), DS_TOUCH, 2, n, 0, DZ_SWELL, Q3 * (l), 0.85f, 0.9f, dy }
#define P3(s) (0.006f + Q3 * (float)(128 + (s)))     /* the effects: sixteenths from the ninth bar on */
#define L3 (Q3 * 32.0f)                              /* the loop: two bars */
static const dstep DEMO3[] = {
  { 0.0f, DS_PHASE, 0 }, { 0.0f, DS_REC, 3 },
  D3(0, 0, 36, 1.0f), D3(0, 0, 42, 0.6f), D3(0, 2, 46, 0.55f), D3(0, 3, 44, 0.4f), D3(0, 4, 38, 0.95f), D3(0, 4, 39, 0.6f), D3(0, 4, 42, 0.5f),
  D3(0, 6, 46, 0.6f), D3(0, 7, 37, 0.5f), D3(0, 8, 42, 0.6f), D3(0, 9, 37, 0.35f), D3(0, 10, 36, 0.95f), D3(0, 10, 46, 0.5f), D3(0, 11, 44, 0.4f),
  D3(0, 12, 38, 0.95f), D3(0, 12, 39, 0.6f), D3(0, 12, 42, 0.5f), D3(0, 14, 46, 0.6f), D3(0, 15, 44, 0.45f),
  D3(1, 0, 36, 1.0f), D3(1, 0, 42, 0.6f), D3(1, 2, 46, 0.55f), D3(1, 3, 44, 0.4f), D3(1, 4, 38, 0.95f), D3(1, 4, 39, 0.6f), D3(1, 4, 42, 0.5f),
  D3(1, 6, 46, 0.6f), D3(1, 7, 36, 0.8f), D3(1, 8, 42, 0.6f), D3(1, 9, 37, 0.5f), D3(1, 10, 36, 0.95f), D3(1, 10, 46, 0.5f), D3(1, 11, 44, 0.4f),
  D3(1, 12, 38, 0.95f), D3(1, 12, 39, 0.6f), D3(1, 12, 42, 0.5f), D3(1, 13, 37, 0.45f), D3(1, 14, 46, 0.6f), D3(1, 15, 40, 0.4f),
  /* the bass: C, then A flat, G and B flat back up */
  { L3, DS_REC, 3 }, { L3, DS_PHASE, 1 }, { L3, DS_REC, 1 },
  B3(0, 0, 48, 2.6f, 0.9f), B3(0, 3, 48, 0.7f, 0.7f), B3(0, 6, 48, 0.8f, 0.75f), B3(0, 10, 46, 0.9f, 0.8f), B3(0, 11, 48, 0.8f, 0.8f), B3(0, 14, 51, 1.4f, 0.85f),
  B3(1, 0, 56, 2.6f, 0.9f), B3(1, 3, 56, 0.7f, 0.7f), B3(1, 6, 56, 0.8f, 0.75f), B3(1, 8, 55, 1.6f, 0.85f), B3(1, 11, 55, 0.7f, 0.75f), B3(1, 14, 58, 1.4f, 0.85f),
  /* organ chords: C minor 9, A flat 9, G minor 7 */
  { 2 * L3, DS_REC, 1 }, { 2 * L3, DS_PHASE, 2 }, { 2 * L3, DS_REC, 0 },
  C3(0, 3, 63, 0.8f), C3(0, 3, 67, 0.8f), C3(0, 3, 70, 0.8f), C3(0, 3, 74, 0.8f), C3(0, 6, 63, 1.0f), C3(0, 6, 67, 1.0f), C3(0, 6, 70, 1.0f), C3(0, 6, 74, 1.0f),
  C3(0, 11, 63, 0.7f), C3(0, 11, 67, 0.7f), C3(0, 11, 70, 0.7f), C3(0, 11, 74, 0.7f), C3(0, 14, 63, 1.0f), C3(0, 14, 67, 1.0f), C3(0, 14, 70, 1.0f), C3(0, 14, 74, 1.0f),
  C3(1, 3, 63, 0.8f), C3(1, 3, 67, 0.8f), C3(1, 3, 70, 0.8f), C3(1, 3, 72, 0.8f), C3(1, 6, 63, 1.0f), C3(1, 6, 67, 1.0f), C3(1, 6, 70, 1.0f), C3(1, 6, 72, 1.0f),
  C3(1, 11, 62, 0.7f), C3(1, 11, 65, 0.7f), C3(1, 11, 70, 0.7f), C3(1, 11, 74, 0.7f), C3(1, 14, 62, 1.0f), C3(1, 14, 65, 1.0f), C3(1, 14, 70, 1.0f), C3(1, 14, 74, 1.0f),
  /* the voice: each finger's slide turns its vowel, a long one glides */
  { 3 * L3, DS_REC, 0 }, { 3 * L3, DS_PHASE, 3 }, { 3 * L3, DS_REC, 2 },
  V3(0, 0, 67, 1.6f, 0.9f), V3(0, 2, 70, 0.8f, -0.6f), V3(0, 5, 72, 3.6f, -0.9f), GL(S3(6, 7), 2, 72, 3, 0.09f), GL(S3(6, 8), 2, 72, 0, 0.1f),
  V3(0, 11, 70, 0.8f, 0.7f), V3(0, 13, 67, 0.8f, -0.7f),
  V3(1, 0, 75, 3.4f, 0.9f), GL(S3(7, 2), 2, 75, -3, 0.16f), V3(1, 6, 70, 0.9f, -0.6f), V3(1, 8, 72, 0.9f, 0.7f), V3(1, 11, 67, 3.6f, -0.9f), GL(S3(7, 13), 2, 67, -2, 0.12f),
  /* the effects by hand: a stutter, the lows out, crushed, half as long a stutter, a climb, and the tape stops */
  { 4 * L3, DS_REC, 2 }, { 4 * L3, DS_PHASE, 4 },
  FXH(P3(12), 2, Q3 * 3.9f), FXH(P3(24), 11, Q3 * 7.9f), FXH(P3(36), 9, Q3 * 3.9f), FXH(P3(44), 1, Q3 * 3.9f), FXH(P3(52), 3, Q3 * 7.9f), FXH(P3(60), 5, Q3 * 3.9f),
  { P3(64) - 0.012f, DS_END },
};
static const struct { const dstep *s; int n; } DEMOS[FP_DEMOS] = {
  { DEMO1, (int)(sizeof DEMO1 / sizeof DEMO1[0]) }, { DEMO2, (int)(sizeof DEMO2 / sizeof DEMO2[0]) }, { DEMO3, (int)(sizeof DEMO3 / sizeof DEMO3[0]) },
};

typedef struct { uint8_t on, part, note, shape, autop, vib; float t0, len, z, dy, b0, b1, bt, bl, sent; } dfinger;
static dfinger DMF[DM_FINGERS];
static volatile int32_t dm_want;                     /* the control flow: which (1..FP_DEMOS; 0: none, stop) + 256 times how often it asked */
static volatile int32_t dm_at;                       /* the audio flow: that number of asking, and the phase + 1 (0 idle) */
static int dm_have, dm_run, dm_i, dm_ph;
static const dstep *dm_s; static int dm_n;
static uint32_t dm_t;                                /* frames since it began */
static uint8_t dm_recd[FP_PARTS];                    /* which parts it has a take open on */
#define DM_STEPS 200
static uint8_t dm_ord[DM_STEPS];                     /* the score's steps in the order they are played */
_Static_assert(sizeof DEMO1 / sizeof DEMO1[0] <= DM_STEPS && sizeof DEMO2 / sizeof DEMO2[0] <= DM_STEPS && sizeof DEMO3 / sizeof DEMO3[0] <= DM_STEPS, "a demo has more steps than dm_ord");
static void dm_sort(void)                            /* by their time; what is at the same time stays as it is written */
{
  for (int i = 0; i < dm_n; i++) {
    int j = i;
    for (; j > 0 && dm_s[dm_ord[j - 1]].t > dm_s[i].t; j--) dm_ord[j] = dm_ord[j - 1];
    dm_ord[j] = (uint8_t)i;
  }
}
static uint32_t dm_fx; static float dm_fxt[FP_FX];   /* the effects it holds, and until when */
#define DM_ON (dm_run || (dm_want & 255))

void fpv_demo(int k) { dm_want = (((dm_want >> 8) + 1) << 8) | (k > 0 && k <= FP_DEMOS ? k : 0); }
int fpv_demo_phase(void) { int32_t a = dm_at; return (a >> 8) == (dm_want >> 8) ? (int)(a & 255) - 1 : -1; }
static void dm_say(int ph) { dm_ph = ph; dm_at = (dm_have & ~255) | (ph + 1); }

static float dm_press(const dfinger *f, float x)
{
  if (f->shape == DZ_SWELL) { float a = x * 1.2f; if (a > 1) a = 1; return f->z * (0.35f + 0.65f * fsin(0.5f * a)); }   /* (fsin: turns) */
  if (f->shape == DZ_LEAN) return f->z * (0.4f + 0.6f * x);
  if (f->shape == DZ_WAVES) return f->z * (0.45f + 0.55f * f_abs(fsin(0.5f * (x * f->len / 1.5f + 0.06f))));
  return f->z;
}
static float dm_bend(const dfinger *f, float t)      /* where the finger is, semitones from its note; at rest a while: its vibrato */
{
  float x = f->bl > 0.0f ? (t - f->bt) / f->bl : 1.0f, b;
  if (x < 0.0f) x = 0.0f; if (x > 1.0f) x = 1.0f;
  b = f->b0 + (f->b1 - f->b0) * x * x * (3.0f - 2.0f * x);
  if (f->vib) {
    float r = t - (f->bt + f->bl) - 0.22f;           /* (since it came to rest) */
    if (r > 0.0f) b += (r < 0.4f ? r / 0.4f : 1.0f) * 0.28f * fsin(5.4f * r);
  }
  return b;
}
static void dm_halt(void)
{
  for (int i = 0; i < DM_FINGERS; i++) if (DMF[i].on) { DMF[i].on = 0; fp_send_audio(C_OFF, FP_DEMO_SLOT + i, 0, 0, 0.5f, 0); }
  for (int p = 0; p < FP_PARTS; p++) if (dm_recd[p] && rec_open(&PP[p])) fp_send_audio(C_UNDO, p, 0, 0, 0, 0);   /* a half-made take goes */
  for (int p = 0; p < FP_PARTS; p++) dm_recd[p] = 0;
  dm_run = 0; dm_fx = 0;
}
/* the block [dm_t, dm_t + n): what begins in it, what moves, what ends */
static void demo_run(int n)
{
  int32_t want = dm_want;
  if (want != dm_have) {                             /* another one was asked for, or none */
    if (dm_run) dm_halt();
    dm_have = want;
    int k = (int)(want & 255) - 1;
    if (k < 0) { dm_say(-1); return; }
    if (M > 0 || running || fields_alive()) fp_send_audio(C_CLEAR_ALL, 0, 0, 0, 0, 0);   /* (the loops of the one before) */
    dm_run = 1; dm_i = 0; dm_t = 0; dm_fx = 0; dm_s = DEMOS[k].s; dm_n = DEMOS[k].n; dm_sort();
    for (int i = 0; i < DM_FINGERS; i++) DMF[i].on = 0;
    dm_say(0);
  }
  if (!dm_run) return;
  float t0 = (float)dm_t * ISR, t1 = (float)(dm_t + (uint32_t)n) * ISR;
  for (int i = 0; i < FP_FX; i++) if ((dm_fx >> i & 1u) && t0 >= dm_fxt[i]) dm_fx &= ~(1u << i);
  for (int i = 0; i < DM_FINGERS; i++) {             /* the fingers down: lifted, or moved */
    dfinger *f = &DMF[i];
    if (!f->on) continue;
    if (t0 >= f->t0 + f->len) { f->on = 0; fp_send_audio(C_OFF, FP_DEMO_SLOT + i, 0, 0, 0.5f, 0); continue; }
    float x = (t0 - f->t0) / f->len; if (x < 0) x = 0;
    if (!f->autop) fp_send_audio(C_PRESS, FP_DEMO_SLOT + i, 0, 0, dm_press(f, x), 0);
    if (f->dy != 0) fp_send_audio(C_SLIDE, FP_DEMO_SLOT + i, 0, 0, f->dy * x, 0);
    float b = dm_bend(f, t0);
    if (b != f->sent) { f->sent = b; fp_send_audio(C_BEND, FP_DEMO_SLOT + i, 0, 0, b, 0); }
  }
  for (; dm_i < dm_n && dm_s[dm_ord[dm_i]].t < t1; dm_i++) {
    const dstep *s = &dm_s[dm_ord[dm_i]];
    if (s->kind == DS_PHASE) dm_say(s->part);
    else if (s->kind == DS_REC) { int p = s->part & 3; fp_send_audio(C_REC, p, 0, 0, 0, 0); dm_recd[p] = (uint8_t)!dm_recd[p]; }
    else if (s->kind == DS_FX) { int x = s->part & (FP_FX - 1); dm_fx |= 1u << x; dm_fxt[x] = s->t + s->len; }
    else if (s->kind == DS_MOVE) {                   /* the finger that landed there last glides on from where it is */
      int k = -1;
      for (int i = 0; i < DM_FINGERS; i++) if (DMF[i].on && DMF[i].part == s->part && DMF[i].note == s->note && (k < 0 || DMF[i].t0 > DMF[k].t0)) k = i;
      if (k < 0) continue;
      dfinger *f = &DMF[k];
      f->b0 = dm_bend(f, s->t); f->b1 = s->z; f->bt = s->t; f->bl = s->len;
    }
    else if (s->kind == DS_END) { dm_run = 0; dm_fx = 0; for (int p = 0; p < FP_PARTS; p++) dm_recd[p] = 0; dm_say(FP_DEMO_DONE); return; }
    else {
      int k = -1;                                    /* a free finger, else the one down longest */
      for (int i = 0; i < DM_FINGERS && k < 0; i++) if (!DMF[i].on) k = i;
      if (k < 0) { k = 0; for (int i = 1; i < DM_FINGERS; i++) if (DMF[i].t0 < DMF[k].t0) k = i; }
      dfinger *f = &DMF[k];
      if (f->on) fp_send_audio(C_OFF, FP_DEMO_SLOT + k, 0, 0, 0.5f, 0);
      f->on = 1; f->part = s->part; f->note = s->note; f->t0 = s->t; f->len = s->len; f->z = s->z; f->dy = s->dy; f->shape = s->shape;
      f->autop = (s->flags & DF_AUTO) != 0; f->vib = (s->flags & DF_VIB) != 0;
      f->b0 = f->b1 = f->bl = f->sent = 0.0f; f->bt = s->t;
      fp_send_audio(C_ON, FP_DEMO_SLOT + k, s->part, s->note, s->vel * DM_VEL,
                    (float)((f->autop ? ON_AUTO : 0) | (s->flags & DF_PAINT ? ON_PAINT : 0)));
      if (!f->autop) fp_send_audio(C_PRESS, FP_DEMO_SLOT + k, 0, 0, dm_press(f, 0), 0);
    }
  }
  dm_t += (uint32_t)n;
}
