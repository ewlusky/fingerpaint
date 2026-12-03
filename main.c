/* FINGERPAINT – an expressive synth and loop pedal for VIBE FM, made for an MPE surface (a pad you strike, press,
 * glide and slide on) beside a keyboard. Every touch shapes the sound and leaves a stroke of paint; the looper keeps the
 * touches themselves, so a layer plays back with every move in it.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * This file is the control flow's logic: the parameters, who is the surface and who the keyboard (MPE), the three
 * modes, the loop buttons and the punch-in effects. The pictures are in fp_view.c, the sound in fp_engine.c. */
#include "fp_ui.h"

VIBE_PARALLEL_AUDIO

static float SR;

/* ================================================================ parameters ===================================== */
vibe_param PARAMS[P_COUNT];
static const char *GROUPS[P_COUNT];
static char pid[P_COUNT][20], pname[P_COUNT][20];
static const char *const MODES[] = { "DUO", "PAINT", "SHAPE" };
static const char *const SURFS[] = { "EXPRESS", "FX" };
static const char *const KPARTS[] = { "SELECTED", "PART 1", "PART 2", "PART 3", "PART 4" };
static const char *const MPES[] = { "AUTO", "ALL", "OFF" };
static const char *const BENDS[] = { "2", "12", "24", "48", "96" };
static const int BEND_ST[5] = { 2, 12, 24, 48, 96 };
static const char *const SLIDES[] = { "RELATIVE", "ABSOLUTE" };
static const char *const AFTER[] = { "PLAY", "DUB" };
static const char *const LINKS[] = { "PICTURE", "KNOBS" };
static const char *const KEYN[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const char *const SCALES[10] = { "MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "MIXOLYD", "HARM MIN", "PENTA MAJ", "PENTA MIN", "BLUES", "CHROMATIC" };
static const uint8_t SC_N[10] = { 7, 7, 7, 7, 7, 7, 5, 5, 6, 12 };
static const uint8_t SC_IV[10][12] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 },
  { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 4, 7, 9 }, { 0, 3, 5, 7, 10 }, { 0, 3, 5, 6, 7, 10 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };
static const char *const ONOFF[] = { "OFF", "ON" };
static const char *const LAYS[] = { "IN KEY", "ALL NOTES" };
static const char *const PADGRIDS[] = { "5 x 5", "4 x 4", "2 x 2", "1 x 1" };
static const char *SOUNDN[FP_SOUNDS];
static const char *const PART_SOUND[FP_PARTS] = { "P1 · SOUND", "P2 · SOUND", "P3 · SOUND", "P4 · SOUND" };
static const char *const PART_TOUCH[FP_PARTS] = { "P1 · TOUCH", "P2 · TOUCH", "P3 · TOUCH", "P4 · TOUCH" };
static const int DEF_SOUND[FP_PARTS] = { 0, 4, 8, 17 };   /* GLASS KEYS, SUB PRESS, SAW HERO, KIT 808 */
const uint32_t PCOL[FP_PARTS] = { PINK, CYAN, YELLOW, GREEN };
const uint32_t FXCOL[FP_FX] = { CYAN, CYAN, CYAN, CYAN, ORANGE, ORANGE, ORANGE, ORANGE, PINK, PINK, PINK, PINK, VIOLET, VIOLET, VIOLET, VIOLET };
const char *const PAGE_NAME[PG_COUNT] = { "PLAY", "SOUND", "TOUCH", "LOOP", "FX", "SETUP" };
const uint32_t PAGE_COL[PG_COUNT] = { PINK, CYAN, YELLOW, GREEN, ORANGE, DIM };

void cat(char *d, const char *a, int n) { int k = 0; while (d[k]) k++; for (int i = 0; a[i] && k < n - 1; i++) d[k++] = a[i]; d[k] = 0; }
static void defp(int i, const char *id, const char *name, float mn, float mx, float df, const char *unit, int steps,
                 const char *const *choices, const char *group)
{
  int k = 0; for (; id[k] && k < 19; k++) pid[i][k] = id[k]; pid[i][k] = 0;
  k = 0; for (; name[k] && k < 19; k++) pname[i][k] = name[k]; pname[i][k] = 0;
  PARAMS[i].id = pid[i]; PARAMS[i].name = pname[i]; PARAMS[i].min = mn; PARAMS[i].max = mx; PARAMS[i].def = df;
  PARAMS[i].unit = unit; PARAMS[i].steps = steps; PARAMS[i].choices = choices; GROUPS[i] = group;
}

static void build_params(void)
{
  defp(P_MODE, "mode", "Mode", 0, MODE_COUNT - 1, MODE_DUO, "", MODE_COUNT, MODES, "SETUP · MODE");
  defp(P_SURFACE, "surface", "Surface", 0, 1, 0, "", 2, SURFS, "SETUP · MODE");
  defp(P_KEYSPART, "keys_part", "Keys play", 0, 4, 0, "", 5, KPARTS, "SETUP · MODE");
  defp(P_LINKPIC, "link_screen", "FM-1 screen", 0, 1, 0, "", 2, LINKS, "SETUP · MODE");
  defp(P_MPE, "mpe", "MPE", 0, 2, 0, "", 3, MPES, "SETUP · MPE");
  defp(P_BEND, "bend_range", "Bend range", 0, 4, 3, "", 5, BENDS, "SETUP · MPE");
  defp(P_SLIDEMODE, "slide_mode", "Slide", 0, 1, 0, "", 2, SLIDES, "SETUP · MPE");
  defp(P_KEY, "key", "Key", 0, 11, 0, "", 12, KEYN, "SETUP · GRID");
  defp(P_SCALE, "scale", "Scale", 0, 9, 7, "", 10, SCALES, "SETUP · GRID");
  defp(P_GRIDOCT, "grid_octave", "Grid octave", -2, 2, 0, "", 5, 0, "SETUP · GRID");
  defp(P_GRIDLAY, "grid_notes", "Grid notes", 0, 1, 0, "", 2, LAYS, "SETUP · GRID");
  defp(P_PADGRID, "pad_grid", "Pad grid", 0, 3, 0, "", 4, PADGRIDS, "SETUP · GRID");
  defp(P_FXPICK, "fx_pick", "FX", 0, FP_FX - 1, 1, "", FP_FX, FP_FX_NAME, "FX · PUNCH");
  defp(P_FXDEPTH, "fx_depth", "Depth", 0, 1, 0.5f, "", 0, 0, "FX · PUNCH");
  defp(P_ECHO, "echo", "Echo", 0, 1, 0.5f, "", 0, 0, "FX · SPACE");
  defp(P_REVERB, "reverb", "Reverb", 0, 1, 0.5f, "", 0, 0, "FX · SPACE");
  defp(P_DRIVE, "drive", "Drive", 0, 1, 0.15f, "", 0, 0, "FX · MASTER");
  defp(P_VOLUME, "volume", "Volume", 0, 1, 0.8f, "", 0, 0, "FX · MASTER");
  defp(P_AFTER, "after_rec", "After rec", 0, 1, 0, "", 2, AFTER, "LOOP · LOOPER");
  for (int t = 0; t < FP_PARTS; t++) {
    char a[20], nm[20];
    a[0] = 0; cat(a, "mix_", 20); a[4] = (char)('1' + t); a[5] = 0; cat(a, "_level", 20);
    nm[0] = 'P'; nm[1] = (char)('1' + t); nm[2] = 0; cat(nm, " Level", 20);
    defp(PM_LEVEL(t), a, nm, 0, 1, 0.8f, "", 0, 0, "LOOP · MIXER");
    a[5] = 0; cat(a, "_pan", 20); nm[2] = 0; cat(nm, " Pan", 20);
    defp(PM_PAN(t), a, nm, -1, 1, t == 2 ? 0.2f : t == 0 ? -0.1f : 0, "", 0, 0, "LOOP · MIXER");
    a[5] = 0; cat(a, "_mute", 20); nm[2] = 0; cat(nm, " Mute", 20);
    defp(PM_MUTE(t), a, nm, 0, 1, 0, "", 2, ONOFF, "LOOP · MIXER");
    static const char *const K[TK_COUNT] = { "sound", "tone", "attack", "release", "space", "press", "slide", "glide", "octave" };
    static const char *const N[TK_COUNT] = { "Sound", "Tone", "Attack", "Release", "Space", "Press", "Slide", "Glide", "Octave" };
    for (int k = 0; k < TK_COUNT; k++) {
      a[0] = 'p'; a[1] = (char)('1' + t); a[2] = '_'; a[3] = 0; cat(a, K[k], 20);
      nm[0] = 'P'; nm[1] = (char)('1' + t); nm[2] = ' '; nm[3] = 0; cat(nm, N[k], 20);
      const char *g = k >= TK_PRESS && k <= TK_GLIDE ? PART_TOUCH[t] : PART_SOUND[t];
      int i = PT(t, k);
      if (k == TK_SOUND) defp(i, a, nm, 0, FP_SOUNDS - 1, (float)DEF_SOUND[t], "", FP_SOUNDS, SOUNDN, g);
      else if (k == TK_OCT) defp(i, a, nm, -2, 2, 0, "", 5, 0, g);
      else defp(i, a, nm, 0, 1, k == TK_GLIDE ? 1.0f : 0.5f, "", 0, 0, g);
    }
  }
  defp(P_SELECT, "mix_select", "Part", 1, FP_PARTS, 1, "", FP_PARTS, 0, "LOOP · MIXER");
}

float pget(int i) { return vibe_param_get(i); }
void pset(int i, float v)
{
  const vibe_param *d = &PARAMS[i];
  v = vd_clamp(v, d->min, d->max);
  if (d->steps > 1) { float st = (d->max - d->min) / (d->steps - 1); v = d->min + (float)(int)((v - d->min) / st + 0.5f) * st; }
  vibe_param_set(i, v);
}
void pturn(int i, float det, int fine)
{
  const vibe_param *d = &PARAMS[i];
  if (d->steps > 1) { float st = (d->max - d->min) / (d->steps - 1); static float acc[P_COUNT]; acc[i] += det; int k = (int)acc[i]; if (k) { acc[i] -= k; pset(i, pget(i) + k * st); } return; }
  pset(i, pget(i) + det * (d->max - d->min) / (fine ? 400.0f : 100.0f));
}
static int pint(int i) { float v = pget(i); return (int)(v + (v < 0 ? -0.5f : 0.5f)); }

void value_text(int i, char *b)
{
  const vibe_param *d = &PARAMS[i];
  float v = pget(i);
  char t[16];
  b[0] = 0;
  if (d->steps > 1) {
    int k = (int)((v - d->min) / ((d->max - d->min) / (d->steps - 1)) + 0.5f);
    if (d->choices) { cat(b, d->choices[k], 24); return; }
    if (d->min < 0 && v > 0.5f) cat(b, "+", 24);
    cat(b, vg_itoa(pint(i), t), 24); return;
  }
  if (d->min < 0) { int pc = (int)(v * 100 + (v < 0 ? -0.5f : 0.5f)); if (!pc) { cat(b, "C", 24); return; } cat(b, pc < 0 ? "L" : "R", 24); cat(b, vg_itoa(pc < 0 ? -pc : pc, t), 24); return; }
  cat(b, vg_itoa((int)((v - d->min) / (d->max - d->min) * 100 + 0.5f), t), 24); cat(b, "%", 24);
}

/* ================================================================ the page, the part, the mode ==================== */
int page, help, shift, sel, mode_now;
char toast[48]; int toast_t;
void say(const char *s) { toast[0] = 0; cat(toast, s, 48); toast_t = 110; }
void open_page(int p) { page = p; help = 0; }
int sound_of(int part) { int s = pint(PT(part, TK_SOUND)); return s < 0 ? 0 : s >= FP_SOUNDS ? FP_SOUNDS - 1 : s; }
int surface_fx(void) { return pget(P_SURFACE) > 0.5f; }
int keys_part(void) { int k = pint(P_KEYSPART); return k >= 1 && k <= FP_PARTS ? k - 1 : sel; }
const char *mode_name(void) { return mode_now == MODE_SHAPE ? (surface_fx() ? "SHAPE FX" : "SHAPE") : MODES[mode_now]; }

void select_part(int t)
{
  if (t < 0) t = 0; if (t >= FP_PARTS) t = FP_PARTS - 1;
  if (t == sel) return;
  sel = t; fp_sel = t; vibe_param_set(P_SELECT, (float)(t + 1));
}
void sound_set(int part, int s) { pset(PT(part, TK_SOUND), (float)((s % FP_SOUNDS + FP_SOUNDS) % FP_SOUNDS)); }
void sound_step(int part, int d) { sound_set(part, sound_of(part) + d); }

/* the encoders 1-4 of each page: a parameter, -1 none (page, SHIFT, column) */
int enc_param(int pg, int sh, int c)
{
  int s = sel;
  switch (pg) {
  case PG_PLAY: { static const int K[2][4] = { { TK_TONE, TK_PRESS, TK_SLIDE, TK_SPACE }, { TK_GLIDE, TK_OCT, -2, -3 } }; int k = K[sh][c]; return k == -2 ? PM_LEVEL(s) : k == -3 ? PM_PAN(s) : PT(s, k); }
  case PG_SOUND: { static const int K[2][4] = { { TK_TONE, TK_ATTACK, TK_RELEASE, TK_SPACE }, { TK_OCT, -2, -3, -1 } }; int k = K[sh][c]; return k == -2 ? PM_LEVEL(s) : k == -3 ? PM_PAN(s) : k < 0 ? -1 : PT(s, k); }
  case PG_TOUCH: { if (sh) { static const int K[4] = { P_SLIDEMODE, P_KEY, P_SCALE, P_GRIDOCT }; return K[c]; } return c == 3 ? P_BEND : PT(s, TK_PRESS + c); }
  case PG_LOOP: return sh ? PM_PAN(c) : PM_LEVEL(c);
  case PG_FX: { static const int K[2][4] = { { P_FXPICK, P_FXDEPTH, P_ECHO, P_REVERB }, { P_DRIVE, P_VOLUME, P_AFTER, -1 } }; return K[sh][c]; }
  default: { static const int K[2][4] = { { P_MODE, P_SURFACE, P_KEYSPART, P_MPE }, { P_PADGRID, P_GRIDLAY, P_SCALE, P_LINKPIC } }; return K[sh][c]; }
  }
}

/* ================================================================ the punch-in effects (control side) ============ */
static uint32_t fx_src[FS_COUNT];                    /* held by: pads, F keys, the stage, PAINT's keys, the surface, a pointer */
uint32_t fx_latch;                                   /* latched (a double tap, DATA pushed) */
static void fx_publish(void) { uint32_t m = fx_latch; for (int i = 0; i < FS_COUNT; i++) m |= fx_src[i]; fp_fx_mask = m; }
int fx_pick(void) { int i = pint(P_FXPICK); return i < 0 ? 0 : i >= FP_FX ? FP_FX - 1 : i; }
/* a double tap on an effect latches it, like a pocket operator's held punch; again: it lets go */
static uint64_t fx_t_dn[FP_FX], fx_t_up[FP_FX];
static void fx_tap(int i, int down)
{
  uint64_t now = vibe_frames(), win = (uint64_t)(SR * 0.3f);
  if (down) {
    if (fx_t_up[i] && now - fx_t_up[i] < win && fx_t_up[i] - fx_t_dn[i] < win) {
      fx_latch ^= 1u << i; say((fx_latch >> i) & 1 ? "LATCHED - DOUBLE TAP TO DROP" : "LATCH OFF");
      fx_t_up[i] = 0;
    }
    fx_t_dn[i] = now;
  } else fx_t_up[i] = now;
}
void fx_hold(int src, int i, int down)
{
  if (i < 0 || i >= FP_FX || src < 0 || src >= FS_COUNT) return;
  if (down) fx_src[src] |= 1u << i; else fx_src[src] &= ~(1u << i);
  if (src != FS_SURF) fx_tap(i, down);
  fx_publish();
}

/* ================================================================ the loop buttons ============================== */
static void mute_toggle(int t) { int m = pget(PM_MUTE(t)) > 0.5f; vibe_param_set(PM_MUTE(t), m ? 0 : 1); say(m ? "UNMUTED" : "MUTED"); }
static void part_cycle(int t)
{
  if (fp_st.state[t] == PS_PLAY) {                   /* a new layer: is there room for one? */
    if (fp_st.events[t] >= FP_EVMAX - 64) { say("PART FULL: TAKE A LAYER OFF OR CLEAR"); return; }
    if (fp_st.takes[t] >= FP_TAKES) { say("8 LAYERS: TAKE ONE OFF FIRST"); return; }
  }
  if (pget(PM_MUTE(t)) > 0.5f) vibe_param_set(PM_MUTE(t), 0);
  fp_send(C_REC, t, 0, 0, 0, 0);
}
static void part_undo(int t)
{
  int st = fp_st.state[t];
  if (!fp_st.takes[t]) { say("NOTHING TO TAKE OFF"); return; }
  fp_send(C_UNDO, t, 0, 0, 0, 0);
  say(st == PS_REC || st == PS_DUB ? "TAKE CANCELLED" : "LAYER TAKEN OFF");
}
/* tap = record / play / a new layer; held a second = take the last layer off. A playing part waits for the key to
   come up before it starts a layer, so a hold never records one. */
typedef struct { int down, fired, defer; uint64_t t0; } holdk;
static holdk hold_part[FP_PARTS];
void part_button(int t, int down, int sh)
{
  if (t < 0 || t >= FP_PARTS) return;
  holdk *h = &hold_part[t];
  if (down) {
    if (sh) { mute_toggle(t); h->down = 0; return; }
    select_part(t);
    h->down = 1; h->fired = 0; h->t0 = vibe_frames();
    h->defer = fp_st.state[t] == PS_PLAY;
    if (!h->defer) part_cycle(t);
  } else if (h->down) {
    if (h->defer && !h->fired) part_cycle(t);
    h->down = 0;
  }
}
static void hold_tick(void)
{
  static uint8_t open[FP_PARTS];
  for (int t = 0; t < FP_PARTS; t++) {
    holdk *h = &hold_part[t];
    if (h->down && !h->fired && vibe_frames() - h->t0 >= (uint64_t)SR) { h->fired = 1; part_undo(t); }
    int o = fp_st.state[t] == PS_REC || fp_st.state[t] == PS_DUB;       /* a part that ran out of room closed its take itself */
    if (open[t] && !o && fp_st.events[t] >= FP_EVMAX - 64) say("PART FULL: ITS LOOP IS CLOSED");
    open[t] = (uint8_t)o;
  }
}

/* ================================================================ touches ======================================== */
/* A touch is one finger on the surface, one key or one pointer. The control flow gives each a slot and tells the audio
   flow when it begins, how it moves and when it ends (fp_send). */
enum { SRC_KEYB = 1, SRC_MPE, SRC_PTR };
typedef struct { uint8_t on, src, ch, note, part; uint32_t age; } ctouch;
static ctouch CT[FP_TOUCH];
static uint32_t ct_age;
float tm[5];
uint32_t mpe_seen;
int bend_from_surface;

static int ct_find(int src, int ch, int note)
{
  for (int i = 0; i < FP_TOUCH; i++) if (CT[i].on && CT[i].src == src && CT[i].ch == ch && CT[i].note == note) return i;
  return -1;
}
static void touch_off(int s, float lift)
{
  if (s < 0 || !CT[s].on) return;
  CT[s].on = 0;
  fp_send(C_OFF, s, 0, 0, lift, 0);
}
static int touch_on(int src, int ch, int key, int note, int part, float vel, int autop)   /* key: who it is; note: what it plays */
{
  int s = ct_find(src, ch, key);
  if (s < 0) {
    for (int i = 0; i < FP_TOUCH && s < 0; i++) if (!CT[i].on) s = i;
    if (s < 0) { uint32_t old = 0xFFFFFFFFu; for (int i = 0; i < FP_TOUCH; i++) if (CT[i].age < old) { old = CT[i].age; s = i; } }
  }
  ctouch *t = &CT[s];
  t->on = 1; t->src = (uint8_t)src; t->ch = (uint8_t)ch; t->note = (uint8_t)key; t->part = (uint8_t)part; t->age = ++ct_age;
  fp_send(C_ON, s, part, note < 0 ? 0 : note > 127 ? 127 : note, vel < 0.01f ? 0.01f : vel > 1 ? 1 : vel, autop ? ON_AUTO : 0);
  return s;
}

/* ---- the keyboard ------------------------------------------------------------------------------------------------ */
/* PAINT: the keys are the loop pedal and the effects. From any C: C D E F = the four loop buttons, C# D# F# G# = their
   mutes, G = undo, and the sixteen keys from A up = the punch-in effects. */
int paint_job(int k)
{
  static const int8_t LOW[9] = { 0, 4, 1, 5, 2, 3, 6, 8, 7 };
  if (k < 0) k = 0; if (k > 24) k = 24;
  return k < 9 ? LOW[k] : 16 + (k - 9);
}
static uint8_t pk_held[128];
static void paint_key(int note, int down)
{
  if (!down) {
    int f = pk_held[note]; pk_held[note] = 0;
    if (!f) return;
    f--;
    if (f < 4) part_button(f, 0, 0); else if (f >= 16) fx_hold(FS_KEYS, f - 16, 0);
    return;
  }
  int f = paint_job(note >= 48 && note <= 72 ? note - 48 : note < 48 ? note % 12 : 12 + note % 12);
  pk_held[note] = (uint8_t)(f + 1);
  if (f < 4) part_button(f, 1, 0);
  else if (f < 8) mute_toggle(f - 4);
  else if (f == 8) part_undo(sel);
  else fx_hold(FS_KEYS, f - 16, 1);
}
static void keyb_note(int ch, int note, int down, float vel, int src)
{
  int host = src == VIBE_NOTE_HOST;
  if (!down) {
    if (pk_held[note]) { paint_key(note, 0); return; }
    touch_off(ct_find(SRC_KEYB, ch, note), 0.5f);
    return;
  }
  if (mode_now == MODE_PAINT && !host) { paint_key(note, 1); return; }   /* (a DAW's notes always play) */
  int kp = keys_part();
  int play = src == VIBE_NOTE_KEYS && fp_sound_is_drums(sound_of(kp)) ? note - 12 * vibe_keys_octave_get() : note;   /* a kit: the lowest C is its first drum */
  touch_on(SRC_KEYB, ch, note, play, kp, vel, 1);
}

/* ---- the surface (MPE: a channel a finger) ---------------------------------------------------------------------- */
typedef struct { float bend, press; int cc74, origin; uint8_t fb, fp, fs, rpn_m, rpn_l; int nheld; float ph[8]; uint64_t pt[8]; int pn; } mchan;
static mchan MC[16];
static uint8_t sfx_note[16][128];                    /* SHAPE FX: the effect a held pad punches (+1) */
static int xp_ch = -1, xp_part;                      /* SHAPE EXPRESS: the channel whose finger shapes the keys' notes */
static float bend_range(void) { int i = pint(P_BEND); return (float)BEND_ST[i < 0 ? 0 : i > 4 ? 4 : i]; }
static int surf_pad(int note);
static void grid_follow(int note, int cc);
/* (RELATIVE: a pad of the surface is about 25 steps of its slide controller high; a little more than one is all the way) */
static float slide_of(const mchan *m)
{
  float s = pget(P_SLIDEMODE) > 0.5f ? (float)(m->cc74 - 64) / 63.0f : m->origin < 0 ? 0.0f : (float)(m->cc74 - m->origin) / 36.0f;
  return s > 1 ? 1 : s < -1 ? -1 : s;
}
static void surf_note(int ch, int note, int down, float vel)
{
  mchan *m = &MC[ch];
  if (down) {
    mpe_seen |= 1u << ch;
    grid_follow(note, m->fs ? m->cc74 : -1);
    m->nheld++;
    m->origin = m->fs ? m->cc74 : -1;
    tm[TM_STRIKE] = vel; tm[TM_PRESS] = m->fp ? m->press : 0; tm[TM_GLIDE] = m->fb ? m->bend : 0; tm[TM_SLIDE] = slide_of(m);
    if (mode_now == MODE_SHAPE) {
      if (surface_fx()) {
        int i = surf_pad(note) % FP_FX;                  /* the pad's squares, from the bottom left: the effects in their order */
        sfx_note[ch][note] = (uint8_t)(i + 1); fx_hold(FS_SURF, i, 1);
        fp_fx_live = 0.15f + 0.85f * (m->fp ? m->press : vel);
      } else {
        if (xp_ch >= 0 && xp_ch != ch) fp_send(C_GLOBAL, xp_part, 3, 0, 0, 0);
        xp_ch = ch; xp_part = keys_part();
        fp_send(C_GLOBAL, xp_part, 1, 0, m->fp ? m->press : 0.3f, 0);
        if (m->fb) fp_send(C_GLOBAL, xp_part, 0, 0, m->bend, 0);
      }
      return;
    }
    int play = fp_sound_is_drums(sound_of(sel)) ? 36 + surf_pad(note) : note;   /* a kit: the pad's corner is its first drum */
    int s = touch_on(SRC_MPE, ch, note, play, sel, vel, 0);
    if (m->fb) fp_send(C_BEND, s, 0, 0, m->bend, 0);
    if (m->fp) fp_send(C_PRESS, s, 0, 0, m->press, 0);
    if (m->fs) fp_send(C_SLIDE, s, 0, 0, slide_of(m), 0);
    return;
  }
  /* LIFT: a note's end comes without its speed here, so it is read from the pressure: how hard the finger still
     pressed a moment (60 ms) before it left. A finger that leaves slowly has let go by then. */
  float lift = vel > 0.001f ? vel : 0.5f;
  if (vel <= 0.001f && m->pn > 0) {
    uint64_t now = vibe_frames(), back = (uint64_t)(SR * 0.06f);
    float ref = -1;
    for (int k = 0; k < 8 && k < m->pn; k++) { int i = (m->pn - 1 - k) & 7; ref = m->ph[i]; if (now - m->pt[i] >= back) break; }
    if (ref >= 0) lift = vd_clamp(0.2f + 1.5f * ref, 0.0f, 1.0f);
  }
  tm[TM_LIFT] = lift; tm[TM_PRESS] = 0;
  if (sfx_note[ch][note]) {
    fx_hold(FS_SURF, sfx_note[ch][note] - 1, 0); sfx_note[ch][note] = 0;
    if (!fx_src[FS_SURF]) fp_fx_live = -1.0f;
  }
  if (ch == xp_ch) { fp_send(C_GLOBAL, xp_part, 3, 0, 0, 0); xp_ch = -1; }
  touch_off(ct_find(SRC_MPE, ch, note), lift);
  if (m->nheld > 0) m->nheld--;
  if (!m->nheld) { m->fb = m->fp = m->fs = 0; m->bend = 0; m->press = 0; m->pn = 0; }   /* what the channel said belongs to that finger only */
}
static void surf_expr(int ch, int k, float v)        /* k: 0 glide (semitones), 1 press 0..1, 2 slide -1..1 */
{
  if (MC[ch].nheld > 0) tm[k == 0 ? TM_GLIDE : k == 1 ? TM_PRESS : TM_SLIDE] = v;
  if (mode_now == MODE_SHAPE) {
    if (surface_fx()) { if (k == 1 && fx_src[FS_SURF]) fp_fx_live = 0.15f + 0.85f * v; }
    else if (ch == xp_ch) fp_send(C_GLOBAL, xp_part, k, 0, v, 0);
    return;
  }
  for (int s = 0; s < FP_TOUCH; s++) if (CT[s].on && CT[s].src == SRC_MPE && CT[s].ch == ch) fp_send(C_BEND + k, s, 0, 0, v, 0);
}

/* nothing may hang when the mode changes or a controller says "all notes off" */
typedef struct { uint8_t on, kind, fx, part, drums; int slot, note, deg; float u0, v0, press, add; uint64_t t0; } ptr_t;
static ptr_t PTR[11];
static int grid_user;
static void release_all(int hard)
{
  fp_send(C_PANIC, hard, 0, 0, 0, 0);
  for (int i = 0; i < FP_TOUCH; i++) CT[i].on = 0;
  for (int c = 0; c < 16; c++) { MC[c].nheld = 0; MC[c].pn = 0; MC[c].fb = MC[c].fp = MC[c].fs = 0; for (int n = 0; n < 128; n++) sfx_note[c][n] = 0; }
  for (int n = 0; n < 128; n++) pk_held[n] = 0;
  for (int i = 0; i < 11; i++) PTR[i].on = 0;
  for (int t = 0; t < FP_PARTS; t++) hold_part[t].down = 0;
  fx_src[FS_KEYS] = fx_src[FS_SURF] = fx_src[FS_PTR] = 0;
  if (hard) { fx_latch = 0; for (int i = 0; i < FS_COUNT; i++) fx_src[i] = 0; }
  fp_fx_live = -1.0f; xp_ch = -1;
  fx_publish();
}

void set_mode(int m, int surf)
{
  release_all(0);
  pset(P_MODE, (float)m); pset(P_SURFACE, (float)surf);
  mode_now = pint(P_MODE);
  say(mode_now == MODE_DUO ? "DUO: PAD AND KEYS BOTH PLAY" : mode_now == MODE_PAINT ? "PAINT: PAD PLAYS, KEYS LOOP + PUNCH"
      : surface_fx() ? "SHAPE FX: KEYS PLAY, PAD PUNCHES" : "SHAPE: KEYS PLAY, PAD BENDS THEM");
}
void cycle_mode(void)                                /* DUO -> PAINT -> SHAPE -> SHAPE FX -> DUO */
{
  if (mode_now == MODE_DUO) set_mode(MODE_PAINT, 0);
  else if (mode_now == MODE_PAINT) set_mode(MODE_SHAPE, 0);
  else if (!surface_fx()) set_mode(MODE_SHAPE, 1);
  else set_mode(MODE_DUO, 0);
}
void param_changed(int i)
{
  if (i == P_MODE || i == P_SURFACE) { release_all(0); mode_now = pint(P_MODE); }
  if (i == P_KEY || i == P_SCALE) vibe_scale_set(pint(P_KEY), pint(P_SCALE), 0);
  if (i == P_GRIDLAY || i == P_PADGRID) grid_user = 1;   /* set by hand: it no longer follows the pad */
  if (i == P_BEND) bend_from_surface = 0;
  if (i == P_SELECT) { int t = pint(P_SELECT) - 1; if (t >= 0 && t < FP_PARTS) { sel = t; fp_sel = t; } }
}

/* ---- MIDI that is not a note ------------------------------------------------------------------------------------ */
static int mpe_mode(void) { return pint(P_MPE); }
static int is_surface(int ch, int src)
{
  if (src == VIBE_NOTE_KEYS || src == VIBE_NOTE_PADS) return 0;
  int m = mpe_mode();
  return m == 1 ? 1 : m == 2 ? 0 : ch >= 1;
}
/* A host without a profile for the controller turns notes 36-51 on MIDI channel 10 into pads. For an MPE surface
   channel 10 is a finger like any other: a pad that comes right with channel 10's glide / press / slide is that
   finger's note, and plays as one. */
static uint64_t ch10_t, pad_t[16];
static uint8_t pad_note[16], pad_fx[16];
static float pad_vel[16];
static void pad_rescue(void)
{
  uint64_t now = vibe_frames();
  for (int p = 0; p < 16; p++) if (pad_fx[p] && now - pad_t[p] < (uint64_t)(SR * 0.06f)) {
    fx_hold(FS_PADS, p, 0); pad_fx[p] = 0; fx_t_dn[p] = fx_t_up[p] = 0;
    pad_note[p] = 1; surf_note(9, 36 + p, 1, pad_vel[p]);
  }
}
static void midi_in(int st, int ch, int d1, int d2)
{
  mchan *m = &MC[ch];
  if (st == 0xB0) {
    if (d1 == 120 || d1 == 123) { release_all(1); return; }
    if (d1 == 101) { m->rpn_m = (uint8_t)d2; return; }
    if (d1 == 100) { m->rpn_l = (uint8_t)d2; return; }
    if (d1 == 6 && m->rpn_m == 0 && m->rpn_l == 0 && ch >= 1) {             /* the surface says how far its glide reaches */
      for (int i = 0; i < 5; i++) if (BEND_ST[i] == d2 && pint(P_BEND) != i) { pset(P_BEND, (float)i); bend_from_surface = 1; }
      return;
    }
  }
  if (!is_surface(ch, VIBE_NOTE_MIDI)) {             /* a keyboard's wheels: for every note the keys play */
    int kp = keys_part();
    if (st == 0xE0) fp_send(C_GLOBAL, kp, 0, 0, (float)((d1 | (d2 << 7)) - 8192) / 8192.0f * 2.0f, 0);
    else if (st == 0xB0 && d1 == 1) fp_send(C_GLOBAL, kp, 2, 0, (float)d2 / 127.0f, 0);
    else if (st == 0xD0) fp_send(C_GLOBAL, kp, 1, 0, 0.72f + 0.28f * (float)d1 / 127.0f, 0);
    return;
  }
  int expr = st == 0xE0 || st == 0xD0 || (st == 0xB0 && d1 == 74);
  if (ch == 9 && expr) { ch10_t = vibe_frames() + 1; pad_rescue(); }
  if (st == 0xE0) { m->bend = (float)((d1 | (d2 << 7)) - 8192) / 8192.0f * bend_range(); m->fb = 1; surf_expr(ch, 0, m->bend); }
  else if (st == 0xD0) { m->press = (float)d1 / 127.0f; m->fp = 1; m->ph[m->pn & 7] = m->press; m->pt[m->pn & 7] = vibe_frames(); m->pn++; surf_expr(ch, 1, m->press); }
  else if (st == 0xA0) { int s = ct_find(SRC_MPE, ch, d1); if (s >= 0) fp_send(C_PRESS, s, 0, 0, (float)d2 / 127.0f, 0); }
  else if (st == 0xB0 && d1 == 74) {
    m->cc74 = d2; m->fs = 1;
    if (m->nheld > 0 && m->origin < 0) m->origin = d2;
    surf_expr(ch, 2, slide_of(m));
  }
}

/* ================================================================ the surface on screen ========================== */
/* A grid like the pad's own. 5 x 5: from the key's C3 up, five pads a row; IN KEY every pad is the next note of the
   scale (with a five-note scale a row is an octave), ALL NOTES every pad is the next semitone and the scale is lit, as
   the pad comes. 4 x 4, 2 x 2, 1 x 1: the pad's small grids, every note from C2 (36) – sixteen drum pads, four big
   ones, one. Gliding from pad to pad lands on the pads' notes. A kit starts at its first drum in the bottom left corner. */
static int sc_id(void) { int sc = pint(P_SCALE); return sc < 0 || sc > 9 ? 9 : sc; }
int grid_n(void) { static const int G[4] = { 5, 4, 2, 1 }; int i = pint(P_PADGRID); return G[i < 0 ? 0 : i > 3 ? 3 : i]; }
static int lay_id(void) { return grid_n() < 5 || pget(P_GRIDLAY) > 0.5f ? 9 : sc_id(); }   /* the scale the pads are laid out in */
static int big_base(void) { return 48 + 12 * pint(P_GRIDOCT) + pint(P_KEY); }
static int key_base(void) { return grid_n() < 5 ? 36 : big_base(); }
static float deg_to_pitch(float d)                   /* a place on the grid, in pads from the bottom left one -> a pitch */
{
  int sc = lay_id(), N = SC_N[sc], D = (int)d;
  if ((float)D > d) D--;
  float fr = d - (float)D;
  int o = D / N, i = D % N; if (i < 0) { i += N; o--; }
  int a = SC_IV[sc][i], b = i + 1 < N ? SC_IV[sc][i + 1] : 12;
  return (float)(key_base() + 12 * o + a) + fr * (float)(b - a);
}
static float pitch_to_deg(float p)
{
  int sc = lay_id(), N = SC_N[sc];
  float r = p - (float)key_base();
  int o = (int)(r / 12.0f); if ((float)o * 12.0f > r) o--;
  r -= 12.0f * (float)o;
  int i = N - 1; while (i > 0 && (float)SC_IV[sc][i] > r) i--;
  int a = SC_IV[sc][i], b = i + 1 < N ? SC_IV[sc][i + 1] : 12;
  return (float)(o * N + i) + (r - (float)a) / (float)(b - a);
}
int in_scale(int note)
{
  int sc = sc_id(), r = ((note - pint(P_KEY)) % 12 + 12) % 12;
  for (int i = 0; i < SC_N[sc]; i++) if (SC_IV[sc][i] == r) return 1;
  return 0;
}
int is_root(int note) { return ((note - pint(P_KEY)) % 12 + 12) % 12 == 0; }
int grid_base(int part) { return fp_sound_is_drums(sound_of(part)) ? 36 : key_base(); }
int grid_note(int part, int col, int row)
{
  int g = grid_n();
  int n = fp_sound_is_drums(sound_of(part)) ? 36 + col + row * g : (int)(deg_to_pitch((float)(col + row * g)) + 0.5f);
  return n < 0 ? 0 : n > 127 ? 127 : n;
}
void note_pos(int part, int note, float pitch, float *u, float *v)   /* where a sounding note sits on the grid, and where its glide took it */
{
  int g = grid_n();
  if (fp_sound_is_drums(sound_of(part))) {
    int rel = note - 36, n = g * g < 16 ? g * g : 16;
    if (rel < 0 || rel >= g * g) rel = (rel % n + n) % n;
    *u = (float)(rel % g) + 0.5f + pitch - (float)note; *v = (float)(rel / g) + 0.5f;
    return;
  }
  float oct = 12.0f * (float)pint(PT(part, TK_OCT)) + (float)fp_sound_oct(sound_of(part));
  float dn = pitch_to_deg((float)note - oct), dp = pitch_to_deg(pitch - oct);
  int N = SC_N[lay_id()], D = (int)(dn + 0.5f); if ((float)D > dn + 0.5f) D--;
  float x = dp - (float)D;
  while (D < 0) D += N;
  while (D >= g * g) D -= N;
  if (D < 0) D = 0;
  *u = (float)(D % g) + 0.5f + x; *v = (float)(D / g) + 0.5f;
}
static int surf_pad(int note)                        /* which of the surface's pads plays this note (0 = the bottom left one) */
{
  float d = pitch_to_deg((float)note);
  int i = (int)(d + (d < 0 ? -0.5f : 0.5f)), g = grid_n();
  if (i < 0 || i >= g * g) i = ((note - 36) % 16 + 16) % 16;
  return i;
}
/* The picture follows the pad. A note that the grid on screen cannot play changes it at once: the small grids are
   notes from 36, the big one starts at 48, and a note outside the scale says the pad shows every note. The pad also
   says where the finger landed: its slide controller comes just before the note and is the height on the whole
   surface (127 at the top edge). A row and a note together tell the layouts apart: two touches in a row that do not
   fit the picture and agree on another layout, and the picture changes. A grid set by hand (SETUP) stays as it is. */
enum { LY_KEY, LY_ALL, LY_4, LY_2, LY_1, LY_N };     /* 5 x 5 IN KEY, 5 x 5 ALL NOTES, 4 x 4, 2 x 2, 1 x 1 */
static int key_index(int note)                       /* the 5 x 5 IN KEY: the pad that plays this note, or -1 */
{
  int sc = sc_id(), N = SC_N[sc], r = note - big_base();
  int o = r >= 0 ? r / 12 : -((11 - r) / 12);
  r -= 12 * o;
  for (int i = 0; i < N; i++) if (SC_IV[sc][i] == r) return o * N + i;
  return -1;
}
/* can layout k play this note (1), and did the finger land in that pad's row (2)? cc < 0: where it landed is not known */
static int lay_fit(int k, int note, int cc)
{
  static const int G[LY_N] = { 5, 5, 4, 2, 1 };
  int g = G[k], idx = k == LY_KEY ? key_index(note) : k == LY_ALL ? note - big_base() : note - 36;
  if (idx < 0 || idx >= g * g) return 0;
  if (cc < 0) return 3;
  float r = (float)cc / 127.0f * (float)g - (float)(idx / g);
  return r > -0.12f && r < 1.12f ? 3 : 1;
}
static void grid_follow(int note, int cc)            /* cc: the slide value the touch began with, or -1 */
{
  static int n_miss, mask, osc, was = -1; static uint64_t flip_t;
  if (grid_user) return;
  if (cc == 0 || cc == 64) cc = -1;                  /* (a slide that starts there on every touch says nothing) */
  int g = grid_n(), lay = pget(P_GRIDLAY) > 0.5f, cur = g == 5 ? lay : g == 4 ? LY_4 : g == 2 ? LY_2 : LY_1, to = -1;
  int ord[LY_N] = { cur < LY_4 ? !cur : LY_4, cur < LY_4 ? LY_4 : cur == LY_2 ? LY_4 : LY_2, cur < LY_4 ? LY_2 : cur == LY_1 ? LY_4 : LY_1, cur < LY_4 ? LY_1 : lay, cur < LY_4 ? cur : !lay };
  int fit[LY_N], fc = lay_fit(cur, note, cc);
  for (int k = 0; k < LY_N; k++) fit[k] = lay_fit(k, note, cc);
  if (!fc) {                                         /* not a note of this grid: the best of the others, now */
    for (int i = 0; i < LY_N && to < 0; i++) if (ord[i] != cur && fit[ord[i]] == 3) to = ord[i];
    for (int i = 0; i < LY_N && to < 0; i++) if (ord[i] != cur && fit[ord[i]]) to = ord[i];
    if (to < 0 && note > 51 && g != 5) to = lay;
    n_miss = 0;
  } else if (cc >= 0) {
    if (fc == 3) n_miss = 0;
    else {
      int m = 0;
      for (int k = 0; k < LY_N; k++) if (k != cur && fit[k] == 3) m |= 1 << k;
      if (n_miss && (mask & m)) mask &= m; else { mask = m; n_miss = 0; }
      if (m) n_miss++;
      if (n_miss >= 2) { for (int i = 0; i < LY_N && to < 0; i++) if (mask & (1 << ord[i])) to = ord[i]; n_miss = 0; }
    }
  }
  if (to < 0 || to == cur) return;
  uint64_t now = vibe_frames();
  osc = to == was && flip_t && now - flip_t < (uint64_t)(SR * 5.0f) ? osc + 1 : 0;      /* back and forth: a surface laid out some other way */
  was = cur; flip_t = now ? now : 1;
  if (osc >= 2) { grid_user = 1; pset(P_PADGRID, 0); say("GRID: SET IT ON SETUP (SHIFT)"); return; }
  pset(P_PADGRID, to == LY_4 ? 1.0f : to == LY_2 ? 2.0f : to == LY_1 ? 3.0f : 0.0f);
  if (to < LY_4) pset(P_GRIDLAY, (float)to);
  say(to == LY_4 ? "4 x 4 GRID, AS THE PAD PLAYS" : to == LY_2 ? "2 x 2 GRID, AS THE PAD PLAYS" : to == LY_1 ? "ONE BIG PAD, AS THE PAD PLAYS"
      : to == LY_ALL ? "5 x 5, ALL NOTES, AS THE PAD PLAYS" : "5 x 5, IN KEY, AS THE PAD PLAYS");
}

enum { PK_NOTE = 1, PK_XP, PK_FX };
int ptr_is_on(int p) { return p >= 0 && p < 11 && PTR[p].on; }
void ptr_down(int p, float u, float v)
{
  if (p < 0 || p > 10) return;
  ptr_t *q = &PTR[p];
  if (q->on) ptr_up(p);
  int g = grid_n(), col = (int)u, row = (int)v;
  if (col < 0) col = 0; if (col > g - 1) col = g - 1; if (row < 0) row = 0; if (row > g - 1) row = g - 1;
  q->u0 = u; q->v0 = v; q->t0 = vibe_frames(); q->add = 0; q->on = 1;
  if (mode_now == MODE_SHAPE) {
    if (surface_fx()) { q->kind = PK_FX; q->fx = (uint8_t)((col + row * g) % FP_FX); fx_hold(FS_PTR, q->fx, 1); }
    else { q->kind = PK_XP; q->part = (uint8_t)keys_part(); q->press = 0.72f; fp_send(C_GLOBAL, q->part, 1, 0, q->press, 0); tm[TM_PRESS] = q->press; tm[TM_GLIDE] = 0; tm[TM_SLIDE] = 0; }
    return;
  }
  float fy = v - (float)row; if (fy < 0) fy = 0; if (fy > 1) fy = 1;
  q->kind = PK_NOTE; q->part = (uint8_t)sel; q->drums = (uint8_t)fp_sound_is_drums(sound_of(sel));
  q->press = q->drums ? 0.3f : 0.35f;
  float vel = 0.5f + 0.45f * fy;                       /* higher on the pad = harder */
  q->deg = col + row * g; q->note = grid_note(sel, col, row);
  q->slot = touch_on(SRC_PTR, p, q->note, q->note, sel, vel, 0);
  fp_send(C_PRESS, q->slot, 0, 0, q->press, 0);
  tm[TM_STRIKE] = vel; tm[TM_PRESS] = q->press; tm[TM_GLIDE] = 0; tm[TM_SLIDE] = 0;
}
void ptr_move(int p, float u, float v)
{
  if (!ptr_is_on(p)) return;
  ptr_t *q = &PTR[p];
  float gl = u - q->u0, sl = v - q->v0;
  if (q->kind == PK_NOTE) {
    if (!q->drums) gl = deg_to_pitch((float)q->deg + gl) - (float)q->note;   /* from pad to pad: the scale's notes */
    sl = sl > 1 ? 1 : sl < -1 ? -1 : sl;
    fp_send(C_BEND, q->slot, 0, 0, gl, 0); fp_send(C_SLIDE, q->slot, 0, 0, sl, 0);
    tm[TM_GLIDE] = gl; tm[TM_SLIDE] = sl;
  } else if (q->kind == PK_XP) {
    sl *= 0.5f; sl = sl > 1 ? 1 : sl < -1 ? -1 : sl;
    fp_send(C_GLOBAL, q->part, 0, 0, gl, 0); fp_send(C_GLOBAL, q->part, 2, 0, sl, 0);
    tm[TM_GLIDE] = gl; tm[TM_SLIDE] = sl;
  }
}
void ptr_up(int p)
{
  if (!ptr_is_on(p)) return;
  ptr_t *q = &PTR[p];
  q->on = 0;
  if (q->kind == PK_NOTE) { touch_off(q->slot, 0.5f); tm[TM_LIFT] = 0.5f; tm[TM_PRESS] = 0; }
  else if (q->kind == PK_XP) { fp_send(C_GLOBAL, q->part, 3, 0, 0, 0); tm[TM_PRESS] = 0; }
  else fx_hold(FS_PTR, q->fx, 0);
}
void ptr_wheel(float steps)                          /* the mouse wheel: how hard the held pointer presses; else the effects' depth */
{
  int any = 0;
  for (int i = 0; i < 11; i++) if (PTR[i].on && PTR[i].kind != PK_FX) { PTR[i].add = vd_clamp(PTR[i].add + steps * 0.08f, -0.7f, 0.7f); any = 1; }
  if (!any) pset(P_FXDEPTH, pget(P_FXDEPTH) + steps * 0.05f);
}
/* a pointer has no pressure of its own: held, it leans in slowly (a kit only rolls when the wheel says so) */
static void ptr_tick(void)
{
  for (int i = 0; i < 11; i++) {
    ptr_t *q = &PTR[i];
    if (!q->on || q->kind == PK_FX) continue;
    float t = (float)(vibe_frames() - q->t0) / SR, pr;
    if (q->kind == PK_NOTE) pr = (q->drums ? 0.3f : 0.35f + 0.45f * (t > 0.6f ? 1.0f : t / 0.6f)) + q->add;
    else pr = 0.72f + 0.28f * (t > 1 ? 1.0f : t) + q->add;
    pr = vd_clamp(pr, 0.0f, 1.0f);
    if (vd_absf(pr - q->press) < 0.01f) continue;
    q->press = pr;
    if (q->kind == PK_NOTE) { fp_send(C_PRESS, q->slot, 0, 0, pr, 0); tm[TM_PRESS] = pr; }
    else { fp_send(C_GLOBAL, q->part, 1, 0, pr, 0); tm[TM_PRESS] = pr; }
  }
}

/* ================================================================ saving ========================================== */
static void save_state(void)
{
  static float v[P_COUNT + 1];
  v[0] = 2;                                          /* version */
  for (int i = 0; i < P_COUNT; i++) v[i + 1] = pget(i);
  vibe_store_write("fingerpaint.state", v, sizeof v);
}
static void load_state(void)
{
  static float v[P_COUNT + 1];
  if (vibe_store_read("fingerpaint.state", v, sizeof v) != (int)sizeof v || v[0] != 2) return;
  for (int i = 0; i < P_COUNT; i++) if (i != P_SELECT && !(i >= P_MIX && i < P_SELECT && (i - P_MIX) % 3 == 2))
    vibe_param_set(i, vd_clamp(v[i + 1], PARAMS[i].min, PARAMS[i].max));
}

/* ================================================================ init =========================================== */
void vibe_on_init(float sample_rate)
{
  SR = sample_rate;
  for (int i = 0; i < FP_SOUNDS; i++) SOUNDN[i] = fp_sound_name(i);
  build_params();
  vibe_params(PARAMS, P_COUNT);
  vibe_param_groups(GROUPS);
  static const vibe_card CARDS[] = { { "SOUND", 8, "the sound this part plays, from the pad, the keys and its loop layers" },
    { "TOUCH", 4, "how far press, slide and glide reach" }, { "MIXER", 8, 0 }, { "LOOPER", 4, "what REC does after the first pass" },
    { "PUNCH", 4, "hold pads 1-16 to punch in" }, { "SPACE", 4, 0 }, { "MASTER", 4, 0 },
    { "MODE", 6, "DUO: pad and keys play · PAINT: pad plays, keys loop and punch · SHAPE: keys play, pad shapes" },
    { "MPE", 6, "what the surface sends" }, { "GRID", 12, "the grid on screen, and the scale it lights" } };
  vibe_editor_cards(CARDS, sizeof CARDS / sizeof CARDS[0]);
  vibe_editor_accent(PINK);
  vibe_editor_tab_color("LOOP", GREEN); vibe_editor_tab_color("FX", ORANGE); vibe_editor_tab_color("SETUP", DIM);
  static const char *const TABS[FP_PARTS] = { "P1", "P2", "P3", "P4" };
  for (int t = 0; t < FP_PARTS; t++) {
    vibe_editor_tab_color(TABS[t], PCOL[t]);
    vibe_editor_control(PM_PAN(t), VIBE_CTL_BIPOLAR); vibe_editor_control(PM_MUTE(t), VIBE_CTL_TOGGLE);
    vibe_editor_control(PT(t, TK_SOUND), VIBE_CTL_MENU);
    vibe_param_help(PT(t, TK_PRESS), "How much pressing into a note does: louder, brighter, a vibrato, a bow on the string, a drum roll.");
    vibe_param_help(PT(t, TK_SLIDE), "How much sliding a finger up and down the pad does: the filter, the timbre, a drum's length.");
    vibe_param_help(PT(t, TK_GLIDE), "How far gliding sideways bends the pitch: 100% follows the finger, 0% keeps every note in tune.");
  }
  vibe_editor_control(P_FXPICK, VIBE_CTL_MENU); vibe_editor_control(P_MODE, VIBE_CTL_MENU); vibe_editor_control(P_SCALE, VIBE_CTL_MENU);
  vibe_editor_control(P_KEY, VIBE_CTL_MENU);
  vibe_editor_control(P_GRIDLAY, VIBE_CTL_MENU); vibe_editor_control(P_PADGRID, VIBE_CTL_MENU);
  vibe_param_help(P_MODE, "DUO: pad and keys both play. PAINT: pad plays, keys loop and punch. SHAPE: keys play, the pad shapes them.");
  vibe_param_help(P_SURFACE, "In SHAPE: EXPRESS = the pad bends, swells and brightens what the keys play. FX = its pads punch in the effects.");
  vibe_param_help(P_MPE, "AUTO: MIDI channel 1 is the keyboard, channels 2-16 the surface (MPE). ALL: every channel is the surface. OFF: none.");
  vibe_param_help(P_BEND, "Semitones a full pitch bend means: the surface's own setting. Most MPE pads and keyboards use 48.");
  vibe_param_help(P_SLIDEMODE, "RELATIVE: slide counts from where the finger landed. ABSOLUTE: from the middle of the pad.");
  vibe_param_help(P_PADGRID, "The pad's grid: 5 x 5 from C3, or a small one from C2: 4 x 4, 2 x 2, one big pad. It follows the pad as you play.");
  vibe_param_help(P_GRIDLAY, "IN KEY: every pad is a note of the scale. ALL NOTES: every semitone, the scale lit, as the pad comes.");
  vibe_param_help(P_SCALE, "The scale the grid plays (IN KEY) or lights (ALL NOTES). Set KEY and SCALE as on your pad.");
  vibe_param_help(P_AFTER, "PLAY: a new loop plays on after the first pass. DUB: it keeps taking layers until REC again.");
  vibe_notes(VIBE_NOTES);
  vf_mode(VF_ON_HOLD); vf_clicks(1);
  fp_engine_init(sample_rate);
  view_init(sample_rate);
  load_state();
  sel = 0; fp_sel = 0; vibe_param_set(P_SELECT, 1);
  mode_now = pint(P_MODE);
  vibe_scale_set(pint(P_KEY), pint(P_SCALE), 0);       /* SHIFT + K1-K6 play in the grid's key */
}

/* ================================================================ events ========================================= */
static const char *const SOFT_MAIN[6] = { "MODE", "UNDO", "REDO", "MUTE", "PUNCH", "CLEAR" };
static const char *const SOFT_FX[6] = { "RPT 1/2", "RPT 1/4", "REVERSE", "TAPESTP", "LOWPASS", "PUNCH" };
static const int SOFT_FX_ID[5] = { 1, 2, 4, 5, 10 };
const char *soft_cap(int k) { return page == PG_FX ? SOFT_FX[k] : SOFT_MAIN[k]; }
int soft_on(int k)
{
  uint32_t m = (uint32_t)fp_st.fx_active;
  if (page == PG_FX) return (int)((m >> (k < 5 ? SOFT_FX_ID[k] : fx_pick())) & 1);
  if (k == 4) return (int)((m >> fx_pick()) & 1);
  if (k == 3) return pget(PM_MUTE(sel)) > 0.5f;
  if (k == 2) return fp_st.redo[sel] > 0;
  return 0;
}
static int clear_arm, clear_all_arm;
static int fshift[6], fk_bit[6];
static void soft_key(int k, int down)
{
  if (down) fshift[k] = shift && k < 4;
  if (fshift[k]) { part_button(k, down, 0); if (!down) fshift[k] = 0; return; }   /* SHIFT + F1-F4: the four loop buttons */
  if (page == PG_FX || k == 4) {                     /* effects while held (a double tap latches) */
    if (down) fk_bit[k] = page == PG_FX && k < 5 ? SOFT_FX_ID[k] : fx_pick();
    fx_hold(FS_SOFT, fk_bit[k], down);
    return;
  }
  if (!down) return;
  switch (k) {
  case 0: cycle_mode(); break;
  case 1: part_undo(sel); break;
  case 2: if (fp_st.redo[sel] > 0) { fp_send(C_REDO, sel, 0, 0, 0, 0); say("LAYER BACK"); } else say("NOTHING TO BRING BACK"); break;
  case 3: mute_toggle(sel); break;
  default:
    if (clear_arm > 0) { fp_send(C_CLEAR, sel, 0, 0, 0, 0); say("PART CLEARED"); clear_arm = 0; }
    else if (fp_st.state[sel] == PS_EMPTY) say("THIS PART IS EMPTY");
    else { clear_arm = 120; say("CLEAR THIS PART? F6 AGAIN"); }
    break;
  }
}

static int rec_t, rec_shift, ped_t;
void vibe_on_event(const vibe_event *e)
{
  int id, r = vf_event(e, &id);
  if (r != VF_NO) return;
  switch (e->type) {
  case VIBE_EV_NOTE: {
    int ch = e->midi[0] & 15, src = e->midi[1];
    if (is_surface(ch, src)) surf_note(ch, e->id & 127, e->down, e->value);
    else keyb_note(ch, e->id & 127, e->down, e->value, src);
    break; }
  case VIBE_EV_MIDI:
    if (e->midi[0] >= 0x80 && e->midi[0] < 0xF0) midi_in(e->midi[0] & 0xF0, e->midi[0] & 15, e->midi[1] & 127, e->midi[2] & 127);
    break;
  case VIBE_EV_PAD: {
    int p = e->id;
    if (p >= 16) break;
    if (e->down) {
      uint64_t now = vibe_frames();
      if (is_surface(9, VIBE_NOTE_MIDI) && ch10_t && now + 1 - ch10_t < (uint64_t)(SR * 0.05f)) { pad_note[p] = 1; surf_note(9, 36 + p, 1, e->value); break; }
      pad_fx[p] = 1; pad_t[p] = now; pad_vel[p] = e->value;
      fx_hold(FS_PADS, p, 1);
    } else {
      if (pad_note[p]) { pad_note[p] = 0; surf_note(9, 36 + p, 0, 0.0f); break; }
      pad_fx[p] = 0;
      fx_hold(FS_PADS, p, 0);
    }
    break; }
  case VIBE_EV_PEDAL:
    if (e->id == VIBE_PEDAL_SWITCH) { if (e->down) ped_t = sel; part_button(ped_t, e->down, 0); }
    else pset(P_FXDEPTH, e->value);
    break;
  case VIBE_EV_ENCODER: {
    float v = e->value;
    if (e->id <= VE_4) { int p = enc_param(page, shift, e->id); if (p >= 0) { pturn(p, v, 0); param_changed(p); } }
    else if (e->id == VE_A) { static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; select_part((sel + k + 4 * FP_PARTS) % FP_PARTS); } }
    else if (e->id == VE_B) { static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; sound_step(sel, k); } }
    else if (e->id == VE_DATA) {
      static float acc; acc += v; int k = (int)acc; if (!k) break; acc -= k;
      uint32_t old = 1u << fx_pick();
      pset(P_FXPICK, (float)((fx_pick() + k + FP_FX * 4) % FP_FX));
      if (fx_latch & old) { fx_latch = (fx_latch & ~old) | (1u << fx_pick()); fx_publish(); }   /* a latched pick walks along */
    }
    break; }
  case VIBE_EV_PARAM: param_changed(e->id); break;
  case VIBE_EV_TRANSPORT:
    if (e->id == VIBE_TRANSPORT_PLAY) fp_send(e->down ? C_PLAY : C_STOP, 0, 0, 0, 0, 0);
    break;
  case VIBE_EV_SAVE: save_state(); break;
  case VIBE_EV_STAGE: view_stage_event(e); break;
  case VIBE_EV_TOUCH: if (!help) view_touch(e->id, VIBE_TOUCH_X(e), VIBE_TOUCH_Y(e)); break;
  case VIBE_EV_BUTTON: {
    int b = e->id;
    if (b == VB_SHIFT) { shift = e->down; break; }
    if (b >= VB_F1 && b <= VB_F6) { soft_key(b - VB_F1, e->down); break; }
    if (b == VB_REC) {                               /* REC: the selected part's loop button; SHIFT + REC = mute */
      if (e->down && shift) { mute_toggle(sel); rec_shift = 1; break; }
      if (!e->down && rec_shift) { rec_shift = 0; break; }
      if (e->down) rec_t = sel;
      part_button(rec_t, e->down, 0);
      break;
    }
    if (!e->down) break;
    if (b == VB_HOME) { help = !help; break; }
    if (b == VB_RETURN) { if (help) help = 0; else open_page(PG_PLAY); break; }
    if (b >= VB_K1 && b <= VB_K6) { int p = b - VB_K1; open_page(page == p ? PG_PLAY : p); break; }
    if (b == VB_MENU) { open_page(page == PG_SETUP ? PG_PLAY : PG_SETUP); break; }
    if (b == VB_LEFT) { select_part((sel + FP_PARTS - 1) % FP_PARTS); break; }
    if (b == VB_RIGHT) { select_part((sel + 1) % FP_PARTS); break; }
    if (b == VB_PLAY) { fp_send(C_PLAY, 0, 0, 0, 0, 0); break; }
    if (b == VB_STOP) {
      if (shift) { if (clear_all_arm > 0) { fp_send(C_CLEAR_ALL, 0, 0, 0, 0, 0); say("ALL LOOPS CLEARED"); clear_all_arm = 0; } else { clear_all_arm = 120; say("SHIFT+STOP AGAIN: CLEAR ALL"); } }
      else fp_send(C_STOP, 0, 0, 0, 0, 0);
      break;
    }
    if (b == VB_DATA_PUSH || b == VB_ENTER) { uint32_t m = 1u << fx_pick(); fx_latch ^= m; fx_publish(); say(fx_latch & m ? "FX LATCHED (PRESS AGAIN TO DROP)" : "FX OFF"); break; }
    break; }
  default: break;
  }
}

void vibe_on_draw(uint16_t *fb)
{
  if (toast_t > 0) toast_t--;
  if (clear_arm > 0) clear_arm--;
  if (clear_all_arm > 0) clear_all_arm--;
  hold_tick();
  ptr_tick();
  view_draw(fb);
}

void vibe_on_audio(const float *in, float *out_l, float *out_r, int frames) { fp_engine_audio(in, out_l, out_r, frames); }
