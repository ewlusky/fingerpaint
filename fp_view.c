/* FINGERPAINT – the pictures: the display's six pages, the FM-1's screen (VIBE FM Link) and the stage, where every
 * touch is a stroke of paint in its part's colour. Control flow only; it reads fp_st and asks main.c to act.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). */
#include "fp_ui.h"

#define STW 960
#define STH 540
static uint16_t stage_px[STW * STH];
static uint16_t link_px[240 * 240];
static float SR = 48000;

/* the display's grid (PLAY) and its part tiles; the stage's canvas and its right column */
#define DG_X 12
#define DG_Y 70
#define DG_S 128
#define DG_C (128.0f / (float)grid_n())             /* a pad of the display's grid */
#define TL_X 150
#define TL_W 80
#define CV_X 20
#define CV_Y 14
#define CV_S 500
#define CV_C ((float)CV_S / (float)grid_n())        /* a pad of the stage's canvas */
#define RP_X 540

static const int CAT_ORDER[CAT_COUNT] = { CAT_KEYS, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_DRUMS };
static int cat_list[CAT_COUNT][8], cat_n[CAT_COUNT];

void view_init(float sample_rate)
{
  SR = sample_rate;
  for (int s = 0; s < FP_SOUNDS; s++) for (int c = 0; c < CAT_COUNT; c++) if (CAT_ORDER[c] == fp_sound_cat(s) && cat_n[c] < 8) cat_list[c][cat_n[c]++] = s;
  vibe_stage(stage_px, STW, STH, BG, 0);             /* the stage: where a host shows one (never needed to play) */
}

/* ================================================================ helpers ======================================== */
static void ring(float cx, float cy, float r, float frac, uint32_t col, uint32_t bg, float th)
{
  const int N = 40;
  for (int i = 0; i < N; i++) {
    float a0 = (float)i / N, a1 = (float)(i + 1) / N;
    float x0 = cx + r * vd_sin(a0), y0 = cy - r * vd_sin(a0 + 0.25f), x1 = cx + r * vd_sin(a1), y1 = cy - r * vd_sin(a1 + 0.25f);
    vg_line(x0, y0, x1, y1, th, a1 <= frac + 0.0001f ? col : bg);
  }
}
static void fit_text(const char *s, int x, int y, int font, uint32_t col, int maxw, int align)
{
  char b[40]; int n = 0;
  for (; s[n] && n < 39; n++) b[n] = s[n];
  b[n] = 0;
  while (n > 1 && vg_text_width(b, font) > maxw) b[--n] = 0;
  vg_text(b, x, y, font, col, align);
}
static void note_name(int n, char *b)
{
  static const char *const NN[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
  char t[8];
  b[0] = 0; cat(b, NN[((n % 12) + 12) % 12], 8); cat(b, vg_itoa(n / 12 - 1, t), 8);
}
static const char *state_name(int t)
{
  int s = fp_st.state[t];
  if (s == PS_EMPTY) return "EMPTY";
  if (s == PS_REC) return fp_st.target[t] ? "CLOSING" : "REC";
  if (s == PS_DUB) return "LAYER";
  if (pget(PM_MUTE(t)) > 0.5f) return "MUTED";
  return fp_st.running ? "PLAY" : "STOPPED";
}
static uint32_t state_col(int t)
{
  int s = fp_st.state[t];
  if (s == PS_REC) return RED;
  if (s == PS_DUB) return ORANGE;
  if (s == PS_EMPTY || pget(PM_MUTE(t)) > 0.5f || !fp_st.running) return DIM;
  return PCOL[t];
}
static float part_frac(int t)
{
  int s = fp_st.state[t];
  if (s == PS_REC) { int tg = fp_st.target[t], M = fp_st.master_len; return tg ? (float)fp_st.rec_frames[t] / tg : M ? (float)(fp_st.rec_frames[t] % M) / M : 1.0f; }
  if (s == PS_EMPTY || !fp_st.len[t]) return 0;
  return (float)fp_st.pos[t] / fp_st.len[t];
}
static void length_text(int t, char *b)              /* "x2 · 3 LAYERS" */
{
  char u[8];
  b[0] = 0;
  if (!fp_st.len[t] || !fp_st.master_len) return;
  int r = (int)((float)fp_st.len[t] / fp_st.master_len + 0.5f);
  cat(b, "x", 24); cat(b, vg_itoa(r < 1 ? 1 : r, u), 24);
  cat(b, " · ", 24); cat(b, vg_itoa(fp_st.takes[t], u), 24); cat(b, fp_st.takes[t] == 1 ? " LAYER" : " LAYERS", 24);
}
static uint32_t mode_col(void) { return mode_now == MODE_DUO ? TEXT : mode_now == MODE_PAINT ? PINK : surface_fx() ? ORANGE : CYAN; }

/* where a sounding voice sits on the grid (u from the left, v from the bottom, in pads), how hard, how loud */
static int voice_uv(int i, float *u, float *v, float *press, float *amp)
{
  int part = fp_st.v_part[i];
  if (part < 0 || part >= FP_PARTS) return -1;
  int note = fp_st.v_note[i];
  note_pos(part, note, fp_st.v_pitch[i], u, v);
  float top = (float)grid_n() - 0.08f;
  *u = vd_clamp(*u, 0.08f, top);
  *v = vd_clamp(*v + fp_st.v_slide[i] * 0.42f, 0.08f, top);
  *press = vd_clamp(fp_st.v_press[i], 0, 1); *amp = vd_clamp(fp_st.v_amp[i], 0, 1);
  return part;
}

/* ---- the paint: where a voice moved, it leaves a stroke that dries away ------------------------------------------ */
typedef struct { float u0, v0, u1, v1, w; uint32_t col; uint64_t born; } seg;
#define NSEG 1024
static seg SEG[NSEG];
static uint32_t seg_n;
static struct { int on, gen; float u, v; uint64_t born; } VL[FP_VOICES];
static void trail_tick(void)
{
  uint64_t now = vibe_frames();
  for (int i = 0; i < FP_VOICES; i++) {
    float u, v, pr, am;
    int part = voice_uv(i, &u, &v, &pr, &am), gen = fp_st.v_gen[i];
    if (part < 0) { VL[i].on = 0; continue; }
    if (!VL[i].on || VL[i].gen != gen) { VL[i].on = 1; VL[i].gen = gen; VL[i].u = u; VL[i].v = v; VL[i].born = now; continue; }
    float du = u - VL[i].u, dv = v - VL[i].v, d2 = du * du + dv * dv;
    if (d2 < 0.0009f) continue;
    if (d2 < 2.6f && am > 0.02f) {                   /* (further: a jump, not a stroke) */
      seg *s = &SEG[seg_n++ % NSEG];
      s->u0 = VL[i].u; s->v0 = VL[i].v; s->u1 = u; s->v1 = v; s->w = 0.07f + 0.22f * pr * (0.4f + 0.6f * am); s->col = PCOL[part]; s->born = now;
    }
    VL[i].u = u; VL[i].v = v;
  }
}

/* ================================================================ the display's pages ============================ */
static uint32_t pad_col(int part, int col, int row, int *lit)
{
  uint32_t c = PCOL[part];
  int n = grid_note(part, col, row);
  *lit = 1;
  if (fp_sound_is_drums(sound_of(part))) {
    int d = ((n - 36) % 16 + 16) % 16;
    static const uint8_t FAM[16] = { 0, 1, 1, 1, 1, 0, 2, 0, 2, 0, 2, 0, 2, 2, 2, 0 };
    return vg_mix(BG, FAM[d] == 0 ? c : FAM[d] == 1 ? TEXT : YELLOW, FAM[d] == 0 ? 0.42f : 0.26f);
  }
  if (is_root(n)) return vg_mix(BG, c, 0.55f);
  static const uint8_t WHITE[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };   /* CHROMATIC: the key's major scale stands out */
  int in = pget(P_SCALE) > 8.5f ? WHITE[(((n - (int)pget(P_KEY)) % 12) + 12) % 12] : in_scale(n);
  if (!in) { *lit = 0; return vg_mix(BG, c, 0.1f); }   /* (ALL NOTES: the notes outside the scale stay dark) */
  return vg_mix(BG, c, 0.24f);
}

static void draw_play(void)
{
  char b[24], u[8];
  int kp = mode_now == MODE_SHAPE ? keys_part() : sel, lit;
  uint32_t fm = (uint32_t)fp_st.fx_active;
  vg_round(DG_X - 2, DG_Y - 1, 132, 130, 6, 0x10101C);
  if (mode_now == MODE_SHAPE && !surface_fx()) {     /* the surface is one pad that shapes what the keys play */
    vg_round(DG_X, DG_Y + 1, 128, 126, 6, vg_mix(BG, PCOL[kp], 0.14f));
    vg_line(DG_X + 64, DG_Y + 8, DG_X + 64, DG_Y + 120, 1, LINE); vg_line(DG_X + 8, DG_Y + 64, DG_X + 120, DG_Y + 64, 1, LINE);
    vg_text("BEND", DG_X + 124, DG_Y + 66, VG_SMALL, DIM, VG_RIGHT); vg_text("BRIGHT", DG_X + 66, DG_Y + 4, VG_SMALL, DIM, VG_LEFT);
    float gx = vd_clamp(tm[TM_GLIDE] / 2.5f, -1, 1), sy = vd_clamp(tm[TM_SLIDE], -1, 1);
    if (tm[TM_PRESS] > 0.01f) vg_circle(DG_X + 64 + gx * 56, DG_Y + 64 - sy * 56, 4 + 10 * tm[TM_PRESS], PCOL[kp]);
  } else {
    int g = grid_n(), cs = (int)DG_C;
    for (int row = 0; row < g; row++) for (int col = 0; col < g; col++) {
      int x = DG_X + (int)(col * DG_C), y = DG_Y + (int)((g - 1 - row) * DG_C);
      if (mode_now == MODE_SHAPE) { int i = (col + row * g) % FP_FX; vg_round(x + 1, y + 1, cs - 1, cs - 1, 4, (fm >> i) & 1 ? FXCOL[i] : vg_mix(BG, FXCOL[i], 0.25f)); }
      else vg_round(x + 1, y + 1, cs - 1, cs - 1, 4, pad_col(sel, col, row, &lit));
    }
  }
  if (mode_now != MODE_SHAPE) for (int i = 0; i < FP_VOICES; i++) {   /* what sounds now, where it sits on the grid */
    float uu, vv, pr, am;
    int part = voice_uv(i, &uu, &vv, &pr, &am);
    if (part < 0 || am < 0.02f) continue;
    float x = DG_X + uu * DG_C, y = DG_Y + ((float)grid_n() - vv) * DG_C, r = 3.0f + 8.0f * pr * (0.3f + 0.7f * am);
    vg_circle(x, y, r, PCOL[part]);
    if (!fp_st.v_loop[i]) vg_circle(x, y, r * 0.4f, 0xFFFFFF);
  }
  for (int t = 0; t < FP_PARTS; t++) {
    int x = TL_X + t * TL_W, cx = x + 38, cy = 104;
    uint32_t c = state_col(t);
    if (t == sel) vg_round(x, 70, 76, 128, 6, PANEL2);
    if (fp_st.state[t] == PS_REC && ((fp_st.blocks >> 6) & 1)) vg_circle(cx, cy, 20, 0x40101A);
    ring((float)cx, (float)cy, 25, part_frac(t), c, LINE, fp_st.state[t] == PS_EMPTY ? 2 : 5);
    vg_text(vg_itoa(t + 1, u), cx, cy - 13, VG_BIG, t == sel ? PCOL[t] : TEXT, VG_CENTER);
    vg_text(state_name(t), cx, 136, VG_SMALL, c, VG_CENTER);
    fit_text(fp_sound_name(sound_of(t)), cx, 152, VG_SMALL, t == sel ? TEXT : DIM, 72, VG_CENTER);
    for (int k = 0; k < fp_st.takes[t] && k < FP_TAKES; k++) vg_circle(x + 9 + k * 7, 180, 2.5f, PCOL[t]);
    if (fp_st.len[t] && fp_st.master_len) { int r = (int)((float)fp_st.len[t] / fp_st.master_len + 0.5f); b[0] = 'x'; b[1] = 0; cat(b, vg_itoa(r < 1 ? 1 : r, u), 24); vg_text(b, x + 72, 172, VG_SMALL, DIM, VG_RIGHT); }
    int m = (int)(fp_st.peak[t] * 46); if (m > 46) m = 46;
    vg_rect(x + 71, 80, 2, 46, LINE); vg_rect(x + 71, 126 - m, 2, m, m > 42 ? RED : PCOL[t]);
  }
}

static void draw_sound(void)
{
  int cur = sound_of(sel);
  for (int c = 0; c < CAT_COUNT; c++) {
    int x = 10 + c * 92;
    vg_text(FP_CAT_NAME[CAT_ORDER[c]], x + 46, 71, VG_SMALL, DIM, VG_CENTER);
    for (int r = 0; r < cat_n[c]; r++) {
      int s = cat_list[c][r], y = 88 + r * 22, on = s == cur;
      vg_round(x + 1, y, 90, 20, 4, on ? PCOL[sel] : PANEL);
      fit_text(fp_sound_name(s), x + 46, y + 3, VG_SMALL, on ? 0x000000 : TEXT, 86, VG_CENTER);
    }
  }
}

static void draw_touch(void)
{
  static const char *const TN[5] = { "STRIKE", "PRESS", "GLIDE", "SLIDE", "LIFT" };
  static const char *const TD[5] = { "how hard a note begins", "swell · vibrato · bow · roll", "bends the pitch", "the filter, the timbre", "how fast a note ends" };
  static const uint32_t TC[5] = { YELLOW, PINK, CYAN, GREEN, VIOLET };
  vg_round(12, 72, 456, 124, 8, PANEL);
  for (int i = 0; i < 5; i++) {
    int y = 76 + i * 24, bip = i == TM_GLIDE || i == TM_SLIDE;
    float v = i == TM_GLIDE ? vd_clamp(tm[i] / 12.0f, -1, 1) : vd_clamp(tm[i], bip ? -1.0f : 0.0f, 1);
    vg_text(TN[i], 22, y + 3, VG_BOLD, TC[i], VG_LEFT);
    vg_round(88, y + 5, 200, 12, 4, BG);
    if (bip) { int m = 188, e = 188 + (int)(v * 98); vg_rect(e < m ? e : m, y + 7, e < m ? m - e : e - m + 2, 8, TC[i]); }
    else vg_rect(90, y + 7, (int)(v * 196), 8, TC[i]);
    vg_text(TD[i], 300, y + 3, VG_SMALL, DIM, VG_LEFT);
  }
}

static void draw_loop(void)
{
  char b[24], u[8];
  for (int t = 0; t < FP_PARTS; t++) {
    int x = 10 + t * 115;
    float cx = x + 56, cy = 114;
    uint32_t c = state_col(t);
    if (t == sel) vg_round(x + 2, 72, 109, 126, 8, PANEL2);
    if (fp_st.state[t] == PS_REC && ((fp_st.blocks >> 6) & 1)) vg_circle(cx, cy, 30, 0x40101A);
    ring(cx, cy, 36, part_frac(t), c, LINE, fp_st.state[t] == PS_EMPTY ? 2 : 6);
    vg_text(vg_itoa(t + 1, u), (int)cx, (int)cy - 25, VG_BIG, t == sel ? PCOL[t] : TEXT, VG_CENTER);
    vg_text(state_name(t), (int)cx, (int)cy + 1, VG_SMALL, c, VG_CENTER);
    fit_text(fp_sound_name(sound_of(t)), (int)cx, 157, VG_SMALL, t == sel ? TEXT : DIM, 100, VG_CENTER);
    length_text(t, b); vg_text(b, (int)cx, 175, VG_SMALL, DIM, VG_CENTER);
    int m = (int)(fp_st.peak[t] * 70); if (m > 70) m = 70;
    vg_rect(x + 104, 80, 4, 72, LINE); vg_rect(x + 104, 152 - m, 4, m, m > 64 ? RED : PCOL[t]);
  }
}

static void draw_fx(void)
{
  int pick = fx_pick(); uint32_t m = (uint32_t)fp_st.fx_active;
  char u[8];
  for (int i = 0; i < FP_FX; i++) {
    int c = i % 4, r = i / 4, x = 12 + c * 115, y = 72 + r * 32, on = (m >> i) & 1;
    vg_round(x, y, 109, 29, 6, on ? FXCOL[i] : PANEL);
    if (i == pick) vg_frame(x, y, 109, 29, 2, TEXT);
    vg_text(vg_itoa(i + 1, u), x + 6, y + 7, VG_SMALL, on ? 0x000000 : DIM, VG_LEFT);
    if ((fx_latch >> i) & 1) vg_circle(x + 100, y + 9, 3, on ? 0x000000 : YELLOW);
    vg_text(FP_FX_NAME[i], x + 58, y + 7, VG_BOLD, on ? 0x000000 : TEXT, VG_CENTER);
  }
}

static void draw_setup(void)
{
  char b[96], t[12];
  vg_round(12, 72, 456, 124, 8, PANEL);
  vg_text("MODE", 22, 78, VG_BOLD, mode_col(), VG_LEFT);
  vg_text(mode_now == MODE_DUO ? "DUO: the pad and the keys both play" : mode_now == MODE_PAINT ? "PAINT: the pad plays, the keys loop and punch"
          : surface_fx() ? "SHAPE FX: the keys play, the pad punches effects" : "SHAPE: the keys play, the pad bends and swells them", 84, 78, VG_SMALL, TEXT, VG_LEFT);
  int n = 0; for (int c = 0; c < 16; c++) n += (mpe_seen >> c) & 1;
  b[0] = 0;
  if (n) { cat(b, vg_itoa(n, t), 96); cat(b, n == 1 ? " channel played · glide reaches " : " channels played · glide reaches ", 96); value_text(P_BEND, t); cat(b, t, 96); cat(b, bend_from_surface ? " st (it said so)" : " st", 96); }
  else cat(b, "nothing yet: channel 1 = the keys, 2-16 = the pad's fingers", 96);
  vg_text("PAD", 22, 98, VG_BOLD, n ? GREEN : DIM, VG_LEFT); vg_text(b, 84, 98, VG_SMALL, n ? TEXT : DIM, VG_LEFT);
  vg_text("PAINT", 22, 118, VG_BOLD, PINK, VG_LEFT);
  vg_text("keys C D E F loop · C# D# F# G# mute · G undo · A up: effects", 84, 118, VG_SMALL, DIM, VG_LEFT);
  b[0] = 0; cat(b, "sound out ", 96); cat(b, vg_itoa(vibe_latency_out(), t), 96); cat(b, " frames late: layers land where you heard them", 96);
  vg_text("TIME", 22, 138, VG_BOLD, DIM, VG_LEFT); vg_text(b, 84, 138, VG_SMALL, DIM, VG_LEFT);
  b[0] = 0; cat(b, "part ", 96); cat(b, vg_itoa(sel + 1, t), 96); cat(b, " holds ", 96); cat(b, vg_itoa(fp_st.events[sel], t), 96); cat(b, " of ", 96); cat(b, vg_itoa(FP_EVMAX, t), 96); cat(b, " moves · ", 96);
  cat(b, vg_itoa(fp_st.voices, t), 96); cat(b, " voices sound", 96);
  vg_text("LOOPS", 22, 158, VG_BOLD, DIM, VG_LEFT); vg_text(b, 84, 158, VG_SMALL, DIM, VG_LEFT);
  vg_text("FINGERPAINT 1.0.1 · MIT · built with the VIBE FM SDK", 458, 178, VG_SMALL, 0x5A5880, VG_RIGHT);
}

/* the FM-1 (VIBE FM Link): a 240 x 240 picture of the four parts for its screen */
static int link_on = -1;
static void draw_link(void)
{
  int want = pget(P_LINKPIC) < 0.5f;
  if (!want) { if (link_on != 0) { vibe_link_screen(0); link_on = 0; } return; }
  link_on = 1;
  char b[24], t8[8];
  vg_begin_size(link_px, 240, 240);
  vg_clear(BG);
  int w = vg_text("FINGER", 8, 4, VG_BOLD, PINK, VG_LEFT); vg_text("PAINT", 8 + w, 4, VG_BOLD, TEXT, VG_LEFT);
  vg_text(mode_name(), 232, 4, VG_BOLD, mode_col(), VG_RIGHT);
  for (int t = 0; t < FP_PARTS; t++) {
    int cx = 60 + (t % 2) * 120, cy = 68 + (t / 2) * 98;
    uint32_t c = state_col(t);
    if (t == sel) vg_round(cx - 56, cy - 44, 112, 94, 8, PANEL2);
    ring((float)cx, (float)cy, 30, part_frac(t), c, LINE, fp_st.state[t] == PS_EMPTY ? 2 : 6);
    vg_text(vg_itoa(t + 1, t8), cx, cy - 22, VG_BIG, t == sel ? PCOL[t] : TEXT, VG_CENTER);
    vg_text(state_name(t), cx, cy + 2, VG_SMALL, c, VG_CENTER);
    fit_text(fp_sound_name(sound_of(t)), cx, cy + 33, VG_SMALL, t == sel ? TEXT : DIM, 106, VG_CENTER);
  }
  vg_rect(0, 218, 240, 22, PANEL);
  b[0] = 0; cat(b, PAGE_NAME[page], 24);
  uint32_t fm = (uint32_t)fp_st.fx_active;
  if (fm) { int i = 0; while (i < FP_FX && !((fm >> i) & 1)) i++; if (i < FP_FX) { b[0] = 0; cat(b, FP_FX_NAME[i], 24); } }
  vg_text(b, 8, 222, VG_SMALL, fm ? ORANGE : PAGE_COL[page], VG_LEFT);
  if (fp_st.master_len) { b[0] = 0; cat(b, vg_itoa((int)(fp_st.bpm + 0.5f), t8), 24); cat(b, " BPM", 24); vg_text(b, 232, 222, VG_SMALL, DIM, VG_RIGHT); }
  vibe_link_screen(link_px);
}

static const char *const HELP_MAIN[] = {
  "PAD (MPE)", "strike · press · glide · slide · lift", "KEYS", "DUO, SHAPE: notes · PAINT: loop + punch",
  "F1 MODE", "DUO · PAINT · SHAPE · SHAPE FX", "REC", "rec / play / new layer (hold 1 s: undo)",
  "SHIFT + F1-F4", "the four parts' loop buttons", "SHIFT + REC", "mute the part",
  "PLAY · STOP", "all loops from the top · stop", "SHIFT + STOP twice", "clear every loop",
  "PADS 1-16", "punch-in effects (double tap: latch)", "F5 · DATA PUSH", "punch the picked effect · latch it",
  "DATA", "pick the effect", "A · B", "the part · its sound",
  "ENCODERS 1-4", "the four values (SHIFT: more)", "F2 F3 F4 F6", "undo · redo · mute · clear (twice)",
  "PEDAL", "the loop button · expression: FX depth", "PAINT: KEYS C D E F", "loop buttons (black keys: mute, G: undo)",
  "PAINT: KEYS A UP", "the sixteen effects", "K1-K6", "PLAY SOUND TOUCH LOOP FX SETUP",
  "TOUCH", "the grid plays · tabs · tiles · values" };
static const char *const HELP_PAGE[] = {
  "ENCODERS 1-4", "the values shown (SHIFT: second row)", "A · B", "the part · its sound",
  "PAD · KEYS", "play (F1: who plays what)", "PADS 1-16", "punch-in effects",
  "REC", "rec / play / new layer (hold: undo)", "F1-F6", "as written above them",
  "RETURN", "back to PLAY", "TAP", "a tab opens it · a tile picks it" };

void view_draw(uint16_t *fb)
{
  char b[48], t[16];
  trail_tick();

  /* lights */
  uint32_t fm = (uint32_t)fp_st.fx_active;
  for (int i = 0; i < 16; i++) vibe_led_pad(i, FXCOL[i], (fm >> i) & 1 ? 1.0f : 0.16f);
  for (int k = 0; k < 6; k++) { vibe_label(VB_F1 + k, soft_cap(k)); vibe_label(VB_K1 + k, PAGE_NAME[k]); vibe_led_button(VB_K1 + k, PAGE_COL[k], k == page ? 1.0f : 0.15f); }
  int anyrec = 0, anydub = 0; for (int i = 0; i < FP_PARTS; i++) { anyrec |= fp_st.state[i] == PS_REC; anydub |= fp_st.state[i] == PS_DUB; }
  vibe_led_button(VB_REC, anyrec ? RED : ORANGE, anyrec || anydub ? 1.0f : 0.1f);
  vibe_led_button(VB_PLAY, GREEN, fp_st.running && fp_st.master_len ? 1.0f : 0.1f);

  draw_link();
  vg_begin(fb);

  if (help) {
    if (page == PG_PLAY || page == PG_LOOP || page == PG_FX) vg_controls("FINGERPAINT", HELP_MAIN, sizeof HELP_MAIN / sizeof HELP_MAIN[0] / 2);
    else vg_controls(PAGE_NAME[page], HELP_PAGE, sizeof HELP_PAGE / sizeof HELP_PAGE[0] / 2);
    return;
  }

  vg_clear(BG);
  /* header: the name, the selected part and its sound, the mode, the tempo the first loop made */
  int tw = vg_text("FINGER", 12, 7, VG_BIG, PINK, VG_LEFT); tw += vg_text("PAINT", 12 + tw, 7, VG_BIG, TEXT, VG_LEFT);
  if (toast_t > 0) vg_text(toast, 24 + tw, 12, vg_text_width(toast, VG_MED) > 440 - tw ? VG_SMALL : VG_MED, YELLOW, VG_LEFT);
  else {
    b[0] = (char)('1' + sel); b[1] = 0; cat(b, " ", 48); cat(b, fp_sound_name(sound_of(sel)), 48);
    int room = 376 - (24 + tw);
    vg_text(b, 24 + tw, vg_text_width(b, VG_BIG) > room ? 12 : 7, vg_text_width(b, VG_BIG) > room ? VG_MED : VG_BIG, PCOL[sel], VG_LEFT);
    vg_text(mode_name(), 468, 4, VG_MED, mode_col(), VG_RIGHT);
    if (fm) { int i = 0; while (i < FP_FX - 1 && !((fm >> i) & 1)) i++; vg_text(FP_FX_NAME[i], 468, 21, VG_SMALL, ORANGE, VG_RIGHT); }   /* an effect is held */
    else if (fp_st.master_len) { b[0] = 0; cat(b, vg_itoa((int)(fp_st.bpm + 0.5f), t), 48); cat(b, " BPM", 48); vg_text(b, 468, 21, VG_SMALL, fp_st.running ? TEXT : DIM, VG_RIGHT); }
    else vg_text("NO LOOP YET", 468, 21, VG_SMALL, DIM, VG_RIGHT);
  }
  /* tabs */
  for (int i = 0; i < PG_COUNT; i++) {
    int w = 460 / PG_COUNT, x = 10 + i * w;
    vg_round(x, 41, w - 4, 26, 5, i == page ? PAGE_COL[i] : PANEL);
    vg_text(PAGE_NAME[i], x + (w - 4) / 2, 46, VG_MED, i == page ? 0x000000 : DIM, VG_CENTER);
  }
  switch (page) {
  case PG_PLAY: draw_play(); break;
  case PG_SOUND: draw_sound(); break;
  case PG_TOUCH: draw_touch(); break;
  case PG_LOOP: draw_loop(); break;
  case PG_FX: draw_fx(); break;
  default: draw_setup(); break;
  }
  /* the four values */
  vf_begin();
  for (int c = 0; c < 4; c++) {
    int p = enc_param(page, shift, c), x = 10 + c * 115;
    vg_round(x + 2, 202, 109, 76, 6, PANEL);
    if (p < 0) { vibe_link_encoder(VE_1 + c, "", ""); continue; }
    value_text(p, b);
    const char *nm = PARAMS[p].name;
    if (nm[0] == 'P' && nm[1] >= '1' && nm[1] <= '4' && nm[2] == ' ') nm += 3;
    float v01 = (pget(p) - PARAMS[p].min) / (PARAMS[p].max - PARAMS[p].min);
    uint32_t col = page == PG_LOOP ? PCOL[c] : p >= P_PART0 || (p >= P_MIX && p < P_SELECT) ? PCOL[sel] : PAGE_COL[page];
    vg_text(nm, x + 10, 207, VG_SMALL, DIM, VG_LEFT);
    vg_text(b, x + 10, 226, vg_text_width(b, VG_BIG) > 96 ? VG_MED : VG_BIG, TEXT, VG_LEFT);
    int bip = PARAMS[p].min < 0;
    vg_rect(x + 10, 262, 93, 5, LINE);
    if (bip) { int m = x + 56, e = x + 10 + (int)(93 * vd_clamp(v01, 0, 1)); vg_rect(e < m ? e : m, 262, e < m ? m - e : e - m + 1, 5, col); }
    else vg_rect(x + 10, 262, (int)(93 * vd_clamp(v01, 0, 1)), 5, col);
    vibe_led_ring(VE_1 + c, vd_clamp(v01, 0, 1), bip);
    vibe_link_encoder(VE_1 + c, nm, b);
    vf_encoder(VE_1 + c, x + 2, 202, 109, 76);
  }
  if (shift) vg_text("SHIFT", 470, 188, VG_SMALL, YELLOW, VG_RIGHT);
  vibe_link_page(PAGE_NAME[page]);
  b[0] = (char)('1' + sel); b[1] = 0; vibe_link_encoder(VE_A, "PART", b);
  vibe_link_encoder(VE_B, "SOUND", fp_sound_name(sound_of(sel)));
  vibe_link_encoder(VE_DATA, "FX", FP_FX_NAME[fx_pick()]);
  vibe_led_ring(VE_A, sel / 3.0f, 0); vibe_led_ring(VE_B, (float)sound_of(sel) / (FP_SOUNDS - 1), 0);
  vibe_led_ring(VE_DATA, fx_pick() / (float)(FP_FX - 1), 0);
  /* soft keys */
  for (int k = 0; k < 6; k++) {
    int x = k * 80, on = soft_on(k);
    uint32_t oc = k == 4 || page == PG_FX ? ORANGE : k == 3 ? DIM : k == 2 ? GREEN : PAGE_COL[page];
    vg_round(x + 3, 285, 74, 31, 5, on && k != 2 ? oc : PANEL);
    if ((k == 4 && page != PG_FX) || (k == 5 && page == PG_FX)) {   /* the effect it punches, above its name */
      fit_text(FP_FX_NAME[fx_pick()], x + 40, 286, VG_SMALL, on ? 0x000000 : ORANGE, 72, VG_CENTER);
      vg_text("PUNCH", x + 40, 300, VG_BOLD, on ? 0x000000 : TEXT, VG_CENTER);
    } else if (k == 0 && page != PG_FX) {
      vg_text(mode_name(), x + 40, 286, VG_SMALL, mode_col(), VG_CENTER);
      vg_text("MODE", x + 40, 300, VG_BOLD, TEXT, VG_CENTER);
    } else vg_text(soft_cap(k), x + 40, 293, VG_BOLD, k == 2 && page != PG_FX ? (on ? TEXT : 0x5A5880) : on ? 0x000000 : TEXT, VG_CENTER);
    vf_key(VB_F1 + k, x + 3, 285, 74, 31);
  }
  vf_end(YELLOW);
}

/* ---- clicks and fingers on the display -------------------------------------------------------------------------- */
static int tdrag = -1, tdrag_y, t_tile = -1;
static void tile_tap(int t)                          /* a part's tile: the first tap selects it, the next is its loop button */
{
  if (t < 0 || t >= FP_PARTS) return;
  if (t != sel) { select_part(t); return; }
  t_tile = t; part_button(t, 1, shift);
}
void view_touch(int id, int x, int y)
{
  if (id == VIBE_TOUCH_DOWN) {
    tdrag = -1;
    if (y >= 40 && y < 68) { int w = 460 / PG_COUNT, i = (x - 10) / w; if (x >= 10 && i >= 0 && i < PG_COUNT) open_page(i); return; }
    if (y < 40) { if (x > 380) cycle_mode(); else if (x > 150) select_part((sel + 1) % FP_PARTS); return; }
    if (y >= 70 && y < 200) {
      switch (page) {
      case PG_PLAY:
        if (x >= DG_X && x < DG_X + DG_S) ptr_down(10, (float)(x - DG_X) / DG_C, (float)(DG_Y + DG_S - y) / DG_C);
        else if (x >= TL_X) tile_tap((x - TL_X) / TL_W);
        break;
      case PG_SOUND: { int c = (x - 10) / 92, r = (y - 88) / 22; if (x >= 10 && c < CAT_COUNT && y >= 88 && r < cat_n[c]) sound_set(sel, cat_list[c][r]); break; }
      case PG_LOOP: if (x >= 10 && x < 470) tile_tap((x - 10) / 115); break;
      case PG_FX: { int c = (x - 12) / 115, r = (y - 72) / 32; if (x >= 12 && c < 4 && r >= 0 && r < 4) pset(P_FXPICK, (float)(r * 4 + c)); break; }
      default: break;
      }
      return;
    }
    if (y >= 202 && y < 280 && x >= 10 && x < 470) { tdrag = (x - 10) / 115; tdrag_y = y; }
  } else if (id == VIBE_TOUCH_MOVE) {
    if (ptr_is_on(10)) ptr_move(10, (float)(x - DG_X) / DG_C, (float)(DG_Y + DG_S - y) / DG_C);
    else if (tdrag >= 0 && tdrag < 4) {
      int p = enc_param(page, shift, tdrag);
      if (p >= 0 && y != tdrag_y) { pturn(p, (float)(tdrag_y - y) * 0.5f, 0); param_changed(p); }
      tdrag_y = y;
    }
  } else {
    if (ptr_is_on(10)) ptr_up(10);
    if (t_tile >= 0) { part_button(t_tile, 0, 0); t_tile = -1; }
    tdrag = -1;
  }
}

/* ================================================================ the stage (SDK 23) ============================= */
/* Beside the device where a host can show it (the plugin, the web player): the pad as a canvas you can play with a
   mouse or fingers – drag sideways to glide, up and down to slide, the wheel to press – and the loops as paint.
   Every element is one base control and says which: the canvas = the PLAY page's grid (and the pad itself), a part's
   tile = SHIFT + F1-F4, an effect = its pad 1-16, the mode = F1, the sound = B. Nothing works only here. */
enum { SH_NONE, SH_CANVAS, SH_PREV, SH_NEXT, SH_MODE, SH_PART = SH_MODE + 4, SH_FX = SH_PART + FP_PARTS };
static int st_ptr[10], st_shift[10];
static int xp_on; static float xp_x, xp_y;            /* SHAPE: a pointer on the field, and where */
static int stage_hit(int x, int y)
{
  if (x >= CV_X && x < CV_X + CV_S && y >= CV_Y && y < CV_Y + CV_S) return SH_CANVAS;
  if (x < RP_X || x >= RP_X + 400) return SH_NONE;
  if (y >= 58 && y < 88) return SH_MODE + (x - RP_X) / 100;
  if (y >= 92 && y < 122) return x < RP_X + 200 ? SH_PREV : SH_NEXT;
  if (y >= 126 && y < 286) { int c = (x - RP_X) / 204, r = (y - 126) / 84; if ((x - RP_X) % 204 < 196 && (y - 126) % 84 < 76) return SH_PART + r * 2 + c; }
  if (y >= 294 && y < 478) { int c = (x - RP_X) / 101, r = (y - 294) / 46; if (c < 4 && r < 4 && (y - 294) % 46 < 42) return SH_FX + r * 4 + c; }
  return SH_NONE;
}
void view_stage_event(const vibe_event *e)
{
  int pt = e->midi[0] < 10 ? e->midi[0] : 9, x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e);
  float u = (float)(x - CV_X) / CV_C, v = (float)(CV_Y + CV_S - y) / CV_C;
  if (e->id == VIBE_STAGE_WHEEL) { ptr_wheel(e->value); return; }
  if (e->id == VIBE_STAGE_DOWN) {
    int h = stage_hit(x, y), sh = (e->midi[1] & VIBE_STAGE_MOD_SHIFT) || shift;
    st_ptr[pt] = h; st_shift[pt] = sh;
    if (h == SH_CANVAS) { ptr_down(pt, u, v); xp_on = mode_now == MODE_SHAPE && !surface_fx(); xp_x = (float)x; xp_y = (float)y; }
    else if (h >= SH_FX) fx_hold(FS_STAGE, h - SH_FX, 1);
    else if (h >= SH_PART) part_button(h - SH_PART, 1, sh);
    else if (h >= SH_MODE) { int m = h - SH_MODE; set_mode(m == 0 ? MODE_DUO : m == 1 ? MODE_PAINT : MODE_SHAPE, m == 3); }
    else if (h == SH_PREV) sound_step(sel, -1);
    else if (h == SH_NEXT) sound_step(sel, 1);
  } else if (e->id == VIBE_STAGE_MOVE) {
    if (st_ptr[pt] == SH_CANVAS) { ptr_move(pt, u, v); xp_x = (float)x; xp_y = (float)y; }
  } else if (e->id == VIBE_STAGE_UP) {
    int h = st_ptr[pt]; st_ptr[pt] = SH_NONE;
    if (h == SH_CANVAS) { ptr_up(pt); xp_on = 0; }
    else if (h >= SH_FX) fx_hold(FS_STAGE, h - SH_FX, 0);
    else if (h >= SH_PART) part_button(h - SH_PART, 0, st_shift[pt]);
  }
}

#define SX(u) (CV_X + (u) * CV_C)
#define SY(v) (CV_Y + ((float)grid_n() - (v)) * CV_C)
void vibe_on_stage(uint16_t *fbs, int w, int h)
{
  (void)fbs; (void)w; (void)h;
  char b[48], u8[12];
  uint32_t fm = (uint32_t)fp_st.fx_active;
  int kp = keys_part(), lit;
  vg_clear(BG);

  /* ---- the canvas ---------------------------------------------------------------------------------------------- */
  int g = grid_n(), cs = (int)CV_C;
  uint64_t now = vibe_frames();
  vg_round(CV_X - 6, CV_Y - 6, CV_S + 12, CV_S + 12, 16, 0x10101C);
  if (mode_now == MODE_SHAPE && !surface_fx()) {
    /* the surface is one field that shapes what the keys play; under it the notes that sound, from low to high */
    vg_round(CV_X + 4, CV_Y + 4, CV_S - 8, 392, 14, vg_mix(BG, PCOL[kp], 0.13f));
    vg_line(CV_X + 250, CV_Y + 66, CV_X + 250, CV_Y + 350, 2, LINE); vg_line(CV_X + 30, CV_Y + 200, CV_X + 470, CV_Y + 200, 2, LINE);
    vg_text("THE PAD SHAPES WHAT THE KEYS PLAY", CV_X + 250, CV_Y + 16, VG_BOLD, TEXT, VG_CENTER);
    vg_text("BEND UP  >", CV_X + 480, CV_Y + 206, VG_BOLD, DIM, VG_RIGHT); vg_text("<  BEND DOWN", CV_X + 20, CV_Y + 206, VG_BOLD, DIM, VG_LEFT);
    vg_text("BRIGHTER", CV_X + 258, CV_Y + 44, VG_BOLD, DIM, VG_LEFT); vg_text("DARKER", CV_X + 258, CV_Y + 336, VG_BOLD, DIM, VG_LEFT);
    vg_text("press = swell  ·  with a mouse: hold = swell, wheel = press", CV_X + 250, CV_Y + 370, VG_SMALL, DIM, VG_CENTER);
    float px = 0, py = 0, pp = tm[TM_PRESS];
    int show = 0;
    if (xp_on) { px = xp_x; py = xp_y; show = 1; if (pp < 0.3f) pp = 0.3f; }
    else if (pp > 0.01f) { px = CV_X + 250 + vd_clamp(tm[TM_GLIDE] / 2.5f, -1, 1) * 200; py = CV_Y + 200 - vd_clamp(tm[TM_SLIDE], -1, 1) * 140; show = 1; }
    if (show) {
      px = vd_clamp(px, CV_X + 44, CV_X + 456); py = vd_clamp(py, CV_Y + 44, CV_Y + 356);
      vg_circle(px, py, 14 + 26 * pp, vg_mix(BG, PCOL[kp], 0.5f)); vg_circle(px, py, 6 + 14 * pp, PCOL[kp]); vg_circle(px, py, 3 + 4 * pp, 0xFFFFFF);
    }
    vg_round(CV_X + 4, CV_Y + 404, CV_S - 8, 92, 14, 0x15152A);
    for (int o = 0; o <= 5; o++) {
      int x = CV_X + 20 + o * 92;
      vg_rect(x, CV_Y + 414, 1, 72, LINE);
      b[0] = 'C'; b[1] = 0; cat(b, vg_itoa(o + 2, u8), 8); vg_text(b, x + 5, CV_Y + 472, VG_SMALL, 0x5A5880, VG_LEFT);
    }
    for (int i = 0; i < FP_VOICES; i++) {
      int part = fp_st.v_part[i];
      float am = vd_clamp(fp_st.v_amp[i], 0, 1), pr = vd_clamp(fp_st.v_press[i], 0, 1);
      if (part < 0 || part >= FP_PARTS || am < 0.015f) continue;
      float x = CV_X + 20 + vd_clamp((fp_st.v_pitch[i] - 36.0f) / 60.0f, 0, 1) * 460.0f, y = CV_Y + 442 - fp_st.v_slide[i] * 16.0f;
      float r = 5.0f + 13.0f * pr * (0.3f + 0.7f * am) + 4.0f * am;
      vg_circle(x, y, r + 5, vg_mix(0x15152A, PCOL[part], 0.45f)); vg_circle(x, y, r, PCOL[part]);
      if (!fp_st.v_loop[i]) vg_circle(x, y, r * 0.42f, 0xFFFFFF);
    }
  } else {
    int drums = fp_sound_is_drums(sound_of(sel));
    for (int row = 0; row < g; row++) for (int col = 0; col < g; col++) {
      int x = CV_X + (int)(col * CV_C), y = CV_Y + (int)((g - 1 - row) * CV_C);
      if (mode_now == MODE_SHAPE) {
        int i = (col + row * g) % FP_FX, on = (fm >> i) & 1;
        vg_round(x + 4, y + 4, cs - 8, cs - 8, 12, on ? FXCOL[i] : vg_mix(BG, FXCOL[i], 0.22f));
        fit_text(FP_FX_NAME[i], x + cs / 2, y + cs / 2 - 8, VG_BOLD, on ? 0x000000 : TEXT, cs - 14, VG_CENTER);
        continue;
      }
      uint32_t pc = pad_col(sel, col, row, &lit);
      vg_round(x + 4, y + 4, cs - 8, cs - 8, 12, pc);
      int n = grid_note(sel, col, row);
      if (drums) fit_text(fp_drum_name(sound_of(sel), n), x + cs / 2, y + cs - 26, VG_SMALL, vg_mix(pc, TEXT, 0.6f), cs - 14, VG_CENTER);
      else { note_name(n, b); vg_text(b, x + 12, y + cs - 24, VG_SMALL, vg_mix(pc, TEXT, lit ? 0.55f : 0.25f), VG_LEFT); }
    }
  }
  /* the paint: strokes drying, then every voice that sounds now (the selected part's, the loops', the keys') */
  if (mode_now != MODE_SHAPE) {
    float life = 1.8f * SR;
    int n = seg_n < NSEG ? (int)seg_n : NSEG;
    for (int k = 0; k < n; k++) {
      const seg *sg = &SEG[(seg_n - (uint32_t)n + (uint32_t)k) % NSEG];
      float t = (float)(now - sg->born) / life;
      if (t >= 1 || t < 0) continue;
      float wd = sg->w * 100.0f * (1.0f - t); if (wd < 1.5f) wd = 1.5f;
      uint32_t col = t < 0.12f ? vg_mix(0xFFFFFF, sg->col, t / 0.12f) : vg_mix(sg->col, 0x202034, (t - 0.12f) * 0.75f);
      vg_line(SX(sg->u0), SY(sg->v0), SX(sg->u1), SY(sg->v1), wd, col);
      vg_circle(SX(sg->u1), SY(sg->v1), wd * 0.5f, col);
    }
    for (int i = 0; i < FP_VOICES; i++) {
      float uu, vv, pr, am;
      int part = voice_uv(i, &uu, &vv, &pr, &am);
      if (part < 0 || am < 0.015f) continue;
      float age = VL[i].on ? (float)(now - VL[i].born) / SR : 1.0f, pop = age < 0.12f ? 1.0f + 0.45f * (1.0f - age / 0.12f) : 1.0f;
      float r = (8.0f + 24.0f * pr * (0.3f + 0.7f * am) + 6.0f * am) * pop, x = SX(uu), y = SY(vv);
      vg_circle(x, y, r + 7, vg_mix(0x10101C, PCOL[part], 0.45f));
      vg_circle(x, y, r, PCOL[part]);
      if (!fp_st.v_loop[i]) vg_circle(x, y, r * 0.42f, 0xFFFFFF);
    }
  }
  /* the beats of the first loop, the one playing lit */
  int nb = fp_st.beats, M = fp_st.master_len;
  if (nb > 0 && M > 0 && nb <= 64) {
    int ref = -1; for (int t = 0; t < FP_PARTS; t++) if (fp_st.len[t] >= M) { ref = t; break; }
    int cur = ref >= 0 ? (int)((float)(fp_st.pos[ref] % M) / M * nb) : -1;
    float dw = 500.0f / nb;
    for (int i = 0; i < nb; i++) vg_round(CV_X + (int)(i * dw) + 2, 524, (int)dw - 4, 8, 3, i == cur && fp_st.running ? TEXT : (i % 4 == 0 ? LINE : PANEL));
  } else vg_text("play the pad, the keys or this grid · REC keeps it as a loop", CV_X + 250, 521, VG_SMALL, 0x5A5880, VG_CENTER);

  /* ---- the right column ---------------------------------------------------------------------------------------- */
  int tw = vg_text("FINGER", RP_X, 4, VG_BIG | VG_X2, PINK, VG_LEFT); tw += vg_text("PAINT", RP_X + tw, 4, VG_BIG | VG_X2, TEXT, VG_LEFT);
  (void)tw;
  if (fp_st.master_len) { vg_text(vg_itoa((int)(fp_st.bpm + 0.5f), u8), 940, 8, VG_BIG, fp_st.running ? TEXT : DIM, VG_RIGHT); vg_text("BPM", 940, 32, VG_SMALL, DIM, VG_RIGHT); }
  /* the mode (F1) */
  static const char *const MN[4] = { "DUO", "PAINT", "SHAPE", "SHAPE FX" };
  int mi = mode_now == MODE_DUO ? 0 : mode_now == MODE_PAINT ? 1 : surface_fx() ? 3 : 2;
  for (int i = 0; i < 4; i++) {
    vg_round(RP_X + i * 100, 58, 96, 28, 8, i == mi ? mode_col() : PANEL);
    vg_text(MN[i], RP_X + i * 100 + 48, 64, VG_BOLD, i == mi ? 0x000000 : DIM, VG_CENTER);
  }
  /* the selected part's sound (B) – or what was just done */
  vg_round(RP_X, 92, 396, 28, 8, PANEL);
  if (toast_t > 0) fit_text(toast, RP_X + 198, 98, VG_BOLD, YELLOW, 380, VG_CENTER);
  else {
    vg_text("<", RP_X + 12, 98, VG_BOLD, DIM, VG_LEFT); vg_text(">", RP_X + 384, 98, VG_BOLD, DIM, VG_RIGHT);
    b[0] = 0; cat(b, "PART ", 48); cat(b, vg_itoa(sel + 1, u8), 48); cat(b, "  ·  ", 48); cat(b, fp_sound_name(sound_of(sel)), 48); cat(b, "  ·  ", 48); cat(b, FP_CAT_NAME[fp_sound_cat(sound_of(sel))], 48);
    vg_text(b, RP_X + 198, 98, VG_BOLD, PCOL[sel], VG_CENTER);
  }
  /* the four parts (SHIFT + F1-F4; the selected one: REC) */
  for (int t = 0; t < FP_PARTS; t++) {
    int x = RP_X + (t % 2) * 204, y = 126 + (t / 2) * 84, cx = x + 40, cy = y + 38;
    uint32_t c = state_col(t);
    vg_round(x, y, 196, 76, 10, t == sel ? PANEL2 : PANEL);
    if (t == sel) vg_frame(x, y, 196, 76, 2, PCOL[t]);
    if (fp_st.state[t] == PS_REC && ((fp_st.blocks >> 6) & 1)) vg_circle(cx, cy, 24, 0x40101A);
    ring((float)cx, (float)cy, 28, part_frac(t), c, LINE, fp_st.state[t] == PS_EMPTY ? 2 : 6);
    vg_text(vg_itoa(t + 1, u8), cx, cy - 13, VG_BIG, t == sel ? PCOL[t] : TEXT, VG_CENTER);
    fit_text(fp_sound_name(sound_of(t)), x + 78, y + 8, VG_BOLD, t == sel ? TEXT : DIM, 104, VG_LEFT);
    vg_text(state_name(t), x + 78, y + 26, VG_MED, c, VG_LEFT);
    length_text(t, b); vg_text(b, x + 78, y + 44, VG_SMALL, DIM, VG_LEFT);
    b[0] = 0; cat(b, "SHIFT+F", 48); cat(b, vg_itoa(t + 1, u8), 48); if (t == sel) cat(b, " · REC", 48);
    vg_text(b, x + 78, y + 58, VG_SMALL, 0x5A5880, VG_LEFT);
    int m = (int)(fp_st.peak[t] * 60); if (m > 60) m = 60;
    vg_rect(x + 186, y + 8, 4, 60, LINE); vg_rect(x + 186, y + 68 - m, 4, m, m > 54 ? RED : PCOL[t]);
  }
  /* the punch-in effects (pads 1-16) */
  for (int i = 0; i < FP_FX; i++) {
    int c = i % 4, r = i / 4, x = RP_X + c * 101, y = 294 + r * 46, on = (fm >> i) & 1;
    vg_round(x, y, 97, 42, 8, on ? FXCOL[i] : PANEL);
    if (i == fx_pick()) vg_frame(x, y, 97, 42, 2, TEXT);
    b[0] = 0; cat(b, "PAD ", 48); cat(b, vg_itoa(i + 1, u8), 48);
    vg_text(b, x + 7, y + 3, VG_SMALL, on ? 0x000000 : vg_mix(PANEL, FXCOL[i], 0.7f), VG_LEFT);
    if ((fx_latch >> i) & 1) vg_text("LATCH", x + 90, y + 3, VG_SMALL, on ? 0x000000 : YELLOW, VG_RIGHT);
    fit_text(FP_FX_NAME[i], x + 48, y + 21, VG_BOLD, on ? 0x000000 : TEXT, 90, VG_CENTER);
  }
  /* the keys: what they do now */
  if (mode_now == MODE_PAINT) {
    static const uint8_t W2K[15] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24 };
    static const uint8_t BK[10] = { 1, 3, 6, 8, 10, 13, 15, 18, 20, 22 }, BW[10] = { 0, 1, 3, 4, 5, 7, 8, 10, 11, 12 };
    for (int i = 0; i < 15; i++) {
      int f = paint_job(W2K[i]), x = RP_X + 3 + i * 26;
      uint32_t c = f < 4 ? (fp_st.state[f] == PS_REC ? RED : fp_st.state[f] == PS_DUB ? ORANGE : PCOL[f]) : f == 8 ? TEXT : FXCOL[f - 16];
      int on = f >= 16 ? (int)((fm >> (f - 16)) & 1) : f < 4 ? fp_st.state[f] != PS_EMPTY : 0;
      vg_round(x, 484, 24, 50, 4, on ? c : vg_mix(BG, c, 0.42f));
      b[0] = 0; if (f < 4) cat(b, vg_itoa(f + 1, u8), 48); else if (f == 8) cat(b, "UN", 48); else cat(b, vg_itoa(f - 15, u8), 48);
      vg_text(b, x + 12, 516, VG_SMALL, on ? 0x000000 : TEXT, VG_CENTER);
    }
    for (int i = 0; i < 10; i++) {
      int f = paint_job(BK[i]), x = RP_X + 3 + BW[i] * 26 + 17;
      uint32_t c = f >= 4 && f < 8 ? PCOL[f - 4] : f >= 16 ? FXCOL[f - 16] : TEXT;
      int on = f >= 16 ? (int)((fm >> (f - 16)) & 1) : f >= 4 && f < 8 ? pget(PM_MUTE(f - 4)) > 0.5f : 0;
      vg_round(x - 1, 483, 18, 30, 4, BG);
      vg_round(x, 484, 16, 28, 3, on ? c : vg_mix(BG, c, 0.22f));
      vg_text(f < 8 ? "M" : vg_itoa(f - 15, u8), x + 8, 490, VG_SMALL, on ? 0x000000 : vg_mix(BG, c, 0.9f), VG_CENTER);
    }
  } else {
    vg_round(RP_X, 484, 396, 50, 8, PANEL);
    b[0] = 0; cat(b, "THE KEYS PLAY PART ", 48); cat(b, vg_itoa(kp + 1, u8), 48); cat(b, " · ", 48); cat(b, fp_sound_name(sound_of(kp)), 48);
    vg_text(b, RP_X + 198, 489, VG_BOLD, PCOL[kp], VG_CENTER);
    vg_text(mode_now == MODE_DUO ? "and so does the pad · PAINT: the keys become loop buttons and effects"
            : surface_fx() ? "the pad's squares punch the effects in · harder = deeper" : "the pad bends, swells and brightens them", RP_X + 198, 510, VG_SMALL, DIM, VG_CENTER);
  }
}
