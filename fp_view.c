/* FINGERPAINT – the pictures: the display's six pages, the FM-1's screen (VIBE FM Link) and the stage, where every
 * touch is a stroke of paint in its part's colour. Control flow only; it reads fp_st and asks main.c to act.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). */
#include "fp_ui.h"
#include "fp_pack.h"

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
static int snd_cat = -1, snd_last = -1;              /* the SOUND page shows one kind: the sound's own, or the one tapped */
static int cat_of(int s) { for (int c = 0; c < CAT_COUNT; c++) if (CAT_ORDER[c] == fp_sound_cat(s)) return c; return 0; }

void view_init(float sample_rate)
{
  SR = sample_rate;
  for (int s = 0; s < FP_SOUNDS; s++) for (int c = 0; c < CAT_COUNT; c++) if (CAT_ORDER[c] == fp_sound_cat(s) && cat_n[c] < 8) cat_list[c][cat_n[c]++] = s;
  vibe_stage(stage_px, STW, STH, BG, VIBE_STAGE_REPLACES);           /* the stage: where a host shows one (never needed to play) */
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
  char b[64]; int n = 0;
  for (; s[n] && n < 63; n++) b[n] = s[n];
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
static const char *state_name(int t)                 /* a part's loop, and "+FIELD" when it has paint too */
{
  static char b[FP_PARTS][16];
  int s = fp_st.state[t], f = fp_st.f_n[t] > 0;
  if (s == PS_EMPTY) return f ? "FIELD" : "EMPTY";
  const char *n = s == PS_REC ? (fp_st.target[t] ? "CLOSING" : "REC") : s == PS_DUB ? "LAYER"
                : pget(PM_MUTE(t)) > 0.5f ? "MUTED" : fp_st.running ? "PLAY" : "STOPPED";
  if (!f) return n;
  b[t][0] = 0; cat(b[t], n, 16); cat(b[t], "+FIELD", 16);
  return b[t];
}
static uint32_t state_col(int t)
{
  int s = fp_st.state[t];
  if (s == PS_REC) return RED;
  if (s == PS_DUB) return ORANGE;
  if (s == PS_EMPTY) return fp_st.f_n[t] ? PCOL[t] : DIM;
  if (pget(PM_MUTE(t)) > 0.5f || !fp_st.running) return DIM;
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
static void field_text(int t, char *b)               /* "5 NOTES PAINTED" */
{
  char u[8];
  b[0] = 0;
  int n = fp_st.f_n[t];
  if (n <= 0) return;
  cat(b, vg_itoa(n, u), 24); cat(b, n == 1 ? " NOTE PAINTED" : " NOTES PAINTED", 24);
}
static const uint32_t MODE_COL[MODE_COUNT] = { TEXT, PINK, CYAN, ORANGE, VIOLET, GREEN };
static uint32_t mode_col(void) { return MODE_COL[mode_now >= 0 && mode_now < MODE_COUNT ? mode_now : 0]; }
static int blank(void)                                 /* nothing recorded or painted anywhere */
{
  if (fp_st.master_len > 0) return 0;
  for (int t = 0; t < FP_PARTS; t++) if (fp_st.state[t] != PS_EMPTY || fp_st.f_n[t] > 0) return 0;
  return 1;
}

/* ---- the first visit (1.8.3) ----------------------------------------------------------------------------------------
   PLAY plays the demo while nothing is recorded (not beside a DAW that runs). Until FINGERPAINT has made its first
   sound everything that says PLAY starts it: a big button on the PLAY page, the lit PLAY tab and K1, whose page is open
   already. The stage's button and PLAY's light, which breathes, offer it too, and again after six quiet seconds. */
static int heard;                                      /* it has sounded since it was opened */
static uint32_t heard_at;                              /* when it last did (br_now) */
static uint32_t br_ms, br_seen;                        /* the breathing's clock: the sound's own, and while that waits (a browser
                                                          holds the sound back until the first click) the pictures' */
static int demo_is(void) { return blank() && !(vibe_transport()->has && vibe_transport()->playing); }   /* PLAY = the demo */
int first_visit(void) { return !heard && demo_is(); }
static uint32_t snd_ms(void) { return (uint32_t)(vibe_frames() * 1000u / (uint64_t)SR); }
static void breath_tick(void)                          /* once a picture */
{
  static int still;
  uint32_t ms = snd_ms();
  still = ms == br_seen ? still + 1 : 0;
  br_ms += still > 6 ? 33u : ms - br_seen;
  br_seen = ms;
}
uint32_t br_now(void) { return br_ms + (snd_ms() - br_seen); }   /* (it goes on with no picture drawn: a closed window) */
void heard_tick(void) { if (fp_st.voices > 0 || !blank()) { heard = 1; heard_at = br_now(); } }
static int offered(void) { return demo_is() && fp_st.voices == 0 && (!heard || br_now() - heard_at > 6000u); }
static float breath(void)                              /* 0 to 1 and back, in 1.6 seconds */
{
  uint32_t t = br_ms % 1600u;
  return (float)(t < 800u ? t : 1600u - t) * (1.0f / 800.0f);
}
/* 1.9: another demo, as long as it is on offer: a button beside the stage's tempo, and on the display in the place of the
   mode and the tempo (F1 says the mode too). Breathing for a while when a demo is over, else quiet */
#define AS_X (RP_X + 256)
#define AS_Y 6
#define AS_W 96
#define AS_H 44
#define AD_X 380
#define AD_Y 4
#define AD_W 90
#define AD_H 33
static int box_shown;                                /* the display's was drawn: a click there is meant for it */
static void another_box(int stage)
{
  int no = demo_offer(), on = !demo_fresh(), x = stage ? AS_X : AD_X, y = stage ? AS_Y : AD_Y, w = stage ? AS_W : AD_W, h = stage ? AS_H : AD_H;
  if (!no) return;
  char b[12], u[8];
  uint32_t bg = on ? PANEL2 : vg_mix(PINK, 0xFFFFFF, 0.05f + 0.25f * breath()), tc = on ? PINK : 0x000000;
  b[0] = 0; cat(b, "DEMO ", 12); cat(b, vg_itoa(no, u), 12);
  vg_round(x, y, w, h, stage ? 8 : 6, bg);
  int y1 = y + (stage ? 5 : 1), y2 = y + (stage ? 24 : 16);
  vg_tri(x + 10, y1 + 3, x + 10, y1 + 15, x + 19, y1 + 9, tc);
  vg_text(b, x + 26, y1, VG_BOLD, tc, VG_LEFT);
  vg_text(demo_name(no), x + w / 2, y2, VG_SMALL, on ? DIM : 0x2A0A1E, VG_CENTER);
}
static int in_box(int x, int y, int bx, int by, int bw, int bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }
#define DO_X (TL_X + 4)                                /* the display's button, over the lower half of the four tiles */
#define DO_Y 136
#define DO_W 308
#define DO_H 58
static void demo_box(int x, int y, int w, int h, const char *how)   /* the button, breathing */
{
  int big = h > 80, tx = big ? x + 88 : x + 62, th = big ? 48 : 30, ty = y + (h - th) / 2;
  vg_round(x - (big ? 6 : 4), y - (big ? 6 : 4), w + (big ? 12 : 8), h + (big ? 12 : 8), big ? 24 : 14, 0x10101C);
  vg_round(x, y, w, h, big ? 20 : 12, vg_mix(PINK, 0xFFFFFF, 0.05f + 0.25f * breath()));
  vg_tri(x + (big ? 30 : 22), ty, x + (big ? 30 : 22), ty + th, x + (big ? 70 : 47), ty + th / 2, 0x000000);
  vg_text("PLAY THE DEMO", tx, y + (big ? 26 : 9), VG_BIG, 0x000000, VG_LEFT);
  vg_text(how, tx, y + (big ? 60 : 36), VG_BOLD, 0x2A0A1E, VG_LEFT);
}

/* ---- 1.8: the FX PAD's zones ----------------------------------------------------------------------------------------
   Laid out as on the pad (15 x 15 lights: two zones of 7 a side, a dark line of 1 between), so a place on screen is the
   same place on the pad. zone_rect: zone z in a square of side S at (x0, y0); zone_at: the surface's u, v (0..1, v from
   the bottom) for a place in zone z (a, b: 0..1, b from the bottom), the way back from fp_xy_in. */
static void zone_rect(int z, float x0, float y0, float S, float *x, float *y, float *w)
{
  *w = S * 7.0f / 15.0f; *x = x0 + ((z & 1) ? S * 8.0f / 15.0f : 0.0f); *y = y0 + ((z & 2) ? S * 8.0f / 15.0f : 0.0f);
}
static void zone_at(int z, float a, float b, float *u, float *v)
{
  *u = (z & 1) ? (8.0f + 7.0f * a) / 15.0f : 7.0f * a / 15.0f; *v = (z & 2) ? 7.0f * b / 15.0f : (8.0f + 7.0f * b) / 15.0f;
}
/* a zone in a box: its effect's colour, brighter as it works; where the finger is (bigger: harder); latched, a white
   frame. size 0: the display's small grid, 1: the FX page's tiles, 2: the stage */
static void zone_draw(int z, int x, int y, int w, int h, int size)
{
  int k = xy_kind(z), on = fp_xy[z].on;
  float lv = vd_clamp(fp_xy_level(z), 0.0f, 1.0f);
  uint32_t a = FP_XY_COL[k][0], b = FP_XY_COL[k][1], bg = vg_mix(BG, vg_mix(a, b, 0.35f), 0.17f + 0.55f * lv);
  vg_round(x, y, w, h, size ? 12 : 4, bg);
  if (on == 2) vg_frame(x, y, w, h, size ? 3 : 2, 0xFFFFFF);
  uint32_t tc = lv > 0.55f ? 0x000000 : vg_mix(a, 0xFFFFFF, 0.25f);
  if (size == 2) {
    fit_text(FP_XY_NAME[k], x + w / 2, y + 12, VG_BIG, tc, w - 100, VG_CENTER);
    vg_text("<", x + 16, y + 12, VG_BIG, vg_mix(bg, TEXT, 0.6f), VG_LEFT); vg_text(">", x + w - 16, y + 12, VG_BIG, vg_mix(bg, TEXT, 0.6f), VG_RIGHT);
    char t[48]; t[0] = 0; cat(t, "X ", 48); cat(t, FP_XY_AXIS[k][0], 48); cat(t, "  Y ", 48); cat(t, FP_XY_AXIS[k][1], 48);
    cat(t, "  Z ", 48); cat(t, FP_XY_AXIS[k][2], 48);
    fit_text(t, x + w / 2, y + h - 24, VG_SMALL, vg_mix(bg, lv > 0.55f ? 0x000000 : TEXT, 0.7f), w - 16, VG_CENTER);
    if (on == 2) vg_text("LATCHED", x + w / 2, y + h - 44, VG_BOLD, 0xFFFFFF, VG_CENTER);
  } else if (size == 1) {
    vg_text(FP_XY_NAME[k], x + 8, y + 5, VG_BOLD, tc, VG_LEFT);
    char t[40]; t[0] = 0; cat(t, FP_XY_AXIS[k][0], 40); cat(t, " · ", 40); cat(t, FP_XY_AXIS[k][1], 40);
    fit_text(t, x + 8, y + h - 18, VG_SMALL, vg_mix(bg, lv > 0.55f ? 0x000000 : TEXT, 0.65f), w - 16, VG_LEFT);
    if (on == 2) vg_text("LATCHED", x + w - 8, y + 5, VG_SMALL, 0xFFFFFF, VG_RIGHT);
  }
  if (on) {                                          /* the finger (a latched zone: where it was left) */
    float px = (float)x + vd_clamp(fp_xy[z].x, 0, 1) * (float)w, py = (float)y + (1.0f - vd_clamp(fp_xy[z].y, 0, 1)) * (float)h;
    float r = (size == 2 ? 9.0f : size ? 4.0f : 2.5f) + (size == 2 ? 22.0f : size ? 7.0f : 4.0f) * vd_clamp(fp_xy[z].z, 0, 1);
    vg_circle(px, py, r + (size ? 4.0f : 2.0f), vg_mix(a, b, 0.5f));
    vg_circle(px, py, r, 0xFFFFFF);
  }
}
static int xy_any(char *b, int n)                    /* a zone a finger is on (else a latched one): "FILTER 42 / 57" */
{
  for (int i = 0; i < FP_XY * 2; i++) {
    int z = i % FP_XY;
    if (fp_xy[z].on != (i < FP_XY ? 1 : 2)) continue;
    char t[12];
    b[0] = 0; cat(b, FP_XY_NAME[xy_kind(z)], n); cat(b, i < FP_XY ? " " : " LATCHED ", n);
    cat(b, vg_itoa((int)(vd_clamp(fp_xy[z].x, 0, 1) * 99.0f + 0.5f), t), n); cat(b, " / ", n);
    cat(b, vg_itoa((int)(vd_clamp(fp_xy[z].y, 0, 1) * 99.0f + 0.5f), t), n);
    return 1;
  }
  return 0;
}

/* where a sounding voice sits on the grid (u from the left, v from the bottom, in pads), how hard, how loud */
/* A glide (MOTION) slides the dot from the pad it left to the pad it goes to, as far as the pitch has got. */
static struct { int gen, note; float fu, fv, fp, u, v; } GL[FP_VOICES];
static float part_u[FP_PARTS], part_v[FP_PARTS]; static int part_seen[FP_PARTS];
static int voice_uv(int i, float *u, float *v, float *press, float *amp)
{
  int part = fp_st.v_part[i];
  if (part < 0 || part >= FP_PARTS) return -1;
  int note = fp_st.v_note[i], gen = fp_st.v_gen[i];
  float pitch = fp_st.v_pitch[i], d = pitch - (float)note;
  if (gen != GL[i].gen || note != GL[i].note) {      /* a new note: did it start from somewhere else? */
    int fresh = gen != GL[i].gen;
    GL[i].fp = 0;
    if ((d > 0.5f || d < -0.5f) && (!fresh || part_seen[part])) {
      GL[i].fu = fresh ? part_u[part] : GL[i].u; GL[i].fv = fresh ? part_v[part] : GL[i].v; GL[i].fp = pitch;
    }
    GL[i].gen = gen; GL[i].note = note;
  }
  float span = (float)note - GL[i].fp;
  if (GL[i].fp != 0 && (span > 0.3f || span < -0.3f)) {
    float k = (pitch - GL[i].fp) / span, tu, tv;
    if (k >= 0.97f) GL[i].fp = 0;                    /* (there: from now on it is the note's own) */
    k = vd_clamp(k, 0, 1);
    note_pos(part, note, (float)note, &tu, &tv);
    *u = GL[i].fu + (tu - GL[i].fu) * k; *v = GL[i].fv + (tv - GL[i].fv) * k;
  } else note_pos(part, note, pitch, u, v);
  GL[i].u = *u; GL[i].v = *v; part_u[part] = *u; part_v[part] = *v; part_seen[part] = 1;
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
  if (is_root(n)) return vg_mix(BG, vg_mix(c, 0xFFFFFF, 0.55f), 0.6f);   /* (the roots near white, as the pad lights them) */
  static const uint8_t WHITE[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };   /* CHROMATIC: the key's major scale stands out */
  int in = pget(P_SCALE) > 8.5f ? WHITE[(((n - (int)pget(P_KEY)) % 12) + 12) % 12] : in_scale(n);
  if (!in) { *lit = 0; return vg_mix(BG, c, 0.1f); }   /* (ALL NOTES: the notes outside the scale stay dark) */
  return vg_mix(BG, c, 0.24f);
}

/* A part's field: its painted notes glow where they sit, as bright as they are heavy, breathing; the one that sounds
   flares. sc = a pad's size in pixels, (x0, y0) = the grid's top left, g pads a side. */
static void field_glow(int part, float x0, float y0, float sc, uint64_t now)
{
  int n = fp_st.f_n[part]; if (n > FP_FIELD) n = FP_FIELD;
  float g = (float)grid_n(), top = g - 0.08f;
  for (int k = 0; k < n; k++) {
    int note = fp_st.f_note[part][k];
    float w = vd_clamp(fp_st.f_w[part][k], 0, 1), u, v;
    note_pos(part, note, (float)note, &u, &v);
    u = vd_clamp(u, 0.08f, top); v = vd_clamp(v, 0.08f, top);
    int on = 0;
    for (int i = 0; i < FP_VOICES; i++) if (fp_st.v_part[i] == part && fp_st.v_note[i] == note && fp_st.v_amp[i] > 0.02f) on = 1;
    float br = 0.5f + 0.5f * vd_sin((float)(now % (uint64_t)(SR * 8)) / (SR * 2.2f) + (float)k * 0.137f);
    float x = x0 + u * sc, y = y0 + (g - v) * sc, r = sc * (0.16f + 0.24f * w) * (0.92f + 0.08f * br);
    uint32_t c = PCOL[part];
    vg_circle(x, y, r * 1.35f, vg_mix(BG, c, (0.10f + 0.22f * w) * (on ? 1.6f : 0.8f + 0.2f * br)));
    vg_circle(x, y, r, vg_mix(BG, c, on ? 0.95f : 0.25f + 0.45f * w));
    if (on) vg_circle(x, y, r * 0.45f, vg_mix(c, 0xFFFFFF, 0.6f));
  }
}
static void field_bar(int part, int x, int y, int w)  /* the field's steps, the one it is on lit */
{
  int S = fp_st.f_steps[part], k = fp_st.f_step[part];
  if (fp_st.f_n[part] <= 0 || S <= 0) return;
  vg_rect(x, y, w, 3, LINE);
  if (k >= 0 && k < S) { int a = x + k * w / S, b = x + (k + 1) * w / S; vg_rect(a, y - 1, b - a > 2 ? b - a : 2, 5, PCOL[part]); }
}

static void draw_play(void)
{
  char b[24], u[8];
  int kp = is_shape() ? keys_part() : sel, lit;
  uint32_t fm = (uint32_t)fp_st.fx_active;
  vg_round(DG_X - 2, DG_Y - 1, 132, 130, 6, 0x10101C);
  if (is_xy()) {                                     /* 1.8: the FX PAD: the four zones as on the pad */
    for (int z = 0; z < FP_XY; z++) { float x, y, w; zone_rect(z, DG_X, DG_Y, 128.0f, &x, &y, &w); zone_draw(z, (int)x, (int)y, (int)w, (int)w, 0); }
  } else if (mode_now == MODE_SHAPE) {     /* the surface is one pad that shapes what the keys play */
    vg_round(DG_X, DG_Y + 1, 128, 126, 6, vg_mix(BG, PCOL[kp], 0.14f));
    vg_line(DG_X + 64, DG_Y + 8, DG_X + 64, DG_Y + 120, 1, LINE); vg_line(DG_X + 8, DG_Y + 64, DG_X + 120, DG_Y + 64, 1, LINE);
    vg_text("BEND", DG_X + 124, DG_Y + 66, VG_SMALL, DIM, VG_RIGHT); vg_text("BRIGHT", DG_X + 66, DG_Y + 4, VG_SMALL, DIM, VG_LEFT);
    float gx = vd_clamp(tm[TM_GLIDE] / 2.5f, -1, 1), sy = vd_clamp(tm[TM_SLIDE], -1, 1);
    if (tm[TM_PRESS] > 0.01f) vg_circle(DG_X + 64 + gx * 56, DG_Y + 64 - sy * 56, 4 + 10 * tm[TM_PRESS], PCOL[kp]);
  } else {
    int g = grid_n(), cs = (int)DG_C;
    for (int row = 0; row < g; row++) for (int col = 0; col < g; col++) {
      int x = DG_X + (int)(col * DG_C), y = DG_Y + (int)((g - 1 - row) * DG_C);
      if (surface_fx()) { int i = (col + row * g) % FP_FX; vg_round(x + 1, y + 1, cs - 1, cs - 1, 4, (fm >> i) & 1 ? FXCOL[i] : vg_mix(BG, FXCOL[i], 0.25f)); }
      else vg_round(x + 1, y + 1, cs - 1, cs - 1, 4, pad_col(sel, col, row, &lit));
    }
    if (!surface_fx()) field_glow(sel, DG_X, DG_Y, DG_C, vibe_frames());
  }
  if (!is_shape() && !is_xy()) for (int i = 0; i < FP_VOICES; i++) {   /* what sounds now, where it sits on the grid */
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
    field_bar(t, x + 6, 190, 60);
    if (fp_st.len[t] && fp_st.master_len) { int r = (int)((float)fp_st.len[t] / fp_st.master_len + 0.5f); b[0] = 'x'; b[1] = 0; cat(b, vg_itoa(r < 1 ? 1 : r, u), 24); vg_text(b, x + 72, 172, VG_SMALL, DIM, VG_RIGHT); }
    int m = (int)(fp_st.peak[t] * 46); if (m > 46) m = 46;
    vg_rect(x + 71, 80, 2, 46, LINE); vg_rect(x + 71, 126 - m, 2, m, m > 42 ? RED : PCOL[t]);
  }
  if (first_visit()) demo_box(DO_X, DO_Y, DO_W, DO_H, "tap, click, or press PLAY");   /* 1.8.3 */
}

static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static void scpy_v(char *d, const char *a, int n) { int i = 0; for (; a[i] && i < n - 1; i++) d[i] = a[i]; d[i] = 0; }
#define CAT_PACKS CAT_COUNT                          /* the sixth tab: packs from a folder (fp_pack.c) */
#define CAT_LIVE (CAT_COUNT + 1)                     /* the seventh (1.5): a take from IN 1 */
static int slot_cat(int s) { return s >= FP_SOUNDS ? (pk.live[s - FP_SOUNDS] ? CAT_LIVE : CAT_PACKS) : -1; }
static int shown_cat(void)
{
  static int sel_last = -1;
  int cur = sound_of(sel);
  if (sel != sel_last) { sel_last = sel; if (snd_cat == CAT_PACKS || snd_cat == CAT_LIVE) snd_last = cur; }   /* another part while browsing
                                                        packs or on LIVE: the tab stays */
  if (cur != snd_last) { snd_last = cur; snd_cat = slot_cat(cur); }   /* B or a knob moved the sound: its kind shows */
  return snd_cat >= 0 ? snd_cat : cat_of(cur);
}
int packs_shown(void) { return page == PG_SOUND && !help && shown_cat() == CAT_PACKS; }
void packs_show(int on) { snd_cat = on ? CAT_PACKS : -1; snd_last = sound_of(sel); }
int live_shown(void) { return page == PG_SOUND && !help && shown_cat() == CAT_LIVE; }
void live_show(int on) { snd_cat = on ? CAT_LIVE : -1; snd_last = sound_of(sel); }

/* the PACKS tab: a folder's packs and sounds, or the open pack's sounds with NOISE's colours; DATA walks, ENTER opens
   or loads into the selected part (each part has a pack slot of its own) */
static int pk_cur, pk_top;
static int pk_rows(void) { return pk.np ? pk.np + 1 : pk.n; }
static void pk_row_name(int r, char *b, int n, int *kind)
{
  if (pk.np) { if (r == 0) { scpy_v(b, "..", n); *kind = PKE_UP; } else { scpy_v(b, pk.p[r - 1].name, n); *kind = PKE_SFZ; } return; }
  scpy_v(b, pk.e[r].name, n); *kind = pk.e[r].kind;
}
void packs_data(int k)
{
  int n = pk_rows(); if (!n) return;
  pk_cur += k; if (pk_cur < 0) pk_cur = 0; if (pk_cur >= n) pk_cur = n - 1;
}
int packs_enter(void)                                 /* returns the slot a load began in, else -1 */
{
  int n = pk_rows(); if (pk_cur < 0 || pk_cur >= n || pk.busy) return -1;
  if (pk.np) {
    if (pk_cur == 0) { pk_up(); pk_cur = pk_top = 0; return -1; }
    return pk_load(sel, pk_cur - 1) ? sel : -1;
  }
  if (pk.e[pk_cur].kind == PKE_SFZ) return pk_load_sfz(sel, pk_cur) ? sel : -1;
  pk_enter(pk_cur); pk_cur = pk_top = 0; return -1;
}
static void draw_packs(void)
{
  char t[64];
  /* the title line: where, and what the loader says */
  vg_round(11, 98, 458, 18, 4, PANEL);
  scpy_v(t, pk.np ? pk.pack : pk.where[0] ? pk.where : "PACKS", sizeof t);
  fit_text(t, 18, 100, VG_SMALL, PCOL[sel], 230, VG_LEFT);
  if (pk.busy) {
    vg_rect(250, 104, 210, 6, LINE); vg_rect(250, 104, (int)(210 * vd_clamp(pk.progress, 0, 1)), 6, PCOL[sel]);
  } else if (pk.msg[0]) fit_text(pk.msg, 462, 100, VG_SMALL, DIM, 200, VG_RIGHT);
  int n = pk_rows();
  if (!n) { vg_text(pk.ready ? "NO FOLDERS HERE" : "NO PACKS: THIS HOST GIVES NO MEDIA", 240, 150, VG_SMALL, DIM, VG_CENTER); return; }
  if (pk_cur >= n) pk_cur = n - 1;
  if (pk_cur < pk_top) pk_top = pk_cur; if (pk_cur >= pk_top + 4) pk_top = pk_cur - 3;
  for (int i = 0; i < 4 && pk_top + i < n; i++) {
    int r = pk_top + i, y = 119 + i * 20, on = r == pk_cur, kind = 0;
    pk_row_name(r, t, sizeof t, &kind);
    const pk_preset *pp = pk.np && r > 0 ? &pk.p[r - 1] : 0;
    int gone = pp && (pp->ok == PKS_SYNTH || pp->ok == PKS_ELSEWHERE);   /* no samples to load: shown, dim, and said why */
    vg_round(11, y, 458, 18, 4, on ? (gone ? LINE : PCOL[sel]) : PANEL);
    const char *tag = kind == PKE_UP ? "<" : kind == PKE_DIR ? ">" : kind == PKE_PACK ? ">" : "";
    if (tag[0]) vg_text(tag, 18, y + 2, VG_SMALL, on ? 0x000000 : DIM, VG_LEFT);
    fit_text(t, 32, y + 2, VG_SMALL, on ? (gone ? TEXT : 0x000000) : gone ? DIM : TEXT, 250, VG_LEFT);
    if (gone) vg_text(pp->ok == PKS_SYNTH ? "SYNTH" : "NOT HERE", 290, y + 2, VG_SMALL, on ? TEXT : DIM, VG_LEFT);
    if (pp) {                                         /* NOISE's colours for the sound: two for a melodic one, a kit's sixteen */
      const pk_preset *p = pp;
      int nc = p->ncol > 16 ? 16 : p->ncol, w = nc > 2 ? 9 : 26;
      for (int c = 0; c < nc; c++) vg_rect(452 - (nc - c) * (w + 2), y + 4, w, 10, p->col[c] & 0xffffff);
      for (int k = 0; k < 4; k++) if (pk.loaded[k] && !scmp(pk.sname[k], p->name)) { char u[4] = { 'P', (char)('1' + k), 0 }; vg_text(u, 290 + k * 18, y + 2, VG_SMALL, on ? 0x000000 : PCOL[k], VG_LEFT); }
    }
  }
}
/* the LIVE tab (1.5): IN 1 into the selected part, played by your fingers. ENTER takes (again: stops), DATA: what is
   plugged into IN 1. The box shows IN 1's level while it listens, then the take's outline, its loop lit */
static float meter_x(float a) { return a > 1e-5f ? vd_clamp(1.0f + 20.0f * 0.30103f * vd_log2(a) / 60.0f, 0.0f, 1.0f) : 0.0f; }   /* -60..0 dBFS */
static void secs_text(char *b, float s, int n) { char u[12]; int d = (int)(s * 10.0f + 0.5f); b[0] = 0; cat(b, vg_itoa(d / 10, u), n); cat(b, ".", n); cat(b, vg_itoa(d % 10, u), n); cat(b, " s", n); }
static void live_status(char *t, int n, int stage)   /* what LIVE does now, in a line (the stage's sound line too: its STOP is beside it) */
{
  int st = pk_live_state(); char u[16];
  t[0] = 0;
  if (st == LV_LISTEN) cat(t, pk_live_noinput() ? (stage ? "NO INPUT: PRESS AUDIO INPUT" : "NO INPUT YET: PRESS AUDIO INPUT, OR SEND AUDIO TO IN 1") : stage ? "LISTENING: SING OR PLAY A NOTE" : "LISTENING: SING OR PLAY ONE NOTE", n);
  else if (st == LV_TAKE) { cat(t, "TAKING ", n); secs_text(u, pk_live_secs(), sizeof u); cat(t, u, n); if (!stage) cat(t, " · ENTER: STOP", n); }
  else if (st == LV_WORK) cat(t, "FINDING ITS PITCH AND A LOOP", n);
}
static void draw_live(void)
{
  static const char *const KIND[3] = { "LINE", "MIC", "GUITAR" };
  char t[64], u[16];
  int st = pk_live_state(), sl = st == LV_OFF ? sel : pk_live_slot();
  uint32_t pc = PCOL[sl];
  vg_round(11, 98, 458, 18, 4, PANEL);
  scpy_v(t, "LIVE · IN 1 INTO PART ", sizeof t); cat(t, vg_itoa(sl + 1, u), sizeof t);
  fit_text(t, 18, 100, VG_SMALL, pc, 240, VG_LEFT);
  scpy_v(t, "IN 1 IS A ", sizeof t); cat(t, KIND[pk.lkind % 3], sizeof t); cat(t, " (DATA)", sizeof t);
  vg_text(t, 462, 100, VG_SMALL, DIM, VG_RIGHT);
  const int bx = 11, by = 119, bw = 458, bh = 40;
  vg_round(bx, by, bw, bh, 4, PANEL);
  float lv = pk_live_level();
  int took = pk.live[sl] && pk.loaded[sl];
  if (st == LV_LISTEN || st == LV_TAKE || st == LV_WORK) {
    live_status(t, sizeof t, 0);
    fit_text(t, bx + bw / 2, by + 5, VG_SMALL, st == LV_TAKE ? RED : st == LV_WORK ? YELLOW : TEXT, bw - 12, VG_CENTER);
    if (st != LV_WORK) {
      int m = (int)(meter_x(lv) * (float)(bw - 8)), th = (int)(meter_x(pk_live_line()) * (float)(bw - 8));
      vg_rect(bx + 4, by + 26, bw - 8, 9, BG);
      vg_rect(bx + 4, by + 26, m, 9, lv > 0.9f ? RED : st == LV_TAKE ? vg_mix(pc, RED, 0.5f) : pc);
      vg_rect(bx + 4 + th, by + 23, 2, 15, TEXT);    /* where a take begins */
      if (st == LV_TAKE) vg_rect(bx + 4, by + 20, (int)(vd_clamp(pk_live_secs() / (float)LV_SECS, 0.0f, 1.0f) * (float)(bw - 8)), 3, YELLOW);
    }
  } else if (took) {                                  /* the take: its outline, the loop that holds it lit */
    float a = pk.lls[sl], b = pk.lle[sl];
    for (int c = 0; c < 112; c++) {
      int h = pk.lwave[sl][c] * (bh - 10) / 255; if (h < 1) h = 1;
      float f = ((float)c + 0.5f) / 112.0f;
      uint32_t col = pk.lloop[sl] == PL_CONT ? (f >= a && f <= b ? pc : vg_mix(PANEL, pc, 0.45f)) : pc;
      vg_rect(bx + 5 + c * 4, by + bh / 2 - h / 2, 3, h, col);
    }
  } else if (lv > 0.0005f) {                          /* nothing taken yet, IN 1 on: its level */
    int m = (int)(meter_x(lv) * (float)(bw - 8));
    vg_rect(bx + 4, by + 26, bw - 8, 9, BG); vg_rect(bx + 4, by + 26, m, 9, lv > 0.9f ? RED : pc);
    vg_text("IN 1 NOW", bx + bw / 2, by + 6, VG_SMALL, DIM, VG_CENTER);
  } else vg_text("NOTHING TAKEN YET", bx + bw / 2, by + 14, VG_SMALL, 0x5A5880, VG_CENTER);
  /* what to do */
  if (st == LV_LISTEN) { vg_text(pk_live_noinput() ? "in the browser: Audio input at the top · in a DAW: the sidechain" : "it starts when it hears you, with what came just before", 240, 165, VG_SMALL, DIM, VG_CENTER); vg_text("ENTER: CALL IT OFF", 240, 182, VG_SMALL, TEXT, VG_CENTER); }
  else if (st == LV_TAKE) { vg_text("it stops when you stop, or at 8 s", 240, 165, VG_SMALL, DIM, VG_CENTER); vg_text("ENTER: STOP NOW", 240, 182, VG_SMALL, TEXT, VG_CENTER); }
  else if (st == LV_WORK) vg_text("one held note gets a loop, so a held key holds it", 240, 165, VG_SMALL, DIM, VG_CENTER);
  else if (took) {
    t[0] = 0; cat(t, pk.sname[sl], sizeof t); cat(t, " · ", sizeof t); secs_text(u, pk.lsecs[sl], sizeof u); cat(t, u, sizeof t);
    cat(t, pk.lloop[sl] == PL_CONT ? " · LOOPED: HOLD A NOTE" : pk.lloop[sl] == PL_ONESHOT ? " · A HIT: TAP IT" : " · PLAYS WHILE HELD", sizeof t);
    fit_text(t, 240, 165, VG_SMALL, pc, 450, VG_CENTER);
    vg_text("the pad, the keys and the grid play it · ENTER: TAKE AGAIN", 240, 182, VG_SMALL, DIM, VG_CENTER);
  } else {
    vg_text("sing, whistle or play one note into IN 1: every key plays it", 240, 165, VG_SMALL, DIM, VG_CENTER);
    vg_text("ENTER: TAKE", 240, 182, VG_SMALL, TEXT, VG_CENTER);
  }
}
static void draw_sound(void)
{
  int cur = sound_of(sel), sc = shown_cat();
  char u[8];
  for (int c = 0; c <= CAT_LIVE; c++) {               /* the five kinds, PACKS and LIVE; the sound's own marked */
    int x = 10 + c * 66, on = c == sc, own = c >= CAT_PACKS ? slot_cat(cur) == c : c == cat_of(cur) && cur < FP_SOUNDS;
    vg_round(x + 1, 71, 63, 22, 5, on ? PCOL[sel] : PANEL);
    vg_text(c == CAT_PACKS ? "PACKS" : c == CAT_LIVE ? "LIVE" : FP_CAT_NAME[CAT_ORDER[c]], x + 32, 75, VG_BOLD, on ? 0x000000 : own ? PCOL[sel] : DIM, VG_CENTER);
    if (c == CAT_LIVE) { int ls = pk_live_state(); vg_circle(x + 9, 82, 3, ls == LV_TAKE || (ls == LV_LISTEN && ((vibe_frames() / (uint64_t)(SR * 0.25f)) & 1)) ? RED : on ? 0x000000 : vg_mix(PANEL, RED, 0.6f)); }
  }
  if (sc == CAT_PACKS) { draw_packs(); return; }
  if (sc == CAT_LIVE) { draw_live(); return; }
  for (int r = 0; r < cat_n[sc]; r++) {               /* its sounds, four a row */
    int s = cat_list[sc][r], x = 10 + (r % 4) * 115, y = 98 + (r / 4) * 50, on = s == cur;
    vg_round(x + 1, y, 111, 46, 6, on ? PCOL[sel] : PANEL);
    vg_text(vg_itoa(s + 1, u), x + 8, y + 4, VG_SMALL, on ? 0x000000 : 0x5A5880, VG_LEFT);
    fit_text(fp_sound_name(s), x + 56, y + 22, VG_BOLD, on ? 0x000000 : TEXT, 104, VG_CENTER);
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

/* 1.8: the FX page's FX PAD tab (K5 again while FX PAD is the way to play): the four zones as tiles, the encoders turn
   what each one is; a tile is a zone to drag in too */
static int xy_tab;
int xy_shown(void) { return page == PG_FX && !help && xy_tab && mode_now == MODE_FXPAD; }
void xy_show(int on) { xy_tab = on; }
#define XT_X(z) (12 + ((z) & 1) * 232)
#define XT_Y(z) (72 + ((z) >> 1) * 64)
#define XT_W 224
#define XT_H 60
static void draw_fx(void)
{
  int pick = fx_pick(); uint32_t m = (uint32_t)fp_st.fx_active;
  char u[8];
  if (xy_shown()) {
    for (int z = 0; z < FP_XY; z++) {
      zone_draw(z, XT_X(z), XT_Y(z), XT_W, XT_H, 1);
      vg_text(vg_itoa(z + 1, u), XT_X(z) + XT_W - 10, XT_Y(z) + XT_H - 18, VG_SMALL, DIM, VG_RIGHT);
    }
    return;
  }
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
  static const char *const MD[MODE_COUNT] = { "DUO: the pad and the keys both play", "PAINT: the pad plays, the keys loop and punch",
    "SHAPE: the keys play, the pad bends and swells them", "SHAPE FX: the keys play, the pad punches effects",
    "FIELD: what you play is painted in and plays on", "FX PAD: the keys play, the pad is four XY effects" };
  vg_text(MD[mode_now >= 0 && mode_now < MODE_COUNT ? mode_now : 0], 84, 78, VG_SMALL, TEXT, VG_LEFT);
  int n = 0; for (int c = 0; c < 16; c++) n += (mpe_seen >> c) & 1;
  b[0] = 0;
  if (n) { cat(b, vg_itoa(n, t), 96); cat(b, n == 1 ? " channel played · glide reaches " : " channels played · glide reaches ", 96); value_text(P_BEND, t); cat(b, t, 96); cat(b, bend_from_surface ? " st (it said so)" : " st", 96); }
  else cat(b, "nothing yet: channel 1 = the keys, 2-16 = the pad's fingers", 96);
  if (pad_on) pad_text(b, 96);                       /* a Lightpad answered: what FINGERPAINT set it to */
  vg_text("PAD", 22, 98, VG_BOLD, n || pad_ok() ? GREEN : DIM, VG_LEFT); vg_text(b, 84, 98, VG_SMALL, n || pad_on ? TEXT : DIM, VG_LEFT);
  vg_text("PAINT", 22, 118, VG_BOLD, PINK, VG_LEFT);
  vg_text("keys C D E F loop · C# D# F# G# mute · G undo · A up: effects", 84, 118, VG_SMALL, DIM, VG_LEFT);
  b[0] = 0; cat(b, "sound out ", 96); cat(b, vg_itoa(vibe_latency_out(), t), 96); cat(b, " frames late: layers land where you heard them", 96);
  vg_text("TIME", 22, 138, VG_BOLD, DIM, VG_LEFT); vg_text(b, 84, 138, VG_SMALL, DIM, VG_LEFT);
  int fr = fp_st.ev_free; if (fr < 0) fr = 0;
  b[0] = 0; cat(b, "room for ", 96); cat(b, vg_itoa(fr, t), 96); cat(b, " more moves · ", 96);
  cat(b, vg_itoa(fp_st.voices, t), 96); cat(b, " of ", 96); cat(b, vg_itoa(FP_VOICES, t), 96); cat(b, " voices sound", 96);
  vg_text("LOOPS", 22, 158, VG_BOLD, DIM, VG_LEFT); vg_text(b, 84, 158, VG_SMALL, DIM, VG_LEFT);
  vg_text("FINGERPAINT 1.9.5 · MIT · built with the VIBE FM SDK", 458, 178, VG_SMALL, 0x5A5880, VG_RIGHT);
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
  "PAD (MPE)", "strike · press · glide · slide · lift", "KEYS", "DUO, SHAPE, FIELD: notes · PAINT: loop + punch",
  "F1 MODE", "DUO · PAINT · SHAPE · SHAPE FX · FIELD · FX PAD", "REC", "rec / play / new layer (hold 1 s: undo)",
  "SHIFT + F1-F4", "the four parts' loop buttons", "SHIFT + REC", "mute the part",
  "PLAY · STOP", "loops from the top (none yet: a demo; SHIFT: the next) · stop", "SHIFT + STOP twice", "clear every loop and field",
  "PADS 1-16", "punch-in effects (double tap: latch)", "F5 · DATA PUSH", "punch the picked effect · latch it",
  "SHIFT + F5 / ENTER", "every latched effect off", "DATA · A · B", "the effect · the part · its sound",
  "ENCODERS 1-4", "the four values (SHIFT: second row) · pushed: reset", "F2 F3 F4 F6", "undo · redo · mute · clear (twice)",
  "FIELD", "notes you play stay painted and play on by dice", "PLAY + SHIFT", "DENSITY DRIFT RATE STAY",
  "SOUND + SHIFT", "MOTION: glide · vibrato · its delay · tremolo", "FX + SHIFT", "drive · volume · after REC · dice",
  "PAINT: KEYS C D E F", "loop buttons (black keys: mute, G: undo)", "PAINT: KEYS A UP", "the sixteen effects",
  "PEDAL", "the loop button · expression: FX depth", "K1-K6", "PLAY SOUND TOUCH LOOP FX SETUP",
  "FX PAD", "four XY effects · double tap latches · K5 twice: zones" };
static const char *const HELP_PAGE[] = {
  "ENCODERS 1-4", "the values shown (SHIFT: second row) · pushed: reset", "A · B", "the part · its sound",
  "PAD · KEYS", "play (F1: who plays what)", "PADS 1-16", "punch-in effects",
  "REC", "rec / play / new layer (hold: undo)", "F1-F6", "as written above them",
  "RETURN", "back to PLAY", "TAP", "a tab opens it · a tile picks it",
  "SOUND: K2 AGAIN", "PACKS, then LIVE: IN 1 played by your fingers" };

/* HOME: the controls, one to a row, full width (the SDK's vg_controls puts 22 rows in two columns and cuts what does not
   fit); eleven to a page, ◀ ▶ (or DATA, or a tap) between them. */
int help_pg, help_pages = 1;
static void help_draw(const char *title, const char *const *rows, int n)
{
  const int per = 11, pages = (n + per - 1) / per;
  help_pages = pages;
  if (help_pg >= pages) help_pg = pages - 1; if (help_pg < 0) help_pg = 0;
  vg_clear(0x0B1220);
  int tw = vg_text("CONTROLS", 10, 8, VG_MED, ORANGE, VG_LEFT);
  vg_text(title, 22 + tw, 10, VG_SMALL, TEXT, VG_LEFT);
  char b[48], t[8]; b[0] = 0;
  if (pages > 1) { cat(b, vg_itoa(help_pg + 1, t), 48); cat(b, "/", 48); cat(b, vg_itoa(pages, t), 48); cat(b, " \xC2\xB7 DATA OR TAP: MORE \xC2\xB7 ", 48); }
  cat(b, "HOME: BACK", 48);
  vg_text(b, 470, 10, VG_SMALL, pages > 1 ? YELLOW : DIM, VG_RIGHT);
  vg_rect(0, 31, 480, 1, ORANGE);
  int nw = 0;
  for (int i = 0; i < n; i++) { int k = vg_text_width(rows[2 * i], VG_SMALL); if (k > nw) nw = k; }
  nw += 14;
  for (int i = help_pg * per, r = 0; i < n && r < per; i++, r++) {
    int y = 40 + r * 25;
    vg_round(10, y, 460, 22, 3, 0x18223A);
    vg_text(rows[2 * i], 17, y + 4, VG_SMALL, 0x8A93A6, VG_LEFT);
    fit_text(rows[2 * i + 1], 17 + nw, y + 4, VG_BOLD, TEXT, 460 - nw - 14, VG_LEFT);
  }
}

void view_draw(uint16_t *fb)
{
  char b[48], t[16];
  trail_tick();
  heard_tick();
  breath_tick();

  /* lights */
  uint32_t fm = (uint32_t)fp_st.fx_active;
  for (int i = 0; i < 16; i++) vibe_led_pad(i, FXCOL[i], (fm >> i) & 1 ? 1.0f : 0.16f);
  for (int k = 0; k < 6; k++) { vibe_label(VB_F1 + k, soft_cap(k)); vibe_label(VB_K1 + k, PAGE_NAME[k]); vibe_led_button(VB_K1 + k, PAGE_COL[k], k == page ? 1.0f : 0.15f); }
  int anyrec = 0, anydub = 0; for (int i = 0; i < FP_PARTS; i++) { anyrec |= fp_st.state[i] == PS_REC; anydub |= fp_st.state[i] == PS_DUB; }
  vibe_led_button(VB_REC, anyrec ? RED : ORANGE, anyrec || anydub ? 1.0f : 0.1f);
  vibe_led_button(VB_PLAY, GREEN, fp_st.running && fp_st.master_len ? 1.0f : offered() ? 0.25f + 0.75f * breath() : 0.1f);

  draw_link();
  vg_begin(fb);

  if (help) {
    if (page == PG_PLAY || page == PG_LOOP || page == PG_FX) help_draw("FINGERPAINT", HELP_MAIN, sizeof HELP_MAIN / sizeof HELP_MAIN[0] / 2);
    else help_draw(PAGE_NAME[page], HELP_PAGE, sizeof HELP_PAGE / sizeof HELP_PAGE[0] / 2);
    return;
  }

  vg_clear(BG);
  /* header: the name, the selected part and its sound, the mode, the tempo the first loop made */
  int tw = vg_text("FINGER", 12, 7, VG_BIG, PINK, VG_LEFT); tw += vg_text("PAINT", 12 + tw, 7, VG_BIG, TEXT, VG_LEFT);
  int offer = demo_offer() && !shift && !fm;         /* 1.9 (SHIFT's second row and a held effect say so in its place) */
  if (toast_t > 0) {
    if (offer && vg_text_width(toast, VG_SMALL) > AD_X - 6 - (24 + tw)) offer = 0;   /* (a long line has the room) */
    vg_text(toast, 24 + tw, 12, vg_text_width(toast, VG_MED) > (offer ? AD_X - 6 - (24 + tw) : 440 - tw) ? VG_SMALL : VG_MED, YELLOW, VG_LEFT);
    if (offer) another_box(0);
  } else {
    b[0] = (char)('1' + sel); b[1] = 0; cat(b, " ", 48); cat(b, fp_sound_name(sound_of(sel)), 48);
    int room = 376 - (24 + tw);
    vg_text(b, 24 + tw, vg_text_width(b, VG_BIG) > room ? 12 : 7, vg_text_width(b, VG_BIG) > room ? VG_MED : VG_BIG, PCOL[sel], VG_LEFT);
    if (offer) another_box(0); else vg_text(mode_name(), 468, 4, VG_MED, mode_col(), VG_RIGHT);
    if (offer) { }
    else if (shift && layer_name(page, 1)[0]) { b[0] = 0; cat(b, "SHIFT · ", 48); cat(b, layer_name(page, 1), 48); vg_text(b, 468, 21, VG_SMALL, YELLOW, VG_RIGHT); }   /* the knobs' second row */
    else if (fm) { int i = 0; while (i < FP_FX - 1 && !((fm >> i) & 1)) i++; vg_text(FP_FX_NAME[i], 468, 21, VG_SMALL, ORANGE, VG_RIGHT); }   /* an effect is held */
    else if (xy_any(b, 48)) vg_text(b, 468, 21, VG_SMALL, GREEN, VG_RIGHT);   /* 1.8: an FX PAD zone, where it is */
    else if (fp_st.master_len && fpv_clk == 3) {   /* 1.7: CLK IN is too far from the loops' tempo: both */
      b[0] = 0; cat(b, "CLK ", 48); cat(b, vg_itoa((int)(fpv_clk_bpm + 0.5f), t), 48); cat(b, " · LOOPS ", 48);
      cat(b, vg_itoa((int)(fp_st.bpm + 0.5f), t), 48); vg_text(b, 468, 21, VG_SMALL, ORANGE, VG_RIGHT);
    }
    else if (fp_st.master_len) { b[0] = 0; if (fpv_clk) cat(b, "CLK ", 48); cat(b, vg_itoa((int)(fp_st.bpm + 0.5f), t), 48); cat(b, " BPM", 48); vg_text(b, 468, 21, VG_SMALL, fp_st.running ? TEXT : DIM, VG_RIGHT); }
    else if (fp_st.f_n[0] + fp_st.f_n[1] + fp_st.f_n[2] + fp_st.f_n[3] > 0) { b[0] = 0; if (fpv_clk) cat(b, "CLK ", 48); cat(b, vg_itoa((int)(fp_st.bpm + 0.5f), t), 48); cat(b, " BPM FIELD", 48); vg_text(b, 468, 21, VG_SMALL, VIOLET, VG_RIGHT); }
    else if (demo_is()) vg_text("PLAY = A DEMO", 468, 21, VG_SMALL, PINK, VG_RIGHT);   /* a first visit: where the sound is */
    else if (fpv_clk) { b[0] = 0; cat(b, "CLK IN ", 48); cat(b, vg_itoa((int)(fpv_clk_bpm + 0.5f), t), 48); cat(b, " BPM", 48); vg_text(b, 468, 21, VG_SMALL, TEXT, VG_RIGHT); }
    else vg_text("NO LOOP YET", 468, 21, VG_SMALL, DIM, VG_RIGHT);
  }
  box_shown = offer;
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
  vibe_link_page(PAGE_NAME[page]);
  b[0] = (char)('1' + sel); b[1] = 0; vibe_link_encoder(VE_A, "PART", b);
  vibe_link_encoder(VE_B, "SOUND", fp_sound_name(sound_of(sel)));
  vibe_link_encoder(VE_DATA, "FX", FP_FX_NAME[fx_pick()]);
  vibe_led_ring(VE_A, sel / 3.0f, 0); vibe_led_ring(VE_B, (float)sound_of(sel) / (FP_NSND - 1), 0);
  vibe_led_ring(VE_DATA, fx_pick() / (float)(FP_FX - 1), 0);
  /* soft keys */
  for (int k = 0; k < 6; k++) {
    int x = k * 80, on = soft_on(k);
    uint32_t oc = k == 4 || page == PG_FX ? ORANGE : k == 3 ? DIM : k == 2 ? GREEN : PAGE_COL[page];
    if (shift) {                                     /* SHIFT: the four loop buttons and FX OFF, whatever the page */
      uint32_t sc = k < 4 ? (fp_st.state[k] == PS_REC ? RED : fp_st.state[k] == PS_DUB ? ORANGE : PCOL[k]) : YELLOW;
      vg_round(x + 3, 285, 74, 31, 5, on ? sc : PANEL);
      vg_text(soft_cap(k), x + 40, 293, VG_BOLD, on ? 0x000000 : k < 4 ? PCOL[k] : k == 4 && fx_latch ? YELLOW : 0x5A5880, VG_CENTER);
      vf_key(VB_F1 + k, x + 3, 285, 74, 31);
      continue;
    }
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
static int tdrag = -1, tdrag_y, t_tile = -1, t_xy = -1;
static void tile_xy(int x, int y, int move)          /* 1.8: the FX tab's zone t_xy, as a finger on it (pointer 10) */
{
  int z = t_xy;
  float a = vd_clamp((float)(x - XT_X(z)) / XT_W, 0.0f, 1.0f), b = vd_clamp((float)(XT_Y(z) + XT_H - y) / XT_H, 0.0f, 1.0f), u, v;
  zone_at(z, a, b, &u, &v);
  if (move) ptr_move(10, u, v); else ptr_down(10, u, v);
}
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
    if (y >= 40 && y < 68) {
      int w = 460 / PG_COUNT, i = (x - 10) / w;
      if (x >= 10 && i == PG_PLAY && page == PG_PLAY && first_visit()) play_pressed();   /* 1.8.3: it is lit and says PLAY */
      else if (x >= 10 && i >= 0 && i < PG_COUNT) open_page(i);
      return;
    }
    if (demo_offer() && y < 40 && x >= AD_X - 8) { if (box_shown) demo_another(); return; }   /* 1.9 (not the mode under it) */
    if (y < 40) { if (x > 380) cycle_mode(); else if (x > 150) select_part((sel + 1) % FP_PARTS); return; }
    if (y >= 70 && y < 200) {
      switch (page) {
      case PG_PLAY:
        if ((first_visit() || demo_just()) && in_box(x, y, DO_X, DO_Y, DO_W, DO_H)) play_pressed();   /* 1.8.3: the DEMO button */
        else if (x >= DG_X && x < DG_X + DG_S) ptr_down(10, (float)(x - DG_X) / DG_C, (float)(DG_Y + DG_S - y) / DG_C);
        else if (x >= TL_X) tile_tap((x - TL_X) / TL_W);
        break;
      case PG_SOUND: {
        int sc = shown_cat();
        if (y < 95) { int c = (x - 10) / 66; if (x >= 10 && c <= CAT_LIVE) snd_cat = c; break; }
        if (sc == CAT_PACKS) {                       /* a row: the cursor there, and open or load it */
          if (y >= 119 && y < 199) { int r = pk_top + (y - 119) / 20; if (r < pk_rows()) { pk_cur = r; packs_enter(); } }
          break;
        }
        if (sc == CAT_LIVE) { if (y >= 98) live_pressed(); break; }   /* LIVE: a tap is ENTER */
        int c = (x - 10) / 115, r = (y - 98) / 50, i = r * 4 + c;
        if (x >= 10 && c < 4 && y >= 98 && i < cat_n[sc]) { sound_set(sel, cat_list[sc][i]); snd_last = cat_list[sc][i]; }
        break;
      }
      case PG_LOOP: if (x >= 10 && x < 470) tile_tap((x - 10) / 115); break;
      case PG_FX:
        if (xy_shown()) {                            /* 1.8: a zone's tile: a finger in that zone */
          for (int z = 0; z < FP_XY; z++) if (x >= XT_X(z) && x < XT_X(z) + XT_W && y >= XT_Y(z) && y < XT_Y(z) + XT_H) { t_xy = z; tile_xy(x, y, 0); }
          break;
        }
        { int c = (x - 12) / 115, r = (y - 72) / 32; if (x >= 12 && c < 4 && r >= 0 && r < 4) pset(P_FXPICK, (float)(r * 4 + c)); }
        break;
      default: break;
      }
      return;
    }
    if (y >= 202 && y < 280 && x >= 10 && x < 470) { tdrag = (x - 10) / 115; tdrag_y = y; }
  } else if (id == VIBE_TOUCH_MOVE) {
    if (ptr_is_on(10) && t_xy >= 0) tile_xy(x, y, 1);
    else if (ptr_is_on(10)) ptr_move(10, (float)(x - DG_X) / DG_C, (float)(DG_Y + DG_S - y) / DG_C);
    else if (tdrag >= 0 && tdrag < 4) {
      int p = enc_param(page, shift, tdrag);
      if (p >= 0 && y != tdrag_y) { pturn(p, (float)(tdrag_y - y) * 0.5f, 0); param_changed(p); }
      tdrag_y = y;
    }
  } else {
    if (ptr_is_on(10)) ptr_up(10);
    t_xy = -1;
    if (t_tile >= 0) { part_button(t_tile, 0, 0); t_tile = -1; }
    tdrag = -1;
  }
}

/* ================================================================ the stage (SDK 23) ============================= */
/* Beside the device where a host can show it (the plugin, the web player): the pad as a canvas you can play with a
   mouse or fingers – drag sideways to glide, up and down to slide, the wheel to press – and the loops as paint.
   Every element is one base control and says which: the canvas = the PLAY page's grid (and the pad itself), a part's
   tile = SHIFT + F1-F4, an effect = its pad 1-16, the mode = F1, the sound = B, ALL OFF = SHIFT + F5. Nothing works
   only here. */
#define FX_Y  294                                    /* the effects: four rows of 36 */
#define FX_H  36
#define DM_Y  442                                    /* DICE and MOTION: what the selected part's dice and glide do */
enum { SH_NONE, SH_CANVAS, SH_PREV, SH_NEXT, SH_DROP, SH_DEMO, SH_ANOTHER, SH_LIVE, SH_MODE, SH_PART = SH_MODE + MODE_COUNT, SH_FX = SH_PART + FP_PARTS,
       SH_XYK = SH_FX + FP_FX };                     /* (1.8: an FX PAD zone's < and >: its effect, as the FX tab's encoders) */
#define MB_W (400 / MODE_COUNT)                      /* the mode buttons, side by side */
static int st_ptr[16], st_shift[16];
static int xp_on; static float xp_x, xp_y;            /* SHAPE: a pointer on the field, and where */
/* 1.3: a first visit sees a big DEMO button in the middle of the empty grid (a judge without a pad heard 10 s of
   silence: the only pointer was the small line under the grid). It is there while nothing is recorded or sounding, 1.8.3:
   but not in the pauses of someone who plays: it came back in every one, and the next note on the grid's middle was the
   demo, with its sounds in all four parts. */
#define DB_X (CV_X + 100)
#define DB_Y (CV_Y + 186)
#define DB_W 300
#define DB_H 104
static int demo_btn(void) { return offered() && mode_now != MODE_FIELD; }
static int stage_hit(int x, int y)
{
  if ((demo_btn() || demo_just()) && in_box(x, y, DB_X, DB_Y, DB_W, DB_H)) return SH_DEMO;   /* (1.8.3: a double click's second
                                                        half too: it played a pad there, which took the demo over at once) */
  if (is_xy()) for (int z = 0; z < FP_XY; z++) {     /* (an FX PAD zone's < and >, in its top corners) */
    float zx, zy, zw; zone_rect(z, CV_X, CV_Y, CV_S, &zx, &zy, &zw);
    if (y >= zy && y < zy + 52) { if (x >= zx && x < zx + 56) return SH_XYK + 2 * z; if (x >= zx + zw - 56 && x < zx + zw) return SH_XYK + 2 * z + 1; }
  }
  if (x >= CV_X && x < CV_X + CV_S && y >= CV_Y && y < CV_Y + CV_S) return SH_CANVAS;
  if (x < RP_X || x >= RP_X + 400) return SH_NONE;
  if (demo_offer() && in_box(x, y, AS_X - 4, AS_Y - 4, AS_W + 8, AS_H + 8)) return SH_ANOTHER;
  if (y >= 58 && y < 88) { int m = (x - RP_X) / MB_W; return m < MODE_COUNT ? SH_MODE + m : SH_NONE; }
  if (y >= 92 && y < 122) return x >= RP_X + 320 ? SH_LIVE : x < RP_X + 158 ? SH_PREV : SH_NEXT;   /* (1.5: LIVE = the LIVE tab's ENTER) */
  if (y >= 126 && y < 286) { int c = (x - RP_X) / 204, r = (y - 126) / 84; if ((x - RP_X) % 204 < 196 && (y - 126) % 84 < 76) return SH_PART + r * 2 + c; }
  if (y >= FX_Y && y < FX_Y + 4 * FX_H) { int c = (x - RP_X) / 101, r = (y - FX_Y) / FX_H; if (c < 4 && r < 4 && (y - FX_Y) % FX_H < FX_H - 4) return SH_FX + r * 4 + c; }
  if (y >= DM_Y && y < DM_Y + 36 && x >= RP_X + 316 && (fx_latch || xy_latch)) return SH_DROP;
  return SH_NONE;
}
void view_stage_event(const vibe_event *e)
{
  int pt = e->midi[0] & 15, x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e);
  float u = (float)(x - CV_X) / CV_C, v = (float)(CV_Y + CV_S - y) / CV_C;
  if (e->id == VIBE_STAGE_WHEEL) { ptr_wheel(e->value); return; }
  if (e->id == VIBE_STAGE_DOWN) {
    if (st_ptr[pt] != SH_NONE) { vibe_event up = *e; up.id = VIBE_STAGE_UP; view_stage_event(&up); }   /* (down twice: the first lets go) */
    int h = stage_hit(x, y), sh = (e->midi[1] & VIBE_STAGE_MOD_SHIFT) || shift;
    if (h == SH_CANVAS && pt > 9) h = SH_NONE;       /* (the canvas takes ten fingers) */
    st_ptr[pt] = h; st_shift[pt] = sh;
    if (h == SH_CANVAS) { ptr_down(pt, u, v); xp_on = mode_now == MODE_SHAPE; xp_x = (float)x; xp_y = (float)y; }
    else if (h >= SH_XYK) xy_kind_step((h - SH_XYK) / 2, (h - SH_XYK) % 2 ? 1 : -1);
    else if (h >= SH_FX) fx_hold(FS_STAGE, h - SH_FX, 1);
    else if (h >= SH_PART) part_button(h - SH_PART, 1, sh);
    else if (h >= SH_MODE) set_mode(h - SH_MODE);
    else if (h == SH_DROP) fx_drop_all();
    else if (h == SH_DEMO) play_pressed();
    else if (h == SH_ANOTHER) demo_another();
    else if (h == SH_LIVE) live_pressed();
    else if (h == SH_PREV) sound_step(sel, -1);
    else if (h == SH_NEXT) sound_step(sel, 1);
  } else if (e->id == VIBE_STAGE_MOVE) {
    if (st_ptr[pt] == SH_CANVAS) { ptr_move(pt, u, v); xp_x = (float)x; xp_y = (float)y; }
  } else if (e->id == VIBE_STAGE_UP) {
    int h = st_ptr[pt]; st_ptr[pt] = SH_NONE;
    if (h == SH_CANVAS) { ptr_up(pt); xp_on = 0; }
    else if (h >= SH_FX && h < SH_XYK) fx_hold(FS_STAGE, h - SH_FX, 0);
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
  if (is_xy()) {                                     /* 1.8: the FX PAD: four zones as on the pad, a finger's place in each */
    for (int z = 0; z < FP_XY; z++) { float zx, zy, zw; zone_rect(z, CV_X, CV_Y, CV_S, &zx, &zy, &zw); zone_draw(z, (int)zx, (int)zy, (int)zw, (int)zw, 2); }
  } else if (mode_now == MODE_SHAPE) {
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
      if (surface_fx()) {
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
  /* the field glowing, the paint: strokes drying, then every voice that sounds now (the part's, the loops', the keys') */
  if (!is_shape() && !is_xy()) {
    field_glow(sel, CV_X, CV_Y, CV_C, now);
    float life = 1.8f * SR;
    int n = seg_n < NSEG ? (int)seg_n : NSEG, k0 = n;
    /* (1.3: a budget of painted area, newest first: twenty fingers gliding at once drew 1024 fat strokes a frame, over
       20 ms; the oldest, most dried ones go first, and a thin stroke needs no round end) */
    for (float area = 0.0f; k0 > 0 && area < 80000.0f; k0--) {
      const seg *sg = &SEG[(seg_n - (uint32_t)n + (uint32_t)(k0 - 1)) % NSEG];
      float t = (float)(now - sg->born) / life;
      if (t >= 1 || t < 0) continue;
      float wd = sg->w * 100.0f * (1.0f - t), du = (sg->u1 - sg->u0) * CV_C, dv = (sg->v1 - sg->v0) * CV_C;
      area += (vd_absf(du) + vd_absf(dv) + wd) * (wd < 1.5f ? 1.5f : wd);
    }
    for (int k = k0; k < n; k++) {
      const seg *sg = &SEG[(seg_n - (uint32_t)n + (uint32_t)k) % NSEG];
      float t = (float)(now - sg->born) / life;
      if (t >= 1 || t < 0) continue;
      float wd = sg->w * 100.0f * (1.0f - t); if (wd < 1.5f) wd = 1.5f;
      uint32_t col = t < 0.12f ? vg_mix(0xFFFFFF, sg->col, t / 0.12f) : vg_mix(sg->col, 0x202034, (t - 0.12f) * 0.75f);
      vg_line(SX(sg->u0), SY(sg->v0), SX(sg->u1), SY(sg->v1), wd, col);
      if (wd > 5.0f) vg_circle(SX(sg->u1), SY(sg->v1), wd * 0.5f, col);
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
  if (demo_btn()) demo_box(DB_X, DB_Y, DB_W, DB_H, "click · or press SPACE");
  /* the beats of the first loop (or of the field's tempo), the one playing lit; the selected part's field steps above */
  int nb = fp_st.beats, M = fp_st.master_len;
  if (nb > 0 && M > 0 && nb <= 64) {
    int cur = (int)((float)(fp_st.m_pos % M) / M * nb);
    float dw = 500.0f / nb;
    for (int i = 0; i < nb; i++) vg_round(CV_X + (int)(i * dw) + 2, 526, (int)dw - 4, 7, 3, i == cur && fp_st.running ? TEXT : (i % 4 == 0 ? LINE : PANEL));
    if (fp_st.running && cur >= 0 && (fp_st.m_pos % M) * nb % M < M / 8)          /* the beat: the canvas's edge breathes */
      vg_frame(CV_X - 6, CV_Y - 6, CV_S + 12, CV_S + 12, 2, vg_mix(0x10101C, cur % 4 == 0 ? PCOL[sel] : LINE, 0.8f));
    field_bar(sel, CV_X + 2, 520, 496);
  } else if (fp_st.f_n[sel] > 0) field_bar(sel, CV_X + 2, 524, 496);
  else if (is_xy())                                                                  /* 1.8: how the zones are played */
    vg_text("hold keys, drag in a zone: X and Y · wheel: Z · double-click: latch · < >: its effect", CV_X + 250, 521, VG_SMALL, GREEN, VG_CENTER);
  else if (demo_is() && mode_now != MODE_FIELD)                                      /* a first visit: where the sound is */
    vg_text("nothing here yet: PLAY or SPACE plays a demo · or drag on this grid", CV_X + 250, 521, VG_SMALL, PINK, VG_CENTER);
  else vg_text(mode_now == MODE_FIELD ? "touch to paint notes in · they play on by dice · REC writes them down"
               : "play the pad, the keys or this grid · REC keeps it as a loop", CV_X + 250, 521, VG_SMALL, 0x5A5880, VG_CENTER);

  /* ---- the right column ---------------------------------------------------------------------------------------- */
  int tw = vg_text("FINGER", RP_X, 4, VG_BIG | VG_X2, PINK, VG_LEFT); tw += vg_text("PAINT", RP_X + tw, 4, VG_BIG | VG_X2, TEXT, VG_LEFT);
  (void)tw;
  if (fp_st.master_len || fpv_clk) {               /* the tempo; 1.7: CLK IN's, where it leads */
    float bpm = fp_st.master_len ? fp_st.bpm : fpv_clk_bpm;
    vg_text(vg_itoa((int)(bpm + 0.5f), u8), 940, 8, VG_BIG, fp_st.running || fpv_clk ? TEXT : DIM, VG_RIGHT);
    if (fpv_clk == 3) { char cb[24]; cb[0] = 0; cat(cb, "BPM · CLK IN ", 24); cat(cb, vg_itoa((int)(fpv_clk_bpm + 0.5f), u8), 24); vg_text(cb, 940, 32, VG_SMALL, ORANGE, VG_RIGHT); }
    else vg_text(fpv_clk ? "BPM · CLK IN" : "BPM", 940, 32, VG_SMALL, fpv_clk ? GREEN : DIM, VG_RIGHT);
  }
  another_box(1);
  /* the mode (F1) */
  static const char *const MN[MODE_COUNT] = { "DUO", "PAINT", "SHAPE", "SHAPE FX", "FIELD", "FX PAD" };
  for (int i = 0; i < MODE_COUNT; i++) {
    int f = vg_text_width(MN[i], VG_BOLD) > MB_W - 8 ? VG_SMALL : VG_BOLD;
    vg_round(RP_X + i * MB_W, 58, MB_W - 4, 28, 8, i == mode_now ? MODE_COL[i] : PANEL);
    fit_text(MN[i], RP_X + i * MB_W + (MB_W - 4) / 2, f == VG_BOLD ? 64 : 66, f, i == mode_now ? 0x000000 : DIM, MB_W - 8, VG_CENTER);
  }
  /* the selected part's sound (B) – or what was just done, or what LIVE does; LIVE beside it (1.5) */
  int lst = pk_live_state(), lon = lst == LV_LISTEN || lst == LV_TAKE;
  vg_round(RP_X, 92, 316, 28, 8, PANEL);
  if (lon || lst == LV_WORK) {
    char lt[64]; live_status(lt, sizeof lt, 1);
    fit_text(lt, RP_X + 158, 97, VG_BOLD, lst == LV_TAKE ? RED : YELLOW, 300, VG_CENTER);
    if (lon) { int m = (int)(meter_x(pk_live_level()) * 300.0f); vg_rect(RP_X + 8, 114, 300, 3, BG); vg_rect(RP_X + 8, 114, m, 3, lst == LV_TAKE ? RED : PCOL[pk_live_slot()]); }
  } else if (toast_t > 0) fit_text(toast, RP_X + 158, 98, VG_BOLD, YELLOW, 300, VG_CENTER);
  else {
    vg_text("<", RP_X + 12, 98, VG_BOLD, DIM, VG_LEFT); vg_text(">", RP_X + 304, 98, VG_BOLD, DIM, VG_RIGHT);
    b[0] = 0; cat(b, "PART ", 48); cat(b, vg_itoa(sel + 1, u8), 48); cat(b, "  ·  ", 48); cat(b, fp_sound_name(sound_of(sel)), 48); cat(b, "  ·  ", 48); cat(b, FP_CAT_NAME[fp_sound_cat(sound_of(sel))], 48);
    fit_text(b, RP_X + 158, 98, VG_BOLD, PCOL[sel], 270, VG_CENTER);
  }
  {                                                  /* LIVE: sing or play into IN 1 (the LIVE tab's ENTER) */
    int blink = (int)((now / (uint64_t)(SR * 0.25f)) & 1);
    uint32_t c = lst == LV_TAKE ? RED : lst == LV_LISTEN ? (blink ? RED : 0x5A1424) : lst == LV_WORK ? PANEL2 : PANEL;
    vg_round(RP_X + 320, 92, 76, 28, 8, c);
    vg_circle(RP_X + 335, 106, 5, lon ? 0xFFFFFF : RED);
    vg_text(lon ? "STOP" : "LIVE", RP_X + 366, 98, VG_BOLD, lon ? 0xFFFFFF : TEXT, VG_CENTER);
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
    length_text(t, b);
    if (!b[0] && fp_st.f_n[t] > 0) { field_text(t, b); vg_text(b, x + 78, y + 44, VG_SMALL, PCOL[t], VG_LEFT); }
    else vg_text(b, x + 78, y + 44, VG_SMALL, DIM, VG_LEFT);
    field_bar(t, x + 8, y + 72, 64);
    b[0] = 0; cat(b, "SHIFT+F", 48); cat(b, vg_itoa(t + 1, u8), 48); if (t == sel) cat(b, " · REC", 48);
    vg_text(b, x + 78, y + 58, VG_SMALL, 0x5A5880, VG_LEFT);
    int m = (int)(fp_st.peak[t] * 60); if (m > 60) m = 60;
    vg_rect(x + 186, y + 8, 4, 60, LINE); vg_rect(x + 186, y + 68 - m, 4, m, m > 54 ? RED : PCOL[t]);
  }
  /* the punch-in effects (pads 1-16) */
  for (int i = 0; i < FP_FX; i++) {
    int c = i % 4, r = i / 4, x = RP_X + c * 101, y = FX_Y + r * FX_H, on = (fm >> i) & 1;
    vg_round(x, y, 97, FX_H - 4, 8, on ? FXCOL[i] : PANEL);
    if (i == fx_pick()) vg_frame(x, y, 97, FX_H - 4, 2, TEXT);
    vg_text(vg_itoa(i + 1, u8), x + 6, y + 2, VG_SMALL, on ? 0x000000 : vg_mix(PANEL, FXCOL[i], 0.7f), VG_LEFT);
    if ((fx_latch >> i) & 1) vg_circle(x + 88, y + 9, 3.5f, on ? 0x000000 : YELLOW);
    fit_text(FP_FX_NAME[i], x + 50, y + 15, VG_BOLD, on ? 0x000000 : TEXT, 86, VG_CENTER);
  }
  /* DICE and MOTION of the selected part: lit where they are not as played */
  {
    static const int DK[2][5] = { { TK_DENSITY, TK_DRIFT, TK_RATE, TK_STAY, TK_DICE }, { TK_PORTA, TK_VIB, TK_VDELAY, TK_TREM, -1 } };
    static const char *const DN[2][5] = { { "DENS", "DRIFT", "", "", "#" }, { "GLIDE", "VIB", "DELAY", "TREM", "" } };
    int wide = fx_latch || xy_latch ? 312 : 396;
    vg_round(RP_X, DM_Y, wide, 36, 8, PANEL);
    for (int row = 0; row < 2; row++) {               /* (one after the other, as wide as each is) */
      int y = DM_Y + 3 + row * 16, x = RP_X + 8, end = RP_X + wide - 6;
      vg_text(row ? "MOTION" : "DICE", x, y, VG_SMALL, row ? CYAN : VIOLET, VG_LEFT);
      x += 58;
      for (int k = 0; k < 5 && DK[row][k] >= 0 && x < end; k++) {
        int pp = PT(sel, DK[row][k]);
        char v[24]; value_text(pp, v);
        b[0] = 0; cat(b, DN[row][k], 48); if (DN[row][k][0] && DN[row][k][0] != '#') cat(b, " ", 48); cat(b, v, 48);
        int lit = pget(pp) != PARAMS[pp].def;
        if (DK[row][k] == TK_VDELAY) lit = pget(PT(sel, TK_VIB)) > 0.005f || pget(PT(sel, TK_TREM)) > 0.005f;   /* (a delay of nothing is nothing) */
        fit_text(b, x, y, VG_SMALL, lit ? PCOL[sel] : 0x5A5880, end - x, VG_LEFT);
        x += vg_text_width(b, VG_SMALL) + 12;
      }
    }
    if (fx_latch || xy_latch) {                     /* SHIFT + F5: every latched effect lets go (an FX PAD zone's too) */
      vg_round(RP_X + 316, DM_Y, 80, 36, 8, YELLOW);
      vg_text("ALL OFF", RP_X + 356, DM_Y + 10, VG_BOLD, 0x000000, VG_CENTER);
    }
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
    const char *tip = tip_now();                     /* 1.9: after a demo, what to try */
    vg_text(tip ? tip : mode_now == MODE_DUO ? "and so does the pad · PAINT: the keys loop and punch"
            : mode_now == MODE_FIELD ? "keys and pad paint the field · leaning in makes a note heavier"
            : surface_fx() ? "the pad's squares punch the effects in · harder = deeper"
            : is_xy() ? "the pad is four XY effects · harder = more" : "the pad bends, swells and brightens them", RP_X + 198, 510, VG_SMALL, tip ? YELLOW : DIM, VG_CENTER);
  }
}
