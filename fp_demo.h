/* FINGERPAINT – the demo: PLAY with nothing recorded, and FINGERPAINT plays itself in, part by part, the way the pad
 * plays (pressure that swells, a slide, a field painted in, a lead that glides), so whoever has no pad hears in the
 * first seconds what the firmware is for. What it plays is recorded as real loops: when the demo is done, or as soon
 * as someone plays a note, presses REC, STOP or CLEAR, they are theirs to punch, layer, mute and clear.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Included by fp_host.c: it runs in the audio flow, before the control flow's commands of the same block, and hands
 * its touches straight to the engine (fp_send_audio), on slots of its own (FP_DEMO_SLOT..FP_TOUCH-1), which the
 * control flow keeps free while it plays. While it plays the blocks are FP_DEMO_BLOCK frames at most, so a touch
 * lands within 1.5 ms of where it was written. The control flow says "go" or "stop" (fpv_demo), the audio flow says
 * where it is (fpv_demo_phase). */

#define DM_FINGERS 6
#define DM_VEL 0.6f                                  /* (the demo's touches softer: it sits with other firmwares, about -13 LUFS) */
enum { DS_REC, DS_TOUCH, DS_PHASE, DS_END };
enum { DZ_FLAT, DZ_SWELL, DZ_LEAN };                 /* the pressure while a finger is down */
#define DF_AUTO  1                                   /* a key: no pressure of its own */
#define DF_PAINT 2                                   /* painted into the part's field */
typedef struct { float t; uint8_t kind, part, note, flags, shape; float len, vel, z, dy; } dstep;

/* Written an instrument at a time and played by the clock (dm_sort). Until 1.8.4 it was played down the page: the kicks came
   first, and every snare, clap and hat waited for the last of them, so the demo's drums were a kick alone, then all the
   rest at once at the end of the loop.
   120 a minute: a beat 0.5 s, a sixteenth 0.125 s, two bars 4 s. Part 4 the drums, part 2 the bass, part 1 a field,
   part 3 the lead (indexes 3, 1, 0, 2). Drum notes are the kit's: 36 KICK, 38 SNARE, 39 CLAP, 42 HAT, 46 OPEN HAT. */
#define S16(bar, s) (0.006f + 2.0f * (float)(bar) + 0.125f * (float)(s))
#define DR(bar, s, n, v, l) { S16(bar, s), DS_TOUCH, 3, n, 0, DZ_FLAT, l, v, 0.3f, 0 }
static const dstep DEMO[] = {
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
#define DEMO_N ((int)(sizeof DEMO / sizeof DEMO[0]))

typedef struct { uint8_t on, part; float t0, len, z, dy; uint8_t shape, autop; } dfinger;
static dfinger DMF[DM_FINGERS];
static volatile int32_t dm_want;                     /* the control flow: 1 = play the demo, 0 = stop (or leave it) */
static volatile int32_t dm_phase = -1;               /* the audio flow: -1 idle, 0..3 the part it plays in, 4 done */
static int dm_run, dm_i;
static uint32_t dm_t;                                /* frames since it began */
static uint8_t dm_recd[FP_PARTS];                    /* which parts it has a take open on */
static uint8_t dm_ord[DEMO_N];                       /* the score's steps in the order they are played */
_Static_assert(DEMO_N <= 256, "dm_ord is bytes");
static void dm_sort(void)                            /* by their time; what is at the same time stays as it is written */
{
  for (int i = 0; i < DEMO_N; i++) {
    int j = i;
    for (; j > 0 && DEMO[dm_ord[j - 1]].t > DEMO[i].t; j--) dm_ord[j] = dm_ord[j - 1];
    dm_ord[j] = (uint8_t)i;
  }
}

void fpv_demo(int on) { dm_want = on; }
int fpv_demo_phase(void) { return dm_phase; }

static float dm_press(const dfinger *f, float x)
{
  if (f->shape == DZ_SWELL) { float a = x * 1.2f; if (a > 1) a = 1; return f->z * (0.35f + 0.65f * fsin(0.5f * a)); }   /* (fsin: turns) */
  if (f->shape == DZ_LEAN) return f->z * (0.4f + 0.6f * x);
  return f->z;
}
static void dm_halt(void)
{
  for (int i = 0; i < DM_FINGERS; i++) if (DMF[i].on) { DMF[i].on = 0; fp_send_audio(C_OFF, FP_DEMO_SLOT + i, 0, 0, 0.5f, 0); }
  for (int p = 0; p < FP_PARTS; p++) if (dm_recd[p] && rec_open(&PP[p])) fp_send_audio(C_UNDO, p, 0, 0, 0, 0);   /* a half-made take goes */
  for (int p = 0; p < FP_PARTS; p++) dm_recd[p] = 0;
  dm_run = 0;
}
/* the block [dm_t, dm_t + n): what begins in it, what moves, what ends */
static void demo_run(int n)
{
  if (!dm_run) {
    if (dm_want && dm_phase < 0) { dm_sort(); dm_run = 1; dm_i = 0; dm_t = 0; dm_phase = 0; for (int i = 0; i < DM_FINGERS; i++) DMF[i].on = 0; }
    else { if (!dm_want && dm_phase >= 0) dm_phase = -1; return; }
  }
  if (!dm_want) { dm_halt(); dm_phase = -1; return; }
  float t0 = (float)dm_t * ISR, t1 = (float)(dm_t + (uint32_t)n) * ISR;
  for (int i = 0; i < DM_FINGERS; i++) {             /* the fingers down: lifted, or moved */
    dfinger *f = &DMF[i];
    if (!f->on) continue;
    if (t0 >= f->t0 + f->len) { f->on = 0; fp_send_audio(C_OFF, FP_DEMO_SLOT + i, 0, 0, 0.5f, 0); continue; }
    float x = (t0 - f->t0) / f->len; if (x < 0) x = 0;
    if (!f->autop) fp_send_audio(C_PRESS, FP_DEMO_SLOT + i, 0, 0, dm_press(f, x), 0);
    if (f->dy != 0) fp_send_audio(C_SLIDE, FP_DEMO_SLOT + i, 0, 0, f->dy * x, 0);
  }
  for (; dm_i < DEMO_N && DEMO[dm_ord[dm_i]].t < t1; dm_i++) {
    const dstep *s = &DEMO[dm_ord[dm_i]];
    if (s->kind == DS_PHASE) dm_phase = s->part;
    else if (s->kind == DS_REC) { int p = s->part & 3; fp_send_audio(C_REC, p, 0, 0, 0, 0); dm_recd[p] = (uint8_t)!dm_recd[p]; }
    else if (s->kind == DS_END) { dm_run = 0; for (int p = 0; p < FP_PARTS; p++) dm_recd[p] = 0; dm_phase = 4; return; }
    else {
      int k = -1;                                    /* a free finger, else the one down longest */
      for (int i = 0; i < DM_FINGERS && k < 0; i++) if (!DMF[i].on) k = i;
      if (k < 0) { k = 0; for (int i = 1; i < DM_FINGERS; i++) if (DMF[i].t0 < DMF[k].t0) k = i; }
      dfinger *f = &DMF[k];
      if (f->on) fp_send_audio(C_OFF, FP_DEMO_SLOT + k, 0, 0, 0.5f, 0);
      f->on = 1; f->part = s->part; f->t0 = s->t; f->len = s->len; f->z = s->z; f->dy = s->dy; f->shape = s->shape;
      f->autop = (s->flags & DF_AUTO) != 0;
      fp_send_audio(C_ON, FP_DEMO_SLOT + k, s->part, s->note, s->vel * DM_VEL,
                    (float)((f->autop ? ON_AUTO : 0) | (s->flags & DF_PAINT ? ON_PAINT : 0)));
      if (!f->autop) fp_send_audio(C_PRESS, FP_DEMO_SLOT + k, 0, 0, dm_press(f, 0), 0);
    }
  }
  dm_t += (uint32_t)n;
}
