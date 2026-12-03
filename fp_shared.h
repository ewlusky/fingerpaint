/* FINGERPAINT – shared declarations between the control flow (events, the display, the stage) and the audio flow
 * (voices, the looper, the effects).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Two flows (README "Two flows"): every shared value says who writes it. 32-bit values with one writer are safe as
 * they are; everything bigger goes through the command ring (control -> audio). */
#ifndef FP_SHARED_H
#define FP_SHARED_H
#include "vibe.h"

#define FP_PARTS   4
#define FP_VOICES  20
#define FP_TOUCH   32                 /* touches held at once, from every source (a touch = one finger, one key) */
#define FP_FX      16
#define FP_SOUNDS  20
#define FP_EVMAX   60000              /* loop events a part (a touch's note, and every move of it afterwards) */
#define FP_TAKES   8                  /* layers a part: each REC pass is one, UNDO takes the last one off */
#define FP_LAPS    32                 /* loop passes a part's layers were played over, in all */

/* ---- parameters ---------------------------------------------------------------------------------------------- */
enum { TK_SOUND, TK_TONE, TK_ATTACK, TK_RELEASE, TK_SPACE, TK_PRESS, TK_SLIDE, TK_GLIDE, TK_OCT, TK_COUNT };   /* per part */
enum {
  P_MODE, P_SURFACE, P_KEYSPART, P_MPE, P_BEND, P_SLIDEMODE,
  P_FXPICK, P_FXDEPTH, P_DRIVE, P_VOLUME, P_ECHO, P_REVERB, P_AFTER, P_LINKPIC,
  P_KEY, P_SCALE, P_GRIDOCT, P_GRIDLAY, P_PADGRID,
  P_MIX,                                                    /* mix_<n>_level, _pan, _mute for n = 1..4 (SDK 11) */
  P_SELECT = P_MIX + 3 * FP_PARTS,                          /* mix_select 1..4 */
  P_PART0,                                                  /* then TK_COUNT per part */
  P_COUNT = P_PART0 + TK_COUNT * FP_PARTS
};
#define PT(t, k) (P_PART0 + (t) * TK_COUNT + (k))
#define PM_LEVEL(t) (P_MIX + (t) * 3)
#define PM_PAN(t)   (P_MIX + (t) * 3 + 1)
#define PM_MUTE(t)  (P_MIX + (t) * 3 + 2)

enum { MODE_DUO, MODE_PAINT, MODE_SHAPE, MODE_COUNT };      /* who plays the notes: both, the surface, the keyboard */
enum { SURF_EXPRESS, SURF_FX };                             /* MODE_SHAPE: what the surface does meanwhile */
enum { CAT_DRUMS, CAT_BASS, CAT_KEYS, CAT_LEAD, CAT_PAD, CAT_COUNT };

/* ---- control -> audio --------------------------------------------------------------------------------------- */
enum { C_ON = 1, C_OFF, C_BEND, C_PRESS, C_SLIDE,           /* a touch: a = its slot 0..FP_TOUCH-1 */
       C_GLOBAL,                                            /* expression for every keyboard note of part a: b = 0 bend 1 press 2 slide 3 off */
       C_REC, C_UNDO, C_REDO, C_CLEAR, C_PLAY, C_STOP, C_CLEAR_ALL, C_PANIC };
#define ON_AUTO 1                     /* C_ON flag: this source has no pressure of its own (a key, a mouse) */
typedef struct { uint8_t cmd, a, b, c; float v, w; } fp_cmd;
void fp_send(int cmd, int a, int b, int c, float v, float w);   /* control flow only */

extern volatile uint32_t fp_fx_mask;                         /* control: bit i = punch-in effect i held */
extern volatile float    fp_fx_live;                         /* control: the depth a finger gives (< 0: the DEPTH knob's) */
extern volatile int32_t  fp_sel;                             /* control: the selected part 0..3 */

/* ---- audio -> control (the display) ------------------------------------------------------------------------- */
enum { PS_EMPTY, PS_REC, PS_PLAY, PS_DUB };
typedef struct {
  volatile int32_t state[FP_PARTS], len[FP_PARTS], pos[FP_PARTS], takes[FP_PARTS], redo[FP_PARTS], target[FP_PARTS],
                   events[FP_PARTS], rec_frames[FP_PARTS];
  volatile int32_t master_len, running, beats, fx_active, voices;
  volatile float peak[FP_PARTS], out_peak, bpm;
  volatile uint32_t blocks;
  /* what sounds now, a voice a slot: the display paints it (gen counts the notes a slot has played) */
  volatile int32_t v_part[FP_VOICES], v_gen[FP_VOICES], v_loop[FP_VOICES], v_note[FP_VOICES];
  volatile float v_pitch[FP_VOICES], v_press[FP_VOICES], v_slide[FP_VOICES], v_amp[FP_VOICES];
} fp_state_t;
extern fp_state_t fp_st;

void fp_engine_init(float sr);
void fp_engine_audio(const float *in, float *l, float *r, int frames);
const char *fp_sound_name(int s);
int  fp_sound_cat(int s);
int  fp_sound_is_drums(int s);
int  fp_sound_oct(int s);                                    /* semitones a sound sits under what is played (a bass: -12) */
const char *fp_drum_name(int kit_sound, int note);           /* the drum a note plays in a kit ("KICK") */
extern const char *const FP_FX_NAME[FP_FX];
extern const char *const FP_CAT_NAME[CAT_COUNT];

#endif
