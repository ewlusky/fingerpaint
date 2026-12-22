/* FINGERPAINT – an expressive synth and loop pedal for VIBE FM, made for an MPE surface (a pad you strike, press,
 * glide and slide on) beside a keyboard. Every touch shapes the sound and leaves a stroke of paint; the looper keeps the
 * touches themselves, so a layer plays back with every move in it, and the dice play on what you painted.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * This file is the control flow's logic: the parameters, who is the surface and who the keyboard (MPE), the six ways
 * to play, the loop buttons, the punch-in effects, the FX PAD's zones and what is saved. The pictures are in fp_view.c; the sound is the
 * FM-1 edition's engine (fm1/app/fpm_engine.c), which fp_host.c runs on the VIBE. */
#include "fp_ui.h"
#include "fp_pack.h"
#include "fm1/app/fpm_pad.h"
#include "fm1/app/fpm_grid.h"

VIBE_PARALLEL_AUDIO

static float SR;

/* ================================================================ parameters ===================================== */
/* Every parameter lives on exactly one page and layer of the encoders (enc_param), or on its own control (A, B, DATA,
   the mixer's mutes): never two knobs for one thing. */
vibe_param PARAMS[P_COUNT];
static const char *GROUPS[P_COUNT];
static char pid[P_COUNT][20], pname[P_COUNT][20];
static const char *const MODES[MODE_COUNT] = { "DUO", "PAINT", "SHAPE", "SHAPE FX", "FIELD", "FX PAD" };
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
static const char *const FEELS[] = { "SOFT", "MEDIUM", "FIRM" };
static const char *const MIDIOUTS[] = { "OFF", "ALL PARTS", "NO DRUMS", "THIS PART" };
static const char *const CVOUTS[] = { "OFF", "PITCH", "PRESS", "SLIDE" };
static const char *SOUNDN[FP_NSND];
static const char *const PART_SOUND[FP_PARTS] = { "P1 · SOUND", "P2 · SOUND", "P3 · SOUND", "P4 · SOUND" };
static const char *const PART_TOUCH[FP_PARTS] = { "P1 · TOUCH", "P2 · TOUCH", "P3 · TOUCH", "P4 · TOUCH" };
static const char *const PART_DICE[FP_PARTS] = { "P1 · DICE", "P2 · DICE", "P3 · DICE", "P4 · DICE" };
static const char *const PART_MOTION[FP_PARTS] = { "P1 · MOTION", "P2 · MOTION", "P3 · MOTION", "P4 · MOTION" };
static const int DEF_SOUND[FP_PARTS] = { 0, 7, 12, 27 };   /* GLASS KEYS, SUB PRESS, SAW HERO, KIT 808 */
const uint32_t PCOL[FP_PARTS] = { PINK, CYAN, YELLOW, GREEN };
const uint32_t FXCOL[FP_FX] = { CYAN, CYAN, CYAN, CYAN, ORANGE, ORANGE, ORANGE, ORANGE, PINK, PINK, PINK, PINK, VIOLET, VIOLET, VIOLET, VIOLET };
const char *const PAGE_NAME[PG_COUNT] = { "PLAY", "SOUND", "TOUCH", "LOOP", "FX", "SETUP" };
const uint32_t PAGE_COL[PG_COUNT] = { PINK, CYAN, YELLOW, GREEN, ORANGE, DIM };
/* the ids a part's parameters carry for ever (p1_glide is how far a glide bends: its name is BEND since 1.1) */
static const char *const TK_ID[TK_COUNT] = { "sound", "tone", "attack", "release", "space", "press", "slide", "glide", "octave",
  "density", "drift", "rate", "stay", "dice", "porta", "vibrato", "vib_delay", "tremolo" };
static const char *const TK_NAME[TK_COUNT] = { "Sound", "Tone", "Attack", "Release", "Space", "Press", "Slide", "Bend", "Octave",
  "Density", "Drift", "Rate", "Stay", "Dice", "Glide", "Vibrato", "Delay", "Tremolo" };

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
  defp(P_MODE, "mode", "Way to play", 0, MODE_COUNT - 1, MODE_DUO, "", MODE_COUNT, MODES, "SETUP · MODE");
  defp(P_KEYSPART, "keys_part", "Keys play", 0, 4, 0, "", 5, KPARTS, "SETUP · MODE");
  defp(P_TEMPO, "tempo", "Tempo", 75, 148, 120, "BPM", 74, 0, "SETUP · MODE");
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
    for (int k = 0; k < TK_COUNT; k++) {
      a[0] = 'p'; a[1] = (char)('1' + t); a[2] = '_'; a[3] = 0; cat(a, TK_ID[k], 20);
      nm[0] = 'P'; nm[1] = (char)('1' + t); nm[2] = ' '; nm[3] = 0; cat(nm, TK_NAME[k], 20);
      const char *g = k >= TK_PRESS && k <= TK_GLIDE ? PART_TOUCH[t] : k >= TK_DENSITY && k <= TK_DICE ? PART_DICE[t]
                    : k >= TK_PORTA ? PART_MOTION[t] : PART_SOUND[t];
      int i = PT(t, k);
      switch (k) {
      case TK_SOUND: defp(i, a, nm, 0, FP_NSND - 1, (float)DEF_SOUND[t], "", FP_NSND, SOUNDN, g); break;   /* (then PACK 1-4: fp_pack.c) */
      case TK_OCT: defp(i, a, nm, -2, 2, 0, "", 5, 0, g); break;
      case TK_RATE: defp(i, a, nm, 0, FP_RATES - 1, 1, "", FP_RATES, FP_RATE_NAME, g); break;
      case TK_STAY: defp(i, a, nm, 0, FP_STAYS - 1, 2, "", FP_STAYS, FP_STAY_NAME, g); break;
      case TK_DICE: defp(i, a, nm, 1, FP_DICE, 1, "", FP_DICE, 0, g); break;
      case TK_GLIDE: case TK_DENSITY: defp(i, a, nm, 0, 1, 1.0f, "", 0, 0, g); break;
      case TK_DRIFT: case TK_PORTA: case TK_VIB: case TK_TREM: defp(i, a, nm, 0, 1, 0.0f, "", 0, 0, g); break;
      case TK_VDELAY: defp(i, a, nm, 0, 1, 0.3f, "", 0, 0, g); break;
      default: defp(i, a, nm, 0, 1, 0.5f, "", 0, 0, g); break;
      }
    }
  }
  defp(P_SELECT, "mix_select", "Part", 1, FP_PARTS, 1, "", FP_PARTS, 0, "LOOP · MIXER");
  defp(P_PADFEEL, "pad_feel", "Pad feel", 0, 2, 0, "", 3, FEELS, "SETUP · MPE");
  defp(P_MIDIOUT, "midi_out", "MIDI out", 0, 3, 0, "", 4, MIDIOUTS, "SETUP · MPE");
  defp(P_CVOUT, "cv_out", "CV out", 0, 3, 1, "", 4, CVOUTS, "SETUP · MPE");
  for (int z = 0; z < FP_XY; z++) {                  /* 1.8: the FX PAD's zones, at first a filter, a repeat, a dub echo, a room */
    char a[20] = "fxpad_zone", nm[20] = "Zone ";
    a[10] = (char)('1' + z); a[11] = 0; nm[5] = (char)('1' + z); nm[6] = 0;
    defp(P_XY + z, a, nm, 0, XY_KINDS - 1, (float)z, "", XY_KINDS, FP_XY_NAME, "FX · FX PAD");
  }
}

static inline int finite_f(float v) { union { float f; uint32_t u; } b; b.f = v; return ((b.u >> 23) & 255u) != 255u; }   /* (-ffast-math: by the bits) */
float pget(int i) { float v = vibe_param_get(i); return finite_f(v) ? v : PARAMS[i].def; }
void pset(int i, float v)
{
  const vibe_param *d = &PARAMS[i];
  if (!finite_f(v)) v = d->def;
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
int part_key(int i) { return i >= P_PART0 && i < P_COUNT ? (i - P_PART0) % TK_COUNT : -1; }

void value_text(int i, char *b)
{
  const vibe_param *d = &PARAMS[i];
  float v = pget(i);
  char t[16];
  int k = part_key(i);
  b[0] = 0;
  if (k == TK_PORTA || k == TK_VDELAY) {               /* MOTION's times, in ms as the FM-1 shows them */
    int ms = k == TK_PORTA ? (int)(v * v * 600.0f + 0.5f) : (int)(v * 1200.0f + 0.5f);
    if (k == TK_PORTA && v < 0.005f) { cat(b, "OFF", 24); return; }
    cat(b, vg_itoa(ms < 1 && k == TK_PORTA ? 1 : ms, t), 24); cat(b, " MS", 24); return;
  }
  if (i == P_TEMPO) { cat(b, vg_itoa(pint(i), t), 24); cat(b, " BPM", 24); return; }
  if (d->steps > 1) {
    int s = (int)((v - d->min) / ((d->max - d->min) / (d->steps - 1)) + 0.5f);
    if (d->choices) { cat(b, d->choices[s < 0 ? 0 : s >= d->steps ? d->steps - 1 : s], 24); return; }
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
void open_page(int p) { page = p; help = 0; if (p != PG_FX) xy_show(0); }
int sound_of(int part) { int s = pint(PT(part, TK_SOUND)); return s < 0 ? 0 : s >= FP_NSND ? FP_NSND - 1 : s; }
static int fx_layer, grid_fx_used;                   /* the pad's side button held (FINGERPAINT GRID): its squares are the effects */
int surface_fx(void) { return mode_now == MODE_SHAPEFX || fx_layer; }
int is_shape(void) { return mode_now == MODE_SHAPE || surface_fx(); }
int keys_part(void) { int k = pint(P_KEYSPART); return k >= 1 && k <= FP_PARTS ? k - 1 : sel; }
const char *mode_name(void) { return MODES[mode_now >= 0 && mode_now < MODE_COUNT ? mode_now : 0]; }
static uint64_t now_f(void) { return vibe_frames(); }
static int armed(uint64_t until) { return until && now_f() < until; }

void select_part(int t)
{
  if (t < 0) t = 0; if (t >= FP_PARTS) t = FP_PARTS - 1;
  if (t == sel) return;
  sel = t; fp_sel = t; vibe_param_set(P_SELECT, (float)(t + 1));
}
void sound_set(int part, int s) { pset(PT(part, TK_SOUND), (float)((s % FP_NSND + FP_NSND) % FP_NSND)); }
void sound_step(int part, int d)                     /* B: the sounds in order, then the pack sounds that are loaded, round again */
{
  int s = sound_of(part), n = d < 0 ? -d : d;
  while (n-- > 0)
    for (int k = 0; k < FP_NSND; k++) { s = ((s + (d > 0 ? 1 : -1)) % FP_NSND + FP_NSND) % FP_NSND; if (s < FP_SOUNDS || pk.loaded[s - FP_SOUNDS]) break; }
  sound_set(part, s);
}

/* the encoders 1-4 of each page: a parameter, -1 none (page, SHIFT, column). Each parameter is here once.
   (The effect is picked with DATA alone: it is what F5 PUNCH and ENTER act on.) */
int enc_param(int pg, int sh, int c)
{
  int s = sel;
  c &= 3; sh = sh ? 1 : 0;
  switch (pg) {
  case PG_PLAY: { static const int K[2][4] = { { TK_TONE, TK_PRESS, TK_SLIDE, TK_SPACE }, { TK_DENSITY, TK_DRIFT, TK_RATE, TK_STAY } }; return PT(s, K[sh][c]); }
  case PG_SOUND: { static const int K[2][4] = { { TK_ATTACK, TK_RELEASE, TK_OCT, TK_GLIDE }, { TK_PORTA, TK_VIB, TK_VDELAY, TK_TREM } }; return PT(s, K[sh][c]); }
  case PG_TOUCH: { static const int K[2][4] = { { P_BEND, P_SLIDEMODE, P_KEY, P_SCALE }, { P_GRIDOCT, P_GRIDLAY, P_PADGRID, P_LINKPIC } }; return K[sh][c]; }
  case PG_LOOP: return sh ? PM_PAN(c) : PM_LEVEL(c);
  case PG_FX: { static const int K[2][4] = { { P_FXDEPTH, P_ECHO, P_REVERB, P_DRIVE }, { P_VOLUME, P_AFTER, -2, -1 } };
    if (!sh && xy_shown()) return P_XY + c;            /* (1.8: the FX PAD tab: what the four zones are) */
    int p = K[sh][c]; return p == -2 ? PT(s, TK_DICE) : p; }
  default: { static const int K[2][4] = { { P_MODE, P_KEYSPART, P_MPE, P_TEMPO }, { P_PADFEEL, P_MIDIOUT, P_CVOUT, -1 } }; return K[sh][c]; }
  }
}
const char *layer_name(int pg, int sh)                 /* what a page's second row is called */
{
  if (!sh) return pg == PG_LOOP ? "LEVEL" : "";
  return pg == PG_PLAY ? "DICE" : pg == PG_SOUND ? "MOTION" : pg == PG_TOUCH ? "GRID" : pg == PG_LOOP ? "PAN" : pg == PG_FX ? "MASTER" : "";
}

/* ================================================================ the punch-in effects (control side) ============ */
enum { TIP_NOTE = 1, TIP_FX = 2 };                   /* 1.9: what a visitor has tried since a demo (tip_now) */
static uint32_t tips;
static uint32_t fx_src[FS_COUNT];                    /* held by: pads, F keys, the stage, PAINT's keys, the surface, a pointer */
uint32_t fx_latch;                                   /* latched (a double tap, DATA pushed) */
static void fx_publish(void)
{
  uint32_t h = 0; for (int i = 0; i < FS_COUNT; i++) h |= fx_src[i];
  fpv_fxh = h; fpv_fx = h | fx_latch; if (h | fx_latch) tips |= TIP_FX;
}
/* how deep the effects go while a finger presses on them: from DEPTH up, the harder the deeper (a light touch is DEPTH
   itself: an effect is always heard) */
static float fx_live_of(float p) { float d = vd_clamp(pget(P_FXDEPTH), 0.0f, 1.0f); return d + (1.0f - d) * vd_clamp(p, 0.0f, 1.0f); }
int fx_pick(void) { int i = pint(P_FXPICK); return i < 0 ? 0 : i >= FP_FX ? FP_FX - 1 : i; }
/* a double tap on an effect latches it, like a pocket operator's held punch; again: it lets go */
static uint64_t fx_t_dn[FP_FX], fx_t_up[FP_FX];
static void fx_tap(int i, int down)
{
  uint64_t now = now_f(), win = (uint64_t)(SR * 0.3f);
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
  if (down) { fx_src[src] |= 1u << i; fpv_fxn[i] = (uint8_t)(fpv_fxn[i] + 1u); } else fx_src[src] &= ~(1u << i);
  if (src != FS_SURF) fx_tap(i, down);
  fx_publish();
}
static void tape_runs(void)                          /* 1.9.2: PLAY, with TAPE STOP latched: the tape runs again (it stood, and
                                                        nothing that was started was heard) */
{
  if (!((fx_latch >> FP_FX_TAPE) & 1u)) return;
  fx_latch &= ~(1u << FP_FX_TAPE); fx_t_dn[FP_FX_TAPE] = fx_t_up[FP_FX_TAPE] = 0; fx_publish();
}
static int xz_unlatch(void);
void fx_drop_all(void)                               /* SHIFT + F5, SHIFT + ENTER, the stage's ALL OFF: every latch lets go
                                                        (1.8: the FX PAD's latched zones too) */
{
  if (!fx_latch && !xy_latch) { say("NO EFFECT IS LATCHED"); return; }
  fx_latch = 0;
  for (int i = 0; i < FP_FX; i++) fx_t_dn[i] = fx_t_up[i] = 0;
  xz_unlatch();
  fx_publish(); say("EVERY LATCHED EFFECT LET GO");
}

static int demo_on(void);
static void demo_end(const char *msg);

/* ================================================================ the loop buttons ============================== */
static void mute_toggle(int t) { int m = pget(PM_MUTE(t)) > 0.5f; vibe_param_set(PM_MUTE(t), m ? 0 : 1); say(m ? "UNMUTED" : "MUTED"); }
static int memory_short(void) { return fp_st.ev_free < 3 * FP_EV_CHUNK; }
static void part_cycle(int t)
{
  if (fp_st.state[t] == PS_PLAY) {                   /* a new layer: is there room for one? */
    if (memory_short()) { say("LOOP MEMORY FULL: TAKE A LAYER OFF"); return; }
    if (fp_st.takes[t] >= FP_TAKES) { say("8 LAYERS: TAKE ONE OFF FIRST"); return; }
  }
  if (pget(PM_MUTE(t)) > 0.5f) vibe_param_set(PM_MUTE(t), 0);
  fpv_send(C_REC, t, 0, 0, 0, 0);
}
static void part_undo(int t)
{
  demo_end(0);
  int st = fp_st.state[t];
  if (!fp_st.takes[t]) { say("NOTHING TO TAKE OFF"); return; }
  fpv_send(C_UNDO, t, 0, 0, 0, 0);
  say(st == PS_REC || st == PS_DUB ? "TAKE CANCELLED" : "LAYER TAKEN OFF");
}
static void part_redo(int t)
{
  demo_end(0);
  if (fp_st.redo[t] > 0) { fpv_send(C_REDO, t, 0, 0, 0, 0); say("LAYER BACK"); } else say("NOTHING TO BRING BACK");
}
static void play_stop(void)
{
  if (fp_st.running && fp_st.master_len > 0) { fpv_send(C_STOP, 0, 0, 0, 0, 0); say("STOPPED"); }
  else if (fp_st.master_len > 0) { tape_runs(); fpv_send(C_PLAY, 0, 0, 0, 0, 0); say("FROM THE TOP"); }
  else say("NO LOOP YET");
}
/* F6 twice: the field first, when the part has one (what plays by dice goes, what was recorded stays), then the loop */
static uint64_t clear_until, clear_all_until; static int clear_part;
static void part_clear(int t)
{
  demo_end(0);
  int paint = fp_st.f_n[t] > 0, loop = fp_st.state[t] != PS_EMPTY;
  if (!paint && !loop) { say("THIS PART IS EMPTY"); return; }
  if (armed(clear_until) && clear_part == t) {
    fpv_send(C_CLEAR, t, paint && loop, 0, 0, 0);
    say(paint && loop ? "FIELD CLEARED - THE LOOP PLAYS ON" : "PART CLEARED");
    clear_until = 0;
  } else { clear_until = now_f() + (uint64_t)(SR * 2.5f); clear_part = t; say(paint ? "CLEAR ITS FIELD? F6 AGAIN" : "CLEAR THIS PART? F6 AGAIN"); }
}
/* tap = record / play / a new layer; held a second = take the last layer off. A playing part waits for the key to
   come up before it starts a layer, so a hold never records one. Whether it was held is decided by how long it was
   down, also when the host draws nothing (a plugin with its window shut); the display only makes it happen sooner. */
typedef struct { int down, fired, defer; uint64_t t0; } holdk;
static holdk hold_part[FP_PARTS];
void part_button(int t, int down, int sh)
{
  if (t < 0 || t >= FP_PARTS) return;
  holdk *h = &hold_part[t];
  if (down) {
    if (sh) { mute_toggle(t); h->down = 0; return; }
    demo_end(0);
    select_part(t);
    h->down = 1; h->fired = 0; h->t0 = now_f();
    h->defer = fp_st.state[t] == PS_PLAY;
    if (!h->defer) part_cycle(t);
  } else if (h->down) {
    if (!h->fired && now_f() - h->t0 >= (uint64_t)SR) { h->fired = 1; part_undo(t); }
    else if (h->defer && !h->fired) part_cycle(t);
    h->down = 0;
  }
}
static void hold_tick(void)
{
  static uint8_t open[FP_PARTS];
  for (int t = 0; t < FP_PARTS; t++) {
    holdk *h = &hold_part[t];
    if (h->down && !h->fired && now_f() - h->t0 >= (uint64_t)SR) { h->fired = 1; part_undo(t); }
    int o = fp_st.state[t] == PS_REC || fp_st.state[t] == PS_DUB;       /* a part that ran out of room closed its take itself */
    if (open[t] && !o && memory_short()) say("LOOP MEMORY FULL: THE LAYER IS CLOSED");
    open[t] = (uint8_t)o;
  }
}

/* ================================================================ touches ======================================== */
/* A touch is one finger on the surface, one key or one pointer. The control flow gives each a slot and tells the audio
   flow when it begins, how it moves and when it ends. In FIELD every touch also paints its note into the field of the
   part it plays (ON_PAINT). */
enum { SRC_KEYB = 1, SRC_MPE, SRC_PTR };
typedef struct { uint8_t on, src, ch, note, part, sus, hand; uint32_t age; float lift; } ctouch;   /* (hand: 1.9.3, FPV_HAND or 0) */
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
  CT[s].on = 0; CT[s].sus = 0;
  fpv_send(C_OFF, s, 0, CT[s].hand, lift, 0);
}
/* a finger, a key or a pointer lets go: under SUSTAIN (CC 64 from any controller, the stage's HOLD) it rings on until
   SUSTAIN comes up, and keeps how it was let go */
int sustain;
static void touch_let_go(int s, float lift)
{
  if (s < 0 || !CT[s].on) return;
  if (sustain) { CT[s].sus = 1; CT[s].lift = lift; return; }
  touch_off(s, lift);
}
void sustain_set(int on)
{
  if (!on == !sustain) return;
  sustain = on;
  if (!on) for (int i = 0; i < FP_TOUCH; i++) if (CT[i].on && CT[i].sus) touch_off(i, CT[i].lift);
  say(on ? "SUSTAIN: WHAT YOU LET GO RINGS ON" : "SUSTAIN OFF");
}
static int touch_on(int src, int ch, int key, int note, int part, float vel, int autop)   /* key: who it is; note: what it plays */
{
  if (demo_on() && fp_st.master_len > 0) demo_end("YOURS NOW: REC ADDS A LAYER");   /* (1.8.3: not before the demo's first
                                                        loop is there, four seconds in: until then it left silence; what is
                                                        played on its drums is kept with them) */
  tips |= TIP_NOTE;
  int s = ct_find(src, ch, key);
  if (s < 0) {
    for (int i = 0; i < FP_TOUCH && s < 0; i++) if (!CT[i].on) s = i;
    if (s < 0) { uint32_t old = 0xFFFFFFFFu; for (int i = 0; i < FP_TOUCH; i++) if (CT[i].age < old) { old = CT[i].age; s = i; } }
  }
  ctouch *t = &CT[s];
  t->on = 1; t->sus = 0; t->src = (uint8_t)src; t->ch = (uint8_t)ch; t->note = (uint8_t)key; t->part = (uint8_t)part; t->age = ++ct_age;
  t->hand = src == SRC_PTR ? FPV_HAND : 0;
  fpv_send(C_ON, s, part, note < 0 ? 0 : note > 127 ? 127 : note, vel < 0.01f ? 0.01f : vel > 1 ? 1 : vel,
           (float)((autop ? ON_AUTO : 0) | (mode_now == MODE_FIELD ? ON_PAINT : 0)));
  return s;
}

/* ---- the demos (fp_demo.h) ------------------------------------------------------------------------------------ */
/* PLAY with nothing recorded and no field: FINGERPAINT plays itself in, a part at a time, and what it plays is kept as
   loops. It sets the four parts' sounds and knobs (it says so); a note played (from its first loop on), REC, STOP, CLEAR
   or F1 takes over at once (so does LIVE; a take it had half made goes), and the loops it made stay. 1.9: three of them.
   As long as nothing of a person's is recorded or painted beside its loops (fpv_theirs), another one is a press away:
   SHIFT + PLAY, the stage's button beside the tempo, the display's below the mode. PLAY after everything is cleared
   plays the next one too. */
typedef struct { uint8_t part, k; float v; } dknob;
typedef struct { const char *name; uint8_t snd[FP_PARTS]; float lvl[FP_PARTS]; uint8_t steps, part[5]; const char *say[5]; dknob knob[13]; } dset;   /* (the knobs end with a k of 0) */
static const dset DSET[FP_DEMOS] = {
  { "FIRST TOUCH", { 6, 11, 16, 27 }, { 0.8f, 0.8f, 0.8f, 0.8f }, 4, { 3, 1, 0, 2 },                              /* GLASS HARP, GROWL BASS, SYNC HERO, KIT 808 */
    { "DEMO 1/4  DRUMS: EVERY HIT KEPT AS A LOOP", "DEMO 2/4  BASS: PRESSURE SWELLS EACH NOTE",
      "DEMO 3/4  A FIELD: PAINTED NOTES PLAY ON", "DEMO 4/4  LEAD: IT GLIDES, VIBRATO COMES LATE" },
    { { 0, TK_RATE, 3 }, { 0, TK_STAY, 5 }, { 0, TK_DENSITY, 0.6f }, { 0, TK_SPACE, 0.7f }, { 0, TK_DRIFT, 0.4f },
      { 2, TK_OCT, 1 }, { 2, TK_PORTA, 0.42f }, { 2, TK_VIB, 0.7f }, { 2, TK_VDELAY, 0.3f }, { 2, TK_TREM, 0.15f } } },
  { "LONG GLIDES", { 19, 7, 14, 29 }, { 0.52f, 0.85f, 0.65f, 1.0f }, 5, { 0, 3, 1, 2, 2 },                           /* SWELL PAD, SUB PRESS, BREATH, KIT GLITCH */
    { "DEMO 1/4  CHORDS: EACH FINGER GLIDES ALONE", "DEMO 2/4  DRUMS: A HELD PAD ROLLS", "DEMO 3/4  BASS: PRESSURE OPENS IT UP",
      "DEMO 4/4  LEAD: ONE FINGER, NEVER LIFTED", "ALL OF IT: LOWPASS IN, THEN ECHO" },
    { { 0, TK_TONE, 0.62f }, { 0, TK_SPACE, 0.65f }, { 2, TK_SPACE, 0.7f }, { 3, TK_SPACE, 0.6f } } },
  { "TWO STEP", { 4, 9, 24, 28 }, { 0.85f, 1.0f, 1.0f, 0.9f }, 5, { 3, 1, 0, 2, 2 },                               /* DRAWBARS, FM BASS, VOWELS, KIT TIGHT */
    { "DEMO 1/5  DRUMS: A TWO-STEP THAT SWINGS", "DEMO 2/5  BASS: SHORT NOTES, LONG NOTES", "DEMO 3/5  CHORDS: AN ORGAN, CUT SHORT",
      "DEMO 4/5  VOICE: SLIDE TURNS ITS VOWEL", "DEMO 5/5  EFFECTS: HELD, THEN LET GO" },
    { { 0, TK_RELEASE, 0.35f }, { 2, TK_ATTACK, 0.2f }, { 2, TK_RELEASE, 0.35f }, { 2, TK_SPACE, 0.6f } } },
};
static int dm_no;                                    /* the demo that plays, or whose loops these are (0: none yet) */
static uint32_t dm_over;                             /* when it was over, or taken over (br_now + 1) */
static int dm_shown = -1;
static uint32_t demo_at;                             /* 1.8.3: when it was asked for (br_now + 1) */
static int demo_on(void) { return dm_shown >= 0 && fpv_demo_phase() != FP_DEMO_DONE; }
int demo_just(void) { return demo_on() && br_now() + 1u - demo_at < 600u; }
static void demo_slots(int keep)                     /* its slots: held while it plays, so no touch of ours takes one */
{
  for (int i = FP_DEMO_SLOT; i < FP_TOUCH; i++) {
    if (keep) { CT[i].on = 1; CT[i].src = 0xFF; CT[i].age = 0xFFFFFFFFu; }
    else if (CT[i].src == 0xFF) { CT[i].on = 0; CT[i].src = 0; CT[i].age = 0; }
  }
}
static void demo_end(const char *msg)
{
  if (dm_shown < 0) return;
  fpv_demo(0); demo_slots(0); dm_shown = -1; dm_over = br_now() + 1u;
  if (msg) say(msg);
}
static int nothing_yet(void)
{
  if (fp_st.master_len > 0) return 0;
  for (int t = 0; t < FP_PARTS; t++) if (fp_st.state[t] != PS_EMPTY || fp_st.f_n[t] > 0) return 0;
  return 1;
}
/* 1.9.3: what is there has not one note in it (REC, nothing played, REC): PLAY went round it in silence. It is nothing yet,
   too: a demo may take its place. Not while a take is open, nor before the audio flow has looked (fpv_hollow) */
static int nothing_in(void)
{
  for (int t = 0; t < FP_PARTS; t++) {
    int st = fp_st.state[t];
    if (fp_st.f_n[t] > 0 || st == PS_REC || st == PS_DUB || (st != PS_EMPTY && !((fpv_hollow >> t) & 1u))) return 0;
  }
  return 1;
}
static void muted_says(void)                         /* PLAY, and every part that has something in it is muted: say so */
{
  int m = -1;
  for (int t = FP_PARTS - 1; t >= 0; t--) {
    if (fp_st.f_n[t] <= 0 && (fp_st.state[t] == PS_EMPTY || ((fpv_hollow >> t) & 1u))) continue;
    if (pget(PM_MUTE(t)) <= 0.5f) return;
    m = t;
  }
  if (m < 0) return;
  select_part(m);
  char b[48], n[12]; b[0] = 0; cat(b, "PART ", 48); cat(b, vg_itoa(m + 1, n), 48); cat(b, " IS MUTED: SHIFT+REC LETS IT PLAY", 48); say(b);
}
static void demo_begin(int no)
{
  const dset *d = &DSET[no - 1];
  for (int t = 0; t < FP_PARTS; t++) {               /* the parts as the demo wants them: their knobs as they came, then its own */
    sound_set(t, d->snd[t]); vibe_param_set(PM_MUTE(t), 0); pset(PM_LEVEL(t), d->lvl[t]); pset(PM_PAN(t), PARAMS[PM_PAN(t)].def);
    for (int k = TK_TONE; k < TK_COUNT; k++) pset(PT(t, k), PARAMS[PT(t, k)].def);
  }
  for (const dknob *q = d->knob; q->k; q++) pset(PT(q->part, q->k), q->v);
  pset(P_AFTER, 0);
  demo_slots(1); dm_shown = FP_DEMO_DONE; demo_at = br_now() + 1u;   /* (asked for, the audio flow has not begun it yet) */
  dm_no = no; fpv_theirs = 0; tips = 0;
  fpv_demo(no);
  say("DEMO: PLAY A NOTE TO TAKE OVER");
}
static void demo_tick(void)                          /* each picture: where the demo is, on the display */
{
  if (dm_shown < 0) return;
  int p = fpv_demo_phase();
  if (p == dm_shown || p < 0) return;
  if (p == FP_DEMO_DONE) { tips = 0; demo_end("YOUR TURN: PLAY · F5 PUNCHES"); return; }
  const dset *d = &DSET[dm_no - 1];
  if (p >= d->steps) return;
  dm_shown = p; select_part(d->part[p]); say(d->say[p]);
}
static int demo_next(void) { return dm_no % FP_DEMOS + 1; }
int demo_offer(void)                                 /* the next demo's number while it may be asked for (0: not now): one plays,
                                                        or its loops are there and nothing of a person's beside them */
{
  if (!dm_no || fpv_theirs || demo_just() || (vibe_transport()->has && vibe_transport()->playing)) return 0;
  return demo_on() || fp_st.master_len > 0 ? demo_next() : 0;
}
const char *demo_name(int no) { return DSET[(no - 1) % FP_DEMOS].name; }
int demo_playing(void) { return demo_on(); }
int demo_fresh(void) { return !demo_on() && dm_over && br_now() + 1u - dm_over < 20000u; }   /* over for less than 20 s */
void demo_another(void)                              /* SHIFT + PLAY, the buttons that say DEMO 2: the next one now */
{
  demo_tick();
  if (demo_just()) return;
  if (vibe_transport()->has && vibe_transport()->playing) { say("THE HOST PLAYS: NO DEMO, REC A LOOP"); return; }
  if (!nothing_yet() && !nothing_in() && !demo_offer()) { say("YOUR LOOPS STAY: SHIFT+STOP CLEARS THEM"); return; }
  tape_runs();
  demo_begin(demo_next());
}
/* after a demo: what to try, a line at a time, until each has been tried or something is recorded */
const char *tip_now(void)
{
  if (!dm_no || demo_on() || fpv_theirs || !fp_st.master_len) return 0;
  return !(tips & TIP_NOTE) ? "now try: drag on the grid, or play the keys" : !(tips & TIP_FX) ? "now try: hold one of the sixteen effects" : "now try: REC, play a line, REC again";
}

/* ---- the keyboard ------------------------------------------------------------------------------------------------ */
/* PAINT: the keys are the loop pedal and the effects. The VIBE's keys by where they are, from the lowest (a C,
   whatever OCT says): C D E F = the four loop buttons, C# D# F# G# = their mutes, G = undo, and the sixteen keys from
   A up = the punch-in effects. A keyboard on MIDI by the notes' names, in every octave: C D E F, C# D# F# G#, G as
   above, A = the effect DATA picked, A# = redo, B = play / stop. */
enum { JOB_UNDO = 8, JOB_REDO, JOB_PLAY, JOB_PUNCH, JOB_FX = 16 };
int paint_job(int k)
{
  static const int8_t LOW[9] = { 0, 4, 1, 5, 2, 3, 6, 8, 7 };
  if (k < 0) k = 0; if (k > 24) k = 24;
  return k < 9 ? LOW[k] : JOB_FX + (k - 9);
}
static int paint_job_name(int pc) { static const int8_t J[12] = { 0, 4, 1, 5, 2, 3, 6, 8, 7, JOB_PUNCH, JOB_REDO, JOB_PLAY }; return J[((pc % 12) + 12) % 12]; }
static uint8_t pk_held[128];                         /* what a held key does: its job + 1 */
static void paint_key(int note, int f, int down)
{
  if (!down) {
    int j = pk_held[note]; pk_held[note] = 0;
    if (!j) return;
    j--;
    if (j < 4) part_button(j, 0, 0); else if (j >= JOB_FX) fx_hold(FS_KEYS, j - JOB_FX, 0);
    return;
  }
  if (pk_held[note]) paint_key(note, 0, 0);          /* (1.9.2: the same note from another keyboard, which may mean another
                                                        effect: the first one was held for good) */
  if (f == JOB_PUNCH) f = JOB_FX + fx_pick();         /* (it lets go of the effect it took, whatever DATA does meanwhile) */
  pk_held[note] = (uint8_t)(f + 1);
  if (f < 4) part_button(f, 1, 0);
  else if (f < 8) mute_toggle(f - 4);
  else if (f == JOB_UNDO) part_undo(sel);
  else if (f == JOB_REDO) part_redo(sel);
  else if (f == JOB_PLAY) play_stop();
  else if (f >= JOB_FX) fx_hold(FS_KEYS, f - JOB_FX, 1);
}
static void keyb_note(int ch, int note, int down, float vel, int src)
{
  int host = src == VIBE_NOTE_HOST;
  if (!down) {
    if (pk_held[note]) { paint_key(note, 0, 0); return; }
    touch_let_go(ct_find(SRC_KEYB, ch, note), 0.5f);
    return;
  }
  if (mode_now == MODE_PAINT && !host) {             /* (a DAW's notes always play) */
    paint_key(note, src == VIBE_NOTE_KEYS ? paint_job(note - 36 - 12 * vibe_keys_octave_get()) : paint_job_name(note), 1);
    return;
  }
  int kp = keys_part();
  int play = src == VIBE_NOTE_KEYS && fp_sound_is_drums(sound_of(kp)) ? note - 12 * vibe_keys_octave_get() : note;   /* a kit: the lowest C is its first drum */
  int s = touch_on(SRC_KEYB, ch, note, play, kp, vel, 1);
  if (src == VIBE_NOTE_KEYS || src == VIBE_NOTE_PADS) CT[s].hand = FPV_HAND;
  tm[TM_STRIKE] = vel;
}
/* ---- the surface (MPE: a channel a finger) ---------------------------------------------------------------------- */
typedef struct { float bend, press, braw; int cc74, origin; uint8_t fb, fp, fs, rpn_m, rpn_l; int nheld; float ph[8]; uint64_t pt[8]; int pn; } mchan;
static mchan MC[16];
static uint8_t sfx_note[16][128];                    /* SHAPE FX: the effect a held pad punches (+1) */
static int sfx_held(int ch) { for (int n = 0; n < 128; n++) if (sfx_note[ch][n] && sfx_note[ch][n] != 255) return 1; return 0; }
static int xp_ch = -1, xp_part;                      /* SHAPE EXPRESS: the channel whose finger shapes the keys' notes */
static float bend_range(void) { int i = pint(P_BEND); return (float)BEND_ST[i < 0 ? 0 : i > 4 ? 4 : i]; }
static int surf_pad(int note);
static void grid_follow(int note, int cc);
int pad_on; static int pad_slide_rel;
/* (RELATIVE: a pad of the surface is about 25 steps of its slide controller high; a little more than one is all the way) */
static float slide_of(const mchan *m)
{
  /* (a pad FINGERPAINT set up to measure from the touch sends 64 where the finger landed, full scale about a pad away:
     56 steps is all the way) */
  float s = pget(P_SLIDEMODE) > 0.5f ? (float)(m->cc74 - 64) / 63.0f : m->origin < 0 ? 0.0f
          : (float)(m->cc74 - m->origin) * (pad_slide_rel ? 1.0f / 56.0f : 1.0f / 36.0f);
  return s > 1 ? 1 : s < -1 ? -1 : s;
}
/* ---- the FX PAD (1.8): the surface as four XY effects, as ROLI Studio's effects screen -----------------------------
   A finger lands in a zone and stays in it: X and Y are where it is in the zone, Z how hard it presses. A double tap on
   a zone latches it (it stays where the finger leaves it, as hard as it was pressed); a double tap again lets it go,
   and so does SHIFT + F5 (every latch). Two fingers in one zone: the newer leads, and when it lifts the other does
   again. A Lightpad FINGERPAINT set up is one pad then (1 x 1, glide 48, slide from the bottom): its glide (+-12 of 48
   semitones across) is X, its slide (0..127, bottom to top) Y, as its zones light (FINGERPAINT GRID 5). Another MPE
   controller: its note picks the zone (C, C#, D, D# = 1..4, and on up), its glide (an octave each way) and its slide
   are X and Y. A pointer (the stage, the display) is a finger without pressure: Z is 0.5, the wheel more or less.
   As the FM-1 does it (fm1/app/fpm_play.c). Who holds a zone: a channel 0-15, or a pointer (XO_PTR + 0..10). */
#define XO_PTR 16
#define XO_N (XO_PTR + 11)
static int8_t xz_of[XO_N] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int8_t xz_own[FP_XY] = { -1, -1, -1, -1 };    /* (a holder's zone; a zone's leading holder; -1: none) */
static uint8_t xz_note[XO_N], xz_wasup[FP_XY];
static uint64_t xz_dn[FP_XY], xz_up[FP_XY];
static float xz_zp[FP_XY];                           /* the press a zone keeps when it latches */
static float xz_u[XO_N], xz_v[XO_N], xz_p[XO_N];     /* a pointer: where it is on the surface (0..1) and how hard */
uint32_t xy_latch;
int is_xy(void) { return mode_now == MODE_FXPAD && !fx_layer; }
int xy_kind(int z) { int k = pint(P_XY + (z & 3)); return k < 0 ? 0 : k >= XY_KINDS ? XY_KINDS - 1 : k; }
void xy_kind_step(int z, int d) { pset(P_XY + (z & 3), (float)(((xy_kind(z) + d) % XY_KINDS + XY_KINDS) % XY_KINDS)); param_changed(P_XY + (z & 3)); }
static void xz_pos(int o, float *u, float *v)        /* where a holder is on the whole surface (0..1, v from the bottom) */
{
  if (o >= XO_PTR) { *u = xz_u[o]; *v = xz_v[o]; return; }
  const mchan *m = &MC[o];
  *u = vd_clamp(0.5f + 2.0f * (m->fb ? m->braw : 0.0f), 0.0f, 1.0f); *v = m->fs ? (float)m->cc74 / 127.0f : 0.5f;
}
static void xz_move(int o)
{
  int z = xz_of[o];
  if (z < 0 || xz_own[z] != o) return;
  float zx, zy, u, v, p = o >= XO_PTR ? xz_p[o] : MC[o].fp ? MC[o].press : 0.0f;
  xz_pos(o, &u, &v);
  if (o >= XO_PTR || pad_ok()) fp_xy_in(z, u, v, &zx, &zy);
  else { zx = vd_clamp(0.5f + (MC[o].fb ? MC[o].bend : 0.0f) / 24.0f, 0.0f, 1.0f); zy = v; }
  fp_xy[z].x = zx; fp_xy[z].y = zy; fp_xy[z].z = p;
  xz_zp[z] = p > xz_zp[z] ? p : xz_zp[z] + (p - xz_zp[z]) * 0.05f;   /* (a lift's last moment, the press falling, is not kept) */
}
static void xz_lift(int o)
{
  int z = xz_of[o];
  if (z < 0) return;
  xz_of[o] = -1; xz_up[z] = now_f(); xz_wasup[z] = 1;
  if (xz_own[z] != o) return;
  for (int c = XO_N - 1; c >= 0; c--) if (xz_of[c] == z) { xz_own[z] = (int8_t)c; xz_move(c); return; }
  xz_own[z] = -1;
  if ((xy_latch >> z) & 1u) { fp_xy[z].z = xz_zp[z]; fp_xy[z].on = 2; } else fp_xy[z].on = 0;
}
static void xz_down(int o, int note)                 /* note < 0: a pointer (its place says the zone) */
{
  int z = note & 3;
  if (xz_of[o] >= 0) xz_lift(o);
  if (o >= XO_PTR || pad_ok()) { float u, v, zx, zy; xz_pos(o, &u, &v); z = fp_xy_zone(u, v, &zx, &zy); }
  uint64_t now = now_f(), win = (uint64_t)(SR * 0.3f);
  if (xz_wasup[z] && now - xz_up[z] < win && xz_up[z] - xz_dn[z] < win) {   /* a double tap: latched, or let go */
    xy_latch ^= 1u << z; xz_wasup[z] = 0;
    char b[48]; b[0] = 0; cat(b, FP_XY_NAME[xy_kind(z)], 48); cat(b, (xy_latch >> z) & 1u ? " LATCHED: DOUBLE TAP TO LET GO" : " LET GO", 48);
    say(b);
  }
  xz_dn[z] = now;
  xz_of[o] = (int8_t)z; xz_note[o] = (uint8_t)(note & 127); xz_own[z] = (int8_t)o; xz_zp[z] = 0.0f;
  xz_move(o);
  fp_xy[z].on = 1;
}
static int xz_unlatch(void)                          /* SHIFT + F5 and the like, everything let go hard: no zone stays */
{
  int had = xy_latch != 0;
  for (int z = 0; z < FP_XY; z++) if ((xy_latch >> z) & 1u) { xy_latch &= ~(1u << z); if (xz_own[z] < 0) fp_xy[z].on = 0; }
  return had;
}
/* 1.9.2: a STOP, whoever pressed it (the DAW too), was carried out: the latched effects that hold a sound let go. The
   others (a filter, CRUSH, GATE ...) stay on, for the next PLAY */
static void fx_stopped(void)
{
  static uint32_t seen;
  uint32_t n = fpv_stops, m = fx_latch & FP_FX_HOLDS; int k = 0; const char *one = 0;
  if (n == seen) return;
  seen = n;
  fx_latch &= ~m;
  for (int i = 0; i < FP_FX; i++) if ((m >> i) & 1u) { k++; one = FP_FX_NAME[i]; fx_t_dn[i] = fx_t_up[i] = 0; }
  for (int z = 0; z < FP_XY; z++) if (((xy_latch >> z) & 1u) && xy_kind(z) == XY_REPEAT) {
    k++; one = FP_XY_NAME[XY_REPEAT]; xy_latch &= ~(1u << z); if (xz_own[z] < 0) fp_xy[z].on = 0;
  }
  if (!k) return;
  fx_publish();
  char b[48], t[12]; b[0] = 0; cat(b, "STOPPED: ", 48);
  if (k > 1) { cat(b, vg_itoa(k, t), 48); cat(b, " LATCHED EFFECTS", 48); } else cat(b, one, 48);
  cat(b, " LET GO", 48); say(b);
}
static void xz_reset(void) { for (int o = 0; o < XO_N; o++) if (xz_of[o] >= 0) xz_lift(o); }   /* (a latched zone stays) */

static void surf_note(int ch, int note, int down, float vel)
{
  mchan *m = &MC[ch];
  if (down) {
    mpe_seen |= 1u << ch;
    if (mode_now != MODE_FXPAD) grid_follow(note, m->fs ? m->cc74 : -1);
    m->nheld++;
    m->origin = m->fs ? m->cc74 : -1;
    tm[TM_STRIKE] = vel; tm[TM_PRESS] = m->fp ? m->press : 0; tm[TM_GLIDE] = m->fb ? m->bend : 0; tm[TM_SLIDE] = slide_of(m);
    if (is_xy()) { xz_down(ch, note); return; }      /* (1.8: the FX PAD: a zone) */
    if (is_shape()) {
      if (surface_fx()) {
        int i = surf_pad(note) % FP_FX;                  /* the pad's squares, from the bottom left: the effects in their order */
        sfx_note[ch][note] = (uint8_t)(i + 1); fx_hold(FS_SURF, i, 1); grid_fx_used |= fx_layer;
        fp_fx_live = fx_live_of(m->fp ? m->press : 0.0f);
      } else {
        if (xp_ch >= 0 && xp_ch != ch) fpv_send(C_GLOBAL, xp_part, 3, 0, 0, 0);
        xp_ch = ch; xp_part = keys_part();
        fpv_send(C_GLOBAL, xp_part, 1, 0, m->fp ? m->press : 0.3f, 0);
        if (m->fb) fpv_send(C_GLOBAL, xp_part, 0, 0, m->bend, 0);
      }
      return;
    }
    int play = fp_sound_is_drums(sound_of(sel)) ? 36 + surf_pad(note) : note;   /* a kit: the pad's corner is its first drum */
    int s = touch_on(SRC_MPE, ch, note, play, sel, vel, 0);
    if (m->fb) fpv_send(C_BEND, s, 0, 0, m->bend, 0);
    if (m->fp) fpv_send(C_PRESS, s, 0, 0, m->press, 0);
    if (m->fs) fpv_send(C_SLIDE, s, 0, 0, slide_of(m), 0);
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
  if (xz_of[ch] >= 0 && xz_note[ch] == note) xz_lift(ch);
  if (sfx_note[ch][note]) {
    fx_hold(FS_SURF, sfx_note[ch][note] - 1, 0); sfx_note[ch][note] = 0;
    if (!fx_src[FS_SURF]) fp_fx_live = -1.0f;
  }
  if (ch == xp_ch) { fpv_send(C_GLOBAL, xp_part, 3, 0, 0, 0); xp_ch = -1; }
  touch_let_go(ct_find(SRC_MPE, ch, note), lift);
  if (m->nheld > 0) m->nheld--;
  if (!m->nheld) { m->fb = m->fp = m->fs = 0; m->bend = 0; m->press = 0; m->pn = 0; }   /* what the channel said belongs to that finger only */
}
static void surf_expr(int ch, int k, float v)        /* k: 0 glide (semitones), 1 press 0..1, 2 slide -1..1 */
{
  if (MC[ch].nheld > 0) tm[k == 0 ? TM_GLIDE : k == 1 ? TM_PRESS : TM_SLIDE] = v;
  if (xz_of[ch] >= 0) { xz_move(ch); return; }       /* (a finger on an FX PAD zone) */
  if (is_shape() && !(fx_layer && mode_now != MODE_SHAPEFX && !sfx_held(ch))) {   /* (side button held: a note from before
                                                                                       keeps its own expression) */
    if (surface_fx()) { if (k == 1 && fx_src[FS_SURF]) fp_fx_live = fx_live_of(v); }
    else if (ch == xp_ch) fpv_send(C_GLOBAL, xp_part, k, 0, v, 0);
    return;
  }
  for (int s = 0; s < FP_TOUCH; s++) if (CT[s].on && !CT[s].sus && CT[s].src == SRC_MPE && CT[s].ch == ch) fpv_send(C_BEND + k, s, 0, 0, v, 0);
}

/* nothing may hang when the mode changes or a controller says "all notes off" */
typedef struct { uint8_t on, kind, fx, part, drums; int slot, note, deg; float u0, v0, press, add, lu, lv, spd; uint64_t t0, lt; } ptr_t;
static ptr_t PTR[11];
static int grid_user;
static void release_all(int hard)
{
  fpv_send(C_PANIC, hard, 0, 0, 0, 0);
  for (int i = 0; i < FP_TOUCH; i++) CT[i].on = CT[i].sus = 0;
  sustain = 0;
  for (int c = 0; c < 16; c++) { MC[c].nheld = 0; MC[c].pn = 0; MC[c].fb = MC[c].fp = MC[c].fs = 0; for (int n = 0; n < 128; n++) sfx_note[c][n] = 0; }
  for (int n = 0; n < 128; n++) { if (pk_held[n]) { int j = pk_held[n] - 1; if (j < 4) hold_part[j].down = 0; } pk_held[n] = 0; }
  for (int i = 0; i < 11; i++) PTR[i].on = 0;
  for (int t = 0; t < FP_PARTS; t++) hold_part[t].down = 0;
  xz_reset();                                        /* (the FX PAD's fingers and pointers; a latched zone stays) */
  fx_src[FS_KEYS] = fx_src[FS_SURF] = fx_src[FS_PTR] = 0;
  if (hard) { fx_latch = 0; for (int i = 0; i < FS_COUNT; i++) fx_src[i] = 0; xz_unlatch(); }
  fp_fx_live = -1.0f; xp_ch = -1;
  fx_publish();
}

static const char *const MODE_SAY[MODE_COUNT] = { "DUO: PAD AND KEYS BOTH PLAY", "PAINT: PAD PLAYS, KEYS LOOP + PUNCH",
  "SHAPE: KEYS PLAY, PAD BENDS THEM", "SHAPE FX: KEYS PLAY, PAD PUNCHES", "FIELD: WHAT YOU PLAY PLAYS ON",
  "FX PAD: KEYS PLAY, PAD IS FOUR XY EFFECTS" };
void set_mode(int m)
{
  release_all(0);
  pset(P_MODE, (float)m);
  mode_now = pint(P_MODE);
  say(MODE_SAY[mode_now]);
}
void cycle_mode(void) { demo_end(0); set_mode((mode_now + 1) % MODE_COUNT); }   /* DUO -> PAINT -> SHAPE -> SHAPE FX -> FIELD -> FX PAD -> DUO */
static int state_dirty;
void param_changed(int i)
{
  if (i == P_MODE) { int m = pint(P_MODE); if (m != mode_now) { release_all(0); mode_now = m; } }
  if (i == P_KEY || i == P_SCALE) vibe_scale_set(pint(P_KEY), pint(P_SCALE), 0);
  if (i == P_GRIDLAY || i == P_PADGRID) grid_user = 1;   /* set by hand: it no longer follows the pad (and that is kept) */
  if (i == P_BEND) bend_from_surface = 0;
  if (i == P_SELECT) { int t = pint(P_SELECT) - 1; if (t >= 0 && t < FP_PARTS) { sel = t; fp_sel = t; } }
  state_dirty = 1;
}

/* 1.8.2: encoders 1-4 pushed (they are buttons on a VIBE; on the web player a click on a knob, a tap on the iPad): the
   value goes back to a new FINGERPAINT's, and pushed again the one you had comes back. Two pushes close together (a
   double click) are one; a detent that comes with the push is the push's own. (Not taken by the firmware, a host plays
   pads 1-4 for them, vibe_extras_own: a knob clicked punched an effect in, and clicked twice it latched one.) */
static uint64_t knob_t[4];                           /* when each was last pushed (+ 1: 0 is never) */
static int knob_just(int c, float s) { return knob_t[c] && now_f() + 1 - knob_t[c] < (uint64_t)(SR * s); }
static void knob_push(int c)
{
  static int had[4] = { -1, -1, -1, -1 };            /* what the knob's last push put back, and the value it had */
  static float had_v[4];
  int p = help ? -1 : enc_param(page, shift, c);
  if (p < 0 || knob_just(c, 0.35f)) return;
  knob_t[c] = now_f() + 1;
  float v = pget(p), to = PARAMS[p].def, tiny = (PARAMS[p].max - PARAMS[p].min) * 0.001f;
  if (vd_absf(v - to) > tiny) { had[c] = p; had_v[c] = v; say("KNOB RESET - PUSH AGAIN TO UNDO"); }
  else if (had[c] == p) { to = had_v[c]; had[c] = -1; say("YOUR VALUE IS BACK"); }
  else { say("ALREADY AS IT CAME"); return; }
  pset(p, to); param_changed(p);
  if (p == P_GRIDLAY || p == P_PADGRID) grid_user = had[c] < 0;   /* (as it came, the grid follows the part and the pad) */
}

/* ---- MIDI that is not a note ------------------------------------------------------------------------------------ */
static int mpe_mode(void) { return pint(P_MPE); }
static int is_surface(int ch, int src)
{
  if (src == VIBE_NOTE_KEYS || src == VIBE_NOTE_PADS) return 0;
  int m = mpe_mode();
  /* (AUTO with a Lightpad that answered: everything is a finger, channel 1 too – a pad another app left in one channel
     still glides, presses and slides; FINGERPAINT asks it for MPE anyway) */
  return m == 1 ? 1 : m == 2 ? 0 : ch >= 1 || (pad_on && fpad.who == FPAD_WHO_PAD);
}
/* 1.9.3: a note ends where it began. Whether it is a finger on a surface or a key was asked anew at its end: with MPE
   turned meanwhile (SETUP), or a Lightpad come or gone, the end went the other way and the note hung, over STOP too */
static uint8_t nt_way[2][16][128];                   /* MIDI, a DAW: 0 not down, 1 it began as a key, 2 on the surface */
static int note_surf(int ch, int note, int down, int src)
{
  int now = is_surface(ch, src);
  if (src != VIBE_NOTE_MIDI && src != VIBE_NOTE_HOST) return now;
  uint8_t *w = &nt_way[src == VIBE_NOTE_HOST][ch][note];
  int was = *w ? *w == 2 : now;
  if (down && was != now) { if (was) surf_note(ch, note, 0, 0.0f); else keyb_note(ch, note, 0, 0.0f, src); }   /* (down again, the other way) */
  *w = (uint8_t)(down ? 1 + now : 0);
  return down ? now : was;
}
/* A host without a profile for the controller turns notes 36-51 on MIDI channel 10 into pads. For an MPE surface
   channel 10 is a finger like any other: a pad that comes right with channel 10's glide / press / slide is that
   finger's note, and plays as one. Only while no finger is held on channel 10 (MPE: one note a channel): a finger
   that is held there keeps sending, and the VIBE's own pads stay the effects meanwhile. */
static uint64_t ch10_t, pad_t[16];
static uint8_t pad_note[16], pad_fx[16];
static float pad_vel[16];
static void pad_rescue(void)
{
  uint64_t now = now_f();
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
    if (d1 == 64) { sustain_set(d2 >= 64); return; }
    if (d1 == 101) { m->rpn_m = (uint8_t)d2; return; }
    if (d1 == 100) { m->rpn_l = (uint8_t)d2; return; }
    if (d1 == 6 && m->rpn_m == 0 && m->rpn_l == 0 && ch >= 1) {             /* the surface says how far its glide reaches */
      for (int i = 0; i < 5; i++) if (BEND_ST[i] == d2 && pint(P_BEND) != i) { pset(P_BEND, (float)i); bend_from_surface = 1; }
      return;
    }
    if (d1 == 121) {                                 /* reset all controllers: the channel's bend, slide and pressure */
      if (!is_surface(ch, VIBE_NOTE_MIDI)) { fpv_send(C_GLOBAL, keys_part(), 3, 0, 0, 0); return; }
      m->bend = 0; m->press = 0; m->cc74 = 64; m->origin = m->nheld > 0 ? 64 : -1;
      surf_expr(ch, 0, 0.0f); surf_expr(ch, 1, 0.0f); surf_expr(ch, 2, slide_of(m));
      return;
    }
  }
  if (!is_surface(ch, VIBE_NOTE_MIDI)) {             /* a keyboard's wheels: for every note the keys play */
    int kp = keys_part();
    if (st == 0xE0) fpv_send(C_GLOBAL, kp, 0, 0, (float)((d1 | (d2 << 7)) - 8192) / 8192.0f * 2.0f, 0);
    else if (st == 0xB0 && d1 == 1) fpv_send(C_GLOBAL, kp, 2, 0, (float)d2 / 127.0f, 0);
    else if (st == 0xB0 && d1 == 74) fpv_send(C_GLOBAL, kp, 2, 0, (float)(d2 - 64) / 63.0f, 0);   /* (a pad left in one channel: its slide) */
    else if (st == 0xD0) fpv_send(C_GLOBAL, kp, 1, 0, 0.72f + 0.28f * (float)d1 / 127.0f, 0);
    return;
  }
  int expr = st == 0xE0 || st == 0xD0 || (st == 0xB0 && d1 == 74);
  if (ch == 9 && expr && !m->nheld) { ch10_t = now_f() + 1; pad_rescue(); }
  if (st == 0xE0) { m->braw = (float)((d1 | (d2 << 7)) - 8192) / 8192.0f; m->bend = m->braw * bend_range(); m->fb = 1; surf_expr(ch, 0, m->bend); }
  else if (st == 0xD0) { m->press = (float)d1 / 127.0f; m->fp = 1; m->ph[m->pn & 7] = m->press; m->pt[m->pn & 7] = now_f(); m->pn++; surf_expr(ch, 1, m->press); }
  else if (st == 0xA0) { int s = ct_find(SRC_MPE, ch, d1); if (s >= 0) fpv_send(C_PRESS, s, 0, 0, (float)d2 / 127.0f, 0); }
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
int grid_n(void) { static const int G[4] = { 5, 4, 2, 1 }; int i = pint(P_PADGRID); return fx_layer ? 4 : mode_now == MODE_FXPAD ? 1 : G[i < 0 ? 0 : i > 3 ? 3 : i]; }
                                                     /* (1.8: the FX PAD is one pad: where a finger is says the zone) */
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
  if (grid_user || pad_ok()) return;           /* (a pad FINGERPAINT set up shows the grid FINGERPAINT asked for) */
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

/* ---- the Lightpad: FINGERPAINT sets it up itself, as the FM-1 does (fm1/app/fpm_pad.c, shared) -------------------
   A ROLI block keeps whatever it was last given (single-channel, ROLI's sensitivities, another key). Here it is asked,
   in ROLI's own BLOCKS SysEx, for its grid now and then while MIDI comes in; once it answers it is set up: MPE on
   channels 2-16, bend, slide, PAD FEEL, and the grid, key, scale and octave FINGERPAINT shows, so the pad's own lights
   agree with the screen. Its side button changes the pad's grid by itself: that is the next part. Ticked from the
   drawing and from every event (a plugin with its window closed does not draw). */
static uint32_t pad_heard_t, pad_probe_t = 0u - 2000u, midi_in_t;   /* (the first question goes out at once) */
static uint32_t pad_side_n;
static uint8_t pad_q[256]; static int pad_qn;         /* (the host takes one SysEx a block: one that did not fit waits here) */
static int pad_send(const uint8_t *m, int n)           /* 1: nothing waits (the next may be made) */
{
  if (n > 0 && n <= 256 && !pad_qn) { for (int i = 0; i < n; i++) pad_q[i] = m[i]; pad_qn = n; }
  if (!pad_qn) return 1;
  if (!fpv_midi_take()) return 0;                     /* (MIDI OUT's notes are going out this moment: next tick) */
  int ok = vibe_midi_send_sysex(pad_q, pad_qn) == 0;
  fpv_midi_give();
  if (ok) pad_qn = 0;
  return ok;
}
static uint32_t ms_now(void) { return (uint32_t)(now_f() * 1000u / (uint64_t)(SR > 1000.0f ? SR : 48000.0f)); }
int pad_ok(void) { return pad_on && fpad.who == FPAD_WHO_PAD && (fpad.answers == FPAD_ASK_YES || fpad.answers == FPAD_ASK_API); }
/* 1.8.2: a ROLI block answered; fpm_pad.c asks it who it is first and sets up only a Lightpad (its serial LPB or LPM). A
   LUMI Keys or a ROLI Piano M answers the same SysEx and would keep FINGERPAINT's settings in its own memory: it is told
   it is not a Lightpad, asked now and then whether it is still there, and played as a keyboard */
static int32_t pad_who_said = FPAD_WHO_ASKING;
static void pad_sysex(const uint8_t *b, int n)
{
  if (n < 8 || b[0] != 0xF0 || b[1] != 0x00 || b[2] != 0x21 || b[3] != 0x10 || b[4] != 0x77 || !(b[5] & 0x40)) return;
  uint32_t ms = ms_now();
  if (!pad_on) { pad_on = 1; fpad_hook = fgrid_hook; fpad_link(1, ms); fgrid_link(1, ms); pad_side_n = fpad.side_n; pad_who_said = FPAD_WHO_ASKING; }
  pad_heard_t = ms;
  fpad_rx(b, n, ms);
  if (fpad.who != pad_who_said && (fpad.who == FPAD_WHO_PAD || fpad.who == FPAD_WHO_OTHER)) {
    pad_who_said = fpad.who;
    say(fpad.who == FPAD_WHO_PAD ? "LIGHTPAD FOUND: SETTING IT UP" : "NOT A LIGHTPAD: LEFT AS IT IS");
  }
}
/* 1.4: FINGERPAINT GRID, our own program, in the pad's memory (fm1/app/fpm_grid.c), the way NOISE drove it: every part
   its own screen (a kit's pads each their colour, a melodic part in the part's colour with its root lit), a sweep across
   when the part changes, and the side button FINGERPAINT's: held, the pad is the sixteen effects (a square each, harder
   = deeper), let go it plays again; a quick press (no effect touched) is the next part, as before. */
static uint32_t grid_down_n, grid_up_n, grid_key = 0xffffffffu, grid_h;
static int grid_feel = -1;
static uint32_t rgb_mix(uint32_t a, uint32_t b, float t)
{
  uint32_t o = 0;
  for (int s = 0; s < 24; s += 8) { float x = (float)((a >> s) & 255) * (1 - t) + (float)((b >> s) & 255) * t; o |= (uint32_t)(x + 0.5f) << s; }
  return o;
}
static int grid_pad_of(int sq, int g) { return (g - 1 - sq / g) * g + sq % g; }   /* a square (from the bottom left) -> the pad's own number (from the top left) */
static void grid_looks(uint32_t ms)
{
  (void)ms;
  if (fgrid.state != FGRID_ON) { grid_key = 0xffffffffu; return; }
  int feel = pint(P_PADFEEL);
  if (feel != grid_feel) {                           /* PAD FEEL: SOFT bends light touches up most and glows under the lightest */
    static const int8_t CURVE[3] = { 3, 1, 0 }, FLOOR[3] = { 25, 10, 0 }, GLOWF[3] = { 40, 25, 15 };
    grid_feel = feel; int f = feel < 0 ? 0 : feel > 2 ? 2 : feel;
    fgrid_touch(CURVE[f], FLOOR[f], 64, GLOWF[f]);
  }
  int g = grid_n(), snd = sound_of(sel), drums = fp_sound_is_drums(snd), pks = snd >= FP_SOUNDS ? snd - FP_SOUNDS : -1;
  uint32_t key = (uint32_t)fx_layer << 20 | (uint32_t)sel << 16 | (uint32_t)snd << 4 | (uint32_t)g | (pks >= 0 ? pk_gen(pks) << 24 : 0u);
  if (is_xy()) key = 1u << 21 | 1u;                  /* (the FX PAD: its own screen, the part plays on the keys) */
  /* the screen, worked out every time and sent when it differs: a KEY, a SCALE or a layout that moves the notes changes
     the colours without changing the part, the sound or the grid's size (the key above then says which way to sweep:
     none, the colours change where they are) */
  uint32_t w[25] = { 0 }, pc = PCOL[sel] & 0xffffffu;
  int n = g * g, melodic = 0;
  if (fx_layer) {                                    /* the effects, in their order from the bottom left, in their colours */
    n = 16;
    for (int i = 0; i < 16; i++) w[grid_pad_of(i, 4)] = FGRID_OWN | FGRID_LOOK(FGRID_SOLID) | (FXCOL[i] & 0xffffffu);
  } else if (is_xy()) {                              /* 1.8: the FX PAD (FINGERPAINT GRID 5): four zones in their effects' two
                                                        colours, a latched one pulsing with its place lit, 'XYZ' 1 in word 24 */
    n = 25;
    for (int z = 0; z < FP_XY; z++) {
      int k = xy_kind(z), lat = fp_xy[z].on == 2;
      w[z] = FGRID_OWN | FGRID_LOOK(lat ? FGRID_PULSE : FGRID_SOLID) | FP_XY_COL[k][0];
      w[8 + z] = FGRID_OWN | FP_XY_COL[k][1];
      if (lat) w[4 + z] = 0x80000000u | (uint32_t)(vd_clamp(fp_xy[z].x, 0.0f, 1.0f) * 255.0f) << 8 | (uint32_t)(vd_clamp(fp_xy[z].y, 0.0f, 1.0f) * 255.0f);
    }
    w[24] = 0x58595A01u;
  } else if (pks >= 0 && drums && pk.ksize[pks] && pk.sncol[pks] >= 4 && g == 4) {
                                                     /* a pack's kit: its own colours, as NOISE put them (fp_pack.c turned its list,
                                                        from the top left, into squares from the bottom left; a 2 x 2 kit in quarters) */
    n = 16;
    for (int sq = 0; sq < 16; sq++) w[grid_pad_of(sq, 4)] = FGRID_OWN | pk.sqcol[pks][sq];
  } else {
    if (pks >= 0 && !drums && pk.sncol[pks] >= 2) pc = pk.scol[pks][0] & 0xffffffu;   /* a pack's melodic sound: its two colours */
    if (drums) {                                     /* a kit: NOISE's way, a colour a column (the part's own first), the top row lit */
      static const uint32_t KIT[4] = { 0, 0x4FA6F3, 0xFB8A4D, 0xCC55DE };
      for (int sq = 0; sq < n; sq++) {
        int col = sq % g, row = sq / g;
        uint32_t c = col == 0 ? pc : KIT[col & 3];
        if (row == g - 1 && g > 1) c = rgb_mix(c, 0xffffff, 0.35f);
        w[grid_pad_of(sq, g)] = FGRID_OWN | c;
      }
    } else {                                         /* melodic, as NOISE: a two-colour gradient by the note's place in the
                                                        octave, the root white, the notes outside the scale a dim slate */
      uint32_t c2 = pks >= 0 && pk.sncol[pks] >= 2 ? pk.scol[pks][1] & 0xffffffu : PCOL[(sel + 1) % FP_PARTS] & 0xffffffu;
      int root = pint(P_KEY);
      melodic = 1;
      for (int sq = 0; sq < n; sq++) {
        int nt = grid_note(sel, sq % g, sq / g), pcl = ((nt - root) % 12 + 12) % 12;
        uint32_t c = pcl == 0 ? 0xffffff : in_scale(nt) ? rgb_mix(pc, c2, (float)pcl / 12.0f) : 0x373744;
        w[grid_pad_of(sq, g)] = FGRID_OWN | c;
      }
    }
  }
  uint32_t h = 2166136261u;
  for (int i = 0; i < n; i++) h = (h ^ w[i]) * 16777619u;
  if (key == grid_key && h == grid_h) return;
  int was_fx = (grid_key >> 20) & 1, was_sel = (int)((grid_key >> 16) & 15), first = grid_key == 0xffffffffu;
  first |= (key >> 21 & 1u) != (grid_key >> 21 & 1u);   /* (into the FX PAD and out of it: from the top) */
  int sweep = first ? FGRID_DOWN : fx_layer && !was_fx ? FGRID_UP                     /* (the next part: to the right) */
            : sel != was_sel ? (sel == (was_sel + 1) % FP_PARTS ? FGRID_RIGHT : FGRID_LEFT) : !fx_layer && was_fx ? FGRID_DOWN : FGRID_NONE;
  grid_key = key; grid_h = h;
  if (melodic) fgrid_colours(0xffffff, pc, 0x373744);
  fgrid_screen(w, n, sweep);
}
static void surface_reset_fx(void)                   /* the effects the pad's squares held let go (not SHAPE FX's own) */
{
  if (mode_now == MODE_SHAPEFX) return;
  for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++)
    if (sfx_note[c][n] && sfx_note[c][n] != 255) { fx_hold(FS_SURF, sfx_note[c][n] - 1, 0); sfx_note[c][n] = 0; }
  if (!fx_src[FS_SURF]) fp_fx_live = -1.0f;
}
static void grid_button(uint32_t ms)                 /* the side button, once FINGERPAINT GRID runs */
{
  if (fgrid.down_n != grid_down_n) {                 /* (notes still held ring on; new touches are effects) */
    grid_down_n = fgrid.down_n;
    if (!fx_layer) { fx_layer = 1; grid_fx_used = 0; say("SIDE BUTTON HELD: THE PAD IS THE EFFECTS"); }
  }
  if (fgrid.up_n != grid_up_n) {
    grid_up_n = fgrid.up_n;
    if (fx_layer) {
      int quick = ms - fgrid.t_down < 300u && !grid_fx_used;
      surface_reset_fx(); fx_layer = 0;
      if (quick) {
        select_part((sel + 1) % FP_PARTS);
        static const char *const SIDE[FP_PARTS] = { "SIDE BUTTON: PART 1", "SIDE BUTTON: PART 2", "SIDE BUTTON: PART 3", "SIDE BUTTON: PART 4" };
        say(SIDE[sel]);
      }
    }
  }
}
static void pad_tick(void)
{
  uint32_t ms = ms_now();
  uint8_t m[256];
  if (!grid_user && (pad_ok() || !mpe_seen)) {       /* the part's own grid: a kit 4 x 4, the rest 5 x 5, as NOISE lays them out
                                                        (a pad we set up, or none at all: the stage alone; an MPE surface we
                                                        cannot set up is followed instead, grid_follow) */
    int g = fp_sound_is_drums(sound_of(sel)) ? 1 : 0;
    if (pint(P_PADGRID) != g) pset(P_PADGRID, (float)g);
  }
  if (!pad_on) {
    /* (asked while MIDI comes in, and in the first 20 s: one 16-byte question every 2 s, which only ROLI blocks read) */
    if ((ms < 20000u || ms - midi_in_t < 30000u) && ms - pad_probe_t >= 2000u) {
      if (pad_send(m, 0)) pad_send(m, fpad_enc_ask(FPAD_ID[FPAD_GRID], m));
      pad_probe_t = ms;
    } else if (pad_qn) pad_send(m, 0);               /* (one that had to wait goes at the next tick) */
    return;
  }
  if (ms - pad_heard_t > 4000u) {                    /* (it answers four times a second while it is there) */
    int was_pad = fpad.who == FPAD_WHO_PAD;
    pad_on = 0; pad_slide_rel = 0; pad_qn = 0; fpad_link(0, ms); fgrid_link(0, ms); pad_probe_t = ms;
    if (fx_layer) { surface_reset_fx(); fx_layer = 0; }
    if (was_pad) say("LIGHTPAD GONE");
    return;
  }
  int g = grid_n(), small = g < 5, b = pint(P_BEND);
  fpad_want(FPAD_GRID, g);
  fpad_want(FPAD_HIDE, !small && pget(P_GRIDLAY) < 0.5f);
  fpad_want(FPAD_KEY, small ? 0 : pint(P_KEY));
  fpad_want(FPAD_OCTAVE, small ? 0 : pint(P_GRIDOCT));
  fpad_want(FPAD_SCALE, fpad_scale_id(sc_id()));
  if (is_xy()) {                                     /* 1.8: the FX PAD: the pad says where a finger is (X as a glide of 48, Y
                                                        as the slide from the bottom), and the zones are read so */
    fpad_want(FPAD_BEND, 48);
    fpad_want(FPAD_SLIDE_MODE, 0);
  } else {
    fpad_want(FPAD_BEND, BEND_ST[b < 0 ? 0 : b > 4 ? 4 : b]);
    fpad_want(FPAD_SLIDE_MODE, pget(P_SLIDEMODE) > 0.5f ? 0 : 2);   /* ABSOLUTE: where the finger is; RELATIVE: from the touch */
  }
  fpad_want(FPAD_MPE, mpe_mode() == 2 ? 2 : 1);                   /* (MPE OFF: the pad in single-channel mode, as asked) */
  fpad_feel(pint(P_PADFEEL));
  if (pad_send(m, 0)) { int n = fpad_next(ms, m); if (!n) n = fgrid_next(ms, m, 200); pad_send(m, n); }   /* (one at a time) */
  pad_slide_rel = pad_ok() && fpad.got[FPAD_SLIDE_MODE] == 2;
  grid_looks(ms);
  if (fgrid.state == FGRID_ON) { grid_button(ms); pad_side_n = fpad.side_n; }
  else if (fpad.side_n != pad_side_n) {              /* the side button (ROLI's own program): the next part */
    pad_side_n = fpad.side_n;
    select_part((sel + 1) % FP_PARTS);
    static const char *const SIDE[FP_PARTS] = { "SIDE BUTTON: PART 1", "SIDE BUTTON: PART 2", "SIDE BUTTON: PART 3", "SIDE BUTTON: PART 4" };
    say(SIDE[sel]);
  }
}
void pad_text(char *b, int n)                        /* the pad's state in a line, for SETUP */
{
  b[0] = 0;
  if (!pad_on) { cat(b, "no Lightpad answered", n); return; }
  if (fpad.who == FPAD_WHO_OTHER) { cat(b, "a ROLI device, not a Lightpad (", n); cat(b, fpad.model, n); cat(b, "): left as it is", n); return; }
  if (fpad.who != FPAD_WHO_PAD) { cat(b, "a ROLI block answered: asking what it is", n); return; }
  if (fpad.answers == FPAD_ASK_NO) { cat(b, "Lightpad answers nothing: set it up in ROLI Dashboard", n); return; }
  if (!pad_ok() || !fpad.set_done) { cat(b, "Lightpad found: setting it up", n); return; }
  int32_t mp = fpad.got[FPAD_MPE], gr = fpad.got[FPAD_GRID];
  cat(b, "Lightpad set up: ", n);
  cat(b, mp == 2 ? "one channel" : mp == FPAD_UNKNOWN ? "MPE" : "MPE 2-16", n);
  if (gr >= 1 && gr <= 5) { char t[6] = { ' ', (char)('0' + gr), 'x', (char)('0' + gr), 0, 0 }; cat(b, " ·", n); cat(b, t, n); }
  cat(b, pad_slide_rel ? " · slide from the touch" : " · slide where the finger is", n);
}

enum { PK_NOTE = 1, PK_XP, PK_FX, PK_XY };
int ptr_is_on(int p) { return p >= 0 && p < 11 && PTR[p].on; }
void ptr_down(int p, float u, float v)
{
  if (p < 0 || p > 10) return;
  ptr_t *q = &PTR[p];
  if (q->on) ptr_up(p);
  int g = grid_n(), col = (int)u, row = (int)v;
  if (col < 0) col = 0; if (col > g - 1) col = g - 1; if (row < 0) row = 0; if (row > g - 1) row = g - 1;
  q->u0 = u; q->v0 = v; q->t0 = vibe_frames(); q->add = 0; q->on = 1;
  q->lu = u; q->lv = v; q->lt = q->t0; q->spd = 0;
  if (is_xy()) {                                     /* 1.8: an FX PAD zone, the one the pointer is in */
    int o = XO_PTR + p;
    q->kind = PK_XY; q->press = 0.5f;
    xz_u[o] = vd_clamp(u / (float)g, 0.0f, 1.0f); xz_v[o] = vd_clamp(v / (float)g, 0.0f, 1.0f); xz_p[o] = q->press;
    xz_down(o, -1);
    tm[TM_PRESS] = q->press; tm[TM_GLIDE] = 0; tm[TM_SLIDE] = 0;
    return;
  }
  if (is_shape()) {
    if (surface_fx()) { q->kind = PK_FX; q->fx = (uint8_t)((col + row * g) % FP_FX); fx_hold(FS_PTR, q->fx, 1); }
    else { q->kind = PK_XP; q->part = (uint8_t)keys_part(); q->press = 0.72f; fpv_send(C_GLOBAL, q->part, 1, 0, q->press, 0); tm[TM_PRESS] = q->press; tm[TM_GLIDE] = 0; tm[TM_SLIDE] = 0; }
    return;
  }
  q->kind = PK_NOTE; q->part = (uint8_t)sel; q->drums = (uint8_t)fp_sound_is_drums(sound_of(sel));
  q->press = q->drums ? 0.3f : 0.35f;
  /* 1.3: like a finger on a Lightpad's square, the further from its middle the harder (the middle a medium strike, so
     a plain click is heard well; a corner the hardest) */
  float dx = u - (float)col - 0.5f, dy = v - (float)row - 0.5f, dd = __builtin_sqrtf(dx * dx + dy * dy) / 0.5f;
  float vel = 0.5f + 0.5f * (dd > 1.0f ? 1.0f : dd);
  q->deg = col + row * g; q->note = grid_note(sel, col, row);
  q->slot = touch_on(SRC_PTR, p, q->note, q->note, sel, vel, 0);
  fpv_send(C_PRESS, q->slot, 0, 0, q->press, 0);
  tm[TM_STRIKE] = vel; tm[TM_PRESS] = q->press; tm[TM_GLIDE] = 0; tm[TM_SLIDE] = 0;
}
void ptr_move(int p, float u, float v)
{
  if (!ptr_is_on(p)) return;
  ptr_t *q = &PTR[p];
  float gl = u - q->u0, sl = v - q->v0;
  uint64_t nw = vibe_frames();
  if (nw > q->lt) {                                  /* how fast it moves, in pads a second (smoothed): a flick lets go fast */
    float dt = (float)(nw - q->lt) / SR, mu = u - q->lu, mv = v - q->lv, s = __builtin_sqrtf(mu * mu + mv * mv) / dt;
    float a = dt / (dt + 0.04f); q->spd += (s - q->spd) * a;
    q->lu = u; q->lv = v; q->lt = nw;
  }
  if (q->kind == PK_NOTE) {
    if (!q->drums) gl = deg_to_pitch((float)q->deg + gl) - (float)q->note;   /* from pad to pad: the scale's notes */
    sl = sl > 1 ? 1 : sl < -1 ? -1 : sl;
    fpv_send(C_BEND, q->slot, 0, 0, gl, 0); fpv_send(C_SLIDE, q->slot, 0, 0, sl, 0);
    tm[TM_GLIDE] = gl; tm[TM_SLIDE] = sl;
  } else if (q->kind == PK_XP) {
    sl *= 0.5f; sl = sl > 1 ? 1 : sl < -1 ? -1 : sl;
    fpv_send(C_GLOBAL, q->part, 0, 0, gl, 0); fpv_send(C_GLOBAL, q->part, 2, 0, sl, 0);
    tm[TM_GLIDE] = gl; tm[TM_SLIDE] = sl;
  } else if (q->kind == PK_XY) {                     /* (it stays in its zone: the edge, past it) */
    int o = XO_PTR + p; float g = (float)grid_n();
    xz_u[o] = vd_clamp(u / g, 0.0f, 1.0f); xz_v[o] = vd_clamp(v / g, 0.0f, 1.0f);
    xz_move(o);
  }
}
void ptr_up(int p)
{
  if (!ptr_is_on(p)) return;
  ptr_t *q = &PTR[p];
  q->on = 0;
  if (q->kind == PK_NOTE) {
    /* 1.3: the lift, as a pad measures it: let go while still = a slow lift (it rings on), flicked off = a fast one;
       a pointer that stopped moving a while ago counts as still */
    float idle = (float)(vibe_frames() - q->lt) / SR, s = idle > 0.08f ? 0.0f : q->spd;
    float lift = vd_clamp(0.2f + s / 8.0f, 0.2f, 1.0f);
    touch_let_go(q->slot, lift); tm[TM_LIFT] = lift; tm[TM_PRESS] = 0;
  }
  else if (q->kind == PK_XP) { fpv_send(C_GLOBAL, q->part, 3, 0, 0, 0); tm[TM_PRESS] = 0; }
  else if (q->kind == PK_XY) { xz_lift(XO_PTR + p); tm[TM_PRESS] = 0; }
  else fx_hold(FS_PTR, q->fx, 0);
}
void ptr_wheel(float steps)                          /* the mouse wheel: how hard the held pointer presses (an FX PAD zone's Z
                                                        too); else the effects' depth */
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
    else if (q->kind == PK_XY) pr = 0.5f + q->add;   /* (an FX PAD zone: as the wheel says, it does not lean in) */
    else pr = 0.72f + 0.28f * (t > 1 ? 1.0f : t) + q->add;
    pr = vd_clamp(pr, 0.0f, 1.0f);
    if (vd_absf(pr - q->press) < 0.01f) continue;
    q->press = pr;
    if (q->kind == PK_XY) { xz_p[XO_PTR + i] = pr; xz_move(XO_PTR + i); tm[TM_PRESS] = pr; }
    else if (q->kind == PK_NOTE) { fpv_send(C_PRESS, q->slot, 0, 0, pr, 0); tm[TM_PRESS] = pr; }
    else { fpv_send(C_GLOBAL, q->part, 1, 0, pr, 0); tm[TM_PRESS] = pr; }
  }
}
/* ================================================================ saving ========================================== */
/* fingerpaint.state: "FPS3", how many values, a checksum, then each value with its parameter's id (a hash of it):
   a file from another version still finds its values, and a damaged one is not read at all. A value that is not a
   number (NaN, infinity: told by its bits, the build does fast maths) never gets in. 1.0's file (version 2, the
   values in that version's order) is read once and taken over. */
#define ST_MAGIC 0x33535046u
#define ST_GRID  0x67726964u                         /* (not a parameter: the grid was set by hand) */
typedef struct { uint32_t id; float v; } st_ent;
static struct { uint32_t magic, n, sum; st_ent e[P_COUNT + 8]; } stf;
static uint32_t pid_hash[P_COUNT];
static uint32_t fnv(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static uint32_t st_sum(const st_ent *e, uint32_t n)
{
  uint32_t h = 2166136261u; const uint8_t *b = (const uint8_t *)e;
  for (uint32_t i = 0; i < n * sizeof(st_ent); i++) { h ^= b[i]; h *= 16777619u; }
  return h ^ n;
}
static int restorable(int i) { return i != P_SELECT && !(i >= P_MIX && i < P_SELECT && (i - P_MIX) % 3 == 2); }   /* (the part and the mutes are the moment's) */
static void save_state(void)
{
  uint32_t n = 0;
  for (int i = 0; i < P_COUNT; i++) { stf.e[n].id = pid_hash[i]; stf.e[n].v = pget(i); n++; }
  stf.e[n].id = ST_GRID; stf.e[n].v = (float)grid_user; n++;
  stf.magic = ST_MAGIC; stf.n = n; stf.sum = st_sum(stf.e, n);
  vibe_store_write("fingerpaint.state", &stf, (int)(12 + n * sizeof(st_ent)));
  state_dirty = 0;
}
static void put_value(int i, float v)
{
  if (i < 0 || !restorable(i) || !finite_f(v)) return;
  float m = 0.001f * (PARAMS[i].max - PARAMS[i].min);
  if (v < PARAMS[i].min - m || v > PARAMS[i].max + m) return;   /* (out of its range: not a value this firmware saved) */
  pset(i, v);
}
static int find_id(const char *id) { uint32_t h = fnv(id); for (int i = 0; i < P_COUNT; i++) if (pid_hash[i] == h) return i; return -1; }
static void load_v2(const float *v)                  /* FINGERPAINT 1.0: 68 values in its own order */
{
  static const char *const G[19] = { "mode", "surface", "keys_part", "mpe", "bend_range", "slide_mode", "fx_pick", "fx_depth", "drive",
    "volume", "echo", "reverb", "after_rec", "link_screen", "key", "scale", "grid_octave", "grid_notes", "pad_grid" };
  static const uint8_t SND[20] = { 0, 1, 2, 3, 7, 8, 9, 10, 12, 13, 14, 15, 19, 20, 21, 22, 23, 27, 28, 29 };   /* its twenty sounds, here */
  static const char *const K[9] = { "sound", "tone", "attack", "release", "space", "press", "slide", "glide", "octave" };
  for (int i = 0; i < 19; i++) if (i != 1) put_value(find_id(G[i]), v[i]);
  if (finite_f(v[0]) && finite_f(v[1]) && (int)(v[0] + 0.5f) == 2 && v[1] > 0.5f) put_value(P_MODE, (float)MODE_SHAPEFX);   /* SHAPE + FX */
  for (int t = 0; t < FP_PARTS; t++) {
    put_value(PM_LEVEL(t), v[19 + 3 * t]); put_value(PM_PAN(t), v[20 + 3 * t]);
    for (int k = 0; k < 9; k++) {
      float x = v[32 + 9 * t + k];
      char id[20]; id[0] = 'p'; id[1] = (char)('1' + t); id[2] = '_'; id[3] = 0; cat(id, K[k], 20);
      if (k == 0) { if (!finite_f(x)) continue; int s = (int)(x + 0.5f); if (s < 0 || s > 19) continue; x = (float)SND[s]; }
      put_value(find_id(id), x);
    }
  }
}
static void load_state(void)
{
  int got = vibe_store_read("fingerpaint.state", &stf, (int)sizeof stf);
  if (got == 69 * 4 && ((const float *)&stf)[0] == 2.0f) { load_v2((const float *)&stf + 1); return; }
  if (got < 12 || stf.magic != ST_MAGIC || stf.n > P_COUNT + 8 || got != (int)(12 + stf.n * sizeof(st_ent)) || st_sum(stf.e, stf.n) != stf.sum) return;
  for (uint32_t k = 0; k < stf.n; k++) {
    if (stf.e[k].id == ST_GRID) { if (finite_f(stf.e[k].v)) grid_user = stf.e[k].v > 0.5f; continue; }
    for (int i = 0; i < P_COUNT; i++) if (pid_hash[i] == stf.e[k].id) { put_value(i, stf.e[k].v); break; }
  }
}
/* 1.9.1: what was played (fp_keep.h) and what is latched. A demo that still plays is not kept: PLAY plays it again */
static void keep_save(void)
{
  fp_kept k = { 0 };
  if (demo_on()) { fpv_keep_save(0); return; }
  k.theirs = fpv_theirs; k.demo = dm_no; k.fx = fx_latch; k.xy = xy_latch;
  for (int z = 0; z < FP_XY; z++) if ((xy_latch >> z) & 1u) { k.xyz[z][0] = fp_xy[z].x; k.xyz[z][1] = fp_xy[z].y; k.xyz[z][2] = xz_zp[z]; }
  if (fpv_keep_save(&k) < 0) say("NO ROOM TO KEEP THE LOOPS");
}
static void keep_load(void)
{
  fp_kept k = { 0 };
  int got = fpv_keep_load(&k);
  if (got < 0) { say(got == -1 ? "LOOPS TOO LONG FOR THIS SAMPLE RATE" : "LOOPS OF A LATER VERSION: NOT OPENED"); return; }
  if (got) {
    fpv_theirs = k.theirs != 0; dm_no = k.demo >= 0 && k.demo <= FP_DEMOS ? k.demo : 0;
    say("BACK AS YOU LEFT IT: PRESS PLAY");
  }
  fx_latch = k.fx & ((1u << FP_FX) - 1u) & ~FP_FX_HOLDS;   /* (1.9.2: what holds a sound has none to hold yet: at PLAY it
                                                        caught the silence before it, and the loops were not heard) */
  for (int z = 0; z < FP_XY; z++) {
    const float *v = k.xyz[z];
    if (xy_kind(z) == XY_REPEAT) continue;
    if (!((k.xy >> z) & 1u) || !finite_f(v[0]) || !finite_f(v[1]) || !finite_f(v[2])) continue;
    fp_xy[z].x = vd_clamp(v[0], 0.0f, 1.0f); fp_xy[z].y = vd_clamp(v[1], 0.0f, 1.0f); fp_xy[z].z = xz_zp[z] = vd_clamp(v[2], 0.0f, 1.0f);
    fp_xy[z].on = 2; xy_latch |= 1u << z;
  }
  fx_publish();
}

/* ================================================================ init =========================================== */
static uint32_t pack_seen[FP_PACKS];                /* each slot's sound as its part last took it (pack_watch) */
void vibe_on_init(float sample_rate)
{
  SR = sample_rate > 1000.0f ? sample_rate : 48000.0f;
  for (int i = 0; i < FP_NSND; i++) SOUNDN[i] = fp_sound_name(i);
  build_params();
  for (int i = 0; i < P_COUNT; i++) pid_hash[i] = fnv(PARAMS[i].id);
  vibe_params(PARAMS, P_COUNT);
  vibe_param_groups(GROUPS);
  static const vibe_card CARDS[] = { { "SOUND", 8, "the sound this part plays, from the pad, the keys, its loop layers and its field" },
    { "TOUCH", 4, "how far press, slide and a finger's glide (BEND) reach" },
    { "DICE", 6, "what the part plays by itself: how much of it, how far it wanders, its field's step and how long paint stays" },
    { "MOTION", 6, "notes glide into each other; a vibrato and a tremolo come in after DELAY" },
    { "MIXER", 8, 0 }, { "LOOPER", 4, "what REC does after the first pass" },
    { "PUNCH", 4, "hold pads 1-16 to punch in" }, { "SPACE", 4, 0 }, { "MASTER", 4, 0 },
    { "FX PAD", 12, "way to play FX PAD: the pad (or the stage) is four XY effects · drag in a zone · double tap: latch" },
    { "MODE", 6, "DUO · PAINT: keys loop and punch · SHAPE: the pad shapes the keys · SHAPE FX · FIELD · FX PAD" },
    { "MPE", 6, "what the surface sends, and what goes out" }, { "GRID", 12, "the grid on screen, and the scale it lights" } };
  vibe_editor_cards(CARDS, sizeof CARDS / sizeof CARDS[0]);
  vibe_editor_accent(PINK);
  vibe_editor_tab_color("LOOP", GREEN); vibe_editor_tab_color("FX", ORANGE); vibe_editor_tab_color("SETUP", DIM);
  static const char *const TABS[FP_PARTS] = { "P1", "P2", "P3", "P4" };
  for (int t = 0; t < FP_PARTS; t++) {
    vibe_editor_tab_color(TABS[t], PCOL[t]);
    vibe_editor_control(PM_PAN(t), VIBE_CTL_BIPOLAR); vibe_editor_control(PM_MUTE(t), VIBE_CTL_TOGGLE);
    vibe_editor_control(PT(t, TK_SOUND), VIBE_CTL_MENU);
    vibe_editor_control(PT(t, TK_RATE), VIBE_CTL_MENU); vibe_editor_control(PT(t, TK_STAY), VIBE_CTL_MENU);
    vibe_param_help(PT(t, TK_PRESS), "How much pressing into a note does: louder, brighter, a vibrato, a bow on the string, a drum roll.");
    vibe_param_help(PT(t, TK_SLIDE), "How much sliding a finger up and down the pad does: the filter, the timbre, a drum's length.");
    vibe_param_help(PT(t, TK_GLIDE), "BEND: how far gliding sideways bends the pitch. 100% follows the finger, 0% keeps every note in tune.");
    vibe_param_help(PT(t, TK_DENSITY), "How much of the part plays: its soft notes go first, the same ones every time round. 100% = everything.");
    vibe_param_help(PT(t, TK_DRIFT), "How far the part wanders from what was played: 0 = every round the same. A change is heard again before the next.");
    vibe_param_help(PT(t, TK_RATE), "The field's step: 1/4 to 1/32 of a beat.");
    vibe_param_help(PT(t, TK_STAY), "How long paint lasts in the field: 1 to 16 bars, or ALWAYS. Fading notes play softer and less often.");
    vibe_param_help(PT(t, TK_DICE), "The part's dice number: another number is another way through the same loop or paint. The old number brings it back.");
    vibe_param_help(PT(t, TK_PORTA), "GLIDE: every note slides in from the one before, in this time (a chord's notes from one place). OFF to 600 ms.");
    vibe_param_help(PT(t, TK_VIB), "A late vibrato, up to a semitone, after DELAY. Every new note starts clean.");
    vibe_param_help(PT(t, TK_VDELAY), "How long a note waits before its vibrato and tremolo come in (0 to 1.2 s).");
    vibe_param_help(PT(t, TK_TREM), "A late tremolo after DELAY, in step with the vibrato.");
  }
  vibe_editor_control(P_FXPICK, VIBE_CTL_MENU); vibe_editor_control(P_MODE, VIBE_CTL_MENU); vibe_editor_control(P_SCALE, VIBE_CTL_MENU);
  vibe_editor_control(P_KEY, VIBE_CTL_MENU);
  vibe_editor_control(P_GRIDLAY, VIBE_CTL_MENU); vibe_editor_control(P_PADGRID, VIBE_CTL_MENU);
  vibe_editor_control(P_MIDIOUT, VIBE_CTL_MENU);
  vibe_param_help(P_MIDIOUT, "What sounds, sent as MPE (a channel a note, 2-16): loops too. All parts, all but drums, or the one selected.");
  vibe_editor_control(P_CVOUT, VIBE_CTL_MENU);
  vibe_param_help(P_CVOUT, "CV and GATE OUT play a modular from the selected part, loops too: its newest note's PITCH (1 V/oct), PRESS or SLIDE.");
  vibe_param_help(P_MODE, "DUO: pad + keys. PAINT: keys loop. SHAPE: pad shapes keys. SHAPE FX: pad punches. FIELD: paint. FX PAD: 4 XY effects.");
  for (int z = 0; z < FP_XY; z++) { vibe_editor_control(P_XY + z, VIBE_CTL_MENU);
    vibe_param_help(P_XY + z, "The FX PAD's zone (1 top left .. 4 bottom right): FILTER, REPEAT, DUB ECHO, SPACE, WOBBLE, CRUSH, DRIVE or GATE."); }
  vibe_param_help(P_TEMPO, "The tempo a field plays at before there is a loop. The first loop sets its own. A DAW, a MIDI clock or CLK IN leads it.");
  vibe_param_help(P_MPE, "AUTO: MIDI channel 1 is the keyboard, channels 2-16 the surface (MPE). ALL: every channel is the surface. OFF: none.");
  vibe_param_help(P_BEND, "Semitones a full pitch bend means: the surface's own setting. Most MPE pads and keyboards use 48.");
  vibe_param_help(P_SLIDEMODE, "RELATIVE: slide counts from where the finger landed. ABSOLUTE: from the middle of the pad.");
  vibe_param_help(P_PADGRID, "The pad's grid: 5 x 5 from C3, or a small one from C2: 4 x 4, 2 x 2, one big pad. It follows the pad as you play.");
  vibe_param_help(P_GRIDLAY, "IN KEY: every pad is a note of the scale. ALL NOTES: every semitone, the scale lit, as the pad comes.");
  vibe_param_help(P_SCALE, "The scale the grid plays (IN KEY) or lights (ALL NOTES). Set KEY and SCALE as on your pad.");
  vibe_param_help(P_AFTER, "PLAY: a new loop plays on after the first pass. DUB: it keeps taking layers until REC again.");
  vibe_param_help(P_DRIVE, "Warmth on the whole mix, at the same loudness: 0 = clean.");
  vibe_notes(VIBE_NOTES);
  vf_mode(VF_ON_HOLD); vf_clicks(1);
  vibe_extras_own(1);                                /* the encoders' pushes come here (knob_push), not as pads 1-4 */
  fpv_engine_init(SR);
  fp_fx_live = -1.0f;
  view_init(SR);
  pk_init(SR);
  for (int k = 0; k < FP_PACKS; k++) pack_seen[k] = pk_gen(k);   /* (LIVE takes back from the store: each part keeps the
                                                        sound it was saved with) */
  load_state();
  for (int t = 0; t < FP_PARTS; t++)                 /* a part on a pack slot nothing will load into: its own sound back */
    if (sound_of(t) >= FP_SOUNDS && !pk_saved_slot(sound_of(t) - FP_SOUNDS)) sound_set(t, DEF_SOUND[t]);
  sel = 0; fp_sel = 0; vibe_param_set(P_SELECT, 1);
  mode_now = pint(P_MODE);
  vibe_scale_set(pint(P_KEY), pint(P_SCALE), 0);       /* SHIFT + K1-K6 play in the grid's key */
  keep_load();
  state_dirty = 0;
}

/* ================================================================ events ========================================= */
static const char *const SOFT_MAIN[6] = { "MODE", "UNDO", "REDO", "MUTE", "PUNCH", "CLEAR" };
static const char *const SOFT_FX[6] = { "RPT 1/2", "RPT 1/4", "REVERSE", "TAPESTP", "LOWPASS", "PUNCH" };
static const char *const SOFT_SHIFT[6] = { "LOOP 1", "LOOP 2", "LOOP 3", "LOOP 4", "FX OFF", "" };
static const int SOFT_FX_ID[5] = { 1, 2, 4, 5, 10 };
const char *soft_cap(int k) { return shift ? SOFT_SHIFT[k] : page == PG_FX ? SOFT_FX[k] : SOFT_MAIN[k]; }
int soft_on(int k)
{
  uint32_t m = (uint32_t)fp_st.fx_active;
  if (shift) return k < 4 ? fp_st.state[k] == PS_REC || fp_st.state[k] == PS_DUB : k == 4 ? fx_latch != 0 : 0;
  if (page == PG_FX) return (int)((m >> (k < 5 ? SOFT_FX_ID[k] : fx_pick())) & 1);
  if (k == 4) return (int)((m >> fx_pick()) & 1);
  if (k == 3) return pget(PM_MUTE(sel)) > 0.5f;
  if (k == 2) return fp_st.redo[sel] > 0;
  if (k == 5) return armed(clear_until);
  return 0;
}
/* what an F key did when it went down is what its release undoes, whatever the page or SHIFT is by then */
enum { FK_NONE, FK_JOB, FK_FX, FK_LOOP, FK_DROP };
static uint8_t fk_kind[6], fk_bit[6];
static void soft_key(int k, int down)
{
  if (down) {
    if (fk_kind[k] != FK_NONE) soft_key(k, 0);       /* (a second press without a release: the first lets go first) */
    fk_kind[k] = shift ? (k < 4 ? FK_LOOP : k == 4 ? FK_DROP : FK_NONE) : (page == PG_FX || k == 4) ? FK_FX : FK_JOB;
    if (fk_kind[k] == FK_FX) fk_bit[k] = (uint8_t)(page == PG_FX && k < 5 ? SOFT_FX_ID[k] : fx_pick());
  }
  int kind = fk_kind[k];
  if (!down) fk_kind[k] = FK_NONE;
  switch (kind) {
  case FK_LOOP: part_button(k, down, 0); return;      /* SHIFT + F1-F4: the four loop buttons */
  case FK_DROP: if (down) fx_drop_all(); return;      /* SHIFT + F5: every latched effect lets go */
  case FK_FX: fx_hold(FS_SOFT, fk_bit[k], down); return;   /* effects while held (a double tap latches) */
  case FK_JOB: break;
  default: return;
  }
  if (!down) return;
  switch (k) {
  case 0: cycle_mode(); break;
  case 1: part_undo(sel); break;
  case 2: part_redo(sel); break;
  case 3: mute_toggle(sel); break;
  default: part_clear(sel); break;
  }
}

static int rec_t, rec_shift, ped_t;
void play_pressed(void)                              /* PLAY, SPACE, the DEMO buttons: nothing yet: the demo; during it: take over; else from the top */
{
  demo_tick();
  if (demo_just()) return;                           /* 1.8.3: many a hand clicks twice: the second click ended the demo before
                                                        its first beat, and there was silence (STOP always stops) */
  tape_runs();
  if (demo_on()) { demo_end("YOURS NOW: REC ADDS A LAYER"); return; }
  if (nothing_yet() || nothing_in()) { if (vibe_transport()->has && vibe_transport()->playing) say("THE HOST PLAYS: NO DEMO, REC A LOOP"); else demo_begin(demo_next()); return; }
  fpv_send(C_PLAY, 0, 0, 0, 0, 0);
  muted_says();
}
static void stop_pressed(void)                       /* STOP: the loops, the fields, the demo; and whoever is recording */
{
  int empty = 0, held = 0;
  demo_end(0);
  for (int t = 0; t < FP_PARTS; t++) empty |= fp_st.state[t] == PS_REC && !fp_st.events[t];
  fpv_send(C_STOP, 0, 0, 0, 0, 0);
  if (empty) say("NOTHING WAS PLAYED: NO LOOP");     /* (1.9.3: rest_in, fp_host.c) */
  if (fp_st.running) return;
  /* 1.9.3: STOP while nothing runs: every note lets go, also one whose end never came (a cable pulled out, a DAW that
     forgot it). While loops play the first STOP is theirs, and what a hand holds sounds on over it */
  for (int i = 0; i < FP_TOUCH; i++) held |= CT[i].on;
  release_all(0);
  if (held) say("EVERY NOTE LET GO");
}
void vibe_on_event(const vibe_event *e)
{
  vibe_event ev;
  heard_tick();
  fx_stopped();
  if (!finite_f(e->value)) { ev = *e; ev.value = 0.0f; e = &ev; }   /* 1.3.2: a host's NaN or infinity ends here. As a
                                                        note's velocity it went into the voice's filter, and from
                                                        there into every line that feeds itself: no sound until the
                                                        firmware was loaded again */
  vf_enable(!packs_shown() && !live_shown() && !help);   /* (the PACKS list, the LIVE tab and the controls' pages take DATA,
                                                            ENTER and a tap themselves; 1.8.2: under the controls a tap
                                                            pressed what the page below has there) */
  int id, r = vf_event(e, &id);
  if (r != VF_NO) return;
  switch (e->type) {
  case VIBE_EV_NOTE: {
    int ch = e->midi[0] & 15, src = e->midi[1];
    if (src == VIBE_NOTE_MIDI) midi_in_t = ms_now() | 1u;
    if (note_surf(ch, e->id & 127, e->down, src)) surf_note(ch, e->id & 127, e->down, e->value);
    else keyb_note(ch, e->id & 127, e->down, e->value, src);
    break; }
  case VIBE_EV_MIDI:
    if (e->midi[0] >= 0x80 && e->midi[0] < 0xF0) midi_in(e->midi[0] & 0xF0, e->midi[0] & 15, e->midi[1] & 127, e->midi[2] & 127);
    break;
  case VIBE_EV_PAD: {
    int p = e->id;
    if (p < 0 || p >= 16) break;
    if (e->down) {
      uint64_t now = now_f();
      if (is_surface(9, VIBE_NOTE_MIDI) && ch10_t && !MC[9].nheld && now + 1 - ch10_t < (uint64_t)(SR * 0.05f)) { pad_note[p] = 1; surf_note(9, 36 + p, 1, e->value); break; }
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
    if (!finite_f(v)) break;
    if (e->id <= VE_4) { int p = knob_just(e->id, 0.15f) ? -1 : enc_param(page, shift, e->id); if (p >= 0) { pturn(p, v, 0); param_changed(p); } }
    else if (e->id == VE_A) { static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; select_part((sel + k + 4 * FP_PARTS) % FP_PARTS); } }
    else if (e->id == VE_B) { static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; sound_step(sel, k); state_dirty = 1; } }
    else if (e->id == VE_DATA && help) {               /* the controls' pages, one a step */
      static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; k += help_pg; help_pg = k < 0 ? 0 : k >= help_pages ? help_pages - 1 : k; }
    }
    else if (e->id == VE_DATA && packs_shown()) { static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; packs_data(k); } }
    else if (e->id == VE_DATA && live_shown()) { static float acc; acc += v; int k = (int)acc; if (k) { acc -= k; pk_live_kind(k); } }   /* LIVE: LINE, MIC, GUITAR */
    else if (e->id == VE_DATA) {
      static float acc; acc += v; int k = (int)acc; if (!k) break; acc -= k;
      uint32_t old = 1u << fx_pick();
      pset(P_FXPICK, (float)((fx_pick() + k + FP_FX * 4) % FP_FX));
      if (fx_latch & old) { fx_latch = (fx_latch & ~old) | (1u << fx_pick()); fx_publish(); }   /* a latched pick walks along */
    }
    break; }
  case VIBE_EV_PARAM: if (e->id >= 0 && e->id < P_COUNT) param_changed(e->id); break;
  case VIBE_EV_TRANSPORT:
    if (e->id == VIBE_TRANSPORT_PLAY && !vibe_transport()->has) fpv_send(e->down ? C_PLAY : C_STOP, 0, 0, 0, 0, 0);   /* (with its place: fp_host.c) */
    break;
  case VIBE_EV_CLOCK: fpv_clock(e->value); break;   /* 1.7: CLK IN (fp_host.c leads with it) */
  case VIBE_EV_SAVE: save_state(); keep_save(); break;   /* (a DAW's project, a preset) */
  case VIBE_EV_MEDIA: pk_media_event(e->id); break;
  case VIBE_EV_STAGE: view_stage_event(e); break;
  case VIBE_EV_SYSEX: { const uint8_t *b = vibe_sysex_in(); int n = (int)e->value; if (b && n > 0 && n <= 4096) pad_sysex(b, n); break; }   /* (4096: the SDK's buffer) */
  case VIBE_EV_TOUCH: if (help && e->id == VIBE_TOUCH_DOWN) help_pg = (help_pg + 1) % help_pages;   /* (a tap on the controls: the next page, round) */
    if (!help || e->id == VIBE_TOUCH_UP) view_touch(e->id, VIBE_TOUCH_X(e), VIBE_TOUCH_Y(e)); break;   /* (a finger's end always counts) */
  case VIBE_EV_BUTTON: {
    int b = e->id;
    if (b == VB_SHIFT) { shift = e->down; break; }
    if (b >= VB_F1 && b <= VB_F6) { soft_key(b - VB_F1, e->down); break; }
    if (b >= VB_X1) { if (e->down && b < VB_X1 + 4) knob_push(b - VB_X1); break; }   /* (A's and B's pushes: nothing) */
    if (b == VB_REC) {                               /* REC: the selected part's loop button; SHIFT + REC = mute */
      if (e->down && shift) { mute_toggle(sel); rec_shift = 1; break; }
      if (!e->down && rec_shift) { rec_shift = 0; break; }
      if (e->down) rec_t = sel;
      part_button(rec_t, e->down, 0);
      break;
    }
    if (!e->down) break;
    if (b == VB_HOME) { help = !help; help_pg = 0; break; }
    if (help && (b == VB_LEFT || b == VB_RIGHT || b == VB_DATA_PUSH)) { help_pg = (help_pg + (b == VB_LEFT ? help_pages - 1 : 1)) % help_pages; break; }   /* the controls' other pages */
    if (b == VB_RETURN) { if (help) help = 0; else open_page(PG_PLAY); break; }
    if (b >= VB_K1 && b <= VB_K6) {                  /* a page's key; again: PLAY (SOUND's: its PACKS tab, then LIVE, first) */
      int p = b - VB_K1;
      if (p == PG_SOUND && page == PG_SOUND && !packs_shown() && !live_shown()) { packs_show(1); break; }
      if (p == PG_SOUND && page == PG_SOUND && packs_shown()) { live_show(1); break; }
      if (p == PG_FX && page == PG_FX && mode_now == MODE_FXPAD && !xy_shown()) { xy_show(1); break; }   /* (1.8: FX's FX PAD tab) */
      if (p == PG_PLAY && page == PG_PLAY && first_visit()) { play_pressed(); break; }   /* 1.8.3: the brightest key, and it says PLAY */
      if (page == p) { packs_show(0); xy_show(0); }
      open_page(page == p ? PG_PLAY : p); break;
    }
    if (b == VB_MENU) { open_page(page == PG_SETUP ? PG_PLAY : PG_SETUP); break; }
    if (b == VB_LEFT) { select_part((sel + FP_PARTS - 1) % FP_PARTS); break; }
    if (b == VB_RIGHT) { select_part((sel + 1) % FP_PARTS); break; }
    if (b == VB_PLAY) { if (shift) demo_another(); else play_pressed(); break; }   /* (1.9: SHIFT + PLAY, another demo) */
    if (b == VB_STOP) {
      if (shift) {
        if (armed(clear_all_until)) { demo_end(0); fpv_send(C_CLEAR_ALL, 0, 0, 0, 0, 0); say("EVERY LOOP AND FIELD CLEARED"); clear_all_until = 0; }
        else { clear_all_until = now_f() + (uint64_t)(SR * 2.5f); say("SHIFT+STOP AGAIN: CLEAR ALL"); }
      } else stop_pressed();
      break;
    }
    if (b == VB_DATA_PUSH || b == VB_ENTER) {
      if (shift) { fx_drop_all(); break; }           /* SHIFT + ENTER: every latched effect lets go */
      if (packs_shown()) { packs_enter(); break; }   /* the PACKS list: open, or load into the selected part's slot */
      if (live_shown()) { live_pressed(); break; }   /* LIVE: listen for a take, stop it, or call it off */
      uint32_t m = 1u << fx_pick(); fx_latch ^= m; fx_publish(); say(fx_latch & m ? "FX LATCHED (PRESS AGAIN TO DROP)" : "FX OFF");
      break;
    }
    break; }
  default: break;
  }
  pad_tick();
}

/* a sound that came in from a pack or LIVE: its part plays it (part k's pack slot is k) */
static int pack_busy; static uint32_t live_said;
void live_pressed(void) { demo_end(0); pk_live_toggle(sel); }   /* ENTER on the LIVE tab; the stage's LIVE (the demo stops:
                                                        the take goes into the part you see) */
static void pack_watch(void)
{
  pk_tick();
  for (int k = 0; k < FP_PACKS; k++) {
    uint32_t g = pk_gen(k);
    if (g == pack_seen[k]) continue;
    pack_seen[k] = g;
    if (g && pk.loaded[k]) { sound_set(k, FP_SOUNDS + k); state_dirty = 1; }
  }
  int pb = pk.busy && pk_live_state() != LV_WORK;   /* (a pack's load: LIVE's own work says its own) */
  if (pack_busy && !pb && pk.msg[0]) say(pk.msg);
  pack_busy = pb;
  if (pk.lmsg_seq != live_said) { live_said = pk.lmsg_seq; say(pk.lmsg); }   /* what LIVE says, once */
}

/* 1.7: what CLK IN does, said once as it changes (the header shows its tempo all along) */
static void clk_watch(void)
{
  static int was;
  int c = fpv_clk;
  if (c == was) return;
  char b[48], t[12];
  b[0] = 0;
  if (c == 3) { cat(b, "CLK IN AT ", 48); cat(b, vg_itoa((int)(fpv_clk_bpm + 0.5f), t), 48); cat(b, ": THE LOOPS KEEP THEIR TEMPO", 48); }
  else if (c && !was) { cat(b, "CLK IN LEADS: ", 48); cat(b, vg_itoa((int)(fpv_clk_bpm + 0.5f), t), 48); cat(b, " BPM", 48); }
  else if (c && was == 3) cat(b, "THE LOOPS FOLLOW CLK IN AGAIN", 48);
  else if (!c && !demo_on() && !vibe_transport()->has) cat(b, "CLK IN STOPPED: PLAYING ON", 48);
  if (b[0]) say(b);
  was = c;
}

void vibe_on_draw(uint16_t *fb)
{
  pad_tick();
  clk_watch();
  pack_watch();
  fx_stopped();
  if (toast_t > 0) toast_t--;
  hold_tick();
  demo_tick();
  ptr_tick();
  view_draw(fb);
}

void vibe_on_audio(const float *in, float *out_l, float *out_r, int frames)
{
  if (frames <= 0) return;
  pk_live_audio(in, frames);                         /* LIVE: IN 1 listened to, a take kept (fp_pack.c) */
  if (out_r && out_r != out_l) fpv_audio(out_l, out_r, frames, 0);
  else {
    float rr[256];                                   /* (one output: both sides into it) */
    for (int done = 0; done < frames; ) {
      int n = frames - done > 256 ? 256 : frames - done;
      fpv_audio(out_l + done, rr, n, done);
      for (int i = 0; i < n; i++) out_l[done + i] = 0.5f * (out_l[done + i] + rr[i]);
      done += n;
    }
  }
  fpv_rear();                                        /* 1.6: CV OUT and GATE OUT from the selected part (fp_host.c) */
}
