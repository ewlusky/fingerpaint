/* FINGERPAINT – the audio flow: the voices (four kinds of sound that answer to strike, glide, slide, press and lift),
 * the looper (it keeps what the fingers did, not the audio: every layer can still change its sound), the sends and
 * the punch-in effects.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Nothing here logs, stores, draws or sets lights (two flows). Commands come in over one ring (fp_send), the display
 * reads fp_st – values of 32 bits that only this flow writes. */
#include "fp_shared.h"
#include "vibe_dsp.h"

void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);

volatile uint32_t fp_fx_mask;
volatile float    fp_fx_live = -1.0f;
volatile int32_t  fp_sel;
fp_state_t fp_st;

static float SR, ISR;
static float SIN[1025];
static inline float fsin(float ph)
{
  ph -= (float)(int)ph; if (ph < 0) ph += 1.0f;
  float x = ph * 1024.0f; int i = (int)x;
  return SIN[i] + (SIN[i + 1] - SIN[i]) * (x - (float)i);
}
/* 2^x and a one-pole's factor, our own. The SDK's vd_exp2 runs its series from 0 to 1 and is a ten-thousandth off just
   under a whole number, which is where a one-pole's factor lives (2^x just under 0): with vd_coef every decay and
   release ended within a quarter of a second, whatever was asked. Here the nearest whole number goes by the exponent
   and the rest, -0.5 to 0.5, by a series one term longer: right to a millionth. */
typedef union { float f; uint32_t u; } fp_fbits;
static float fp_exp2(float x)
{
  if (x < -100.0f) return 0.0f;
  if (x > 100.0f) x = 100.0f;
  int i = (int)(x + 100.5f) - 100;
  float f = x - (float)i;
  float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * (0.00133336f + f * 0.00015404f)))));
  fp_fbits b; b.u = (uint32_t)(i + 127) << 23;
  return p * b.f;
}
static inline float fp_coef(float s, float rate) { return s <= 0 ? 0.0f : fp_exp2(-1.442695f / (s * rate)); }   /* 1/e in s */
static inline float pblep(float t, float dt)
{
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}

/* ================================================================ the sounds ===================================== */
enum { K_VA, K_FM, K_STR, K_DRUM };
typedef struct {
  const char *name; int kind, cat, mono;
  float shape, pw, mix2, tune2, det, sub, noise;     /* the source (what each means: see the kind's render) */
  float cut, res, ktrk, fenv, fdec;                  /* the filter: cutoff as a note number, its envelope in semitones */
  float atk, dec, sus, rel;
  float pamp, pcut, pvib, pmod;                      /* PRESS -> level (0..1), cutoff (st), vibrato (st), timbre */
  float scut, smod;                                  /* SLIDE -> cutoff (st), timbre (both ways from where the finger landed) */
  float vcut;                                        /* STRIKE -> cutoff (st) */
  float vibd, vibdly, porta;                         /* a vibrato that comes by itself after a while; mono glide (s) */
  float cho, dly, rev, gain;
} fp_sound;

static const fp_sound SOUNDS[FP_SOUNDS] = {
  /* name          kind    cat        mono  shape  pw    mix2  tune2 det   sub   noise  cut  res   ktrk  fenv fdec   atk    dec   sus   rel    pamp pcut pvib  pmod   scut smod   vcut  vibd vibdly porta  cho   dly   rev   gain */
  { "GLASS KEYS", K_FM, CAT_KEYS, 0, 0.28f, 0.0f, 0.5f, 14.0f, 4, 0.0f, 0.0f, 110, 0.0f, 0.3f, 1.1f, 0.22f, 0.002f, 1.6f, 0.0f, 0.5f, 0.0f, 0, 0.25f, 0.6f, 0, 1.2f, 0, 0.0f, 0.0f, 0, 0.35f, 0.15f, 0.35f, 1.15f },
  { "NYLON", K_STR, CAT_KEYS, 0, 0.55f, 0.35f, 0.0f, 0.0f, 0, 0.0f, 1.0f, 112, 0.0f, 0.5f, 0, 0.2f, 0.001f, 0.3f, 0.45f, 0.25f, 0.0f, 10, 0.2f, 0.0f, 0, 0.35f, 18, 0.0f, 0.0f, 0, 0.1f, 0.1f, 0.3f, 1.1f },
  { "MALLETS", K_FM, CAT_KEYS, 0, 2.4f, 0.0f, 0.0f, 3.5f, 0, 0.25f, 0.0f, 120, 0.0f, 0.2f, 3.0f, 0.12f, 0.001f, 0.7f, 0.0f, 0.4f, 0.0f, 0, 0.0f, 0.5f, 0, 1.0f, 0, 0.0f, 0.0f, 0, 0.1f, 0.25f, 0.4f, 0.9f },
  { "SQUEEZEBOX", K_VA, CAT_KEYS, 0, 0.5f, 0.5f, 0.5f, 12.0f, 3, 0.5f, 0.0f, 96, 0.1f, 0.4f, 0, 0.2f, 0.01f, 0.2f, 1.0f, 0.12f, 0.75f, 24, 0.0f, 0.0f, 18, 0.3f, 0, 0.0f, 0.0f, 0, 0.6f, 0.0f, 0.3f, 0.3f },
  { "SUB PRESS", K_VA, CAT_BASS, 1, 0.0f, 0.5f, 0.0f, 0.0f, 0, 0.9f, 0.0f, 62, 0.25f, 0.3f, 14, 0.18f, 0.003f, 0.3f, 0.85f, 0.12f, 0.0f, 40, 0.0f, 0.0f, 24, 0.0f, 10, 0.0f, 0.0f, 0.05f, 0.0f, 0.0f, 0.05f, 0.5f },
  { "ACID SLIDE",  K_VA,   CAT_BASS,  1,    0.15f, 0.5f, 0.0f, 0.0f,  0,   0.0f, 0.0f,  70,  0.78f, 0.2f, 30,  0.16f, 0.002f, 0.25f, 0.6f, 0.08f, 0.0f, 20, 0.0f,  0.0f,  36,  0.3f,  14,   0.0f, 0.0f, 0.07f, 0.0f,  0.2f,  0.1f,  0.6f },
  { "FM BASS", K_FM, CAT_BASS, 0, 2.2f, 0.25f, 0.0f, 1.0f, 0, 0.4f, 0.0f, 110, 0.0f, 0.2f, 3.5f, 0.1f, 0.002f, 0.35f, 0.55f, 0.1f, 0.0f, 0, 0.0f, 0.8f, 0, 1.5f, 0, 0.0f, 0.0f, 0, 0.0f, 0.0f, 0.05f, 0.65f },
  { "RUBBER BASS", K_STR, CAT_BASS, 0, 0.35f, 0.6f, 0.0f, 0.0f, 0, 0.3f, 1.0f, 100, 0.1f, 0.4f, 0, 0.2f, 0.001f, 0.3f, 0.3f, 0.15f, 0.0f, 12, 0.15f, 0.0f, 0, 0.35f, 12, 0.0f, 0.0f, 0, 0.0f, 0.0f, 0.08f, 1.2f },
  { "SAW HERO",    K_VA,   CAT_LEAD,  0,    0.0f,  0.5f, 0.6f, 0.0f,  9,   0.0f, 0.0f,  92,  0.3f, 0.5f, 12,   0.3f, 0.004f, 0.4f, 0.8f, 0.2f,  0.2f, 18, 0.4f,  0.0f,  24,  0.0f,  10,   0.3f, 0.35f, 0,     0.3f,  0.3f,  0.3f,  0.5f },
  { "PULSE HERO", K_VA, CAT_LEAD, 1, 0.6f, 0.5f, 0.0f, 0.0f, 0, 0.0f, 0.0f, 104, 0.1f, 0.5f, 0, 0.2f, 0.002f, 0.2f, 0.9f, 0.08f, 0.0f, 8, 0.5f, 0.0f, 0, 0.4f, 0, 0.35f, 0.3f, 0.04f, 0.1f, 0.35f, 0.2f, 0.38f },
  { "BREATH", K_VA, CAT_LEAD, 0, 0.5f, 0.5f, 0.0f, 0.0f, 0, 0.6f, 0.22f, 84, 0.05f, 0.8f, 0, 0.2f, 0.03f, 0.2f, 1.0f, 0.15f, 1.0f, 26, 0.25f, 0.0f, 14, 0.25f, 0, 0.12f, 0.5f, 0, 0.15f, 0.2f, 0.45f, 0.36f },
  { "BOWED", K_STR, CAT_LEAD, 0, 0.14f, 0.3f, 0.5f, 0.0f, 0, 0.0f, 0.3f, 98, 0.15f, 0.5f, 0, 0.2f, 0.04f, 0.3f, 1.0f, 0.2f, 0.35f, 14, 0.3f, 1.0f, 0, 0.3f, 0, 0.1f, 0.6f, 0, 0.2f, 0.15f, 0.45f, 1.8f },
  { "SWELL PAD", K_VA, CAT_PAD, 0, 0.0f, 0.5f, 0.9f, 0.0f, 14, 0.2f, 0.0f, 78, 0.1f, 0.3f, 0, 0.5f, 0.35f, 0.6f, 0.9f, 1.2f, 0.5f, 30, 0.0f, 0.0f, 24, 0.0f, 0, 0.0f, 0.0f, 0, 0.7f, 0.25f, 0.6f, 0.44f },
  { "TAPE STRINGS", K_VA, CAT_PAD, 0, 0.2f, 0.5f, 0.8f, 12.0f, 11, 0.0f, 0.02f, 90, 0.0f, 0.4f, 0, 0.5f, 0.18f, 0.5f, 0.85f, 0.7f, 0.3f, 18, 0.3f, 0.0f, 18, 0.2f, 0, 0.12f, 0.4f, 0, 0.8f, 0.1f, 0.5f, 0.38f },
  { "CHOIR GLASS", K_FM, CAT_PAD, 0, 0.7f, 0.1f, 0.8f, 2.0f, 7, 0.0f, 0.0f, 108, 0.0f, 0.3f, 0.6f, 1.2f, 0.25f, 0.8f, 0.85f, 1.4f, 0.6f, 0, 0.2f, 1.4f, 0, 1.6f, 0, 0.0f, 0.0f, 0, 0.6f, 0.3f, 0.7f, 0.48f },
  { "SHIMMER", K_FM, CAT_PAD, 0, 0.6f, 0.0f, 0.7f, 7.0f, 10, 0.0f, 0.0f, 124, 0.0f, 0.2f, 1.6f, 1.5f, 0.02f, 2.5f, 0.3f, 2.0f, 0.3f, 0, 0.15f, 1.0f, 0, 1.2f, 0, 0.0f, 0.0f, 0, 0.5f, 0.45f, 0.8f, 0.46f },
  { "DRONE", K_STR, CAT_PAD, 0, 0.2f, 0.45f, 0.35f, 0.0f, 0, 0.3f, 0.2f, 96, 0.2f, 0.4f, 0, 0.2f, 0.3f, 0.5f, 1.0f, 1.5f, 0.25f, 20, 0.0f, 0.8f, 0, 0.4f, 0, 0.0f, 0.0f, 0, 0.4f, 0.2f, 0.7f, 1.8f },
  { "KIT 808", K_DRUM, CAT_DRUMS, 0, 0, 0, 0, 0, 0, 0, 0, 130, 0, 0, 0, 0.1f, 0.001f, 0.1f, 0, 0.1f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.05f, 0.12f, 0.8f },
  { "KIT TIGHT", K_DRUM, CAT_DRUMS, 0, 1, 0, 0, 0, 0, 0, 0, 130, 0, 0, 0, 0.1f, 0.001f, 0.1f, 0, 0.1f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.18f, 0.8f },
  { "KIT GLITCH", K_DRUM, CAT_DRUMS, 0, 2, 0, 0, 0, 0, 0, 0, 130, 0, 0, 0, 0.1f, 0.001f, 0.1f, 0, 0.1f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.2f, 0.15f, 0.78f },
};
const char *const FP_CAT_NAME[CAT_COUNT] = { "DRUMS", "BASS", "KEYS", "LEAD", "PAD" };
const char *fp_sound_name(int s) { return SOUNDS[s < 0 ? 0 : s >= FP_SOUNDS ? FP_SOUNDS - 1 : s].name; }
int fp_sound_cat(int s) { return SOUNDS[s < 0 ? 0 : s >= FP_SOUNDS ? FP_SOUNDS - 1 : s].cat; }
int fp_sound_is_drums(int s) { return SOUNDS[s < 0 ? 0 : s >= FP_SOUNDS ? FP_SOUNDS - 1 : s].kind == K_DRUM; }
/* a bass sits an octave under what is played: the pad's grid starts at C3, the keys too */
int fp_sound_oct(int s) { return fp_sound_cat(s) == CAT_BASS ? -12 : 0; }

/* the drums of a kit: sixteen, a note each (from C1 = 36 up, and again every sixteen notes) */
typedef struct { const char *name; float f0, sweep, tsw, tdec, tone, nlev, nfreq, ndec; int metal, clap, hp; } drumdef;
static const drumdef DRUMS[16] = {
  { "KICK",     48,  3.2f, 0.035f, 0.55f, 1.0f, 0.04f, 3000, 0.02f, 0, 0, 0 },
  { "RIM",      430, 0.4f, 0.01f,  0.035f, 0.7f, 0.35f, 2500, 0.03f, 0, 0, 0 },
  { "SNARE",    185, 0.6f, 0.02f,  0.14f, 0.55f, 0.75f, 2400, 0.2f,  0, 0, 0 },
  { "CLAP",     0,   0,    0.01f,  0.01f, 0.0f, 1.0f,  1300, 0.25f, 0, 1, 0 },
  { "SNARE 2",  240, 0.4f, 0.015f, 0.09f, 0.5f, 0.85f, 3800, 0.13f, 0, 0, 1 },
  { "TOM LO",   95,  0.9f, 0.05f,  0.4f,  1.0f, 0.06f, 1500, 0.04f, 0, 0, 0 },
  { "HAT",      0,   0,    0.01f,  0.01f, 0.0f, 0.0f,  8000, 0.055f, 1, 0, 1 },
  { "TOM MID",  140, 0.9f, 0.05f,  0.33f, 1.0f, 0.06f, 1800, 0.04f, 0, 0, 0 },
  { "HAT 2",    0,   0,    0.01f,  0.01f, 0.0f, 0.2f,  9500, 0.025f, 1, 0, 1 },
  { "TOM HI",   200, 0.8f, 0.045f, 0.27f, 1.0f, 0.06f, 2200, 0.04f, 0, 0, 0 },
  { "OPEN HAT", 0,   0,    0.01f,  0.01f, 0.0f, 0.0f,  8000, 0.42f, 1, 0, 1 },
  { "CONGA",    310, 0.25f, 0.02f, 0.2f,  1.0f, 0.1f,  2000, 0.02f, 0, 0, 0 },
  { "COWBELL",  0,   0,    0.01f,  0.01f, 0.0f, 0.0f,  2600, 0.28f, 2, 0, 0 },
  { "CRASH",    0,   0,    0.01f,  0.01f, 0.0f, 0.5f,  6500, 1.3f,  1, 0, 1 },
  { "SHAKER",   0,   0,    0.01f,  0.01f, 0.0f, 1.0f,  7500, 0.07f, 0, 0, 1 },
  { "ZAP",      160, 14.0f, 0.045f, 0.22f, 0.9f, 0.0f, 3000, 0.02f, 0, 0, 0 },
};
typedef struct { float pitch, decay, noise, sweep, crush; } kitdef;
static const kitdef KITS[3] = { { 1.0f, 1.0f, 1.0f, 1.0f, 0 }, { 1.4f, 0.55f, 1.25f, 0.7f, 0 }, { 0.75f, 0.7f, 1.0f, 2.6f, 1 } };
static int drum_of(int note) { int d = (note - 36) % 16; return d < 0 ? d + 16 : d; }
const char *fp_drum_name(int s, int note) { (void)s; return DRUMS[drum_of(note)].name; }

/* ================================================================ the command ring ============================== */
#define QN 2048
static fp_cmd q[QN];
static volatile uint32_t qw, qr;
void fp_send(int cmd, int a, int b, int c, float v, float w)
{
  uint32_t wi = qw;
  if (wi - qr >= QN - 64 && cmd >= C_BEND && cmd <= C_GLOBAL) return;   /* nearly full: a move may be lost, a note never */
  if (wi - qr >= QN) return;
  fp_cmd *x = &q[wi % QN];
  x->cmd = (uint8_t)cmd; x->a = (uint8_t)a; x->b = (uint8_t)b; x->c = (uint8_t)c; x->v = v; x->w = w;
  VIBE_RELEASE();
  qw = wi + 1;
}

/* ================================================================ the voices ==================================== */
#define OWN_LOOP 0x80000000u
#define G_LIVE FP_TAKES                              /* the group of what is played now (a part's layers: 0..FP_TAKES-1) */
typedef struct {
  int on, gate, part, group, note, kind, autop, drum, loop;
  uint32_t owner, age;
  const fp_sound *s;
  float vel, lift;
  float bend_t, press_t, slide_t, bend, press, slide;   /* what the finger says, and smoothed */
  int fresh;
  float note_cur;                                    /* the pitch it glides from (mono) */
  float ph1, ph2, ph3, phs, fbz, dt, g;
  float env, a_inc, d_coef, r_coef, sus; int est;
  float fe;                                          /* the filter's envelope, 1 -> 0 */
  float vibph, t;
  vd_svf f; vd_noise nz;
  float pan;
  /* string */
  int dw, exc_n; float dlp, exc_lp, exc_amp, dlen, dcx;
  /* drum */
  float d_t, d_ta, d_na, d_ph, d_mph[4], d_hold; int d_clap, d_cnt; float roll;
} voice;
static voice V[FP_VOICES];
static float STR[FP_VOICES][4096];
static uint32_t vage;
static int vgen[FP_VOICES];

/* a block's copy of what the knobs say, a part each */
typedef struct { int sound; float tone, atk, rel, space, press, slide, glide; int oct; float level, pan; int mute; } partprm;
static partprm PR[FP_PARTS];
static float gx[FP_PARTS][FP_TAKES + 1][3]; static int gon[FP_PARTS][FP_TAKES + 1];   /* expression for a whole group */
static float beat_len = 24000;

static voice *voice_find(uint32_t own) { for (int i = 0; i < FP_VOICES; i++) if (V[i].on && V[i].owner == own) return &V[i]; return 0; }
static voice *voice_alloc(void)
{
  int best = -1; float bl = 1e9f;
  for (int i = 0; i < FP_VOICES; i++) if (!V[i].on) return &V[i];
  for (int i = 0; i < FP_VOICES; i++) if (!V[i].gate && V[i].env < bl) { bl = V[i].env; best = i; }
  if (best < 0) { uint32_t old = 0xFFFFFFFFu; for (int i = 0; i < FP_VOICES; i++) if (V[i].age < old) { old = V[i].age; best = i; } }
  return &V[best];
}

static void env_setup(voice *v, const fp_sound *s, const partprm *p)
{
  float a = s->atk * p->atk, r = s->rel * p->rel;
  if (a < 0.0005f) a = 0.0005f;
  v->a_inc = 1.0f / (a * SR);
  v->d_coef = fp_coef(s->dec * 0.4f, SR);
  v->r_coef = fp_coef((r < 0.004f ? 0.004f : r) * 0.4f, SR);
  v->sus = s->sus;
}

static void drum_start(voice *v, int d, float vel)
{
  v->drum = d; v->d_t = 0; v->d_ph = 0; v->d_clap = DRUMS[d].clap ? 3 : 0; v->d_cnt = 0;
  v->d_ta = DRUMS[d].tone * vel; v->d_na = (DRUMS[d].nlev + (DRUMS[d].metal ? 1.0f : 0.0f)) * vel;
  v->roll = 0;
}

static void voice_on(uint32_t own, int group, int part, int note, float vel, int autop)
{
  const partprm *p = &PR[part];
  const fp_sound *s = &SOUNDS[p->sound];
  if (vel < 0.02f) vel = 0.02f; if (vel > 1) vel = 1;
  if (s->kind != K_DRUM) { note += 12 * p->oct + fp_sound_oct((int)(s - SOUNDS)); if (note < 0) note = 0; if (note > 127) note = 127; }
  voice *v = 0;
  if (s->mono) {                                      /* one voice a group: a new note takes it over and glides there */
    for (int i = 0; i < FP_VOICES; i++) if (V[i].on && V[i].gate && V[i].group == group && V[i].part == part && V[i].s == s) { v = &V[i]; break; }
    if (v) { v->owner = own; v->note = note; v->vel = vel; v->autop = autop; v->bend_t = 0; v->slide_t = 0; v->press_t = 0; v->age = ++vage; v->fe = 1; return; }
  }
  if (s->kind == K_DRUM) {
    int d = drum_of(note);
    if (d == 6 || d == 8)                              /* a closed hat chokes the open one */
      for (int i = 0; i < FP_VOICES; i++) if (V[i].on && V[i].kind == K_DRUM && V[i].part == part && V[i].drum == 10) { V[i].gate = 0; V[i].owner = 0; V[i].d_na *= 0.2f; }
  }
  v = voice_alloc();
  int idx = (int)(v - V);
  memset(v, 0, sizeof *v);
  v->on = 1; v->gate = 1; v->part = part; v->group = group; v->note = note; v->kind = s->kind; v->autop = autop;
  v->owner = own; v->loop = (own & OWN_LOOP) != 0; v->age = ++vage; v->s = s; v->vel = vel; v->fresh = 1; v->note_cur = (float)note;
  v->nz.s = 0x9E3779B9u ^ (vage * 2654435761u);
  v->pan = ((float)((note * 37) % 13) - 6.0f) / 6.0f * 0.3f;
  v->fe = 1; v->est = 1;
  env_setup(v, s, p);
  if (s->kind == K_STR) { memset(STR[idx], 0, sizeof STR[idx]); v->exc_amp = 0.35f + 0.65f * vel; v->exc_n = -1; }
  if (s->kind == K_DRUM) drum_start(v, drum_of(note), vel * vel * 0.6f + vel * 0.4f);
  vgen[idx]++;
}
static void voice_off(uint32_t own, float lift)
{
  voice *v = voice_find(own);
  if (!v || !v->gate) return;
  v->gate = 0; v->lift = lift; v->owner = 0;           /* (it answers to no one now: the slot's next note is another voice) */
  if (v->kind == K_DRUM) return;                       /* a drum rings out */
  /* LIFT: a quick lift ends the note short, a slow one lets it ring as the sound's release says */
  float r = v->s->rel * PR[v->part].rel * (1.6f - 1.3f * lift);
  v->r_coef = fp_coef((r < 0.004f ? 0.004f : r) * 0.4f, SR);
  v->est = 3;
}
static void voices_off_where(int part, int group, int loops_only)   /* group < 0: every group of the part; part < 0: all */
{
  for (int i = 0; i < FP_VOICES; i++) {
    voice *v = &V[i];
    if (!v->on) continue;
    if (part >= 0 && v->part != part) continue;
    if (group >= 0 && v->group != group) continue;
    if (loops_only && !v->loop) continue;
    v->gate = 0; v->owner = 0;
    if (v->kind != K_DRUM) { v->r_coef = fp_coef(0.03f, SR); v->est = 3; }
  }
}

/* ---- one voice, n frames (at most 32) into out ------------------------------------------------------------------ */
#define SUB 32
static void voice_render(voice *v, float *out, int n)
{
  const fp_sound *s = v->s; const partprm *p = &PR[v->part];
  int idx = (int)(v - V);
  /* what the finger says, smoothed (a new voice starts where the finger is) */
  float k = v->fresh ? 1.0f : 0.35f;
  float gb = 0, gs = 0, gp = -1;
  if (gon[v->part][v->group]) { gb = gx[v->part][v->group][0]; gp = gx[v->part][v->group][1]; gs = gx[v->part][v->group][2]; }
  float pt = v->autop ? (gp >= 0 ? gp : 0.72f) : v->press_t;
  float bt = v->bend_t + (v->autop ? gb : 0), st = v->slide_t + (v->autop ? gs : 0);
  if (st > 1) st = 1; if (st < -1) st = -1;
  v->bend += (bt - v->bend) * k; v->press += (pt - v->press) * k; v->slide += (st - v->slide) * k;
  v->fresh = 0;
  float press = v->press * p->press; if (press > 1.3f) press = 1.3f;
  float slide = v->slide * p->slide;
  float dts = (float)n * ISR;
  v->t += dts;

  if (v->kind == K_DRUM) {
    const drumdef *d = &DRUMS[v->drum]; const kitdef *kt = &KITS[(int)s->shape];
    float decm = kt->decay * fp_exp2(v->slide * p->slide * 1.6f + (p->rel - 1.0f) * 0.5f);
    float pr = fp_exp2((v->bend * p->glide + (p->tone - 0.5f) * 14.0f) / 12.0f) * kt->pitch;
    float tco = fp_coef(d->tdec * decm * 0.45f, SR), nco = fp_coef(d->ndec * decm * (v->gate || v->drum != 10 ? 1.0f : 0.25f) * 0.45f, SR);
    float sw = d->sweep * kt->sweep, swc = fp_coef(d->tsw * 0.6f, SR);
    float f0 = d->f0 * pr * ISR;
    vd_svf_c c; vd_svf_set(&c, d->nfreq * pr * (0.7f + 0.6f * v->vel), 0.9f, SR);
    float mf[4] = { 0, 0, 0, 0 };
    if (d->metal == 1) { mf[0] = 3160 * pr * ISR; mf[1] = 4273 * pr * ISR; mf[2] = 5391 * pr * ISR; mf[3] = 7101 * pr * ISR; }
    if (d->metal == 2) { mf[0] = 540 * pr * ISR; mf[1] = 800 * pr * ISR; }
    float swv = sw * fp_exp2(-v->d_t / (d->tsw * 0.6f) * 1.44f);
    /* PRESS after the hit: held down hard it rolls, sixteenths, then thirty-seconds */
    if (v->gate && !v->autop && v->press_t * p->press > 0.42f) {
      v->roll += (float)n;
      float iv = beat_len * (v->press_t * p->press > 0.8f ? 0.125f : 0.25f);
      if (v->roll >= iv) { float lv = vd_clamp(v->press_t * p->press, 0, 1); drum_start(v, v->drum, lv * lv * 0.8f); swv = sw; }
    }
    for (int i = 0; i < n; i++) {
      float o = 0;
      if (v->d_ta > 0.0002f) { v->d_ph += f0 * (1.0f + swv); if (v->d_ph >= 1) v->d_ph -= 1; o += fsin(v->d_ph) * v->d_ta; v->d_ta *= tco; swv *= swc; }
      if (v->d_na > 0.0002f) {
        float nzv = 0;
        if (d->metal) { for (int m = 0; m < (d->metal == 1 ? 4 : 2); m++) { v->d_mph[m] += mf[m]; if (v->d_mph[m] >= 1) v->d_mph[m] -= 1; nzv += v->d_mph[m] < 0.5f ? 0.25f : -0.25f; } nzv += vd_noise_next(&v->nz) * d->nlev; }
        else nzv = vd_noise_next(&v->nz) * 0.7f * kt->noise;
        vd_svf_out fo = vd_svf_tick(&v->f, &c, nzv);
        o += (d->hp ? fo.hp : fo.bp * 1.6f) * v->d_na; v->d_na *= nco;
        if (v->d_clap) { v->d_cnt++; if (v->d_cnt > (int)(0.011f * SR)) { v->d_cnt = 0; v->d_clap--; v->d_na = v->vel * 0.9f; } }
      }
      if (kt->crush > 0) { v->d_hold += 0.16f; if (v->d_hold >= 1) { v->d_hold -= 1; v->fbz = (float)(int)(o * 12.0f) / 12.0f; } o = v->fbz; }
      out[i] = o * s->gain;
    }
    v->d_t += dts;
    v->env = vd_maxf(v->d_ta, v->d_na * 0.5f);
    if (v->d_ta < 0.0003f && v->d_na < 0.0003f && !(v->gate && !v->autop && v->press_t > 0.3f)) v->on = 0;
    if (v->d_t > 6) v->on = 0;
    return;
  }

  /* pitch: the note (gliding there if mono), the bend as far as GLIDE lets it, vibrato from PRESS and by itself */
  if (s->porta > 0) { float pc = 1.0f - fp_coef(s->porta, SR / (float)n); v->note_cur += ((float)v->note - v->note_cur) * pc; } else v->note_cur = (float)v->note;
  v->vibph += 5.6f * dts; if (v->vibph >= 1) v->vibph -= 1;
  float vd = s->pvib * press;
  if (s->vibd > 0 && v->t > s->vibdly) { float rmp = (v->t - s->vibdly) * 3.0f; vd += s->vibd * (rmp > 1 ? 1 : rmp); }
  float pn = v->note_cur + v->bend * p->glide + vd * fsin(v->vibph);
  float freq = vd_mtof(pn);
  if (freq > SR * 0.45f) freq = SR * 0.45f;
  float dt1 = freq * ISR, dt0 = v->dt > 0 ? v->dt : dt1, ddt = (dt1 - dt0) / (float)n;
  v->dt = dt1;
  /* the filter */
  float tone = (p->tone - 0.5f) * 2.0f;
  float cn = s->cut + s->ktrk * ((float)v->note - 60.0f) + tone * 30.0f + s->fenv * v->fe * (s->kind == K_FM ? 0 : 1)
           + s->pcut * press + s->scut * slide + s->vcut * (v->vel - 0.5f) * 2.0f;
  if (cn > 136) cn = 136; if (cn < 16) cn = 16;
  vd_svf_c c; vd_svf_set(&c, vd_mtof(cn), 0.6f + s->res * 9.0f, SR);
  float fco = fp_coef(s->fdec, SR / (float)n);
  /* level */
  float pa = s->pamp, pe = press > 1 ? 1 : press;
  float vg = v->vel * (0.35f + 0.65f * v->vel); vg += (1.0f - vg) * pa * 0.5f;   /* (a sound that PRESS drives listens less to the strike) */
  float g1 = vg * (1.0f - pa + pa * pe * (0.3f + 0.7f * pe) * 1.25f) * s->gain;
  float g0 = v->g, dg = (g1 - g0) / (float)n;
  v->g = g1;
  float mod = s->pmod * press + s->smod * slide;

  if (v->kind == K_VA) {
    float tim = vd_clamp(s->shape + mod * 0.5f + tone * 0.15f, 0, 1);
    float sq = tim < 0.5f ? tim * 2.0f : 1.0f, pw = tim < 0.5f ? 0.5f : 0.5f - (tim - 0.5f) * 0.84f;
    float r2 = fp_exp2((s->tune2 + s->det * 0.01f) / 12.0f), mix2 = s->mix2, sub = s->sub, nl = s->noise * (0.4f + 0.6f * pe);
    float dt = dt0;
    for (int i = 0; i < n; i++) {
      dt += ddt;
      v->ph1 += dt; if (v->ph1 >= 1) v->ph1 -= 1;
      float o = 2.0f * v->ph1 - 1.0f - pblep(v->ph1, dt);
      if (sq > 0.001f) { float p2 = v->ph1 + pw; if (p2 >= 1) p2 -= 1; float s2 = 2.0f * p2 - 1.0f - pblep(p2, dt); o -= s2 * sq; }
      if (mix2 > 0) { float d2 = dt * r2; v->ph2 += d2; if (v->ph2 >= 1) v->ph2 -= 1; o += (2.0f * v->ph2 - 1.0f - pblep(v->ph2, d2)) * mix2; }
      if (sub > 0) { v->phs += dt * 0.5f; if (v->phs >= 1) v->phs -= 1; o += fsin(v->phs) * sub; }
      if (nl > 0) o += vd_noise_next(&v->nz) * nl;
      float e;
      switch (v->est) { case 1: v->env += v->a_inc; if (v->env >= 1) { v->env = 1; v->est = 2; } break; case 2: v->env = v->sus + (v->env - v->sus) * v->d_coef; break; default: v->env *= v->r_coef; break; }
      e = v->env; g0 += dg;
      out[i] = vd_svf_tick(&v->f, &c, o * 0.5f).lp * e * g0;
    }
  } else if (v->kind == K_FM) {
    float idx0 = s->shape + s->fenv * v->fe + mod * 2.2f + tone * 1.5f + (v->vel - 0.5f) * s->shape * 0.8f; if (idx0 < 0) idx0 = 0;
    float ix = idx0 * 0.159155f, fb = s->pw * 0.35f, rt = s->tune2, mix2 = s->mix2, sub = s->sub;
    float r2 = fp_exp2(s->det * 0.01f / 12.0f);
    float dt = dt0;
    for (int i = 0; i < n; i++) {
      dt += ddt;
      v->ph2 += dt * rt; if (v->ph2 >= 1) v->ph2 -= (float)(int)v->ph2;
      float m = fsin(v->ph2 + fb * v->fbz); v->fbz = m;
      v->ph1 += dt; if (v->ph1 >= 1) v->ph1 -= 1;
      float o = fsin(v->ph1 + ix * m);
      if (mix2 > 0) { v->ph3 += dt * r2; if (v->ph3 >= 1) v->ph3 -= 1; o += fsin(v->ph3 + ix * m) * mix2; }
      if (sub > 0) { v->phs += dt * 0.5f; if (v->phs >= 1) v->phs -= 1; o += fsin(v->phs) * sub; }
      switch (v->est) { case 1: v->env += v->a_inc; if (v->env >= 1) { v->env = 1; v->est = 2; } break; case 2: v->env = v->sus + (v->env - v->sus) * v->d_coef; break; default: v->env *= v->r_coef; break; }
      g0 += dg;
      out[i] = vd_svf_tick(&v->f, &c, o * 0.5f).lp * v->env * g0;
    }
  } else {                                           /* K_STR: a string that is plucked, and bowed by PRESS */
    float *dl = STR[idx];
    float damp = vd_clamp(1.0f - s->pw + slide * s->smod + tone * 0.3f + (v->vel - 0.5f) * 0.2f, 0.06f, 1.0f);
    float D1 = SR / freq - (1.0f - damp) / damp - 1.0f; if (D1 < 2) D1 = 2; if (D1 > 4000) D1 = 4000;
    float D0 = v->dlen > 0 ? v->dlen : D1, dD = (D1 - D0) / (float)n; v->dlen = D1;
    float t60 = v->gate ? 0.25f + s->sus * 9.0f : 0.05f + s->rel * p->rel * (1.6f - 1.3f * v->lift);
    float fbk = fp_exp2(-9.97f / (freq * t60)); if (fbk > 0.9995f) fbk = 0.9995f;
    float bright = vd_clamp(0.15f + s->shape * 0.8f + v->vel * 0.25f + tone * 0.3f, 0.05f, 1.0f);
    float bow = (s->mix2 * 0.4f + mod * 0.4f) * (v->gate ? 1.0f : 0.0f) * 0.09f; if (bow < 0) bow = 0;
    float sub = s->sub, dcc = 31.4f * ISR;         /* (the loop forgets what stands still: no DC builds up under the bow) */
    if (v->exc_n < 0) v->exc_n = (int)D1 + 1;
    for (int i = 0; i < n; i++) {
      D0 += dD;
      float rp = (float)v->dw - D0; int i0 = (int)rp; float fr = rp - (float)i0; if (fr < 0) { fr += 1; i0--; }
      float a = dl[i0 & 4095], b = dl[(i0 + 1) & 4095];
      float y = a + (b - a) * fr;
      v->dlp += (y - v->dlp) * damp;
      float ex = 0;
      if (v->exc_n > 0) { v->exc_n--; ex = vd_noise_next(&v->nz) * v->exc_amp * s->noise; }
      if (bow > 0) ex += vd_noise_next(&v->nz) * bow;
      v->exc_lp += (ex - v->exc_lp) * bright;
      float fbv = v->dlp * fbk; v->dcx += (fbv - v->dcx) * dcc;
      dl[v->dw & 4095] = v->exc_lp + fbv - v->dcx + 1e-20f; v->dw++;
      float o = y;
      if (sub > 0) { v->phs += dt1 * 0.5f; if (v->phs >= 1) v->phs -= 1; o += fsin(v->phs) * sub * vd_absf(y) * 3.0f; }
      switch (v->est) { case 1: v->env += v->a_inc; if (v->env >= 1) { v->env = 1; v->est = 2; } break; case 2: break; default: v->env *= v->r_coef; break; }
      g0 += dg;
      out[i] = vd_svf_tick(&v->f, &c, o).lp * v->env * g0;
    }
  }
  v->fe *= fco;
  /* gone when it has faded: let go, or a struck sound (no sustain) under a key or a finger that still holds it */
  if ((v->est == 3 || (v->est == 2 && v->sus <= 0.0f && v->kind != K_STR)) && v->env < 0.0006f) v->on = 0;
}

/* ================================================================ the looper ==================================== */
/* A layer keeps the touches themselves: when each began and ended, and every move in between. An event is 8 bytes:
   w0 = its time in frames (24 bits) | its kind << 24, w1 = the note's number in its layer << 16 | a value.
   Times are absolute on the loop clock (a lap's base + n loops + t), so nothing is ever sorted or rotated. */
typedef struct { uint32_t w0, w1; } fp_ev;
static fp_ev EV[FP_PARTS][FP_EVMAX];
enum { E_ON = 1, E_OFF, E_BEND, E_PRESS, E_SLIDE, E_GBEND, E_GPRESS, E_GSLIDE, E_GOFF };
#define EV_T(e)    ((e).w0 & 0xFFFFFFu)
#define EV_KIND(e) ((e).w0 >> 24)
#define EV_ID(e)   ((e).w1 >> 16)
#define EV_VAL(e)  ((e).w1 & 0xFFFFu)

typedef struct { int32_t start, count, cur, open, take, cyc; int64_t base; } lap_t;
typedef struct { int32_t lap0, nlaps, ev0, nev; } take_t;
typedef struct {
  int state, L, ntakes, nredo, nlaps, nev, target, Lsave;
  take_t takes[FP_TAKES]; lap_t laps[FP_LAPS];
  int64_t rec_c0, rec_base;                          /* when REC arrived, and where the layer begins in the music (latency) */
  int rec_lap, rec_k;                                /* the lap being written, and how many loops the layer has run */
  int serial;
  uint16_t t_serial[FP_TOUCH]; uint8_t t_rec[FP_TOUCH];
  float t_last[FP_TOUCH][3], g_last[3];
} part_t;
static part_t PP[FP_PARTS];
static int64_t clk, origin;                          /* the loop clock (runs while playing); where the first loop began */
static int running, M, lat;
typedef struct { uint8_t on, part, note, autop; float vel, bend, press, slide; } ltouch;
static ltouch LT[FP_TOUCH];

static int rec_open(const part_t *p) { return p->state == PS_REC || p->state == PS_DUB; }

static void ev_put(int pi, int kind, int id, int val)
{
  part_t *p = &PP[pi];
  if (p->nev >= FP_EVMAX - (kind == E_OFF || kind == E_GOFF ? 0 : 64)) return;   /* (full: the last room is for the notes' ends) */
  lap_t *lp = &p->laps[p->rec_lap];
  int64_t t = clk - p->rec_c0;
  if (p->L) t -= (int64_t)p->rec_k * p->L;
  if (t < 0) t = 0; if (t > 0xFFFFFF) t = 0xFFFFFF;
  if (val < 0) val = 0; if (val > 0xFFFF) val = 0xFFFF;
  fp_ev *e = &EV[pi][p->nev];
  e->w0 = (uint32_t)t | ((uint32_t)kind << 24); e->w1 = ((uint32_t)(id & 0xFFFF) << 16) | (uint32_t)val;
  p->nev++; lp->count++;
}
static inline int enc_bend(float st) { int v = (int)(st * 256.0f) + 32768; return v < 0 ? 0 : v > 65535 ? 65535 : v; }
static inline float dec_bend(int v) { return (float)(v - 32768) * (1.0f / 256.0f); }
static inline int enc_bi(float x) { int v = (int)(x * 32767.0f) + 32768; return v < 0 ? 0 : v > 65535 ? 65535 : v; }
static inline float dec_bi(int v) { return (float)(v - 32768) * (1.0f / 32767.0f); }

static void rec_touch_on(int pi, int slot)
{
  part_t *p = &PP[pi]; ltouch *t = &LT[slot];
  if (p->serial >= 0xFFF0) return;
  int id = p->serial++;
  p->t_rec[slot] = 1; p->t_serial[slot] = (uint16_t)id;
  int vel = (int)(t->vel * 255.0f); if (vel < 1) vel = 1; if (vel > 255) vel = 255;
  ev_put(pi, E_ON, id, t->note | (t->autop ? 0x80 : 0) | (vel << 8));
  if (!t->autop) {
    ev_put(pi, E_BEND, id, enc_bend(t->bend)); ev_put(pi, E_PRESS, id, (int)(t->press * 65535.0f)); ev_put(pi, E_SLIDE, id, enc_bi(t->slide));
    p->t_last[slot][0] = t->bend; p->t_last[slot][1] = t->press; p->t_last[slot][2] = t->slide;
  }
}

static void lap_seek(const part_t *p, lap_t *lp, int pi)
{
  if (!p->L || !lp->count) { lp->cur = 0; lp->cyc = 1; return; }
  int64_t rel = clk - lp->base, n = rel / p->L;
  if (n < 1) n = 1;
  int64_t rem = rel - n * p->L;
  int cur = 0;
  if (rem > 0) {
    int lo = 0, hi = lp->count;
    while (lo < hi) { int mid = (lo + hi) >> 1; if ((int64_t)EV_T(EV[pi][lp->start + mid]) < rem) lo = mid + 1; else hi = mid; }
    cur = lo;
    if (cur >= lp->count) { cur = 0; n++; }
  }
  lp->cur = cur; lp->cyc = (int32_t)n;
}

static int any_loop(void) { for (int i = 0; i < FP_PARTS; i++) if (PP[i].L) return 1; return 0; }

static void rec_start(int pi)
{
  part_t *p = &PP[pi];
  if (p->ntakes >= FP_TAKES || p->nlaps >= FP_LAPS || p->nev >= FP_EVMAX - 64) return;
  p->nredo = 0;
  if (!running) running = 1;
  if (!M) origin = clk;
  take_t *tk = &p->takes[p->ntakes];
  tk->lap0 = p->nlaps; tk->nlaps = 1; tk->ev0 = p->nev; tk->nev = 0;
  lap_t *lp = &p->laps[p->nlaps];
  p->rec_c0 = clk; p->rec_base = clk - (M ? lat : 0); p->rec_k = 0; p->rec_lap = p->nlaps;
  lp->start = p->nev; lp->count = 0; lp->cur = 0; lp->cyc = 1; lp->open = 1; lp->take = p->ntakes; lp->base = p->rec_base;
  p->nlaps++; p->ntakes++;
  p->serial = 0; p->target = 0;
  for (int i = 0; i < FP_TOUCH; i++) p->t_rec[i] = 0;
  p->g_last[0] = p->g_last[1] = p->g_last[2] = -99;
  p->state = p->L ? PS_DUB : PS_REC;
  for (int i = 0; i < FP_TOUCH; i++) if (LT[i].on && LT[i].part == pi) rec_touch_on(pi, i);   /* what is held already belongs to it */
}

static void rec_release_touches(int pi)                /* a layer ends: what is still held ends in it too */
{
  part_t *p = &PP[pi];
  for (int i = 0; i < FP_TOUCH; i++) if (p->t_rec[i]) { ev_put(pi, E_OFF, p->t_serial[i], 32768); p->t_rec[i] = 0; }
  if (gon[pi][G_LIVE]) ev_put(pi, E_GOFF, 0xFFFF, 0);
}

static void rec_finalize(int pi, int L)                /* the first layer of a part gets its length */
{
  part_t *p = &PP[pi];
  take_t *tk = &p->takes[p->ntakes - 1];
  rec_release_touches(pi);
  if (L < 64) L = 64;
  /* events past the end belong to the next time round: laps of their own */
  lap_t *lp = &p->laps[tk->lap0];
  int n0 = lp->start, n1 = p->nev, i = n0, k = 0;
  lp->count = 0; lp->open = 0; lp->base = p->rec_base; lp->cyc = 1; lp->cur = 0;
  for (; i < n1; i++) {
    uint32_t t = EV_T(EV[pi][i]); int kk = (int)(t / (uint32_t)L);
    if (kk != k) {
      if (p->nlaps >= FP_LAPS) { p->nev = i; break; }
      k = kk; lp = &p->laps[p->nlaps++]; tk->nlaps++;
      lp->start = i; lp->count = 0; lp->open = 0; lp->take = p->ntakes - 1; lp->base = p->rec_base + (int64_t)k * L; lp->cyc = 1; lp->cur = 0;
    }
    EV[pi][i].w0 = (EV[pi][i].w0 & 0xFF000000u) | (t - (uint32_t)k * (uint32_t)L);
    lp->count++;
  }
  tk->nev = p->nev - tk->ev0;
  p->L = L; p->Lsave = L; p->target = 0;
  if (!M) { M = L; origin = p->rec_c0; for (int j = 0; j < FP_PARTS; j++) if (j != pi) PP[j].nredo = 0; }
  for (int j = tk->lap0; j < tk->lap0 + tk->nlaps; j++) lap_seek(p, &p->laps[j], pi);
  p->state = PS_PLAY;
  if (vibe_param_get(P_AFTER) > 0.5f) rec_start(pi);
}

static void rec_stop(int pi)
{
  part_t *p = &PP[pi];
  if (p->state == PS_DUB) {
    take_t *tk = &p->takes[p->ntakes - 1];
    rec_release_touches(pi);
    p->laps[p->rec_lap].open = 0; tk->nev = p->nev - tk->ev0;
    p->state = PS_PLAY;
    if (!tk->nev) { p->ntakes--; p->nlaps = tk->lap0; p->nev = tk->ev0; }   /* nothing was played: no layer */
    return;
  }
  if (p->state != PS_REC || p->target) return;
  int64_t D = clk - p->rec_c0;
  if (!M) {
    int minl = (int)(SR * 0.25f);
    if (D < minl) D = minl; if (D > 0xFFFFF0) D = 0xFFFFF0;
    rec_finalize(pi, (int)D);
  } else {                                           /* a part's own loop: as long as the first, or 2, 4, 8 times it */
    int mult = 1; float best = 1e30f;
    for (int m = 1; m <= 8; m *= 2) { float e = vd_absf((float)(M * m) - (float)D); if (e < best && (int64_t)M * m < 0xFFFFF0) { best = e; mult = m; } }
    int L = M * mult;
    if (D >= L) rec_finalize(pi, L); else p->target = L;
  }
}

static void part_clear(int pi)
{
  part_t *p = &PP[pi];
  voices_off_where(pi, -1, 1);
  p->state = PS_EMPTY; p->L = 0; p->ntakes = 0; p->nredo = 0; p->nlaps = 0; p->nev = 0; p->target = 0;
  for (int i = 0; i < FP_TOUCH; i++) p->t_rec[i] = 0;
  for (int k = 0; k < FP_TAKES; k++) gon[pi][k] = 0;
  if (!any_loop()) { int rec = 0; for (int i = 0; i < FP_PARTS; i++) rec |= PP[i].state == PS_REC; if (!rec) { M = 0; } }
}

static void part_undo(int pi)
{
  part_t *p = &PP[pi];
  if (!p->ntakes) return;
  take_t *tk = &p->takes[p->ntakes - 1];
  int open = rec_open(p);
  voices_off_where(pi, p->ntakes - 1, 1); gon[pi][p->ntakes - 1] = 0;
  if (open) { for (int i = 0; i < FP_TOUCH; i++) p->t_rec[i] = 0; p->target = 0; }
  else tk->nev = p->nev - tk->ev0;
  p->ntakes--; p->nlaps = tk->lap0; p->nev = tk->ev0;
  p->nredo = open ? 0 : p->nredo + 1;
  if (!p->ntakes) { p->state = PS_EMPTY; p->L = 0; if (!any_loop()) M = 0; }
  else p->state = PS_PLAY;
}
static void part_redo(int pi)
{
  part_t *p = &PP[pi];
  if (!p->nredo || rec_open(p) || p->ntakes >= FP_TAKES) return;
  if (!p->L) { if (M && p->Lsave % M) { p->nredo = 0; return; } p->L = p->Lsave; if (!M) { M = p->L; origin = clk; } }
  take_t *tk = &p->takes[p->ntakes];
  p->ntakes++; p->nredo--; p->nlaps = tk->lap0 + tk->nlaps; p->nev = tk->ev0 + tk->nev;
  for (int j = tk->lap0; j < tk->lap0 + tk->nlaps; j++) { p->laps[j].open = 0; lap_seek(p, &p->laps[j], pi); }
  p->state = PS_PLAY;
}

static void stop_all(void)
{
  for (int i = 0; i < FP_PARTS; i++) {
    part_t *p = &PP[i];
    if (p->state == PS_REC) { if (p->target) rec_finalize(i, p->target); else rec_stop(i); if (p->state == PS_REC && p->target) rec_finalize(i, p->target); }
    if (p->state == PS_DUB) rec_stop(i);
  }
  running = 0;
  voices_off_where(-1, -1, 1);
  for (int i = 0; i < FP_PARTS; i++) for (int k = 0; k < FP_TAKES; k++) gon[i][k] = 0;
}
static void play_all(void)                           /* every loop from its top */
{
  int Lmax = 0;
  for (int i = 0; i < FP_PARTS; i++) { if (PP[i].state == PS_REC && !PP[i].target) rec_stop(i); if (PP[i].L > Lmax) Lmax = PP[i].L; }
  running = 1;
  if (!Lmax) return;
  voices_off_where(-1, -1, 1);
  int64_t rel = clk - origin, n = rel / Lmax + 1;
  clk = origin + n * Lmax;
  for (int i = 0; i < FP_PARTS; i++) {
    part_t *p = &PP[i];
    if (rec_open(p)) continue;
    for (int j = 0; j < p->nlaps; j++) lap_seek(p, &p->laps[j], i);
  }
}

/* a lap boundary while a layer is written; a first layer that waits for its length */
static void rec_tick(void)
{
  for (int i = 0; i < FP_PARTS; i++) {
    part_t *p = &PP[i];
    if (p->state == PS_REC) {
      int64_t D = clk - p->rec_c0;
      if (p->target && D >= p->target) rec_finalize(i, p->target);
      else if (D > 0xFFFF00 || p->nev >= FP_EVMAX - 64) { if (!M) rec_finalize(i, (int)(D > 0xFFFF00 ? 0xFFFF00 : D)); else if (!p->target) rec_stop(i); }
    } else if (p->state == PS_DUB) {
      int64_t D = clk - p->rec_c0;
      if (p->nev >= FP_EVMAX - 64) { rec_stop(i); continue; }   /* the part's memory is full: the layer ends here */
      if (D >= (int64_t)(p->rec_k + 1) * p->L) {
        take_t *tk = &p->takes[p->ntakes - 1];
        if (!p->laps[p->rec_lap].count) {              /* nothing played this time round: the same lap waits on */
          p->rec_k++; p->laps[p->rec_lap].base = p->rec_base + (int64_t)p->rec_k * p->L;
          continue;
        }
        p->laps[p->rec_lap].open = 0;
        if (p->nlaps >= FP_LAPS || p->nev >= FP_EVMAX - 64) { rec_stop(i); continue; }
        p->rec_k++;
        lap_t *lp = &p->laps[p->nlaps];
        lp->start = p->nev; lp->count = 0; lp->cur = 0; lp->cyc = 1; lp->open = 1; lp->take = p->ntakes - 1;
        lp->base = p->rec_base + (int64_t)p->rec_k * p->L;
        p->rec_lap = p->nlaps; p->nlaps++; tk->nlaps++;
      }
    }
  }
}

static void loop_emit(int pi, int take, const fp_ev *e, int muted)
{
  uint32_t own = OWN_LOOP | ((uint32_t)pi << 28) | ((uint32_t)take << 20) | EV_ID(*e);
  int val = (int)EV_VAL(*e);
  switch (EV_KIND(*e)) {
  case E_ON: if (!muted) voice_on(own, take, pi, val & 0x7F, (float)(val >> 8) / 255.0f, (val >> 7) & 1); break;
  case E_OFF: voice_off(own, (float)val / 65535.0f); break;
  case E_BEND: { voice *v = voice_find(own); if (v) v->bend_t = dec_bend(val); break; }
  case E_PRESS: { voice *v = voice_find(own); if (v) v->press_t = (float)val / 65535.0f; break; }
  case E_SLIDE: { voice *v = voice_find(own); if (v) v->slide_t = dec_bi(val); break; }
  case E_GBEND: case E_GPRESS: case E_GSLIDE:
    if (!gon[pi][take]) { gx[pi][take][0] = 0; gx[pi][take][1] = -1; gx[pi][take][2] = 0; gon[pi][take] = 1; }
    if (EV_KIND(*e) == E_GBEND) gx[pi][take][0] = dec_bend(val); else if (EV_KIND(*e) == E_GPRESS) gx[pi][take][1] = (float)val / 65535.0f; else gx[pi][take][2] = dec_bi(val);
    break;
  case E_GOFF: gon[pi][take] = 0; break;
  }
}

static void loops_play(int n)
{
  for (int pi = 0; pi < FP_PARTS; pi++) {
    part_t *p = &PP[pi];
    if (!p->L) continue;
    int muted = PR[pi].mute;
    for (int j = 0; j < p->nlaps; j++) {
      lap_t *lp = &p->laps[j];
      if (!lp->count) continue;
      for (int guard = 0; guard < 4096; guard++) {
        if (lp->cur >= lp->count) { if (lp->open) break; lp->cur = 0; lp->cyc++; }
        const fp_ev *e = &EV[pi][lp->start + lp->cur];
        int64_t due = lp->base + (int64_t)lp->cyc * p->L + EV_T(*e);
        if (due >= clk + n) break;
        loop_emit(pi, lp->take, e, muted);
        lp->cur++;
      }
    }
  }
}

/* ================================================================ sends and punch-in effects ==================== */
const char *const FP_FX_NAME[FP_FX] = { "REPEAT 1", "REPEAT 1/2", "REPEAT 1/4", "RISE", "REVERSE", "TAPE STOP", "HALF", "DOUBLE",
  "WOBBLE", "CRUSH", "LOWPASS", "HIPASS", "GATE", "PUMP", "ECHO", "FREEZE" };
enum { FX_RPT1, FX_RPT2, FX_RPT4, FX_RISE, FX_REV, FX_STOP, FX_HALF, FX_DBL, FX_WOB, FX_CRUSH, FX_LP, FX_HP, FX_GATE, FX_PUMP, FX_ECHO, FX_FREEZE };

static float cho_buf[4096]; static int cho_w; static float cho_p1, cho_p2;
#define DN (1 << 17)
static float dly_buf[2][DN]; static int dly_w; static float dly_time, dly_lp[2];
#define RVN 8
static float rv_buf[RVN][8192]; static int rv_w, rv_len[RVN]; static float rv_lp[RVN];
static float ap_buf[2][1024]; static int ap_w, ap_len[2];
static float rv_g = 0.86f;

#define HN (1 << 19)
static float hist[2][HN];
static int64_t hw;
typedef struct { int mode; double base, pos, rate; int L; } reader;
enum { RM_LIVE, RM_RPT, RM_RISE, RM_REV, RM_STOP, RM_HALF };
static reader rd_cur, rd_old;
static float xf = 1;
static int cur_tm = -1;
static float wob_buf[2][4096]; static int wob_w; static float wob_mix, wob_ph, wob_ph2;
static float crush_mix, crush_hold[2], crush_cnt;
static vd_svf lpf[2], hpf[2]; static float lp_cut = 19000, hp_cut = 20, gate_g = 1, pump_g = 1, echo_send, frz;
static int64_t freeclk;

static inline float hread(int c, double p)
{
  int64_t i = (int64_t)p; float fr = (float)(p - (double)i);
  float a = hist[c][i & (HN - 1)], b = hist[c][(i + 1) & (HN - 1)];
  return a + (b - a) * fr;
}
static void reader_init(reader *r, int m)
{
  r->mode = RM_LIVE; r->rate = 1; r->pos = (double)(hw - 1);
  int bl = (int)beat_len;
  switch (m) {
  case FX_RPT1: r->mode = RM_RPT; r->L = bl; break;
  case FX_RPT2: r->mode = RM_RPT; r->L = bl / 2; break;
  case FX_RPT4: r->mode = RM_RPT; r->L = bl / 4; break;
  case FX_RISE: r->mode = RM_RISE; r->L = bl / 4; break;
  case FX_DBL:  r->mode = RM_RPT; r->L = bl / 2; r->rate = 2; break;
  case FX_REV:  r->mode = RM_REV; r->rate = -1; break;
  case FX_STOP: r->mode = RM_STOP; break;
  case FX_HALF: r->mode = RM_HALF; r->rate = 0.5; break;
  default: break;
  }
  if (r->mode == RM_RPT || r->mode == RM_RISE) { if (r->L < 64) r->L = 64; if (r->L > HN / 2) r->L = HN / 2; r->base = (double)(hw - r->L); r->pos = 0; }
}
static inline void reader_read(reader *r, float *l, float *rr, float depth)
{
  switch (r->mode) {
  case RM_LIVE: *l = hist[0][(hw - 1) & (HN - 1)]; *rr = hist[1][(hw - 1) & (HN - 1)]; return;
  case RM_RPT: case RM_RISE: {
    double p = r->base + r->pos;
    *l = hread(0, p); *rr = hread(1, p);
    float e = (float)(r->L - r->pos); float g = e < 64 ? e / 64.0f : 1; if (r->pos < 32) g *= (float)r->pos / 32.0f;
    *l *= g; *rr *= g;
    r->pos += r->rate; if (r->pos >= r->L) r->pos -= r->L;
    if (r->mode == RM_RISE) { r->rate *= 1.0f + (0.35f + depth) / (beat_len * 2.0f); if (r->rate > 4) r->rate = 4; }
    return; }
  case RM_STOP:
    *l = hread(0, r->pos) * (float)r->rate; *rr = hread(1, r->pos) * (float)r->rate;
    r->pos += r->rate; r->rate -= 1.0 / ((0.25 + 1.2 * depth) * SR); if (r->rate < 0) r->rate = 0;
    return;
  default:
    if (hw - r->pos > HN - 4096) r->rate = 0;
    *l = hread(0, r->pos); *rr = hread(1, r->pos);
    r->pos += r->rate; if (r->pos > hw - 1) r->pos = (double)(hw - 1);
    return;
  }
}

/* ================================================================ init + the block ============================== */
void fp_engine_init(float sr)
{
  SR = sr; ISR = 1.0f / sr;
  for (int i = 0; i <= 1024; i++) SIN[i] = vd_sin((float)i / 1024.0f);
  static const int RL[RVN] = { 1423, 1637, 1811, 1999, 2203, 2399, 2617, 2803 };
  for (int i = 0; i < RVN; i++) { int l = (int)(RL[i] * sr / 48000.0f); rv_len[i] = l > 8000 ? 8000 : l; }
  ap_len[0] = (int)(142 * sr / 48000.0f); ap_len[1] = (int)(379 * sr / 48000.0f);
  for (int i = 0; i < 2; i++) if (ap_len[i] > 1000) ap_len[i] = 1000;
  beat_len = sr * 0.5f; dly_time = beat_len * 0.75f;
  for (int i = 0; i < FP_PARTS; i++) { PR[i].atk = PR[i].rel = 1; PR[i].press = PR[i].slide = PR[i].glide = 1; PR[i].tone = 0.5f; PR[i].space = 0.5f; PR[i].level = 0.8f; }
}

static float smooth_lvl[FP_PARTS], smooth_pan[FP_PARTS];

static void command(const fp_cmd *c)
{
  switch (c->cmd) {
  case C_ON: {
    int s = c->a % FP_TOUCH, pi = c->b & 3; ltouch *t = &LT[s];
    if (t->on) { voice_off((uint32_t)s + 1, 0.5f); if (PP[t->part].t_rec[s]) { ev_put(t->part, E_OFF, PP[t->part].t_serial[s], 32768); PP[t->part].t_rec[s] = 0; } }
    t->on = 1; t->part = (uint8_t)pi; t->note = c->c & 127; t->autop = ((int)c->w & ON_AUTO) != 0; t->vel = c->v; t->bend = 0; t->press = 0; t->slide = 0;
    voice_on((uint32_t)s + 1, G_LIVE, pi, t->note, t->vel, t->autop);
    if (rec_open(&PP[pi])) rec_touch_on(pi, s);
    break; }
  case C_OFF: {
    int s = c->a % FP_TOUCH; ltouch *t = &LT[s];
    if (!t->on) break;
    voice_off((uint32_t)s + 1, c->v);
    part_t *p = &PP[t->part];
    if (p->t_rec[s]) { ev_put(t->part, E_OFF, p->t_serial[s], (int)(c->v * 65535.0f)); p->t_rec[s] = 0; }
    t->on = 0;
    break; }
  case C_BEND: case C_PRESS: case C_SLIDE: {
    int s = c->a % FP_TOUCH, k = c->cmd - C_BEND; ltouch *t = &LT[s];
    if (!t->on) break;
    voice *v = voice_find((uint32_t)s + 1);
    if (k == 0) { t->bend = c->v; if (v) v->bend_t = c->v; } else if (k == 1) { t->press = c->v; if (v) v->press_t = c->v; } else { t->slide = c->v; if (v) v->slide_t = c->v; }
    part_t *p = &PP[t->part];
    if (p->t_rec[s]) {
      static const float STEP[3] = { 0.04f, 0.012f, 0.02f };
      if (vd_absf(c->v - p->t_last[s][k]) >= STEP[k]) {
        p->t_last[s][k] = c->v;
        ev_put(t->part, E_BEND + k, p->t_serial[s], k == 0 ? enc_bend(c->v) : k == 1 ? (int)(c->v * 65535.0f) : enc_bi(c->v));
      }
    }
    break; }
  case C_GLOBAL: {
    int pi = c->a & 3, k = c->b; part_t *p = &PP[pi];
    if (k >= 3) { gon[pi][G_LIVE] = 0; if (rec_open(p)) ev_put(pi, E_GOFF, 0xFFFF, 0); p->g_last[0] = p->g_last[1] = p->g_last[2] = -99; break; }
    if (!gon[pi][G_LIVE]) { gx[pi][G_LIVE][0] = 0; gx[pi][G_LIVE][1] = -1; gx[pi][G_LIVE][2] = 0; }
    gx[pi][G_LIVE][k] = c->v; gon[pi][G_LIVE] = 1;
    if (rec_open(p)) {
      static const float STEP[3] = { 0.04f, 0.012f, 0.02f };
      if (vd_absf(c->v - p->g_last[k]) >= STEP[k]) { p->g_last[k] = c->v; ev_put(pi, E_GBEND + k, 0xFFFF, k == 0 ? enc_bend(c->v) : k == 1 ? (int)(c->v * 65535.0f) : enc_bi(c->v)); }
    }
    break; }
  case C_REC: {
    int pi = c->a & 3; part_t *p = &PP[pi];
    if (rec_open(p)) rec_stop(pi);
    else {
      for (int i = 0; i < FP_PARTS; i++) if (i != pi && rec_open(&PP[i]) && !PP[i].target) rec_stop(i);   /* one layer at a time */
      if (!running && any_loop()) play_all();
      rec_start(pi);
    }
    break; }
  case C_UNDO: part_undo(c->a & 3); break;
  case C_REDO: part_redo(c->a & 3); break;
  case C_CLEAR: part_clear(c->a & 3); break;
  case C_PLAY: play_all(); break;
  case C_STOP: stop_all(); break;
  case C_CLEAR_ALL: for (int i = 0; i < FP_PARTS; i++) part_clear(i); running = 0; M = 0; break;
  case C_PANIC:
    for (int i = 0; i < FP_TOUCH; i++) if (LT[i].on) {
      part_t *p = &PP[LT[i].part];
      voice_off((uint32_t)i + 1, 0.8f); LT[i].on = 0;
      if (p->t_rec[i]) { ev_put(LT[i].part, E_OFF, p->t_serial[i], 52000); p->t_rec[i] = 0; }
    }
    for (int i = 0; i < FP_PARTS; i++) { gon[i][G_LIVE] = 0; if (c->a) voices_off_where(i, G_LIVE, 0); }
    break;
  default: break;
  }
}

void fp_engine_audio(const float *in, float *out_l, float *out_r, int frames)
{
  (void)in;
  /* ---- what the knobs say, once a block ------------------------------------------------------------------- */
  for (int i = 0; i < FP_PARTS; i++) {
    partprm *p = &PR[i];
    int s = (int)(vibe_param_get(PT(i, TK_SOUND)) + 0.5f); p->sound = s < 0 ? 0 : s >= FP_SOUNDS ? FP_SOUNDS - 1 : s;
    p->tone = vibe_param_get(PT(i, TK_TONE));
    p->atk = fp_exp2((vibe_param_get(PT(i, TK_ATTACK)) - 0.5f) * 8.0f);
    p->rel = fp_exp2((vibe_param_get(PT(i, TK_RELEASE)) - 0.5f) * 6.0f);
    p->space = vibe_param_get(PT(i, TK_SPACE)) * 2.0f;
    p->press = vibe_param_get(PT(i, TK_PRESS)) * 2.0f;
    p->slide = vibe_param_get(PT(i, TK_SLIDE)) * 2.0f;
    p->glide = vibe_param_get(PT(i, TK_GLIDE));
    p->oct = (int)(vibe_param_get(PT(i, TK_OCT)) + (vibe_param_get(PT(i, TK_OCT)) < 0 ? -0.5f : 0.5f));
    int mute = vibe_param_get(PM_MUTE(i)) > 0.5f;
    if (mute && !p->mute) voices_off_where(i, -1, 1);
    p->mute = mute;
    p->level = vibe_param_get(PM_LEVEL(i)); p->pan = vibe_param_get(PM_PAN(i));
  }
  lat = vibe_latency_out(); if (lat < 0) lat = 0; if (lat > 8192) lat = 8192;
  if (M > 0) {
    int b = 1; float bpm = 60.0f * SR / (float)M;
    while (bpm < 75.0f && b < 64) { b *= 2; bpm *= 2; }
    beat_len = (float)M / (float)b; fp_st.beats = b; fp_st.bpm = bpm;
  } else { beat_len = SR * 0.5f; fp_st.beats = 0; fp_st.bpm = 120; }

  /* ---- what the control flow asked for -------------------------------------------------------------------- */
  rec_tick();
  uint32_t w = qw;
  VIBE_ACQUIRE();
  for (uint32_t k = qr; k != w; k++) command(&q[k % QN]);
  VIBE_RELEASE(); qr = w;

  float depth = fp_fx_live >= 0 ? fp_fx_live : vibe_param_get(P_FXDEPTH);
  uint32_t mask = fp_fx_mask;
  int tm = -1;
  static const int ORDER[8] = { FX_RISE, FX_RPT4, FX_RPT2, FX_RPT1, FX_DBL, FX_STOP, FX_REV, FX_HALF };
  for (int i = 0; i < 8; i++) if (mask & (1u << ORDER[i])) { tm = ORDER[i]; break; }
  if (tm != cur_tm) { rd_old = rd_cur; reader_init(&rd_cur, tm); cur_tm = tm; xf = 0; }
  float vol = vibe_param_get(P_VOLUME), drive = 1.0f + vibe_param_get(P_DRIVE) * 4.0f;
  float echo_lvl = vibe_param_get(P_ECHO), rev_lvl = vibe_param_get(P_REVERB);
  float sm = fp_coef(0.02f, SR);
  int wob_on = (mask >> FX_WOB) & 1, crush_on = (mask >> FX_CRUSH) & 1, lp_on = (mask >> FX_LP) & 1, hp_on = (mask >> FX_HP) & 1,
      gate_on = (mask >> FX_GATE) & 1, pump_on = (mask >> FX_PUMP) & 1, echo_on = (mask >> FX_ECHO) & 1, frz_on = (mask >> FX_FREEZE) & 1;
  float lp_target = lp_on ? 180.0f + (1.0f - depth) * 1600.0f : 19000.0f, hp_target = hp_on ? 300.0f + depth * 3600.0f : 20.0f;
  float fcoef = fp_coef(0.09f, SR);
  /* the echo's time: three sixteenths of the beat the first loop made */
  float dtg = beat_len * 0.75f; while (dtg > DN - 64) dtg *= 0.5f; if (dtg < 512) dtg = 512;
  float pk[FP_PARTS] = { 0 }, opk = 0;
  float send[FP_PARTS][3];
  for (int i = 0; i < FP_PARTS; i++) { const fp_sound *s = &SOUNDS[PR[i].sound]; float sp = PR[i].space; send[i][0] = s->cho; send[i][1] = s->dly * sp; send[i][2] = s->rev * sp; if (send[i][1] > 1) send[i][1] = 1; if (send[i][2] > 1) send[i][2] = 1; }

  for (int done = 0; done < frames; ) {
    int n = frames - done; if (n > SUB) n = SUB;
    if (running) loops_play(n);
    /* the voices, a part's bus each */
    static float pb[FP_PARTS][2][SUB], vb[SUB];
    memset(pb, 0, sizeof pb);
    for (int i = 0; i < FP_VOICES; i++) {
      voice *v = &V[i];
      if (!v->on) continue;
      voice_render(v, vb, n);
      float gl = 0.5f - 0.5f * v->pan, gr = 0.5f + 0.5f * v->pan;
      float *bl = pb[v->part][0], *br = pb[v->part][1];
      for (int k = 0; k < n; k++) { bl[k] += vb[k] * gl; br[k] += vb[k] * gr; }
    }
    for (int k = 0; k < n; k++) {
      float dl = 0, dr = 0, sc = 0, sd = 0, sr_ = 0;
      for (int t = 0; t < FP_PARTS; t++) {
        smooth_lvl[t] = PR[t].level + (smooth_lvl[t] - PR[t].level) * sm;
        smooth_pan[t] = PR[t].pan + (smooth_pan[t] - PR[t].pan) * sm;
        float g = smooth_lvl[t] * 2.2f, a = pb[t][0][k] * g, b = pb[t][1][k] * g;
        float pl = smooth_pan[t] > 0 ? 1.0f - smooth_pan[t] : 1.0f, pr = smooth_pan[t] < 0 ? 1.0f + smooth_pan[t] : 1.0f;
        a *= pl; b *= pr;
        float m = (a + b) * 0.5f, am = m < 0 ? -m : m;
        if (am > pk[t]) pk[t] = am;
        dl += a; dr += b; sc += m * send[t][0]; sd += m * send[t][1]; sr_ += m * send[t][2];
      }
      /* chorus */
      cho_buf[cho_w & 4095] = sc;
      cho_p1 += 0.6f * ISR; if (cho_p1 >= 1) cho_p1 -= 1; cho_p2 += 0.47f * ISR; if (cho_p2 >= 1) cho_p2 -= 1;
      {
        float d1 = (0.012f + 0.004f * fsin(cho_p1)) * SR, d2 = (0.016f + 0.005f * fsin(cho_p2)) * SR;
        float r1 = (float)cho_w - d1, r2 = (float)cho_w - d2; int i1 = (int)r1, i2 = (int)r2; float f1 = r1 - (float)i1, f2 = r2 - (float)i2;
        dl += cho_buf[i1 & 4095] + (cho_buf[(i1 + 1) & 4095] - cho_buf[i1 & 4095]) * f1;
        dr += cho_buf[i2 & 4095] + (cho_buf[(i2 + 1) & 4095] - cho_buf[i2 & 4095]) * f2;
      }
      cho_w++;
      /* the echo: ping-pong, a little darker each time round; ECHO (punch-in) throws the whole mix into it */
      echo_send += ((echo_on ? 0.5f + 0.5f * depth : 0.0f) - echo_send) * 0.002f;
      dly_time += (dtg - dly_time) * 0.0004f;
      {
        float rp = (float)dly_w - dly_time; int i0 = (int)rp; float fr = rp - (float)i0;
        float el = dly_buf[0][i0 & (DN - 1)] + (dly_buf[0][(i0 + 1) & (DN - 1)] - dly_buf[0][i0 & (DN - 1)]) * fr;
        float er = dly_buf[1][i0 & (DN - 1)] + (dly_buf[1][(i0 + 1) & (DN - 1)] - dly_buf[1][i0 & (DN - 1)]) * fr;
        dly_lp[0] += (el - dly_lp[0]) * 0.45f; dly_lp[1] += (er - dly_lp[1]) * 0.45f;
        float fbk = 0.42f + 0.3f * echo_send;
        float thr = (dl + dr) * 0.5f * echo_send;
        dly_buf[0][dly_w & (DN - 1)] = sd + thr + dly_lp[1] * fbk + 1e-20f;
        dly_buf[1][dly_w & (DN - 1)] = dly_lp[0] * fbk + 1e-20f;
        dly_w++;
        float eg = echo_lvl * 1.2f + echo_send * 0.6f;
        dl += el * eg; dr += er * eg;
        sr_ += (el + er) * 0.15f * echo_lvl;
      }
      /* the room: eight delay lines feeding each other; FREEZE holds what is in it */
      frz += ((frz_on ? 1.0f : 0.0f) - frz) * 0.0015f;
      {
        float inx = sr_ * (1.0f - frz) + (dl + dr) * 0.25f * (frz_on && frz < 0.7f ? 1.0f : 0.0f);
        for (int a = 0; a < 2; a++) {                /* two all-passes smear the way in */
          float d = ap_buf[a][(ap_w - ap_len[a]) & 1023], x = inx + d * 0.5f;
          ap_buf[a][ap_w & 1023] = x; inx = d - x * 0.5f;
        }
        ap_w++;
        float rd[RVN], sum = 0, g = rv_g + (1.0f - rv_g) * frz, dmp = 0.42f + 0.58f * frz;
        for (int a = 0; a < RVN; a++) { rd[a] = rv_buf[a][(rv_w - rv_len[a]) & 8191]; rv_lp[a] += (rd[a] - rv_lp[a]) * dmp; sum += rv_lp[a]; }
        sum *= 2.0f / RVN;
        float wl = 0, wr = 0;
        for (int a = 0; a < RVN; a++) {
          rv_buf[a][rv_w & 8191] = (rv_lp[a] - sum) * g + inx + 1e-20f;
          if (a & 1) wr += rd[a] * (a & 2 ? 1.0f : -1.0f); else wl += rd[a] * (a & 2 ? 1.0f : -1.0f);
        }
        rv_w++;
        float rg = rev_lvl * 0.5f + frz * 0.35f;
        dl += wl * rg; dr += wr * rg;
      }

      /* the punch-in effects: the history and its heads */
      hist[0][hw & (HN - 1)] = dl; hist[1][hw & (HN - 1)] = dr; hw++;
      float yl, yr;
      reader_read(&rd_cur, &yl, &yr, depth);
      if (xf < 1) { float ol, orr; reader_read(&rd_old, &ol, &orr, depth); yl = ol + (yl - ol) * xf; yr = orr + (yr - orr) * xf; xf += 1.0f / (SR * 0.006f); }
      wob_mix += ((wob_on ? 1.0f : 0.0f) - wob_mix) * 0.001f;
      wob_buf[0][wob_w & 4095] = yl; wob_buf[1][wob_w & 4095] = yr;
      if (wob_mix > 0.001f) {
        wob_ph += (1.2f + 3.0f * depth) * ISR; if (wob_ph >= 1) wob_ph -= 1;
        wob_ph2 += 9.0f * ISR; if (wob_ph2 >= 1) wob_ph2 -= 1;
        float sc48 = SR / 48000.0f, dly = (400.0f + (250.0f + 900.0f * depth) * (1.0f + fsin(wob_ph)) * 0.5f + 12.0f * fsin(wob_ph2)) * sc48;
        if (dly > 4000) dly = 4000;
        float rp = (float)wob_w - dly; int i0 = (int)rp; float f2 = rp - (float)i0; if (f2 < 0) { f2 += 1; i0--; }
        float wl = wob_buf[0][i0 & 4095] + (wob_buf[0][(i0 + 1) & 4095] - wob_buf[0][i0 & 4095]) * f2;
        float wr = wob_buf[1][i0 & 4095] + (wob_buf[1][(i0 + 1) & 4095] - wob_buf[1][i0 & 4095]) * f2;
        yl += (wl - yl) * wob_mix; yr += (wr - yr) * wob_mix;
      }
      wob_w++;
      crush_mix += ((crush_on ? 1.0f : 0.0f) - crush_mix) * 0.004f;
      if (crush_mix > 0.001f) {
        crush_cnt += (0.03f + (1.0f - depth) * 0.25f) * (48000.0f * ISR);
        if (crush_cnt >= 1) { crush_cnt -= 1; float qn = 6.0f + (1.0f - depth) * 26.0f; crush_hold[0] = (float)(int)(yl * qn) / qn; crush_hold[1] = (float)(int)(yr * qn) / qn; }
        yl += (crush_hold[0] - yl) * crush_mix; yr += (crush_hold[1] - yr) * crush_mix;
      }
      lp_cut = lp_target + (lp_cut - lp_target) * fcoef; hp_cut = hp_target + (hp_cut - hp_target) * fcoef;
      if (lp_cut < 18000.0f) { yl = vd_svf_run(&lpf[0], yl, lp_cut, 1.3f, SR).lp; yr = vd_svf_run(&lpf[1], yr, lp_cut, 1.3f, SR).lp; }
      if (hp_cut > 25.0f) { yl = vd_svf_run(&hpf[0], yl, hp_cut, 1.1f, SR).hp; yr = vd_svf_run(&hpf[1], yr, hp_cut, 1.1f, SR).hp; }
      {
        int64_t c = running ? clk + k - origin : freeclk + k; if (c < 0) c = 0;
        float ph = (float)((double)c / (double)beat_len); ph -= (float)(int)ph;       /* where in the beat */
        float gt = 1, pg = 1;
        if (gate_on) { float p4 = ph * 4.0f; p4 -= (float)(int)p4; gt = p4 < 0.5f ? 1.0f : 1.0f - (0.6f + 0.4f * depth); }
        if (pump_on) { float e = 1.0f - ph; pg = 1.0f - (0.5f + 0.5f * depth) * e * e * e; }
        gate_g += (gt - gate_g) * 0.01f; pump_g += (pg - pump_g) * 0.01f;
        yl *= gate_g * pump_g; yr *= gate_g * pump_g;
      }
      yl = vd_tanh(yl * drive) * vol * (1.0f / (0.6f + 0.4f * drive)) * 1.25f; yr = vd_tanh(yr * drive) * vol * (1.0f / (0.6f + 0.4f * drive)) * 1.25f;
      if (yl > 1) yl = 1; if (yl < -1) yl = -1; if (yr > 1) yr = 1; if (yr < -1) yr = -1;
      out_l[done + k] = yl; out_r[done + k] = yr;
      float a = yl < 0 ? -yl : yl; if (a > opk) opk = a;
    }
    if (running) clk += n; else freeclk += n;
    done += n;
    if (running) rec_tick();
  }

  /* ---- for the display -------------------------------------------------------------------------------------- */
  int nv = 0;
  for (int i = 0; i < FP_VOICES; i++) {
    voice *v = &V[i];
    if (v->on) nv++;
    fp_st.v_part[i] = v->on ? v->part : -1; fp_st.v_gen[i] = vgen[i]; fp_st.v_loop[i] = v->loop; fp_st.v_note[i] = v->note;
    fp_st.v_pitch[i] = (v->kind == K_DRUM ? (float)v->note : v->note_cur) + v->bend * PR[v->part].glide;
    fp_st.v_press[i] = v->autop ? v->press : v->press_t; fp_st.v_slide[i] = v->slide; fp_st.v_amp[i] = v->env * (v->kind == K_DRUM ? 1.0f : v->g * 3.0f);
  }
  fp_st.voices = nv;
  for (int i = 0; i < FP_PARTS; i++) {
    part_t *p = &PP[i];
    fp_st.state[i] = p->state; fp_st.len[i] = p->L; fp_st.takes[i] = p->ntakes; fp_st.redo[i] = p->nredo; fp_st.target[i] = p->target;
    fp_st.events[i] = p->nev; fp_st.rec_frames[i] = rec_open(p) ? (int)(clk - p->rec_c0) : 0;
    if (p->L) { int64_t r = (clk - origin) % p->L; fp_st.pos[i] = (int)(r < 0 ? r + p->L : r); } else fp_st.pos[i] = 0;
    fp_st.peak[i] = pk[i] > fp_st.peak[i] ? pk[i] : fp_st.peak[i] * 0.9f;
  }
  fp_st.master_len = M; fp_st.running = running; fp_st.fx_active = (int32_t)mask;
  fp_st.out_peak = opk > fp_st.out_peak ? opk : fp_st.out_peak * 0.92f;
  fp_st.blocks++;
}
