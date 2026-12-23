/* FINGERPAINT for the FM-1 – the sound engine's face: what the panel, the pad link and the screen may ask of it.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * The engine knows no hardware: no calls into the platform, no `double`, no maths library. The app calls it three
 * times a block (begin, the voices – on one core or two –, end) and reads fp_st for the screen.
 *
 * What a part plays by itself: its loop (what the fingers did, layer on layer) and its field (notes that were painted
 * and are played on by dice, db_dice.h). DENSITY and DRIFT are for both: how much of it sounds, and how far it
 * wanders from what was played. At DENSITY 1 and DRIFT 0 a loop is exactly what was played, every time round.
 *
 * Who writes what: the main loop writes fp_prm (but each part's mute) and sends commands with fp_send; the player
 * (fpm_play.c), in the audio interrupt before fp_block_begin, sends with fp_send_audio and writes fp_sel, fp_fx_mask,
 * fp_fx_live and the mutes; the engine writes fp_st. Every shared value is 32 bits wide and has one writer. */
#ifndef FPM_ENGINE_H
#define FPM_ENGINE_H
#include <stdint.h>
#include <stddef.h>

#define FP_PARTS   4
#ifndef FP_VOICES
#define FP_VOICES  10                 /* voices that may sound at once (a build may give more; 1.5: 10, was 8) */
#endif
#define FP_TOUCH   32                 /* touches held at once, from every source (a touch = one finger, one key) */
#define FP_FX      16
#define FP_FXK     3                  /* (1.6, the FM-1) settings an effect has of its own */
#ifndef FP_HOST
#define FP_SOUNDS  31                 /* (1.6: KIT ARCADE, the sampled kit, is the FM-1 edition's alone) */
#else
#define FP_SOUNDS  30
#endif
#define FP_MACROS  3                  /* (1.6, the FM-1) named macros a sound */
#define FP_TAKES   8                  /* layers a part: each REC pass is one, UNDO takes the last one off */
#define FP_LAPS    32                 /* loop passes a part's layers were played over, in all */
#define FP_SUB     32                 /* the engine's step inside a block: loop events land on it */
#define FP_BLOCK   256                /* the most frames a block may have (always a multiple of FP_SUB) */
#define FP_FIELD   12                 /* notes a part's field holds: the lightest gives way to a new one */
#define FP_RATES   6                  /* a field's step: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 of the bar */
#define FP_STAYS   6                  /* how long paint stays: 1, 2, 4, 8, 16 bars, always */
#define FP_DICE    99                 /* a part's dice: a number 1..99 is always the same phrase */
#ifndef FP_SPLIT
#define FP_SPLIT   4                  /* voices 0..FP_SPLIT-1 are the first core's (it also runs the effects; 1.5: 4 of 10) */
#endif

/* loop memory: one pool for the four parts, handed out in pieces (a part that plays more gets more) */
#define FP_EV_CHUNK  64
#ifndef FP_EV_CHUNKS
#define FP_EV_CHUNKS 150
#endif
#define FP_EVMAX   (FP_EV_CHUNKS * FP_EV_CHUNK)

enum { CAT_DRUMS, CAT_BASS, CAT_KEYS, CAT_LEAD, CAT_PAD, CAT_COUNT };

/* ---- commands ------------------------------------------------------------------------------------------------ */
enum { C_ON = 1, C_OFF, C_BEND, C_PRESS, C_SLIDE,           /* a touch: a = its slot 0..FP_TOUCH-1 */
       C_GLOBAL,                                            /* expression for every keyboard note of part a: b = 0 bend 1 press 2 slide 3 off */
       C_REC, C_UNDO, C_REDO, C_CLEAR, C_PLAY, C_STOP, C_CLEAR_ALL, C_PANIC };
#define ON_AUTO 1                     /* C_ON flag: this source has no pressure of its own (a plain key) */
#define ON_PAINT 2                    /* C_ON flag: the touch paints its note into the part's field */
typedef struct { uint8_t cmd, a, b, c; float v, w; } fp_cmd;
void fp_send(int cmd, int a, int b, int c, float v, float w);         /* the main loop only */
void fp_send_audio(int cmd, int a, int b, int c, float v, float w);   /* the audio interrupt only, before fp_block_begin */
#ifndef FP_HOST
/* ---- (1.6, the FM-1's arp and strums) the player's notes on the beat ------------------------------------------
   A touch's C_ON, C_OFF and moves may fall inside the block: b's high bits say on which of its steps (FP_SUB frames
   each; C_ON keeps its part in b's low two), FP_AT(step). What comes later for that touch never comes before it, and
   C_PANIC forgets what was still to come. C_PHASE starts the free beat clock's bar at this block's first frame (an
   arp's first note, with nothing in time playing). The engine says where its beat clock is where the next block
   begins (running: from the first loop's top; else the free clock): fp_beat_n whole beats and fp_beat_pos frames into
   the next one, fp_beat_len frames a beat. fp_lock (the player): an arp plays in time, so a first loop begins on the
   bar REC came in (as with a host) and is 1, 2, 4 or 8 whole bars long (as with a field). */
enum { C_PHASE = C_PANIC + 1,
       C_SECTION,                     /* (1.6) a = the section the loops are to be, 0..FP_SECS-1 (below); (1.7) b: with a
                                         fill up to its bar line, c = the part whose kit plays it, if it can be */
       C_FILL,                        /* (1.7) a fill from here to the next bar line (below): a = the part whose kit
                                         plays it, if it can be. b 1: the fill that is on is called off */
       C_REST };                      /* (1.7.1) a 1: with no loop yet, the painted fields rest (PLAY stops them: they
                                         are quiet and keep their paint, which does not fade meanwhile); a 0: they play
                                         on. A layer begun (C_REC) or a note painted has them play on too */
#define FP_SECS 4                     /* sections: four sets of the four parts' loops, A to D */
#define FP_AT(step) ((step) << 2)
#define ON_CLOCK 4                    /* C_ON flag: a note the arp put on the beat. A layer lays it where it fell (a
                                         finger's notes go in earlier by what the ear hears them late; this one is not
                                         late), and lays it once: the same note at the same place again is not laid */
extern volatile uint32_t fp_beat_n;
extern volatile float fp_beat_pos, fp_beat_len;
extern volatile int32_t fp_lock;
int fp_sound_mono(int s);             /* one voice a part: a chord would be its last note alone */
/* (1.6) Studio's synth macros: three a sound, each named for what it does to that sound (a kit's: KICK, SNAP, GRIT) */
const char *fp_macro_name(int s, int k);
/* (1.6) the stems: each part on a line of its own and what the effects add, as 16-bit samples (32767: the output's
   full scale), FP_STEMS a frame: parts 1 to 4, then the effects' return, left and right. A part's line is its voices
   at its place in MIX (mute and all), left and right as one, before every effect; the return is what the chorus, the
   echo and the room add to the dry mix. Neither has the punch-in effects or DRIVE: those are the output's. They are
   FP_STEM_G of the output's level (its level with DRIVE at 0).
   fp_stems (once, or before a fp_block_begin): get(off, &run) says where frame off of the block being made goes
   (n samples there, the next frame's stride int16s on, run frames in a row: it is asked again where they end), or
   NULL: nobody takes this block's, and the engine does no work for them. n under FP_STEMS: only the first n lines. */
#define FP_STEMS (FP_PARTS + 2)
#define FP_STEM_G 0.25f               /* the lines' level under the output's: 12 dB of room. The output's DRIVE rounds a loud
                                         chord off; a line is clean, and eight hard notes of the loudest sound reach 0.89 of
                                         its full scale (measured: SYNC HERO, KIT 808, RUBBER BASS) */
typedef int16_t *(*fp_stem_fn)(uint32_t off, uint32_t *run);
void fp_stems(fp_stem_fn get, int stride, int n);
#endif

/* ---- what the knobs say (the main loop writes, a block reads once) ------------------------------------------- */
typedef struct {
  int32_t sound, oct, mute;           /* 0..FP_SOUNDS-1, -2..2, 0/1 (mute silences the part's loops) */
  float tone, attack, release, space, press, slide, glide;   /* 0..1, 0.5 = as the sound was made (glide: 1 = all the way) */
  float level, pan;                   /* 0..1, -1..1 */
  float density, drift;               /* what the part plays by itself: how much of it sounds (1 = all), how far it wanders (0 = not) */
  float porta, vib, vdelay, trem;     /* MOTION, 0..1: notes glide into each other, a vibrato and a tremolo come in late (0 = as the sound was made) */
  int32_t rate, stay, dice;           /* its field: the step 0..FP_RATES-1, how long paint stays 0..FP_STAYS-1, the dice 1..FP_DICE */
#ifndef FP_HOST
  float mac[FP_MACROS];               /* (1.6) the sound's three named macros, 0..1: 0 the sound as it was made */
  float mwander;                      /* (1.6) WANDER, 0..1: the three move about where they are set, slowly and each its own
                                         way, a move every two beats (as DRIFT's, by the part's dice); 0 holds them */
#endif
} fp_part_prm;
typedef struct {
  fp_part_prm part[FP_PARTS];
  float fx_depth, drive, volume, echo, reverb;               /* 0..1 */
  int32_t after;                      /* after a part's first pass: 0 = play, 1 = go on recording a second layer */
  int32_t latency;                    /* frames between a touch and its sound in the ear: layers are laid that much earlier */
  int32_t tempo;                      /* beats a minute until a first loop sets the tempo: 75..148 */
  int32_t feel;                       /* FEEL, how a strike becomes a level: 0 SOFT (a light touch, strike 20 of 127, 7 dB
                                         under the hardest), 1 MEDIUM (11 dB), 2 FIRM (17 dB) */
  int32_t slide_knob;                 /* 1 (the FM-1 with no pad linked): the keys do not slide, so a part's SLIDE knob is
                                         the slide itself, from the middle (left darker, right brighter); 0: how much a
                                         finger's slide does. In the middle the two are the same */
  /* a host that leads (the VIBE in a DAW; the FM-1 leaves these 0): its tempo is the tempo before a loop, a first loop
     begins on the bar REC was pressed in and is whole bars long, and PLAY from the host lands where the song is */
  int32_t host_on;                    /* 1 = a host plays and gives a tempo */
  float host_bpm;                     /* its tempo (> 0 while it gives one, playing or not) */
  int32_t host_pre;                   /* frames since its bar began, at this block's first frame */
  int64_t host_pos;                   /* frames since its song began, at this block's first frame */
  int32_t xy_kind[4];                 /* the FX PAD: what each of its four zones is (XY_FILTER..XY_GATE) */
#ifndef FP_HOST
  float fxp[FP_FX][FP_FXK];           /* (1.6) each punch-in effect's own three settings, 0..1 (fp_fx_val: what a knob's
                                         number is here): [0] its DEPTH, [1] and [2] what FP_FXSET names. The engine goes
                                         by these, not by fx_depth: the FX page's DEPTH sets every effect's own at once */
#endif
} fp_params;
extern fp_params fp_prm;
extern volatile uint32_t fp_fx_mask;  /* bit i = punch-in effect i held */
extern volatile float    fp_fx_live;  /* the depth a finger gives (< 0: fx_depth). The FM-1, 1.6: the press itself, 0..1
                                         (< 0: none), on the effects of fp_fx_touch: each goes from its own DEPTH upward */
#ifndef FP_HOST
extern volatile uint32_t fp_fx_touch; /* (1.6) bit i = effect i is under a key or a finger now (one that is only locked is
                                         not: it sounds as it does held with no pressure) */
/* (1.6) an effect's own settings, on KNOB 1 to 3 while it is held: their names, where they start (a number as the knob
   has it: 0..100, or a place 0..steps-1) and how many places the knob has (0: it runs 0..100). Where they start an
   effect sounds as it did before it had them, to the sample. */
typedef struct { const char *name[FP_FXK]; uint8_t def[FP_FXK], steps[FP_FXK]; } fp_fxset;
extern const fp_fxset FP_FXSET[FP_FX];
const char *fp_fx_step(int fx, int k, int pos);              /* what a knob with places shows at one ("1/8") */
static inline float fp_fx_val(int fx, int k, int v)          /* the knob's number as fp_prm.fxp takes it */
{
  int n = FP_FXSET[fx & (FP_FX - 1)].steps[k];
  return n > 1 ? (float)v / (float)(n - 1) : (float)v * 0.01f;
}
#endif
extern volatile int32_t  fp_sel;      /* the selected part 0..3 */
extern volatile int32_t  fp_voice_limit;   /* voices that may sound at once (the app lowers it when the chip runs hot) */

/* ---- the FX PAD: four XY zones (ROLI Studio's effects screen), while the keys play ------------------------------
   A finger on a zone brings its effect in: X and Y are two of its controls, the press (Z) how deep it goes. Let go and
   it is gone (an echo and a room ring on), unless the zone is latched: then it stays where the finger left it. Two
   zones of one kind: the newer touch leads. The player (the control flow on the VIBE) writes fp_xy, one writer. */
#define FP_XY 4
enum { XY_FILTER, XY_REPEAT, XY_ECHO, XY_SPACE, XY_WOBBLE, XY_CRUSH, XY_DRIVE, XY_GATE, XY_KINDS };
typedef struct { volatile int32_t on; volatile float x, y, z; } fp_xy_t;   /* on: 0 off, 1 a finger, 2 latched; x, y
                                                        0..1 (left to right, bottom to top), z the press 0..1 */
extern fp_xy_t fp_xy[FP_XY];
extern const char *const FP_XY_NAME[XY_KINDS];
extern const char *const FP_XY_AXIS[XY_KINDS][3];         /* what X, Y and Z do ("CUTOFF") */
extern const uint32_t FP_XY_COL[XY_KINDS][2];             /* a zone's two colours (0xRRGGBB), as Studio's families */
float fp_xy_level(int zone);                              /* how far in a zone's effect is now, 0..1 (the screen's) */
/* The zones on a pad of 15 x 15 lights (the Lightpad): four squares of 7 x 7, one line of lights between them; zone 0
   top left, 1 top right, 2 bottom left, 3 bottom right. u, v: where a finger is on the whole pad, 0..1 (left to right,
   bottom to top); zx, zy: where it is in a zone, 0..1. A finger stays in the zone it landed in (fp_xy_in). */
static inline void fp_xy_in(int zone, float u, float v, float *zx, float *zy)
{
  float xl = u * 15.0f, yl = v * 15.0f, a = (zone & 1) ? (xl - 8.0f) * (1.0f / 7.0f) : xl * (1.0f / 7.0f);
  float b = (zone & 2) ? yl * (1.0f / 7.0f) : (yl - 8.0f) * (1.0f / 7.0f);
  *zx = a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a; *zy = b < 0.0f ? 0.0f : b > 1.0f ? 1.0f : b;
}
static inline int fp_xy_zone(float u, float v, float *zx, float *zy)
{
  int z = (u * 15.0f >= 7.5f ? 1 : 0) + (v * 15.0f >= 7.5f ? 0 : 2);
  fp_xy_in(z, u, v, zx, zy);
  return z;
}

/* ---- for the screen ------------------------------------------------------------------------------------------- */
enum { PS_EMPTY, PS_REC, PS_PLAY, PS_DUB };
typedef struct {
  volatile int32_t state[FP_PARTS], len[FP_PARTS], pos[FP_PARTS], takes[FP_PARTS], redo[FP_PARTS], target[FP_PARTS],
                   events[FP_PARTS], rec_frames[FP_PARTS];
  volatile int32_t master_len, running, beats, fx_active, voices, ev_free;
  volatile float peak[FP_PARTS], out_peak, bpm;
  volatile uint32_t blocks;
  /* what sounds now, a voice a slot (gen counts the notes a slot has played) */
  volatile int32_t v_part[FP_VOICES], v_gen[FP_VOICES], v_loop[FP_VOICES], v_note[FP_VOICES];
  volatile float v_pitch[FP_VOICES], v_press[FP_VOICES], v_slide[FP_VOICES], v_amp[FP_VOICES];
  /* the fields: a part's painted notes (as they are played, before the part's octave) and how heavy each is, 0..1;
     the step of the phrase it is on and how many steps the phrase has (0: it does not play now) */
  volatile int32_t f_n[FP_PARTS], f_note[FP_PARTS][FP_FIELD], f_step[FP_PARTS], f_steps[FP_PARTS], f_dice[FP_PARTS];
  volatile float f_w[FP_PARTS][FP_FIELD];
  volatile int32_t m_pos;              /* where the first loop's clock is in it (0..master_len-1) */
#ifndef FP_HOST
  /* (1.6) sections. The loops are one of four sets, A to D (C_SECTION): sec is the one that is on, and state[], len[],
     takes[] and the rest above are its parts'. sec_next: the one asked for, which comes at the next bar line (-1:
     none). sec_has: bit s = section s has a loop. sec_own: bit s = it has had loops of its own (a copy too): gone to
     while it is empty, such a one stays empty, and only one that never had any starts as a copy of the one left. The
     first loop's length (master_len) is all the sections'. */
  volatile int32_t sec, sec_next, sec_has, sec_own;
  /* (1.7) the fill. While the loops play, C_FILL has a kit play a fill from where it is asked for to the next bar line
     of the first loop, in place of what that part's loop and field would play; the other parts play on, and the bar
     line gets a crash. fill: 0 none, else 1 + the kit's part + 4 * which of the seven figures it is. */
  volatile int32_t fill;
  volatile int32_t f_rest;             /* (1.7.1) the fields rest (C_REST): f_step[] is -1 meanwhile */
#endif
} fp_state_t;
extern fp_state_t fp_st;

/* ---- keeping the loops (the FM-1, 1.4: SAVE held writes them to the flash, a power-on reads them back) ------------ */
/* Kept: every part's layers (their touches, laps and DENSITY) and the first loop's length; not the fields, not what
   could still be redone. The main loop calls these with the audio locked out (plat_lock), the loops stopped. */
int fp_keep_size(void);                                      /* the bytes the loops take, kept (a header alone: no loop) */
int fp_keep_read(uint32_t off, uint8_t *dst, int n);         /* the kept bytes from off: n of them (fewer at the end) */
int fp_keep_load(const uint8_t *src, int n);                 /* the loops from kept bytes, in place of any (1 = done,
                                                                0 = not loops this version reads: none then) */
int fp_keep_check(const uint8_t *src, int n);                /* (1.6) fp_keep_load's checks alone, nothing changed: 1 = it
                                                                would load them (a file from a computer is tried first) */

/* ---- the block -------------------------------------------------------------------------------------------------- */
void fp_engine_init(float sr);
void fp_block_begin(int frames);                            /* first core: commands and loops become each voice's list */
void fp_block_voices(int first, int last, int bus);         /* any core: voices first..last-1 into bus 0 or 1 */
void fp_block_end(float *out_l, float *out_r);              /* first core: both busses, the effects, the output (-1..1) */

const char *fp_sound_name(int s);
int  fp_sound_cat(int s);
int  fp_sound_is_drums(int s);
int  fp_sound_oct(int s);                                    /* semitones a sound sits under what is played (a bass: -12) */
const char *fp_drum_name(int kit_sound, int note);           /* the drum a note plays in a kit ("KICK") */
#ifdef FP_HOST
/* ---- sounds from a pack (the VIBE only: NOISE packs read from a folder by fp_pack.c) ------------------------------
   Slot k is sound FP_SOUNDS + k. The loader writes fp_pk[k] and its samples (fp_pk_pcm, mono, 16 bits) only while
   fp_pk_gen[k] is 0 and fp_pk_ack[k] says the engine has seen that 0 (it has stopped every voice of the slot); then
   fp_pack_ready(k) makes the sound and gives it a new generation. A voice of an older generation stops at once. */
#define FP_PACKS  4
#define FP_PREG   160                 /* regions (samples on keys and velocities) a sound may have */
#define FP_NSND   (FP_SOUNDS + FP_PACKS)
enum { PL_NONE, PL_ONESHOT, PL_CONT, PL_SUST };
typedef struct {
  int32_t off, len, loop0, loop1;     /* frames in fp_pk_pcm: where it starts, how long; its loop (from off; loop1 > loop0) */
  float rate, root, gain;             /* its sample rate; the note it is in tune at (with tune and transpose); volume factor */
  uint8_t lokey, hikey, lovel, hivel, loop, track, pad0, pad1;   /* track: 0 = every key plays it at its own pitch (a kit) */
} fp_preg;
typedef struct {
  char name[24];
  int32_t cat, drums, n, shift;       /* shift: semitones added to what is played (the grid's middle into the sound's range) */
  float atk, rel;                     /* s */
  float cut, res, pamp, pcut, scut, vcut, pvib, gain;   /* the filter and the five dimensions (fp_sound's meaning) */
  char pad[16][12];                   /* a kit: what each pad is called */
  fp_preg r[FP_PREG];
} fp_pack_info;
extern fp_pack_info fp_pk[FP_PACKS];
extern const int16_t *fp_pk_pcm;
extern volatile uint32_t fp_pk_gen[FP_PACKS], fp_pk_ack[FP_PACKS];
void fp_pack_ready(int k, uint32_t gen);   /* the control flow: fp_pk[k] and its samples are in */
#endif
extern const char *const FP_FX_NAME[FP_FX];
extern const char *const FP_CAT_NAME[CAT_COUNT];
extern const char *const FP_RATE_NAME[FP_RATES];
extern const char *const FP_STAY_NAME[FP_STAYS];

#endif
