/* FINGERPAINT – what the control flow's two files share: main.c (parameters, MPE, the modes, the loop buttons) and
 * fp_view.c (the display, the FM-1's screen, the stage).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). */
#ifndef FP_UI_H
#define FP_UI_H
#include "fp_shared.h"
#include "vibe_dsp.h"
#include "vibe_gfx.h"

#define BG     0x0B0B14
#define PANEL  0x1A1A2A
#define PANEL2 0x2A2A44
#define LINE   0x3A3A58
#define TEXT   0xF4F2FF
#define DIM    0x8E8CAE
#define PINK   0xFF4FA3
#define CYAN   0x35D0FF
#define YELLOW 0xFFD23F
#define GREEN  0x5BE37A
#define RED    0xFF3B4E
#define ORANGE 0xFF9838
#define VIOLET 0xA98BFF
extern const uint32_t PCOL[FP_PARTS];                  /* a part's paint */
extern const uint32_t FXCOL[FP_FX];

enum { PG_PLAY, PG_SOUND, PG_TOUCH, PG_LOOP, PG_FX, PG_SETUP, PG_COUNT };
extern const char *const PAGE_NAME[PG_COUNT];
extern const uint32_t PAGE_COL[PG_COUNT];
enum { FS_PADS, FS_SOFT, FS_STAGE, FS_KEYS, FS_SURF, FS_PTR, FS_COUNT };   /* who holds a punch-in effect */
enum { TM_STRIKE, TM_PRESS, TM_GLIDE, TM_SLIDE, TM_LIFT };                  /* the last touch, for the TOUCH page */

extern vibe_param PARAMS[P_COUNT];
extern int page, help, shift, sel, mode_now, help_pg, help_pages;
extern char toast[48]; extern int toast_t;
extern uint32_t fx_latch;
extern float tm[5];
extern uint32_t mpe_seen;                              /* bit c: channel c + 1 sent a touch */
extern int bend_from_surface;                          /* the surface said its bend range itself (RPN 0) */
/* 1.3: the Lightpad, when the MIDI out reaches it (fpm_pad.c): FINGERPAINT sets it up and reads it back */
extern int pad_on;                                     /* a ROLI block answered our SysEx */
extern int sustain;                                    /* held notes ring on (CC 64, the stage's HOLD) */
void  sustain_set(int on);
int   pad_ok(void);                                    /* a Lightpad answered and FINGERPAINT set it up */
void  pad_text(char *b, int n);                        /* its state in a line, for SETUP */
void  play_pressed(void);                              /* PLAY (the button, SPACE, the DEMO buttons) */
int   demo_just(void);                                 /* 1.8.3: the demo was asked for less than 0.6 s ago: a double click's second */
int   demo_offer(void);                                /* 1.9: the next demo's number while it may be asked for, else 0 */
int   demo_playing(void);
int   demo_fresh(void);                                /* it ended less than 20 s ago */
const char *demo_name(int no);
void  demo_another(void);                              /* play it (SHIFT + PLAY, the stage's and the display's button) */
const char *tip_now(void);                             /* after a demo: what to try next, or 0 */

float pget(int i);
void  pset(int i, float v);
void  pturn(int i, float det, int fine);
void  param_changed(int i);
void  value_text(int i, char *b);
void  cat(char *d, const char *a, int n);
void  say(const char *s);
int   enc_param(int pg, int sh, int c);
const char *soft_cap(int k);
int   soft_on(int k);
int   fx_pick(void);
int   sound_of(int part);
int   surface_fx(void);                                /* SHAPE FX: the surface's pads are the effects */
int   is_shape(void);                                  /* SHAPE or SHAPE FX: the surface plays, the keys hold */
int   is_xy(void);                                     /* 1.8: FX PAD (and the pad's side button not held): the surface is
                                                          four XY effects, fp_xy[] (fpm_engine.h) */
extern uint32_t xy_latch;                              /* the FX PAD's zones that stay where a finger left them (bit z) */
int   xy_kind(int z);                                  /* what zone z is (XY_FILTER ...) */
void  xy_kind_step(int z, int d);                      /* the next or the one before */
int   keys_part(void);
const char *mode_name(void);
void  open_page(int p);
void  select_part(int t);
void  sound_step(int part, int d);
void  sound_set(int part, int s);
void  cycle_mode(void);
void  set_mode(int m);
void  part_button(int t, int down, int sh);            /* a part's loop button: tap = rec / play / new layer, held 1 s = undo */
void  fx_hold(int src, int i, int down);
void  fx_drop_all(void);                               /* every latched effect lets go */
const char *layer_name(int pg, int sh);                /* a page's knob row: "SOUND", "MOTION" ... */
int   part_key(int i);                                 /* a part parameter's TK_ index, or -1 */
int   paint_job(int k);                                /* PAINT: what key k (0 = C) does: 0-3 loop, 4-7 mute, 8 undo, 16+ an effect */

/* the playing surface on screen: a grid like the pad's (5 x 5, or its small 4 x 4), u = columns from the left,
   v = rows from the bottom, both in pads */
int   grid_n(void);                                    /* pads a side: 5 or 4 */
int   grid_base(int part);
int   grid_note(int part, int col, int row);
int   in_scale(int note);
int   is_root(int note);
void  note_pos(int part, int note, float pitch, float *u, float *v);
void  ptr_down(int p, float u, float v);               /* pointers 0-9: the stage's; 10: the display's */
void  ptr_move(int p, float u, float v);
void  ptr_up(int p);
void  ptr_wheel(float steps);
int   ptr_is_on(int p);

/* fp_view.c */
void view_init(float sample_rate);
void view_draw(uint16_t *fb);
int  packs_shown(void);                               /* the SOUND page shows its PACKS tab (DATA and ENTER are the list's) */
void packs_show(int on);
void packs_data(int k);
int  packs_enter(void);                               /* a load began: its slot, else -1 */
int  live_shown(void);                                /* the SOUND page shows its LIVE tab (1.5: DATA and ENTER are its own) */
void live_show(int on);
void live_pressed(void);                              /* ENTER on the LIVE tab, the stage's LIVE: a take from IN 1 (main.c) */
int  xy_shown(void);                                  /* 1.8: the FX page shows its FX PAD tab (K5 again, in FX PAD): the
                                                         encoders are the zones' effects */
void xy_show(int on);
void view_touch(int id, int x, int y);
void view_stage_event(const vibe_event *e);
/* 1.8.3: the first visit */
void heard_tick(void);                                /* notes that it has sounded (each event, each picture) */
int  first_visit(void);                               /* it has not, and PLAY plays the demo */
uint32_t br_now(void);                                /* milliseconds that also pass while a browser holds the sound back */

#endif
