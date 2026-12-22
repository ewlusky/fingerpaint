/* FINGERPAINT – shared declarations between the control flow (events, the display, the stage) and the audio flow
 * (the sound engine, fm1/app/fpm_engine.c: one source for the VIBE and the FM-1).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Two flows (README "Two flows"): every shared value says who writes it. 32-bit values with one writer are safe as
 * they are; commands go through fp_host.c's ring (control -> audio), with fences. */
#ifndef FP_SHARED_H
#define FP_SHARED_H
#include "vibe.h"

/* ---- the engine, as the VIBE builds it (the FM-1's own values are in fpm_engine.h) ------------------------------- */
#define FP_VOICES    20                /* voices at once */
#define FP_VSPLIT    10                /* voices 0..9 sound in the audio flow, 10..19 in a worker job (VIBE_JOBS) */
#define FP_EV_CHUNKS 3200              /* loop memory: 3200 x 64 = 204,800 moves for the four parts together */
#define FP_STRN      8192              /* a string's line: down to 23 Hz at 192 kHz */
#define FP_CHO_N     8192              /* the chorus, the wobble, the punch-in memory, the echo, the room: long */
#define FP_WOB_N     8192              /*   enough for 192 kHz */
#define FP_HIST_N    262144
#define FP_ECHO_N    65536
#define FP_ROOM_N    36864
#define FP_OUTPUT(l, r, n) fpv_output(l, r, n)   /* the output stage: fp_host.c (clean, level-matched) */
#define FP_HOST      1                 /* a host may lead (a DAW): fp_prm.host_* (fp_host.c) */
void fpv_output(float *l, float *r, int n);
#include "fm1/app/fpm_engine.h"

/* ---- parameters ---------------------------------------------------------------------------------------------- */
enum { TK_SOUND, TK_TONE, TK_ATTACK, TK_RELEASE, TK_SPACE, TK_PRESS, TK_SLIDE, TK_GLIDE /* BEND: how far a glide bends */,
       TK_OCT, TK_DENSITY, TK_DRIFT, TK_RATE, TK_STAY, TK_DICE,                    /* DICE */
       TK_PORTA /* GLIDE */, TK_VIB, TK_VDELAY, TK_TREM,                            /* MOTION */
       TK_COUNT };                                                                    /* per part */
enum {
  P_MODE, P_KEYSPART, P_MPE, P_BEND, P_SLIDEMODE,
  P_FXPICK, P_FXDEPTH, P_DRIVE, P_VOLUME, P_ECHO, P_REVERB, P_AFTER, P_LINKPIC,
  P_KEY, P_SCALE, P_GRIDOCT, P_GRIDLAY, P_PADGRID, P_TEMPO,
  P_MIX,                                                    /* mix_<n>_level, _pan, _mute for n = 1..4 (SDK 11) */
  P_SELECT = P_MIX + 3 * FP_PARTS,                          /* mix_select 1..4 */
  P_PART0,                                                  /* then TK_COUNT per part */
  P_PADFEEL = P_PART0 + TK_COUNT * FP_PARTS,                /* 1.3: the Lightpad's sensitivities (fpm_pad.c), at the end: */
  P_MIDIOUT,                                                /* 1.3.1: MIDI OUT (fp_host.c): OFF, ALL PARTS, NO DRUMS, THIS PART */
  P_CVOUT,                                                  /* 1.6: CV OUT and GATE OUT (fp_host.c): OFF, PITCH, PRESS, SLIDE */
  P_XY,                                                     /* 1.8: the FX PAD's four zones (P_XY + zone): which effect each is */
  P_COUNT = P_XY + FP_XY                                    /*   every index before them stays what it was */
};
#define PT(t, k) (P_PART0 + (t) * TK_COUNT + (k))
#define PM_LEVEL(t) (P_MIX + (t) * 3)
#define PM_PAN(t)   (P_MIX + (t) * 3 + 1)
#define PM_MUTE(t)  (P_MIX + (t) * 3 + 2)

/* the six ways to play: who plays the notes, and what the other hand does (1.8: FX PAD, the pad as four XY effects) */
enum { MODE_DUO, MODE_PAINT, MODE_SHAPE, MODE_SHAPEFX, MODE_FIELD, MODE_FXPAD, MODE_COUNT };

/* ---- control -> audio --------------------------------------------------------------------------------------- */
void fpv_engine_init(float sr);                                  /* fp_engine_init */
void fpv_send(int cmd, int a, int b, int c, float v, float w);   /* control flow only: a command for the engine */
void fpv_audio(float *l, float *r, int frames, int at);          /* audio flow: any block size, any rate (at: where l[0] is
                                                                    in the host's block, for MIDI OUT's stamps) */
void fpv_rear(void);                                             /* audio flow, once a host block after the sound: CV OUT
                                                                    and GATE OUT from the selected part (1.6) */
void fpv_clock(float s);                                         /* control flow: a pulse on CLK IN, s seconds after the
                                                                    one before (VIBE_EV_CLOCK; 1.7) */
extern volatile int32_t fpv_clk;                                 /* what CLK IN does now: 0 nothing (it leads nothing), 1 it
                                                                    leads, 2 it holds the loops, 3 the loops keep their own
                                                                    tempo (it is more than 3 % away from it) */
extern volatile float fpv_clk_bpm;                               /* its tempo */
/* what was played stays with a project (fp_keep.h; 1.9.1): the loops, the fields' paint, and what main.c adds to them */
typedef struct {
  int32_t theirs, demo;                                          /* fpv_theirs; the demo whose loops these are (0: none) */
  uint32_t fx, xy;                                               /* the latched effects; the FX PAD's latched zones, */
  float xyz[FP_XY][3];                                           /*   and where each stays */
} fp_kept;
int  fpv_keep_save(const fp_kept *k);                            /* control flow, in VIBE_EV_SAVE alone (no block runs): 0 = it is
                                                                    in the store, -1 = no room (k 0: nothing is kept) */
int  fpv_keep_load(fp_kept *k);                                  /* in vibe_on_init alone: 1 = loops or paint are back, 0 = none (k
                                                                    may have latches), -1 = the loops are too long for this
                                                                    sample rate, -2 = a later version's */
/* the MIDI queue has one writer at a time: MIDI OUT's notes go from the audio flow, the Lightpad's SysEx from the control
   flow. Each takes the queue only for the moment it writes, and neither ever waits: refused, it tries again later. */
int  fpv_midi_take(void);                                        /* 1: the queue is this flow's until fpv_midi_give */
void fpv_midi_give(void);

/* ---- the demos (fp_demo.h): PLAY with nothing recorded --------------------------------------------------------- */
#define FP_DEMO_SLOT (FP_TOUCH - 6)                              /* its touches' slots: the control flow keeps them free */
#define FP_DEMOS 3
#define FP_DEMO_DONE 9
void fpv_demo(int k);                                            /* control flow: play demo k (1..FP_DEMOS; what is recorded
                                                                    goes first), 0 = stop it (or done) */
int fpv_demo_phase(void);                                        /* -1 idle (or not begun), 0.. the step of it that plays, FP_DEMO_DONE */
extern volatile uint32_t fpv_fx;                                 /* control flow: the punch-in effects held or latched (a demo
                                                                    adds its own in the audio flow, and the engine gets both) */
extern volatile uint32_t fpv_fxh;                                /* control flow: those of them a hand holds, latched or not */
extern volatile uint8_t fpv_fxn[FP_FX];                          /* 1.9.3: control flow: +1 as each effect is pressed: a tap may
                                                                    be over before a block has seen it in fpv_fx */
#define FPV_HAND 1                                                /* 1.9.3: C_OFF's c: a hand let go, not MIDI (TAP_QUICK, fp_host.c) */
extern volatile uint32_t fpv_hollow;                             /* 1.9.3: audio flow: bit t: part t's loop has no note in it */
extern volatile uint32_t fpv_stops;                              /* 1.9.2: audio flow: how many STOPs it has carried out, whoever
                                                                    asked. What is latched and holds a sound ends with one */
#define FP_FX_TAPE 5                                              /* TAPE STOP: it stands, and PLAY after it was silent */
#define FP_FX_HOLDS (1u << 0 | 1u << 1 | 1u << 2 | 1u << 3 | 1u << FP_FX_TAPE | 1u << 7 | 1u << 15)   /* that, and REPEAT 1, 1/2, 1/4,
                                                                    RISE, DOUBLE and FREEZE: a piece they caught goes round
                                                                    until they are let go */
extern volatile int32_t fpv_theirs;                              /* 1 since a person recorded or painted something (fpv_send);
                                                                    the control flow puts it back to 0 as a demo begins */

#endif
