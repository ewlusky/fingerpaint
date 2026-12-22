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
volatile int32_t fpv_theirs;
volatile uint32_t fpv_fx, fpv_fxh, fpv_stops;
void fpv_send(int cmd, int a, int b, int c, float v, float w)
{
  uint32_t wi = cqw, ri = cqr;
  if (wi - ri >= CQN - 64 && cmd >= C_BEND && cmd <= C_GLOBAL) return;   /* nearly full: a move may be lost, a note never */
  if (wi - ri >= CQN) return;
  if (cmd == C_REC || (cmd == C_ON && ((int)w & ON_PAINT))) fpv_theirs = 1;   /* (1.9: a take, or a painted note, of theirs) */
  fp_cmd *x = &cq[wi % CQN];
  x->cmd = (uint8_t)cmd; x->a = (uint8_t)a; x->b = (uint8_t)b; x->c = (uint8_t)c; x->v = v; x->w = w;
  VIBE_RELEASE();
  cqw = wi + 1;
}
/* 1.9.3: a tap on a laptop's trackpad lets a key go a millisecond or two after it was pressed. Both fell into one block: the
   note was over before its first sample, and an effect was never on. No finger is that quick. What a hand lets go (FPV_HAND:
   the VIBE's keys, the stage, the display; and every effect) within 30 ms of pressing it stays until it has been down for
   100. It is counted here, in the audio flow, so it needs no picture, and a layer keeps the note as it was heard. MIDI and
   a DAW's notes end where they say. */
#define TAP_QUICK ((uint32_t)(SR * 0.03f))
#define TAP_LEN   ((uint32_t)(SR * 0.1f))
static uint32_t tap_now, tap_t0[FP_TOUCH], tap_wait; /* frames made so far; when each touch began; whose end waits (a bit a slot) */
static float tap_lift[FP_TOUCH];
static void tap_end(int s) { tap_wait &= ~(1u << s); fp_send_audio(C_OFF, s, 0, 0, tap_lift[s], 0); }
static int tap_keeps(const fp_cmd *x)                /* 1: this end waits */
{
  int s = x->a % FP_TOUCH;
  if (x->cmd == C_PANIC) tap_wait = 0;               /* (everything ends) */
  if (x->cmd != C_ON && x->cmd != C_OFF) return 0;
  if (x->cmd == C_OFF && x->c == FPV_HAND && tap_now - tap_t0[s] < TAP_QUICK) { tap_wait |= 1u << s; tap_lift[s] = x->v; return 1; }
  if (x->cmd == C_OFF) tap_wait &= ~(1u << s);
  else { if ((tap_wait >> s) & 1u) tap_end(s); tap_t0[s] = tap_now; }   /* (its slot is taken again: it ends now) */
  return 0;
}
volatile uint8_t fpv_fxn[FP_FX];
static uint32_t fx_was, fx_tap, fx_t0[FP_FX];        /* the mask a block ago; the effects kept on; when each was pressed */
static uint32_t fx_taps(uint32_t m)                  /* the effects held or latched, and those a tap has just pressed */
{
  static uint8_t seen[FP_FX];
  for (int i = 0; i < FP_FX; i++) {
    uint32_t b = 1u << i; uint8_t n = fpv_fxn[i];
    if (n != seen[i]) { seen[i] = n; fx_t0[i] = tap_now; if (!(m & b)) fx_tap |= b; }   /* (pressed and let go since the last block) */
    else if ((fx_was & ~m & b) && tap_now - fx_t0[i] < TAP_QUICK) fx_tap |= b;
    if ((m & b) || tap_now - fx_t0[i] >= TAP_LEN) fx_tap &= ~b;
  }
  fx_was = m;
  return m | fx_tap;
}
static int ci_land_ok;                               /* (1.7, CLK IN below: PLAY may land where its bars are) */
static void ci_land(void);
static void cmds_in(void)                            /* into the engine's own queue for this block (it takes 160 at most) */
{
  uint32_t w = cqw;
  VIBE_ACQUIRE();
  uint32_t r = cqr;
  for (int s = 0; tap_wait && s < FP_TOUCH; s++) if (((tap_wait >> s) & 1u) && tap_now - tap_t0[s] >= TAP_LEN) tap_end(s);
  for (int n = 0; r != w && n < 144; n++, r++) {
    const fp_cmd *x = &cq[r % CQN];
    if (tap_keeps(x)) continue;
    if (ci_land_ok && ((x->cmd == C_PLAY && x->b == 0) || (x->cmd == C_REC && !running))) {   /* 1.7: CLK IN leads: the
                                                        loops start where its bars are (a REC from a stop too) */
      ci_land();
      if (x->cmd == C_PLAY) continue;
    }
    fp_send_audio(x->cmd, x->a, x->b, x->c, x->v, x->w);
  }
  VIBE_RELEASE();
  cqr = r;
}

/* ================================================================ a field at rest (1.9.1) ======================== */
/* With no loop recorded a field plays on by itself, and STOP did not stop it, though the manual says it stops everything.
   Now STOP lays the fields to rest: they keep their paint (it does not fade meanwhile) until PLAY, REC, the host's start
   or a note painted. So does a project's start: what it brings back waits. Loops that are stopped keep the fields quiet as
   they did. (To the engine a resting field is a muted part's: what is played by hand sounds all the same.) */
static int field_rest;
/* 1.9.2: a latched effect that holds a sound (FP_FX_HOLDS, the FX PAD's REPEAT) went on with it after STOP, for ever. STOP
   lets go of it: here at once, and the latch itself goes where it is kept (main.c fx_stopped), as soon as that flow runs
   (a plugin's window may be closed). One that a hand holds is the hand's. */
static uint32_t fx_off;
/* 1.9.3: a first take that STOP closes with nothing played in it leaves no loop, as a layer with nothing in it never was
   one: it left a silent one of whatever length, PLAY played that, and the next take had to fit into it. (REC closes one all
   the same: whoever wants a length first gets it.) fpv_hollow: the loops without a note, for the control flow's PLAY. */
volatile uint32_t fpv_hollow;
static int hollow(int i)
{
  const part_t *p = &PP[i];
  for (int k = 0; k < p->nev; k++) if (EV_KIND(*eva(i, k)) == E_ON) return 0;
  return 1;
}
static void hollow_look(void)                        /* once a block; it looks through a loop only after its layers changed */
{
  static int nev[FP_PARTS], takes[FP_PARTS];
  uint32_t h = fpv_hollow;
  for (int i = 0; i < FP_PARTS; i++) {
    const part_t *p = &PP[i];
    if (rec_open(p) || !p->L) { h &= ~(1u << i); takes[i] = 0; continue; }
    if (p->nev == nev[i] && p->ntakes == takes[i]) continue;
    nev[i] = p->nev; takes[i] = p->ntakes;
    h = (h & ~(1u << i)) | (uint32_t)hollow(i) << i;
  }
  fpv_hollow = h;
}
static void rest_in(void)                            /* after everything this block does is asked for */
{
  int more = 0;                                      /* (a note or a take that this very block begins) */
  for (int k = 0; k < aqn; k++) {
    const fp_cmd *c = &aq[k];
    more |= c->cmd == C_ON || c->cmd == C_REC;
    if (c->cmd == C_STOP) {
      field_rest = 1; fx_off = FP_FX_HOLDS; fx_tap = 0; fpv_stops = fpv_stops + 1u;
      for (int z = 0; z < FP_XY; z++) if (fp_xy[z].on == 2 && fp_prm.xy_kind[z] == XY_REPEAT) fp_xy[z].on = 0;
      for (int i = 0; i < FP_PARTS && !more; i++) if (PP[i].state == PS_REC && hollow(i)) part_undo(i);
    }
    else if (c->cmd == C_PLAY || c->cmd == C_REC || (c->cmd == C_ON && ((int)c->w & ON_PAINT))) field_rest = 0;
  }
  if (field_rest) for (int i = 0; i < FP_PARTS; i++) { fp_prm.part[i].mute = 1; fp_prm.part[i].stay = FP_STAYS - 1; }
}

/* ================================================================ the demo (PLAY with nothing recorded) ========== */
#include "fp_demo.h"
#include "fp_keep.h"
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
  for (int z = 0; z < FP_XY; z++) { int k = pvi(P_XY + z); fp_prm.xy_kind[z] = k < 0 ? 0 : k >= XY_KINDS ? XY_KINDS - 1 : k; }   /* 1.8: the FX PAD's zones */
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
static void clk_pulses(void), clk_host(int n), clk_quiet(void);
static void host_in(int n)
{
  const vibe_transport_info *ti = vibe_transport();
  clk_pulses();                                      /* (1.7: CLK IN's pulses since the last block, whoever leads) */
  if (!ti || !ti->has || !fin_d(ti->bpm) || !(ti->bpm > 1.0f) || !(ti->bpm < 1000.0f)) {
    fp_prm.host_on = 0; fp_prm.host_bpm = 0; fp_prm.host_pre = 0; fp_prm.host_pos = 0;
    if (h_play && ti && ti->has) fp_send_audio(C_STOP, 0, 0, 0, 0, 0);
    h_play = 0;
    if (!ti || !ti->has) clk_host(n); else clk_quiet();   /* no DAW and no MIDI clock: CLK IN may lead */
    return;
  }
  clk_quiet();                                       /* (a DAW or a MIDI clock leads: CLK IN waits) */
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

/* ================================================================ CLK IN (1.7) ================================= */
/* The rear's CLK IN leads where neither a DAW nor a MIDI clock does: its pulses are the host above. Closer than 45 ms
   apart they are a clock of 24 a quarter, closer than 230 ms sixteenths, farther than 270 ms apart quarter notes (a
   hand's taps); between, what they were. The tempo is the straight line through the last pulses (four bars of them; a
   step of more than 6 %, 20 % for taps, starts it anew), and a run's first pulse is a bar's first beat. Before a loop the
   fields play at its tempo and on its beats; REC lays a first loop that begins on the bar it came in and is 1, 2, 4 or
   8 bars long; from then on the loops are held on the pulses, a frame in 32 at most (3 %), so nothing jumps and no
   note is cut: a clock that wanders is followed, one turned more than 3 % away from the loops' tempo is not (they keep
   theirs, and are held again when it comes back). A loop laid without the clock is held too where it is 1, 2, 4,
   8 ... of the clock's beats long, to 3 % (taken where it plays, onto the nearest pulse). PLAY, and REC from a stop, start the
   loops where the clock's bars are. No pulse for a second (or for two and a half of them): everything plays on, the
   fields at the clock's last tempo until TEMPO is turned. The demo plays as it always did and is held once it is
   done. Where the pulses are heard: the block's own place plus what the host still has to play out (its latency). */
#define KQN 64
static uint32_t kq[KQN];                             /* the pulses, microseconds after the one before (0: the first) */
static volatile uint32_t kqw, kqr;
void fpv_clock(float s)                              /* control flow: a pulse (VIBE_EV_CLOCK's value: seconds since the last) */
{
  uint32_t wi = kqw;
  if (wi - kqr >= KQN) return;
  kq[wi % KQN] = s > 0.0f && s < 3600.0f ? (uint32_t)(s * 1e6f + 0.5f) : 0u;
  VIBE_RELEASE();
  kqw = wi + 1;
}
volatile int32_t fpv_clk;                            /* for the screen: 0 CLK IN leads nothing, 1 it leads, 2 it holds the
                                                        loops, 3 the loops keep their own tempo (it is more than 3 % away) */
volatile float fpv_clk_bpm;
static int ci_st, ci_div = 4, ci_n, ci_w, ci_run, ci_seen, ci_lock, ci_flock, ci_lpm, ci_fix, ci_oh, ci_keept;
static float ci_bpm, ci_keep;                        /* ci_st: 0 none, 1 a run's first pulse, 2 it gives a tempo */
#define CI_W 96
static double ci_T[CI_W], ci_sp;                     /* the last pulses' times, seconds; the time a pulse they make */
static int64_t ci_cnt;                               /* pulses since the run's first */
static uint64_t ci_now, ci_at;                       /* frames made so far; the block the last pulse came in */
static double ci_org, ci_acc, ci_I, ci_d, ci_rate;         /* the pulse the loops' top is on; the hold's fraction of a frame; where
                                                        PLAY lands now (frames into the loops); their tempo against theirs */
static int32_t ci_M;                                 /* the first loop ci_lpm (its length in pulses) was found for */
static inline double d_floor(double x) { return __builtin_floor(x); }
static inline double d_abs(double x) { return __builtin_fabs(x); }
static void ci_fit(void)                             /* the time a pulse: the straight line through the window's pulses
                                                        (least squares: a pulse that jitters moves it a little, where the
                                                        mean of the gaps moves by all of the first's and the last's) */
{
  int n = ci_n;
  double t0 = ci_T[(ci_w - n + CI_W) % CI_W], sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (int i = 0; i < n; i++) { double y = ci_T[(ci_w - n + i + CI_W) % CI_W] - t0; sx += i; sy += y; sxx += (double)i * i; sxy += (double)i * y; }
  double den = (double)n * sxx - sx * sx;
  if (n >= 2 && den > 0.0) ci_sp = ((double)n * sxy - sx * sy) / den;
}
static void ci_pulse(uint32_t us)
{
  float s = (float)us * 1e-6f;
  if (!ci_st || !us || (ci_st == 1 && s > 2.0f)) {   /* a run's first pulse (the first, or after a pause): no tempo from it */
    ci_st = 1; ci_cnt = 0; ci_at = ci_now; ci_run++;
    ci_T[ci_w] = 0.0; ci_w = (ci_w + 1) % CI_W; ci_n = 1;
    return;
  }
  ci_at = ci_now; ci_cnt++;
  double t = ci_T[(ci_w + CI_W - 1) % CI_W] + (double)s;
  ci_T[ci_w] = t; ci_w = (ci_w + 1) % CI_W;
  if (s > 2.0f) { ci_n = 1; return; }                /* (a late one while it leads: counted; the line starts again from it) */
  int d = s < 0.045f ? 24 : s < 0.230f ? 4 : s > 0.270f ? 1 : ci_div;
  if (d != ci_div) {
    ci_div = d; ci_n = 1; ci_lpm = 0;
    if (ci_st == 2) { ci_cnt = 0; ci_run++; }        /* another kind of pulse while it leads: a run of its own from here */
  }
  float tol = ci_div == 1 ? 0.20f : 0.06f;           /* another tempo (6 % away, 20 % for taps): from the pulse before on */
  if (ci_n >= 2 && ((double)s > ci_sp * (1.0 + (double)tol) || (double)s < ci_sp * (1.0 - (double)tol))) ci_n = 1;
  int W = ci_div == 1 ? 16 : ci_div == 4 ? 64 : CI_W;   /* (four bars of taps or of sixteenths; a bar of 24 a quarter) */
  if (ci_n < W) ci_n++;
  if (ci_n == 2) ci_sp = (double)s; else ci_fit();
  ci_bpm = (float)(60.0 / (ci_sp * (double)ci_div));
  ci_st = 2;
}
static void clk_pulses(void)                         /* audio flow, once a block: the pulses that came */
{
  ci_land_ok = 0;
  uint32_t w = kqw;
  VIBE_ACQUIRE();
  uint32_t r = kqr;
  for (; r != w; r++) ci_pulse(kq[r % KQN]);
  VIBE_RELEASE();
  kqr = r;
}
static void clk_quiet(void) { ci_lock = ci_flock = 0; fpv_clk = 0; }
static void ci_hold(uint32_t *c, double e, int n)    /* moves the clock c toward where the pulses are, e frames away: half a
                                                        second's pull, and what it learns over two (a loop a little longer
                                                        or shorter than the pulses keeps up without lagging); a frame in
                                                        32 at most */
{
  const double cap = 1.0 / (double)FP_SUB, tp = 0.5 * (double)SR, ti = 2.0 * (double)SR;
  ci_I += e * (double)n / (tp * ti);
  if (ci_I > cap) ci_I = cap; else if (ci_I < -cap) ci_I = -cap;
  double u = e / tp + ci_I;
  if (u > cap) u = cap; else if (u < -cap) u = -cap;
  ci_acc += u * (double)n;
  int adj = (int)ci_acc;
  ci_acc -= (double)adj;
  *c += (uint32_t)adj;
}
static void clk_host(int n)                          /* audio flow, once a block, where no DAW and no MIDI clock leads */
{
  int demo = DM_ON;
  if (ci_st) {                                       /* no pulse for a second, or for 2.5 of them: it stopped */
    float per = ci_st == 2 ? 60.0f / (ci_bpm * (float)ci_div) : 0.8f, quiet = (float)(int64_t)(ci_now - ci_at) * ISR;
    if (quiet > (per * 2.5f > 1.0f ? per * 2.5f : 1.0f)) {
      if (fpv_clk) { ci_keep = ci_bpm; ci_keept = pvi(P_TEMPO); }
      ci_st = 0;
    }
  }
  int lead = ci_st == 2 && ci_bpm >= 20.0f && ci_bpm <= 400.0f && !demo;
  if (!lead) {
    clk_quiet();
    if (ci_keep > 0.0f && !demo) { if (pvi(P_TEMPO) != ci_keept) ci_keep = 0.0f; else fp_prm.host_bpm = ci_keep; }   /* the fields keep its tempo */
    return;
  }
  ci_keep = 0.0f;
  double pf = (double)SR * 60.0 / ((double)ci_bpm * (double)ci_div);   /* frames a pulse */
  double frac = (double)(int64_t)(ci_now - ci_at) / pf;
  int still = frac > 1.5;                            /* (a pulse half a pulse late: perhaps the last one; nothing is moved) */
  if (frac < 0.0) frac = 0.0; else if (frac > 1.0) frac = 1.0;          /* (a late pulse: the clock waits for it, never runs past) */
  double P = (double)ci_cnt + frac, bp = 4.0 * (double)ci_div, pre = P - bp * d_floor(P / bp);
  fp_prm.host_on = 1; fp_prm.host_bpm = ci_bpm;
  fp_prm.host_pre = (int32_t)(pre * pf + 0.5);
  fp_prm.host_pos = (int64_t)(P * pf + 0.5);
  double Ph = P + (double)fp_prm.latency / pf;        /* where the clock is when this block is heard */
  if (ci_seen != ci_run) { ci_seen = ci_run; ci_lock = ci_flock = 0; ci_org = 0.0; ci_I = 0.0; }   /* a new run: its first pulse is the loops' top
                                                        (stopped), or they are taken where they play */
  int state = 1;
  if (M > 0) {
    int Lmax = 0;
    ci_flock = 0;
    for (int i = 0; i < FP_PARTS; i++) if (PP[i].L > Lmax) Lmax = PP[i].L;
    double r = (double)M / pf;                       /* the first loop, in pulses now */
    if (M != ci_M) { ci_M = M; ci_lpm = 0; ci_lock = 0; ci_I = 0.0; }
    if (!ci_lpm) {                                   /* 1, 2, 4, 8 ... of the clock's beats (or a half, a quarter ...), to 3 % */
      int c = ci_div;
      while (!(c & 1) && (double)c * 0.7071 > r) c >>= 1;
      while (c < (1 << 20) && (double)c * 1.4142 < r) c <<= 1;
      if (d_abs(r / (double)c - 1.0) <= 0.03) ci_lpm = c;
    }
    if (!ci_lpm || d_abs(r / (double)ci_lpm - 1.0) > 0.03) { ci_lock = 0; state = 3; }
    else if (Lmax > 0) {
      double fpp = (double)M / (double)ci_lpm, Lp = (double)Lmax / fpp;   /* the loops' frames a pulse; all of them, in pulses */
      int64_t c = (int64_t)(int32_t)(clk - origin) % (int64_t)Lmax;
      double ph = (double)(c < 0 ? c + Lmax : c), t;  /* where they are */
      if (running) {
        if (!ci_lock) { ci_org = d_floor(Ph - ph / fpp + 0.5); ci_lock = 1; ci_acc = 0.0; }   /* taken where they play */
        t = Ph - ci_org; t -= Lp * d_floor(t / Lp);
        double e = t * fpp - ph;
        if (e > 0.5 * Lmax) e -= Lmax; else if (e < -0.5 * Lmax) e += Lmax;
        if (d_abs(e) > 0.5 * fpp) {                  /* (it slipped more than half a pulse: held again where it is) */
          ci_org = d_floor(Ph - ph / fpp + 0.5); ci_acc = 0.0;
          t = Ph - ci_org; t -= Lp * d_floor(t / Lp);
          e = t * fpp - ph;
          if (e > 0.5 * Lmax) e -= Lmax; else if (e < -0.5 * Lmax) e += Lmax;
        }
        if (!still) ci_hold(&clk, e, n);
        ci_rate = fpp / pf;
        state = 2;
      } else ci_lock = 0;
      t = Ph - ci_org; t -= Lp * d_floor(t / Lp);
      ci_d = t * fpp; if (!(ci_d >= 0.0) || ci_d >= (double)Lmax) ci_d = 0.0;
      ci_land_ok = 1;                                /* PLAY lands there */
    }
  } else if (!running) {                             /* no loop yet: the fields' phrase on the pulses */
    tempo_set();                                     /* (this block's beat, as the engine works it out) */
    uint32_t len = 8u * (uint32_t)(int32_t)beat_len;
    int k = (int)((double)len / pf + 0.5);
    if (len >= 64u && k >= 1) {
      double fpp = (double)len / (double)k, t = Ph - (double)k * d_floor(Ph / (double)k), e = t * fpp - (double)(freeclk % len);
      if (e > 0.5 * len) e -= len; else if (e < -0.5 * len) e += len;
      if (!ci_flock || d_abs(e) > 0.5 * fpp) { freeclk += (uint32_t)(int32_t)d_floor(e + 0.5); ci_flock = 1; ci_acc = ci_I = 0.0; }   /* (onto its beat) */
      else if (!still) ci_hold(&freeclk, e, n);
    }
  } else ci_flock = 0;
  if (state != 2) ci_lock = 0;
  fpv_clk_bpm = ci_bpm; fpv_clk = state;
}
static void ci_land(void)                            /* PLAY, or REC from a stop, while CLK IN leads: where its bars are */
{
  fp_prm.host_pos = org_song + (int64_t)ci_d;
  if (!ci_fix) { ci_oh = org_host; ci_fix = 1; }     /* (given back after the block: a DAW's start keeps its own) */
  org_host = 1;
  ci_lock = 0;
  fp_send_audio(C_PLAY, 0, 1, 0, 0, 0);
}
static void clk_after(int n)                         /* after the block's beginning */
{
  if (ci_fix) { org_host = ci_oh; ci_fix = 0; }
  if (ci_lock) fp_st.bpm *= (float)ci_rate;          /* (the tempo the loops play at now: the clock's) */
  ci_now += (uint64_t)n;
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
  if (DM_ON && n > FP_DEMO_BLOCK) n = FP_DEMO_BLOCK;
  params_in(pend);
  host_in(n);
  demo_run(n);                                       /* (before the control flow's commands: a take-over follows its stop) */
  cmds_in();
  rest_in();
  fx_off &= fpv_fx & ~fpv_fxh;                       /* (the latch is off by now, or a hand is on it) */
  fp_fx_mask = (fx_taps(fpv_fx) & ~fx_off) | dm_fx;  /* (1.9: the hands' effects and the demo's) */
  fp_block_begin(n);
  clk_after(n);
  vibe_jobs_begin(1u, n);                            /* the second half of the voices on another core, where there is one */
  fp_block_voices(0, FP_VSPLIT, 0);
  vibe_jobs_wait();
  fp_block_end(ob_l, ob_r);
  if (field_rest) for (int i = 0; i < FP_PARTS; i++) fp_st.f_step[i] = -1;
  hollow_look();
  tap_now += (uint32_t)n;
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
   sample peak there), so nothing goes over -1 dBTP. 1.9: it sees a peak a millisecond before it comes and is down by
   then, along a ramp (until 1.8 it dropped on the peak's own sample, which bends the wave as clipping does), and the
   whole sits 2 dB higher, beside the other Vibes. Below the ceiling nothing touches the sound: no clipping, at any
   setting. */
#define OUT_CEIL 0.84f                               /* (-1.5 dB, on the true peak) */
#define OUT_TRIM 1.215f                              /* (1.2.1: 1.53, 1.3 to 1.8: 0.965; at the default DRIVE and VOLUME) */
#define OUT_LOOK 64                                  /* samples it looks ahead: 1.3 ms at 48 kHz (a power of two) */
#define OUT_REF  0.32f                               /* (the level a mix sits at: DRIVE is matched there) */
static float o_l[2][OUT_LOOK], o_a[OUT_LOOK];        /* the sound that waits, and the gain asked for in the meantime */
static double o_sum = OUT_LOOK; static int o_at, o_hold, o_new = 1;   /* (their sum: what is applied is their mean) */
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
  if (o_new) { o_new = 0; for (int i = 0; i < OUT_LOOK; i++) o_a[i] = 1.0f; }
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
    /* the gain this peak needs is asked for now and kept until the peak has left; what is applied is the mean of what was
       asked for since the sample that leaves came in, so it is all the way down by then */
    if (a * lim >= OUT_CEIL * 0.98f) { if (a * lim > OUT_CEIL) lim = OUT_CEIL / a; o_hold = OUT_LOOK; }
    else if (o_hold > 0) o_hold--;
    else lim += (1.0f - lim) * rel;
    int q = o_at; o_at = (q + 1) & (OUT_LOOK - 1);
    float ul = o_l[0][q], ur = o_l[1][q];
    o_sum += (double)lim - (double)o_a[q]; o_a[q] = lim; o_l[0][q] = hl[7]; o_l[1][q] = hr[7];
    float ga = (float)(o_sum * (1.0 / OUT_LOOK));
    l[k] = ul * ga; r[k] = ur * ga;
  }
  o_lim = lim;
}
