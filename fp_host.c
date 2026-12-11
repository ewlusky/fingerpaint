/* FINGERPAINT – the sound engine on the VIBE: fm1/app/fpm_engine.c (the FM-1 edition's own, built here with twenty
 * voices and long lines) and what the VIBE asks of it that the FM-1 does not: any block size, any sample rate, two
 * flows that run at the same time, a worker core, and an output stage of its own.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 *   control flow (main.c)   fpv_send       commands into a ring, data first, then a release fence, then the count
 *   audio flow              fpv_audio      the knobs into fp_prm, the ring into the engine, then blocks of 32..256
 *                                          frames (multiples of FP_SUB) through a small FIFO: the host may ask for 1
 *   a worker (VIBE_JOBS)    vibe_on_job    voices FP_VSPLIT..FP_VOICES-1 into the engine's second bus */
#include "fp_shared.h"
#include "fm1/app/fpm_engine.c"

VIBE_JOBS(1)

/* ================================================================ init ========================================== */
/* (1.3.2 laid the room out again here for hosts past about 209 kHz; since 1.3.3 the engine does that itself.) */
void fpv_engine_init(float sr) { fp_engine_init(sr); }

/* ================================================================ commands: control -> audio ===================== */
#define CQN 1024
static fp_cmd cq[CQN];
static volatile uint32_t cqw, cqr;
void fpv_send(int cmd, int a, int b, int c, float v, float w)
{
  uint32_t wi = cqw, ri = cqr;
  if (wi - ri >= CQN - 64 && cmd >= C_BEND && cmd <= C_GLOBAL) return;   /* nearly full: a move may be lost, a note never */
  if (wi - ri >= CQN) return;
  fp_cmd *x = &cq[wi % CQN];
  x->cmd = (uint8_t)cmd; x->a = (uint8_t)a; x->b = (uint8_t)b; x->c = (uint8_t)c; x->v = v; x->w = w;
  VIBE_RELEASE();
  cqw = wi + 1;
}
static void cmds_in(void)                            /* into the engine's own queue for this block (it takes 160 at most) */
{
  uint32_t w = cqw;
  VIBE_ACQUIRE();
  uint32_t r = cqr;
  for (int n = 0; r != w && n < 144; n++, r++) { const fp_cmd *x = &cq[r % CQN]; fp_send_audio(x->cmd, x->a, x->b, x->c, x->v, x->w); }
  VIBE_RELEASE();
  cqr = r;
}

/* ================================================================ the demo (PLAY with nothing recorded) ========== */
#include "fp_demo.h"
#define FP_DEMO_BLOCK 64                             /* frames a block while the demo plays: its touches land within 1.5 ms */

/* ================================================================ the knobs: the host's parameters -> fp_prm ===== */
extern vibe_param PARAMS[P_COUNT];
static inline float pv(int i)                        /* (never a NaN or an infinity: -ffast-math, so by the bits) */
{
  union { float f; uint32_t u; } b; b.f = vibe_param_get(i);
  return ((b.u >> 23) & 255u) != 255u ? b.f : PARAMS[i].def;
}
static inline int pvi(int i) { float v = pv(i); return (int)(v + (v < 0 ? -0.5f : 0.5f)); }
static void params_in(int pend)
{
  for (int t = 0; t < FP_PARTS; t++) {
    fp_part_prm *p = &fp_prm.part[t];
    p->sound = pvi(PT(t, TK_SOUND)); p->oct = pvi(PT(t, TK_OCT)); p->mute = pv(PM_MUTE(t)) > 0.5f;
    p->tone = pv(PT(t, TK_TONE)); p->attack = pv(PT(t, TK_ATTACK)); p->release = pv(PT(t, TK_RELEASE)); p->space = pv(PT(t, TK_SPACE));
    p->press = pv(PT(t, TK_PRESS)); p->slide = pv(PT(t, TK_SLIDE)); p->glide = pv(PT(t, TK_GLIDE));
    p->level = pv(PM_LEVEL(t)); p->pan = pv(PM_PAN(t));
    p->density = pv(PT(t, TK_DENSITY)); p->drift = pv(PT(t, TK_DRIFT));
    p->rate = pvi(PT(t, TK_RATE)); p->stay = pvi(PT(t, TK_STAY)); p->dice = pvi(PT(t, TK_DICE));
    p->porta = pv(PT(t, TK_PORTA)); p->vib = pv(PT(t, TK_VIB)); p->vdelay = pv(PT(t, TK_VDELAY)); p->trem = pv(PT(t, TK_TREM));
  }
  fp_prm.fx_depth = pv(P_FXDEPTH); fp_prm.drive = pv(P_DRIVE); fp_prm.volume = pv(P_VOLUME);
  fp_prm.echo = pv(P_ECHO); fp_prm.reverb = pv(P_REVERB); fp_prm.after = pv(P_AFTER) > 0.5f;
  fp_prm.tempo = pvi(P_TEMPO);
  int lat = vibe_latency_out(); if (lat < 0) lat = 0;
  fp_prm.latency = lat + pend;                       /* (what the FIFO still holds is heard before this block too) */
}

/* ================================================================ the host leads (a DAW; a MIDI clock) ========== */
/* Where the host gives its place (vibe_transport()->has), its tempo is the tempo before a loop, a first loop begins on
   the bar REC came in and is whole bars long, and its start, stop and jumps start, stop and move the loops: they land
   where the song is. Without it, VIBE_EV_TRANSPORT's play and stop do as before (main.c). */
static int h_play;
static double h_next;
static int fin_d(double v) { union { double d; uint64_t u; } b; b.d = v; return ((b.u >> 52) & 2047u) != 2047u; }   /* (-ffast-math: by the bits) */                                /* where the host should be at the next block, in quarter notes */
static void host_in(int n)
{
  const vibe_transport_info *ti = vibe_transport();
  if (!ti || !ti->has || !fin_d(ti->bpm) || !(ti->bpm > 1.0f) || !(ti->bpm < 1000.0f)) {
    fp_prm.host_on = 0; fp_prm.host_bpm = 0; fp_prm.host_pre = 0; fp_prm.host_pos = 0;
    if (h_play && ti && ti->has) fp_send_audio(C_STOP, 0, 0, 0, 0, 0);
    h_play = 0; return;
  }
  double fpb = (double)SR * 60.0 / (double)ti->bpm, beat = ti->beat, pre = beat - ti->bar_start;
  if (!fin_d(beat) || beat < -1e9 || beat > 1e9) beat = 0;   /* (never a NaN into the clock) */
  if (!fin_d(pre) || pre < 0 || pre > 64) pre = 0;
  fp_prm.host_bpm = ti->bpm;
  fp_prm.host_on = ti->playing != 0;
  fp_prm.host_pre = ti->playing ? (int32_t)(pre * fpb + 0.5) : 0;
  fp_prm.host_pos = (int64_t)(beat * fpb + (beat >= 0 ? 0.5 : -0.5));
  int jump = h_play && ti->playing && (beat - h_next > 0.05 || h_next - beat > 0.05);   /* the host loops or is moved */
  if (ti->playing && (!h_play || jump)) fp_send_audio(C_PLAY, 0, 1, 0, 0, 0);
  else if (!ti->playing && h_play) fp_send_audio(C_STOP, 0, 0, 0, 0, 0);
  h_play = ti->playing != 0;
  h_next = beat + (double)n / fpb;
}

/* ================================================================ MIDI OUT: what sounds, as MPE (1.3.1) ========= */
/* MIDI OUT (SETUP, SHIFT) sends what sounds the way a Lightpad would send it, so a DAW track records it and any MPE
   synth plays it: each note on a channel of its own (2-16, the lower zone), with its glide as pitch bend (48 semitones),
   its slide as controller 74 (64 in the middle) and its press as channel pressure, all three before the note-on; the
   lift as the note-off's velocity. The loops' notes too, and the demo's. ALL PARTS, NO DRUMS, or THIS PART (the one
   selected: a DAW records the parts a track each). More notes than 15 channels: the oldest gives its channel up.
   From the audio flow, after each block the engine makes, stamped where that block begins in the host's block. Switched
   on, it first says so (the MPE Configuration Message, and 48 semitones of bend on each channel). */
static volatile uint32_t mo_lock;                    /* (0 free, 1 taken: the MIDI queue's one writer at a time) */
int  fpv_midi_take(void) { uint32_t z = 0; return __atomic_compare_exchange_n(&mo_lock, &z, 1u, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED); }
void fpv_midi_give(void) { __atomic_store_n(&mo_lock, 0u, __ATOMIC_RELEASE); }

enum { MO_OFF, MO_ALL, MO_NODRUMS, MO_PART };
#define MO_CHS 15                                    /* member channels 2..16 */
typedef struct { uint8_t slot1, note; int16_t bend; int8_t cc, pr; uint32_t t_on, t_off, t_x; } mo_chan;
static mo_chan mo_c[MO_CHS];                         /* slot1: the voice slot + 1 its note is (0: free) */
static int8_t mo_ch[FP_VOICES];                      /* a slot's channel + 1 (0: none; -1: it gave its channel up) */
static int32_t mo_gen[FP_VOICES];
static uint32_t mo_t;                                /* frames since the start */
static int mo_at, mo_cfg, mo_n;                      /* (mo_n: sent in this host block) */
#define MO_MAX 160                                   /* of the 256 the queue holds a block */
static void mo_send(int st, int d1, int d2)
{
  if (mo_n < MO_MAX && vibe_midi_send_at((uint8_t)st, (uint8_t)d1, (uint8_t)d2, mo_at) == 0) mo_n++;
}
static int mo_7(float v) { int x = (int)(v * 127.0f + 0.5f); return x < 0 ? 0 : x > 127 ? 127 : x; }
static int mo_bend(int i, int note)                  /* the slot's pitch against its note, 48 semitones = the whole wheel */
{
  float b = 8192.0f + (fp_st.v_pitch[i] - (float)note) * (8192.0f / 48.0f);
  return b < 0.0f ? 0 : b > 16383.0f ? 16383 : (int)(b + 0.5f);
}
static int mo_cc(int i) { return mo_7(0.5f + 0.5f * fp_st.v_slide[i]); }
static int mo_pr(int i) { return mo_7(fp_st.v_press[i]); }
static int mo_wants(int i, int mode)                 /* the slot's note should be heard on a channel: its finger (or its
                                                        loop's) is down, even where its own sound has died away */
{
  const voice *w = &V[i]; const vrender *v = &w->r;
  if (!((w->c_on && w->c_gate) || fp_held[i])) return 0;
  if (mode == MO_NODRUMS && v->kind == K_DRUM) return 0;
  if (mode == MO_PART && (int)v->part != fp_sel) return 0;
  return mode != MO_OFF;
}
static void mo_expr(int c, int i, int now)           /* bend, slide and press where they moved (at most every 4 ms) */
{
  mo_chan *m = &mo_c[c];
  int st = c + 1, b = mo_bend(i, m->note), cc = mo_cc(i), pr = mo_pr(i);
  if (!now && (mo_t - m->t_x < (uint32_t)(SR * 0.004f) || mo_n > MO_MAX - 40)) return;
  int db = b - m->bend; if (db < 0) db = -db;
  if (now || db >= 3) { mo_send(0xE0 | st, b & 127, b >> 7); m->bend = (int16_t)b; }
  if (now || cc != m->cc) { mo_send(0xB0 | st, 74, cc); m->cc = (int8_t)cc; }
  if (now || pr != m->pr) { mo_send(0xD0 | st, pr, 0); m->pr = (int8_t)pr; }
  m->t_x = mo_t;
}
static void mo_off(int c, int vel)
{
  mo_chan *m = &mo_c[c];
  mo_send(0x80 | (c + 1), m->note, vel);
  m->slot1 = 0; m->t_off = mo_t;
}
static int mo_free(void)                             /* a free channel, the one quiet longest (its release has rung out
                                                        most); none: the oldest note's */
{
  int best = -1; uint32_t age = 0;
  for (int c = 0; c < MO_CHS; c++) if (!mo_c[c].slot1 && (best < 0 || mo_t - mo_c[c].t_off > age)) { best = c; age = mo_t - mo_c[c].t_off; }
  if (best >= 0) return best;
  for (int c = 0; c < MO_CHS; c++) if (best < 0 || mo_t - mo_c[c].t_on > age) { best = c; age = mo_t - mo_c[c].t_on; }
  mo_ch[mo_c[best].slot1 - 1] = -1;
  mo_off(best, 64);
  return best;
}
static void mo_config(void)                          /* MPE on: the lower zone, 15 channels; 48 semitones each; then the
                                                        RPN closed again (a stray data entry changes nothing) */
{
  mo_send(0xB0, 101, 0); mo_send(0xB0, 100, 6); mo_send(0xB0, 6, MO_CHS); mo_send(0xB0, 101, 127); mo_send(0xB0, 100, 127);
  for (int c = 1; c <= MO_CHS; c++) {
    mo_send(0xB0 | c, 101, 0); mo_send(0xB0 | c, 100, 0); mo_send(0xB0 | c, 6, 48); mo_send(0xB0 | c, 38, 0);
    mo_send(0xB0 | c, 101, 127); mo_send(0xB0 | c, 100, 127);
  }
}
static void mo_run(int n, int at)                    /* after each engine block: what changed goes out */
{
  int mode = pvi(P_MIDIOUT);
  if (mode < MO_OFF || mode > MO_PART) mode = MO_OFF;
  mo_t += (uint32_t)n;
  int busy = 0;
  for (int c = 0; c < MO_CHS; c++) if (mo_c[c].slot1) { busy = 1; break; }
  if (mode == MO_OFF) mo_cfg = 0;
  if (mode == MO_OFF && !busy) return;
  if (!fpv_midi_take()) return;                      /* (the Lightpad's SysEx is going out this moment: next block) */
  mo_at = at;
  if (mode != MO_OFF && !mo_cfg) { mo_config(); mo_cfg = 1; fpv_midi_give(); return; }
  for (int i = 0; i < FP_VOICES; i++) {              /* notes that end: let go, a new note in the slot, or not sent now */
    int c = mo_ch[i] - 1;
    if (mo_ch[i] < 0 && vgen[i] != mo_gen[i]) mo_ch[i] = 0;   /* (gave its channel up: its next note may have one) */
    if (c < 0) continue;
    const vrender *v = &V[i].r;
    int want = mo_wants(i, mode), same = vgen[i] == mo_gen[i];
    if (want && same && v->note == mo_c[c].note) continue;
    if (want && same) {                              /* a mono sound's next note, the same finger: on before off, so a
                                                        synth that glides glides (the bend carries the glide itself) */
      int old = mo_c[c].note;
      mo_c[c].note = v->note;
      mo_expr(c, i, 1);
      mo_send(0x90 | (c + 1), v->note, mo_7(v->vel) ? mo_7(v->vel) : 1);
      mo_send(0x80 | (c + 1), old, 64);
      continue;
    }
    mo_off(c, same && v->on && !v->gate ? mo_7(v->lift) : 64);
    mo_ch[i] = 0;
  }
  for (int i = 0; i < FP_VOICES; i++) {              /* notes that begin */
    if (mo_ch[i] || !mo_wants(i, mode) || mo_n > MO_MAX - 8) continue;
    int c = mo_free();
    mo_chan *m = &mo_c[c];
    const vrender *v = &V[i].r;
    m->slot1 = (uint8_t)(i + 1); m->note = v->note; m->t_on = mo_t;
    mo_ch[i] = (int8_t)(c + 1); mo_gen[i] = vgen[i];
    mo_expr(c, i, 1);
    int vel = mo_7(v->vel);
    mo_send(0x90 | (c + 1), v->note, vel ? vel : 1);
  }
  for (int c = 0; c < MO_CHS; c++) if (mo_c[c].slot1) mo_expr(c, mo_c[c].slot1 - 1, 0);
  fpv_midi_give();
}

/* ================================================================ CV OUT and GATE OUT (1.6) ===================== */
/* The rear's 3.5 mm jacks play a modular from the selected part, its fingers and its loop: GATE OUT is high (5 V) while
   one of its notes is held, and CV OUT follows the newest of them, as a mono synth with last-note priority does (a note
   let go hands it back to the newest still held). PITCH: that note's pitch with its glide and bend, 1 V an octave,
   0 V = C2 (the pad's grid starts at C3, 1 V); PRESS: its pressure, 0..5 V, back to 0 V when it is let go; SLIDE: its
   slide, 0..5 V (2.5 V in the middle). A new note while the gate is high takes the gate to 0 V for that one host block
   (2.7 ms at 128 frames), so an envelope starts again; a finger that moves on to a new note of a mono sound (a glide)
   and a return to a note still held keep it high. OFF: both at 0 V. Between notes PITCH and SLIDE hold their value. */
enum { CV_OFF, CV_PITCH, CV_PRESS, CV_SLIDE };
static int cv_slot = -1, cv_gen, cv_gate;
static uint32_t cv_top;                              /* the newest note's age so far (vage): only a newer one is new */
static float cv_v;
void fpv_rear(void)
{
  int mode = pvi(P_CVOUT);
  if (mode <= CV_OFF || mode > CV_SLIDE) { cv_slot = -1; cv_gate = 0; cv_v = 0.0f; vibe_gate_out(0); vibe_cv_out(0.0f); return; }
  int best = -1, gate = 0;
  for (int i = 0; i < FP_VOICES; i++)
    if (mo_wants(i, MO_PART) && (best < 0 || (int32_t)(V[i].c_age - V[best].c_age) > 0)) best = i;
  if (best >= 0) {
    int other = best != cv_slot || vgen[best] != cv_gen, newer = (int32_t)(V[best].c_age - cv_top) > 0;
    gate = !(other && newer && cv_gate);             /* (a new note on a gate that was high: 0 V for this block) */
    if (newer) cv_top = V[best].c_age;
    cv_slot = best; cv_gen = vgen[best];
    float v = mode == CV_PITCH ? (fp_st.v_pitch[best] - 36.0f) * (1.0f / 12.0f)
            : mode == CV_PRESS ? 5.0f * fp_st.v_press[best] : 2.5f + 2.5f * fp_st.v_slide[best];
    union { float f; uint32_t u; } b; b.f = v;
    if (((b.u >> 23) & 255u) != 255u) cv_v = f_clamp(v, 0.0f, 5.0f);   /* (-ffast-math: a NaN by the bits) */
  } else {
    cv_slot = -1;
    if (mode == CV_PRESS) cv_v = 0.0f;
  }
  cv_gate = gate;
  vibe_gate_out(gate);
  vibe_cv_out(cv_v);
}

/* ================================================================ the block ===================================== */
void vibe_on_job(int k, int frames) { (void)frames; if (k == 0) fp_block_voices(FP_VSPLIT, FP_VOICES, 1); }

static float ob_l[FP_BLOCK], ob_r[FP_BLOCK];
static int ob_n, ob_pos;                             /* rendered and not yet given to the host */
static void render(int want, int pend, int at)
{
  int n = (want + FP_SUB - 1) / FP_SUB * FP_SUB;
  if (n > FP_BLOCK) n = FP_BLOCK;
  if (n < FP_SUB) n = FP_SUB;
  if ((dm_run || dm_want) && n > FP_DEMO_BLOCK) n = FP_DEMO_BLOCK;
  params_in(pend);
  host_in(n);
  demo_run(n);                                       /* (before the control flow's commands: a take-over follows its stop) */
  cmds_in();
  fp_block_begin(n);
  vibe_jobs_begin(1u, n);                            /* the second half of the voices on another core, where there is one */
  fp_block_voices(0, FP_VSPLIT, 0);
  vibe_jobs_wait();
  fp_block_end(ob_l, ob_r);
  ob_n = n; ob_pos = 0;
  mo_run(n, at);
}
void fpv_audio(float *l, float *r, int frames, int at)
{
  int done = 0, pend = ob_n - ob_pos;
  if (at == 0) mo_n = 0;                             /* (a new host block: the queue was emptied) */
  while (done < frames) {
    if (ob_pos >= ob_n) render(frames - done, pend, at + done);
    int k = ob_n - ob_pos; if (k > frames - done) k = frames - done;
    for (int i = 0; i < k; i++) { l[done + i] = ob_l[ob_pos + i]; r[done + i] = ob_r[ob_pos + i]; }
    done += k; ob_pos += k;
  }
}

/* ================================================================ the output stage ============================== */
/* What leaves the VIBE: no DC (a bend of 96 semitones takes a saw down to nothing), DRIVE as a saturation that keeps
   the level where it was (at 0 the path is straight), VOLUME, then a limiter that only moves when a peak would pass
   -1.5 dB and gives the level back in 60 ms. 1.3: the peak it watches is the TRUE peak, the one a D/A converter or an
   MP3 makes between the samples (three points between each two, from a 16-tap windowed sinc, as ITU-R BS.1770-4
   measures it; the sound waits 8 samples, 0.17 ms, for it: bit-crushed and 1-bit sounds reach almost twice their
   sample peak there), so nothing goes over -1 dBTP; and it sits 4 dB lower
   than 1.2.1's, since the 1.3 engine's lighter strikes come out louder (judged in the Playground on 8 Dec: -10.8 LUFS,
   +2.3 dBTP). Below the ceiling nothing touches the sound: no clipping, at any setting. */
#define OUT_CEIL 0.84f                               /* (-1.5 dB, on the true peak) */
#define OUT_TRIM 0.965f                              /* (1.2.1: 1.53; at the default DRIVE and VOLUME) */
#define OUT_REF  0.32f                               /* (the level a mix sits at: DRIVE is matched there) */
static float o_dx[2], o_dy[2], o_R, o_rel, o_lim = 1.0f, o_g = -1.0f, o_drv = -1.0f, o_dg = 1.0f, o_mk = 1.0f, o_wet;
static float o_h[2][16], o_c[3][16];                 /* the last 16 samples of each side; the taps for 1/4, 1/2, 3/4 between */
static void drive_set(float d)
{
  o_drv = d; o_dg = 1.0f + 4.0f * d; o_wet = d * 8.0f > 1.0f ? 1.0f : d * 8.0f;
  float a = 0, b = 0;                                /* the saturated sine's level against the straight one's */
  for (int i = 0; i < 64; i++) { float s = OUT_REF * fsin(((float)i + 0.5f) * (0.25f / 64.0f)), y = f_tanh(o_dg * s); a += s * s; b += y * y; }
  o_mk = b > 1e-12f ? __builtin_sqrtf(a / b) : 1.0f;
}
static void tp_taps(void)                            /* Lanczos (a = 8): sinc(x) sinc(x / 8), each set summed to 1 */
{
  for (int f = 0; f < 3; f++) {
    float sum = 0.0f;
    for (int j = 0; j < 16; j++) {
      float x = (float)j - 7.0f - 0.25f * (float)(f + 1), ax = f_abs(x);
      float c = ax < 1e-6f ? 1.0f : fsin(0.5f * x) / (3.14159265f * x) * (fsin(0.0625f * x) / (0.39269908f * x));
      o_c[f][j] = c; sum += c;
    }
    for (int j = 0; j < 16; j++) o_c[f][j] /= sum;
  }
}
static float tp_peak(const float *h)                 /* the biggest of h[7] and the three points between it and h[8] */
{
  float p = f_abs(h[7]);
  for (int f = 0; f < 3; f++) {
    const float *c = o_c[f];
    float v = 0.0f;
    for (int j = 0; j < 16; j++) v += c[j] * h[j];
    v = f_abs(v);
    if (v > p) p = v;
  }
  return p;
}
void fpv_output(float *l, float *r, int n)
{
  if (o_R == 0.0f) { o_R = 1.0f - 6.2831853f * 5.0f * ISR; o_rel = 1.0f - f_coef(0.06f, SR); tp_taps(); }
  float d = f_clamp(fp_prm.drive, 0, 1);
  if (d != o_drv) drive_set(d);
  float g1 = f_clamp(fp_prm.volume, 0, 1) * OUT_TRIM, g = o_g < 0 ? g1 : o_g, dg = (g1 - g) / (float)n;
  o_g = g1;
  float R = o_R, rel = o_rel, lim = o_lim, wet = o_wet, mk = o_mk, dr = o_dg;
  float *hl = o_h[0], *hr = o_h[1];
  for (int k = 0; k < n; k++) {
    float xl = l[k], xr = r[k];
    float yl = xl - o_dx[0] + R * o_dy[0], yr = xr - o_dx[1] + R * o_dy[1];
    o_dx[0] = xl; o_dx[1] = xr; o_dy[0] = snap0(yl); o_dy[1] = snap0(yr);
    if (wet > 0.0f) { yl += (mk * f_tanh(dr * yl) - yl) * wet; yr += (mk * f_tanh(dr * yr) - yr) * wet; }
    g += dg; yl *= g; yr *= g;
    for (int j = 0; j < 15; j++) { hl[j] = hl[j + 1]; hr[j] = hr[j + 1]; }
    hl[15] = yl; hr[15] = yr;
    float a = tp_peak(hl), b = tp_peak(hr); if (b > a) a = b;
    if (a * lim > OUT_CEIL) lim = OUT_CEIL / a; else lim += (1.0f - lim) * rel;
    l[k] = hl[7] * lim; r[k] = hr[7] * lim;
  }
  o_lim = lim;
}
