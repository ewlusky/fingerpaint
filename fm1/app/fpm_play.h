/* FINGERPAINT for the FM-1 – the player: what a finger on the pad, a key and a loop button mean in each way to play.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * It knows no hardware. The app hands it MIDI as it comes in (fpp_midi) and what the panel's keys and loop buttons did
 * (fpp_post), and it tells the sound engine what to play (fp_send_audio).
 *
 * Who writes what: everything here runs in the audio interrupt (fpp_block, then fpp_midi, both before fp_block_begin),
 * but fpp_post, which the app calls (its tick, and its main loop under plat_lock). The main loop writes fpp_set and reads fpp_st; every shared value is 32
 * bits wide and has one writer. The player is the one writer of fp_sel, fp_fx_mask, fp_fx_live and of each part's
 * mute in fp_prm. */
#ifndef FPM_PLAY_H
#define FPM_PLAY_H
#include "fpm_engine.h"

/* ---- the ways to play ------------------------------------------------------------------------------------------- */
enum { FPM_DUO,                       /* the pad and the keys both play */
       FPM_PAINT,                     /* the pad plays; the keys are the loop pedal and the effects */
       FPM_SHAPE,                     /* the keys play; a finger on the pad bends, swells and brightens their notes */
       FPM_SHAPEFX,                   /* the keys play; the pad's squares punch the effects in */
       FPM_FIELD,                     /* the pad and the keys play and paint: what they play goes into the part's field, which plays on */
       FPM_FXPAD,                     /* 1.5: the keys play; the pad is four XY effect zones (fp_xy: Studio's effects screen) */
       FPM_LOOPS,                     /* 1.6: the keys play; the pad is the loop pedal: a column a part (from the top LOOP,
                                         MUTE, LAYER OFF, LAYER BACK, the part the keys play), the fifth column PLAY and the sections A to D */
       FPM_MODES };
#define FPP_LOOPS_BASE 48             /* LOOPS: the pad's 5 x 5 of every note from C3 (key 0, octave 0): square = note - 48 */
enum { FPP_LQ_LOOP = 4, FPP_LQ_MUTE = 3, FPP_LQ_OFF = 2, FPP_LQ_BACK = 1, FPP_LQ_PART = 0 };   /* LOOPS: a column's rows */
extern const char *const FPP_MODE_NAME[FPM_MODES];

/* ---- the pad's grid --------------------------------------------------------------------------------------------- */
enum { LY_KEY, LY_ALL, LY_4, LY_2, LY_1, LY_N };   /* 5 x 5 in key, 5 x 5 every note, 4 x 4, 2 x 2, one big pad */
enum { FPG_FOLLOW, FPG_SET };         /* fpp_set.grid: 0 = as the pad plays, 1 + LY_* = set by hand */
#define FPP_SCALES 10
extern const char *const FPP_SCALE_NAME[FPP_SCALES];
extern const char *const FPP_KEY_NAME[12];
extern const char *const FPP_LAYOUT_NAME[LY_N];

/* ---- Smart Chords and the arp (1.6): ROLI Studio's two note modules, as AFTERGLOW plays them (fpm_mods.h) ------- */
enum { FPC_SMART, FPC_MAJOR, FPC_MINOR, FPC_DIM, FPC_HALFDIM, FPC_AUG, FPC_SUS2, FPC_SUS4, FPC_TYPES };   /* a chord's kind */
enum { FPC_FIFTH, FPC_TRIAD, FPC_SEVENTH, FPC_NINTH, FPC_ELEVENTH, FPC_DYNAMIC, FPC_SIZES };              /* its size */
enum { FPC_AUTO = 1, FPC_BASS = 2 };  /* VOICING's bits: each chord near the one before (AUTO INVERT); its root an octave under it */
enum { FPA_PRESET, FPA_UP, FPA_DOWN, FPA_UPDOWN, FPA_DOWNUP, FPA_UPUPDOWN, FPA_DOWNDOWNUP, FPA_PLAYED, FPA_RANDOM,
       FPA_PERMUTE, FPA_PATS };       /* the order the arp plays the held notes in (PRESET: each layer its preset's) */
#define FPA_PRESETS 10                /* Studio's own: each three layers of Euclidean rhythm */
#define FPA_LAYERS 3
extern const char *const FPC_TYPE_NAME[FPC_TYPES];
extern const char *const FPC_SIZE_NAME[FPC_SIZES];
extern const char *const FPA_PAT_NAME[FPA_PATS];
extern const char *const FPA_PRESET_NAME[FPA_PRESETS];
typedef struct {                      /* a part's (the main loop writes, the player reads at each touch and block) */
  volatile int32_t chord;             /* 0 off, else 1 + FPC_* (not on a kit; on a sound of one voice: its root alone) */
  volatile int32_t size;              /* FPC_FIFTH .. FPC_DYNAMIC (DYNAMIC: a triad struck soft, a seventh, a ninth hard) */
  volatile int32_t strum;             /* -100..100: up from the lowest note (+) or down from the highest (-), 120 ms
                                         between two notes at 100; 0 all at once */
  volatile int32_t voicing;           /* FPC_AUTO | FPC_BASS */
  volatile int32_t arp;               /* 0 off, else 1 + a preset */
  volatile int32_t pattern;           /* FPA_* */
  volatile int32_t density;           /* 0..100: 50 the preset's hits, under it fewer, over it more, up to every step */
  volatile int32_t octaves;           /* 1..4: the held notes, then again an octave up, .. (a kit: 1) */
} fpp_mods_t;

/* ---- what the main loop sets (it alone writes these) --------------------------------------------------------- */
typedef struct {
  volatile int32_t mode;              /* FPM_* */
  volatile int32_t keys_part;         /* the part the keys play: 0 = the selected one, 1..4 */
  volatile int32_t key_press;         /* 1: a key's own pressure counts (the FM-1's keys feel it) */
  volatile int32_t octave;            /* the keys' octave, -2..2 */
  volatile int32_t mpe;               /* 0 AUTO (MIDI channel 1 = a keyboard, 2-16 = the pad), 1 every channel is the pad, 2 none is */
  volatile int32_t bend;              /* what a full pitch bend means: 0 AUTO (48, or what the pad says), 1..5 = 2 12 24 48 96 semitones */
  volatile int32_t slide_abs;         /* slide: 0 from where the finger landed, 1 from the middle of the pad */
  volatile int32_t grid;              /* FPG_FOLLOW, or FPG_SET + LY_* */
  volatile int32_t key, scale, grid_oct;   /* 0..11, 0..FPP_SCALES-1, -2..2 */
  volatile int32_t pad_link;          /* 1: a ROLI pad is linked and FINGERPAINT set it up (fpm_pad.c): every channel it
                                         sends on is a finger, and its grid is the one FINGERPAINT asked for */
  volatile int32_t pad_notes;         /* the 5 x 5 of a melodic part: 0 every note, the scale lit (as NOISE); 1 only the
                                         scale's notes (the pad's hide mode) */
  volatile int32_t slide_rel;         /* 1: the pad measures slide from where the finger landed (64 there) */
  fpp_mods_t md[FP_PARTS];            /* 1.6: each part's Smart Chords and arp */
} fpp_set_t;
extern fpp_set_t fpp_set;

/* ---- the panel, main loop -> player ----------------------------------------------------------------------------- */
enum { PE_KEY = 1,                    /* a = key 0..26 (0 = F3), b = velocity 1..127, 0 = let go */
       PE_KPRESS,                     /* a = key, b = how hard it is pressed, 0..127 */
       PE_BTN,                        /* a = PB_*, b = 1 pressed, 0 let go */
       PE_SELECT,                     /* a = the part to select, 0..3 */
       PE_LINK_LOST,                  /* the pad or the keyboard went away: let its notes go */
       PE_FX_USED,                    /* FX was held for something the main loop does itself (the dice): letting go is no tap */
       PE_SIDE,                       /* the pad's side button: the next part (as NOISE's next instrument) */
       PE_SUSTAIN,                    /* a = 1: notes ring on after the finger or the key lets go, 0: they all let go now */
       PE_SIDE_HOLD,                  /* 1.4, FINGERPAINT GRID on the pad: a = 1 the side button down (the pad's squares are the
                                         effects while it is held), 0 up (b = how long it was held, in 4 ms steps up to 255:
                                         a press under 0.3 s with no effect touched is the next part) */
       PE_FX_LOCK,                    /* 1.6: a = an effect 0..15, b = 1 it is locked on (it stays when its key is let go), 0 it lets go */
       PE_SECTION,                    /* 1.6: a = the loops' section, 0..3 (A to D): at once, or at the next bar line while they play */
       PE_FILL };                     /* 1.7: a fill to the next bar line, as FX + SEQ (one that is on: called off) */
#define FPP_SIDE_TAP 75               /* (PE_SIDE_HOLD's b: under 0.3 s, a tap. 1.6: b was ms in a byte, so a long hold could
                                         wrap round and count as a tap) */
enum { PB_FX,                         /* held: the keys work as in PAINT (white = effects, black = loops) */
       PB_PART1, PB_PART2, PB_PART3, PB_PART4,   /* select the part (FX held: mute it) */
       PB_REC,                        /* the selected part's loop button: record / play / a new layer; held a second = take a layer off (FX held: clear the part's field, or, when it has none, the part) */
       PB_PLAY,                       /* every loop from its top / stop (FX held, twice: clear them all) */
       PB_REDO,                       /* the layer taken off comes back */
       PB_COUNT };
void fpp_post(int ev, int a, int b);  /* the app's 1 kHz tick, or the main loop with the tick locked out */
#define FPP_KEYS 27

/* ---- for the screen (the player writes) ------------------------------------------------------------------------- */
enum { TM_STRIKE, TM_PRESS, TM_GLIDE, TM_SLIDE, TM_LIFT, TM_COUNT };
enum { SAY_NONE, SAY_MUTED, SAY_UNMUTED, SAY_MEMORY_FULL, SAY_8_LAYERS, SAY_NOTHING_OFF, SAY_TAKE_CANCELLED, SAY_LAYER_OFF,
       SAY_LAYER_BACK, SAY_NOTHING_BACK, SAY_PART_CLEARED, SAY_PART_EMPTY, SAY_CLEAR_ALL_ASK, SAY_ALL_CLEARED,
       SAY_LATCHED, SAY_LATCH_OFF, SAY_FX_OFF, SAY_FULL_CLOSED, SAY_GRID, SAY_GRID_SET, SAY_PLAY, SAY_STOP, SAY_NO_LOOPS,
       SAY_FIELD_CLEARED, SAY_SIDE, SAY_SUSTAIN, SAY_XY_LATCHED, SAY_XY_OFF, SAY_PHRASE, SAY_REC_BAR, SAY_SECTION, SAY_FILL, SAY_FIELD, SAY_COUNT };   /* (SAY_XY_*: arg = the zone;
                                         SAY_REC_BAR, 1.6: an arp plays, so a first loop's REC waits for the bar) */
typedef struct {
  volatile int32_t layout;            /* LY_*: the pad's grid as the picture shows it */
  volatile int32_t bend_st;           /* semitones a full bend means now */
  volatile int32_t say, say_arg;      /* SAY_*, and its part or effect */
  volatile uint32_t say_n;            /* counts the messages: a change is a new one */
  volatile uint32_t fx_latch;         /* effects latched (a double tap) */
  volatile int32_t fx_shift;          /* FX is held */
  volatile uint32_t midi_n, surf_n;   /* MIDI messages in, and those of them that came from the pad */
  volatile uint32_t mpe_seen;         /* bit c: a finger played on MIDI channel c + 1 */
  volatile int32_t shaping;           /* SHAPE: a finger is on the pad */
  volatile int32_t fingers;           /* fingers on the pad now */
  volatile float tm[TM_COUNT];        /* the last touch: strike, press, glide (semitones), slide, lift */
  volatile int32_t fx_layer;          /* 1.4: the pad's side button held: its squares are the effects */
  volatile int32_t sel;               /* the selected part */
  volatile uint32_t xy_latch;         /* 1.5, FX PAD: bit i = zone i is latched (stays on when the finger lifts) */
  volatile uint32_t side_taps;        /* 1.6: quick side-button presses that selected the next part, and */
  volatile int32_t side_from;         /*   the part selected before the last of them (a double tap goes back to it) */
  volatile uint32_t loops_held;       /* 1.6, LOOPS: bit sq = a finger on that square (0 = the bottom left one) */
  volatile int32_t phrase;            /* 1.6: PLAY's phrase plays (PLAY with no loops) */
  volatile int32_t ch_part, ch_root, ch_m;   /* 1.6: the last chord heard: its part, the note it is on, its notes */
  volatile uint32_t ch_ivs, ch_n;     /*   (from the root up, 5 bits each), and a count (a change is a new one) */
  volatile uint32_t arp_run, arp_n;   /* 1.6: a bit a part whose arp plays; the notes the arps have played */
  volatile int32_t rec_wait;          /* 1.6: a part (+1) whose first loop waits for the bar (REC in an arp's last beat) */
  volatile int32_t fx_edit;           /* 1.6: the effect held last by a key or a finger (KNOB 1 to 3 are its own settings,
                                         KNOB 4 its lock), -1: none is held */
} fpp_state_t;
extern fpp_state_t fpp_st;
void fpp_say_text(int code, int arg, const char **a, const char **b);   /* a message in two halves, for the screen */

/* ---- the block (audio interrupt) -------------------------------------------------------------------------------- */
void fpp_init(float sr);
void fpp_block(int frames);           /* first: the panel's events, the settings, the held buttons */
void fpp_midi(int status, int d1, int d2);   /* then every MIDI message that came in (status with its channel) */
void fpp_midi_pad(int status, int d1, int d2);   /* the same for a message from the linked pad: every channel a finger */
void fpp_mods(int frames);            /* (1.6) last, after every touch of the block: the strums' and the arps' notes in it */
void fpp_chord_name(int root, uint32_t ivs, int n, char *out);   /* (1.6) "Cm7", "Fmaj9#11" (out: 16 bytes) */
/* what the pad should show now (the main loop reads it for fpm_pad.c): its grid 1, 2, 4, 5 pads a side, hide mode, and
   the key and octave its lowest note comes from (a kit: 0 and 0, so that the 4 x 4 starts at its first drum, C1) */
void fpp_pad_wants(int32_t *grid, int32_t *hide, int32_t *key, int32_t *oct);

/* ---- the grid, for the picture (they only read) ------------------------------------------------------------------ */
int   fpp_grid_n(void);                                   /* pads a side: 5, 4, 2, 1 */
int   fpp_grid_note(int part, int col, int row);          /* the note a pad plays (row 0 = the bottom one) */
void  fpp_note_pos(int part, int note, float pitch, float *u, float *v);   /* where a sounding note sits, in pads */
int   fpp_in_scale(int note);
int   fpp_is_root(int note);
int   fpp_keys_part(void);                                /* the part the keys play now */
int   fpp_key_job(int key);                               /* what a key does when the keys are the loop pedal: JOB_* */
int   fpp_key_note(int key);                              /* the note a key plays now */
int   fpp_keys_are_jobs(void);
enum { JOB_PART = 0, JOB_MUTE = 4, JOB_UNDO = 8, JOB_REDO, JOB_PLAY, JOB_FX = 16 };

#endif
