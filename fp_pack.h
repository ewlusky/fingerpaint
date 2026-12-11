/* FINGERPAINT – packs: sounds read from a folder at run time (SDK 13 media), the way ROLI NOISE loaded its packs: each
 * sound with its own Lightpad colours, a kit pad by pad. The VIBE edition only. Nothing of a pack is ever built into the
 * firmware: it reads the folder the user gives it (the VIBE's card or a stick, the browser's or the plugin's folder).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * What it reads: a pack = a folder with a <name>.manifest (NOISE's own packs as they come out of their zips) or any
 * folder of .sfz files. In a NOISE pack a melodic sound is an .equatorpreset: its sampler module that is switched on
 * names a sample set, Equator/Samples/<set>/<set>.sfz (samples FLAC or WAV, 8-32 bits, any rate, mono or stereo – mixed
 * to mono); the preset also says what Strike, Press, Glide, Slide and Lift do (the engine's five dimensions are set
 * from it). A kit is a .Multisynth: one patch per pad, each naming a sample of the <kit>.Multisynth.resources folder
 * beside it (NNN name[-lovel-hivel].wav). Each sound has its .colours (NOISE's pad colours: 2 for a melodic sound, 16
 * for a 4 x 4 kit, 4 for a 2 x 2 kit). A sound with no samples (Equator's synth-only presets, kits of synth patches)
 * shows in the list but does not load. When a sound is bigger than its slot, the loader keeps one velocity layer,
 * shortens long samples (a fade at the cut), halves the rate and at last thins the zones, in that order.
 *
 * Everything here runs in the control flow (vibe_on_event / vibe_on_draw); the engine reads only fp_pk and the samples,
 * behind the handshake in fpm_engine.h. */
#ifndef FP_PACK_H
#define FP_PACK_H
#include <stdint.h>

#define PK_LIST     64                 /* entries of a folder shown at once */
#define PK_PRESETS  96                 /* sounds of a pack */
#define PK_NAME     40

enum { PKE_DIR, PKE_PACK, PKE_SFZ, PKE_UP };          /* a row of the browser: a folder, a pack (it has a manifest), a sound, ".." */
typedef struct { char name[PK_NAME]; int kind; } pk_entry;
enum { PKS_UNKNOWN = -1, PKS_SYNTH = 0, PKS_OK = 1, PKS_ELSEWHERE = 2 };   /* a sound: not looked at yet, no samples, loads, samples not in the pack */
typedef struct {
  char name[PK_NAME];
  int drums;                           /* a kit (16 or 4 colours, a pad a sound) */
  int ok;                              /* PKS_* */
  int ncol; uint32_t col[16];          /* NOISE's colours, 0xRRGGBB (a kit: pad 0 = top left) */
} pk_preset;

typedef struct {
  /* the browser */
  int ready;                           /* the host has media (SDK 13) */
  char where[64];                      /* the folder shown, for the screen ("" = the sources) */
  int n; pk_entry e[PK_LIST];
  /* the pack open */
  char pack[PK_NAME]; int np; pk_preset p[PK_PRESETS];
  /* a sound on its way in */
  int busy;                            /* 1 while a sound loads */
  int slot, preset;                    /* where to, what */
  float progress;                      /* 0..1 */
  char msg[64];                        /* the last thing worth saying ("LOADED", "NO SAMPLES FOUND" ...) */
  /* what each slot holds */
  int loaded[4]; char sname[4][PK_NAME]; int sdrums[4]; int sncol[4]; uint32_t scol[4][16];
  int ksize[4];                        /* a kit's own grid: 4 (4 x 4) or 2 (2 x 2, each sound a quarter of the pad); 0 melodic */
  uint32_t sqcol[4][16];               /* a kit: each square's colour, square 0 = bottom left (NOISE's list starts top left) */
  char fit[4][48];                     /* what the slot had to give up to fit ("" = nothing) */
  /* LIVE (1.5): a slot that holds a take from IN 1 */
  int live[4];                         /* 1: the slot's sound is a LIVE take */
  float lroot[4], lsecs[4];            /* its pitch (a MIDI note; 0 = none found) and length */
  int lloop[4];                        /* PL_CONT (one note, looped), PL_NONE, PL_ONESHOT (a short hit) */
  float lls[4], lle[4];                /* the loop's start and end, 0..1 of the take (lloop PL_CONT) */
  uint8_t lwave[4][112];               /* its outline for the screen: a peak a column, 0..255 */
  char lmsg[48]; uint32_t lmsg_seq;    /* what LIVE last had to say (the toast shows each once) */
  int lkind;                           /* IN 1 is a LINE, a MIC or a GUITAR (the VIBE's input stage; DATA on the LIVE tab) */
} pk_state;
extern pk_state pk;

void pk_init(float sample_rate);       /* vibe_on_init: asks the host for its sources, brings LIVE takes back */
void pk_tick(void);                    /* vibe_on_draw (and the media event): reads, decodes, steps the browser */
void pk_media_event(int id);           /* VIBE_EV_MEDIA */
void pk_enter(int row);                /* the browser: open a folder or a pack, or go up */
void pk_up(void);
int  pk_load(int slot, int preset);    /* a sound of the open pack into a slot (0..3): 1 = started, 0 = busy or nothing open */
int  pk_load_sfz(int slot, int row);   /* a plain .sfz of the folder shown */
uint32_t pk_gen(int slot);             /* changes when a slot's sound changes (the screen and the Lightpad redraw) */
int  pk_saved_slot(int slot);          /* the slot had a sound when FINGERPAINT last ran (it loads again once its card is there) */

/* LIVE (1.5): sing, whistle or play one note into IN 1 and the part plays it on every key and pad. The audio flow
 * listens and takes; the control flow finds the take's pitch and, where it holds one note, a loop of whole periods,
 * then puts it into the slot as a pack's sound goes in. A take is kept in the store (fingerpaint.live1-4). */
enum { LV_OFF, LV_LISTEN, LV_TAKE, LV_WORK };
#define LV_SECS 8                      /* the longest take */
void  pk_live_audio(const float *in, int frames);   /* vibe_on_audio, first: IN 1 (NULL while it is off) */
int   pk_live_toggle(int slot);        /* ENTER on the LIVE tab, the stage's LIVE: listen for a take into slot, stop it,
                                          or call it off; 1 = it did one of those */
int   pk_live_state(void);             /* LV_*: what LIVE is doing now */
int   pk_live_slot(void);              /* the slot it listens for */
float pk_live_level(void);             /* IN 1 now: a peak meter, 0..1 */
float pk_live_line(void);              /* the level a take begins at */
float pk_live_secs(void);              /* how long the take is so far */
int   pk_live_noinput(void);           /* it listens, and the host gives no IN 1 (the browser waits for its permission) */
void  pk_live_kind(int d);             /* LINE, MIC, GUITAR: one on or back */

#endif
