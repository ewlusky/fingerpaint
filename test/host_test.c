/* FINGERPAINT for the VIBE FM – the checks that need the firmware's own C under a host written here (the SDK's C
 * linked in and called as a host calls it), built with the address and undefined sanitizers: what the scenarios
 * beside this file (fptest.mjs, the .wasm) cannot see, since a write past a buffer's end inside a .wasm's memory
 * stops nothing.
 *
 *   rate <Hz> <block>        the demo and held notes at that sample rate and block size: the sound is there, whole
 *                            numbers only, under full level; the room's eight lines lie inside its memory (above
 *                            209 kHz the engine's own layout does not fit: fp_host.c lays them again), and up to
 *                            192 kHz they are the engine's own; CV OUT moves and GATE OUT opens with the selected
 *                            part's notes (1.6), never outside 0..5 V
 *   nan                      a host's broken numbers: a note, a key and a pad with a NaN and an infinite velocity,
 *                            the same on an encoder, the pedal and the wheel: the next note sounds as it should, and
 *                            CV OUT and GATE OUT stay numbers inside 0..5 V
 *   sysex                    SysEx of every length the SDK can hand over, ROLI's header on noise, and lengths no
 *                            host should say: nothing is read outside the SDK's buffer
 *   midiout <block> <every>  MIDI OUT switched off and on every <every> blocks while the demo plays (each "on" sends
 *                            the 95 messages of the MPE set-up, then every sounding note): the host holds exactly the
 *                            notes the firmware believes it sent, and none is left on at the end
 *   demos <Hz> <block>       SHIFT + PLAY over the first demo, then over the second one's loops (1.9): each plays all its
 *                            steps in order to its end, leaves a loop in every part, no broken number, under full level
 *   packs <dir>              every pack in <dir> (served as a media source by this host: lists, stat, reads in
 *                            pieces, every new thing "not yet" first) opened, each of its sounds looked at and loaded
 *                            into slot 1 while the audio runs, a few notes played: each slot's regions inside its part
 *                            of the pool, loops inside their samples, no broken numbers (test/host_test.sh gives it the
 *                            test pack and a pack of broken files: cut FLACs, lying WAV headers, odd .sfz and XML)
 *   live <Hz> <block>        LIVE (1.5) at that rate: IN 1 sings a 220 Hz note (a NaN and an infinity in it too) into
 *                            part 1 and is taken; its region lies inside the slot's part of the pool, its loop inside
 *                            it; it is found at 220 Hz; A3 plays it with no broken numbers, under full level
 *
 *   clk <Hz> <block>         CLK IN (1.7): pulses that are no number, infinite, negative, 0, huge and a thousand in one
 *                            block first (nothing leads after them); then sixteenths at 120 lead at 120, a loop of keys is
 *                            held on them (through STOP and PLAY, and a clock 0.4 % faster), one 25 % faster is not followed,
 *                            CLEAR ALL, 24 a quarter at 400 BPM and taps at 30 lead at their tempo, and with no pulse for
 *                            a while nothing leads: no broken number, nothing over full level
 *
 * One case a process (a firmware starts once). test/host_test.sh builds and runs them; the vibe-build workflow calls it.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../fp_host.c"

float *vibe_wasm_io(void);
void vibe_wasm_init(float sr);
void vibe_wasm_event(int type, int id, int down, float value, int midi);
void vibe_wasm_audio(int frames, int has_input);
uint16_t *vibe_wasm_draw(void);
uint16_t *vibe_wasm_stage_draw(void);
int vibe_wasm_param_count(void);
const void *vibe_wasm_param_info(int i);
void vibe_wasm_param_set(int i, float v);
void *vibe_wasm_midi_out(void);
uint8_t *vibe_wasm_sysex_buf(void);
void vibe_wasm_sysex_in(int n);
void *vibe_wasm_rear(void);

/* ---- the host: nothing stored; media only for "packs": one source, "card", a folder ---- */
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>
#include "../fp_pack.h"
int live_shown(void);                                /* (fp_view.c) */
void vibe_host_log(const char *s, int len) { (void)s; (void)len; }
void vibe_host_request(int what) { (void)what; }
static const char *media_dir;
static long media_calls, media_pending;
static int media_abs(const char *name, int nl, char *out, int max)   /* "card/a/b" -> <dir>/a/b */
{
  if (nl < 4 || memcmp(name, "card", 4) || (nl > 4 && name[4] != '/')) return 0;
  int k = snprintf(out, (size_t)max, "%s", media_dir);
  for (int i = 4; i < nl && k < max - 1; i++) out[k++] = name[i];
  out[k] = 0;
  while (k > 1 && out[k - 1] == '/') out[--k] = 0;
  return strstr(out, "/..") == 0;
}
static int media_wait(int op, const char *name, int nl)            /* each new thing: "not yet" once */
{
  static char seen[4096][96]; static int n;
  char t[96]; snprintf(t, sizeof t, "%d|%.*s", op, nl > 90 ? 90 : nl, name);
  for (int i = 0; i < n; i++) if (!strcmp(seen[i], t)) return 0;
  if (n < 4096) strcpy(seen[n++], t);
  media_pending++; return 1;
}
typedef struct { char name[256]; int dir; long size; } m_ent;
static int m_cmp(const void *a, const void *b) { const m_ent *x = a, *y = b; return x->dir != y->dir ? y->dir - x->dir : strcasecmp(x->name, y->name); }
int vibe_host_store(int op, const char *name, int nl, void *data, int len)
{
  if (!media_dir) return -1;
  media_calls++;
  unsigned char *d = data; char abs[2048];
  if (op == 6) { int w = snprintf((char *)d, (size_t)len, "card\t\tTEST\n"); return w < len ? w : 0; }
  if (op < 7 || op > 9 || !media_abs(name, nl, abs, sizeof abs)) return -1;
  if (op != 9 && media_wait(op, name, nl)) return -2;
  if (op == 7) {
    if (len < 4) return -1;
    unsigned skip = d[0] | d[1] << 8 | d[2] << 16 | (unsigned)d[3] << 24;
    DIR *dir = opendir(abs); if (!dir) return -1;
    static m_ent e[2048]; int n = 0; struct dirent *de;
    while ((de = readdir(dir)) && n < 2048) {
      if (de->d_name[0] == '.') continue;
      char p[2600]; struct stat st; snprintf(p, sizeof p, "%s/%s", abs, de->d_name);
      if (lstat(p, &st) || S_ISLNK(st.st_mode)) continue;
      snprintf(e[n].name, sizeof e[n].name, "%s", de->d_name); e[n].dir = S_ISDIR(st.st_mode); e[n].size = (long)st.st_size; n++;
    }
    closedir(dir);
    qsort(e, (size_t)n, sizeof e[0], m_cmp);
    int w = 0;
    for (int i = (int)skip; i < n; i++) {
      char l[400]; int k = e[i].dir ? snprintf(l, sizeof l, "d\t\t%s\n", e[i].name) : snprintf(l, sizeof l, "f\t%ld\t%s\n", e[i].size, e[i].name);
      if (w + k > len) break; memcpy(d + w, l, (size_t)k); w += k;
    }
    return w;
  }
  struct stat st; if (stat(abs, &st)) return -1;
  if (op == 8) {
    if (len < 16) return -1;
    uint64_t t[2] = { (uint64_t)st.st_size, (uint64_t)st.st_mtime }; memcpy(d, t, 16);
    return S_ISDIR(st.st_mode) ? 2 : 1;
  }
  if (len < 8 || !S_ISREG(st.st_mode)) return -1;              /* read: the offset in the first 8 bytes; stops at 64 KB edges */
  uint64_t off = 0; for (int i = 0; i < 8; i++) off |= (uint64_t)d[i] << (8 * i);
  if (media_wait(op, name, nl) && off == 0) return -2;
  if (off >= (uint64_t)st.st_size) return 0;
  long want = len, edge = (long)(65536 - off % 65536); if (want > edge) want = edge;
  FILE *f = fopen(abs, "rb"); if (!f) return -1;
  fseek(f, (long)off, SEEK_SET); long got = (long)fread(d, 1, (size_t)want, f); fclose(f);
  return (int)got;
}

static float rate = 48000.0f;
static long frames_done, bad_samples;
static float peak;
static double sum2;
static uint8_t held[16][128];                         /* MIDI out, as a host hears it: the notes that are on */
static long midi_msgs;
static long rear_bad, gate_blocks;                    /* 1.6: CV OUT and GATE OUT as a host reads them after a block */
static float cv_lo = 9.0f, cv_hi = -9.0f;
static void block(int n)
{
  float *io = vibe_wasm_io();
  vibe_wasm_audio(n, 0);
  for (int i = 0; i < 2 * 256; i++) {                 /* (left at 256, right at 512) */
    float v = io[256 + i];
    if (i % 256 >= n) continue;
    if (!(v == v) || v > 1e30f || v < -1e30f) { bad_samples++; continue; }
    if (fabsf(v) > peak) peak = fabsf(v);
    sum2 += (double)v * v;
  }
  uint8_t *base = vibe_wasm_midi_out();               /* w @0, r @4, the messages @16, 6 bytes each (vibe_sdk.c) */
  uint32_t w, r; memcpy(&w, base, 4); memcpy(&r, base + 4, 4);
  for (; r != w; r++) {
    const uint8_t *q = base + 16 + (r % 256u) * 6u;
    if (!q[5]) { uint32_t z = 0; memcpy(base + 12, &z, 4); continue; }   /* (the SysEx: taken) */
    int hi = q[2] & 0xF0, c = q[2] & 15;
    midi_msgs++;
    if (hi == 0x90 && q[4]) held[c][q[3]]++;
    else if ((hi == 0x80 || hi == 0x90) && held[c][q[3]]) held[c][q[3]]--;
  }
  memcpy(base + 4, &w, 4);
  const float *rr = vibe_wasm_rear();                 /* cv_out, gate_out, ... (vibe_sdk.c) */
  if (!(rr[0] == rr[0]) || rr[0] < 0.0f || rr[0] > 5.0f || (rr[1] != 0.0f && rr[1] != 5.0f)) rear_bad++;
  else { if (rr[0] < cv_lo) cv_lo = rr[0]; if (rr[0] > cv_hi) cv_hi = rr[0]; gate_blocks += rr[1] > 2.5f; }
  frames_done += n;
}
static void run(double secs, int n) { long k = (long)(secs * rate / n + 0.5); while (k-- > 0) { block(n); if (!(k & 3)) { vibe_wasm_draw(); vibe_wasm_stage_draw(); } } }
static void meter0(void) { peak = 0; sum2 = 0; frames_done = 0; }
static double rms(void) { return frames_done ? sqrt(sum2 / (2.0 * (double)frames_done)) : 0.0; }
static void button(int id, int n) { vibe_wasm_event(VIBE_EV_BUTTON, id, 1, 0, 0); run(0.03, n); vibe_wasm_event(VIBE_EV_BUTTON, id, 0, 0, 0); run(0.03, n); }
static void note(int ch, int nn, int down, float vel) { vibe_wasm_event(VIBE_EV_NOTE, nn, down, vel, ch | VIBE_NOTE_MIDI << 8); }
static int param(const char *id)
{
  for (int i = 0; i < vibe_wasm_param_count(); i++) if (!strcmp(((const vibe_param *)vibe_wasm_param_info(i))->id, id)) return i;
  printf("no parameter %s\n", id); exit(2);
}
static int fail(const char *what) { printf("FAILED: %s\n", what); return 1; }

/* ---- live ---- */
static double lv_ph;
static void block_in(int n, double t)                 /* a block with IN 1: a 220 Hz voice from 0.3 s to 1.5 s */
{
  float *io = vibe_wasm_io();
  for (int i = 0; i < n; i++) {
    double tt = t + (double)i / rate, a = tt >= 0.3 && tt < 1.5 ? 0.3 : 0.0;
    lv_ph += 220.0 / rate; if (lv_ph >= 1.0) lv_ph -= 1.0;
    io[i] = (float)(a * (sin(6.283185307 * lv_ph) + 0.5 * sin(12.56637061 * lv_ph) + 0.25 * sin(18.84955592 * lv_ph)));
  }
  union { uint32_t u; float f; } qn = { 0x7FC00000u }, inf = { 0x7F800000u };
  if (t > 0.8 && t < 0.8 + (double)n / rate) { io[0] = qn.f; io[n - 1] = inf.f; }   /* (a host's broken numbers) */
  vibe_wasm_audio(n, 1);
  float *o = io + 256;
  for (int i = 0; i < n; i++) if (!(o[i] == o[i]) || o[i] > 1e30f || o[i] < -1e30f) bad_samples++;
}
static int t_live(int n)
{
  run(0.1, n);
  button(VB_K2, n); button(VB_K2, n); button(VB_K2, n);   /* SOUND, PACKS, LIVE */
  if (!live_shown()) return fail("K2 three times is not the LIVE tab");
  button(VB_ENTER, n);
  double t = 0.0; long k = 0;
  while (t < 3.2) { block_in(n, t); t += (double)n / rate; if (!(k++ & 3)) { vibe_wasm_draw(); vibe_wasm_stage_draw(); } }
  for (int i = 0; i < 400 && pk_live_state() != LV_OFF; i++) { block(n); vibe_wasm_draw(); }
  if (!pk.live[0] || !pk.loaded[0]) return fail("no take in part 1's slot");
  const fp_preg *g = &fp_pk[0].r[0];
  int slotn = 16 * 1024 * 1024 / FP_PACKS;
  printf("live %.0f, blocks of %d: %s, root %.2f, %.2f s, loop %d (%d-%d of %d), rate %.0f\n", (double)rate, n, pk.sname[0], (double)pk.lroot[0],
         (double)pk.lsecs[0], g->loop, g->loop0, g->loop1, g->len, (double)g->rate);
  if (fp_pk[0].n != 1 || g->off != 0 || g->len <= 0 || g->len > slotn) return fail("the take lies outside its slot");
  if (g->loop == PL_CONT && (g->loop0 < 0 || g->loop1 <= g->loop0 + 4 || g->loop1 > g->len)) return fail("the loop lies outside the take");
  if (fabsf(pk.lroot[0] - 57.0f) > 0.15f) return fail("not found at 220 Hz (A3)");
  meter0(); note(1, 57, 1, 0.8f); run(1.0, n); note(1, 57, 0, 0.5f); run(0.5, n);
  printf("  A3 played: peak %.3f, rms %.4f\n", (double)peak, rms());
  if (bad_samples) return fail("a sample that is no number");
  if (peak > 1.0f) return fail("over full level");
  if (rms() < 0.01) return fail("no sound");
  return 0;
}

/* ---- rate ---- */
static int t_rate(int n)
{
  static const int RL[RVN] = { 1423, 1637, 1811, 1999, 2203, 2399, 2617, 2803 };
  int bad = 0, own = 1, end = 0;
  for (int i = 0; i < RVN; i++) {
    if (rv_off[i] < 0 || rv_len[i] < 8 || rv_off[i] + rv_len[i] > FP_ROOM_N || rv_off[i] < end) bad = 1;
    end = rv_off[i] + rv_len[i];
    if (rv_len[i] != ((int)((float)RL[i] * rate * (0.5f / 48000.0f)) | 1)) own = 0;
  }
  if (bad) return fail("a line of the room lies outside its memory");
  if (rate <= 192000.0f && !own) return fail("the room's lines are not the engine's own at a rate it was built for");
  vibe_wasm_param_set(param("reverb"), 1.0f); vibe_wasm_param_set(param("echo"), 1.0f);
  run(0.1, n);
  button(VB_PLAY, n);                                 /* the demo */
  meter0();
  run(2.5, n);
  for (int k = 0; k < 5; k++) note(1 + k, 48 + 4 * k, 1, 0.9f);   /* and five fingers on it: its loops are ours now */
  run(1.5, n);
  for (int k = 0; k < 5; k++) note(1 + k, 48 + 4 * k, 0, 0.5f);
  run(1.0, n);
  double r = rms();
  printf("rate %.0f, blocks of %d: peak %.3f, rms %.4f, room %d of %d samples%s; CV OUT %.2f to %.2f V, GATE high %ld blocks\n", (double)rate, n, (double)peak, r, end, FP_ROOM_N, own ? "" : " (laid out again: the engine's own does not fit)", (double)cv_lo, (double)cv_hi, gate_blocks);
  if (bad_samples) return fail("a sample that is no number");
  if (rear_bad) return fail("CV OUT or GATE OUT outside 0..5 V (or not a number)");
  if (!gate_blocks || cv_hi <= cv_lo) return fail("the selected part's notes did not reach CV OUT and GATE OUT");
  if (peak > 1.0f) return fail("over full level");
  if (r < 0.01) return fail("no sound");
  return 0;
}

/* ---- nan ---- */
static int t_nan(int n)
{
  union { uint32_t u; float f; } qn = { 0x7FC00000u }, inf = { 0x7F800000u }, ninf = { 0xFF800000u };
  const float BADV[3] = { qn.f, inf.f, ninf.f };
  run(0.2, n);
  note(1, 60, 1, 0.8f); run(0.4, n); note(1, 60, 0, 0.5f);
  meter0(); note(1, 64, 1, 0.8f); run(0.5, n); note(1, 64, 0, 0.5f);
  double before = rms();
  run(1.5, n);
  for (int k = 0; k < 3; k++) {
    float v = BADV[k];
    note(2, 62, 1, v); run(0.1, n); note(2, 62, 0, v);
    vibe_wasm_event(VIBE_EV_KEY, 5, 1, v, 0); run(0.1, n); vibe_wasm_event(VIBE_EV_KEY, 5, 0, v, 0);
    vibe_wasm_event(VIBE_EV_NOTE, 65, 1, v, 0 | VIBE_NOTE_HOST << 8); run(0.1, n); vibe_wasm_event(VIBE_EV_NOTE, 65, 0, v, 0 | VIBE_NOTE_HOST << 8);
    vibe_wasm_event(VIBE_EV_PAD, 3, 1, v, 0); run(0.1, n); vibe_wasm_event(VIBE_EV_PAD, 3, 0, v, 0);
    for (int e = 0; e < 8; e++) vibe_wasm_event(VIBE_EV_ENCODER, e, 0, v, 0);
    vibe_wasm_event(VIBE_EV_PEDAL, VIBE_PEDAL_EXPR, 0, v, 0);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_WHEEL, 1, v, 0);
    vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_DOWN, 1, v, 0); vibe_wasm_event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, v, 0);
    vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_DOWN, 1, v, 0); vibe_wasm_event(VIBE_EV_TOUCH, VIBE_TOUCH_UP, 0, v, 0);
    run(0.3, n);
  }
  for (int p = 0; p < 16; p++) { vibe_wasm_event(VIBE_EV_PAD, p, 0, 0, 0); }
  button(VB_STOP, n);
  run(2.0, n);
  long was_bad = bad_samples;
  vibe_wasm_param_set(param("mix_select"), 1.0f);
  meter0(); note(1, 64, 1, 0.8f); run(0.5, n); note(1, 64, 0, 0.5f);
  double after = rms();
  printf("nan: a note before %.4f rms, the same note after the broken numbers %.4f rms, samples that are no number %ld\n", before, after, bad_samples);
  if (bad_samples || was_bad) return fail("a host's NaN or infinity reached the sound");
  if (rear_bad) return fail("a host's NaN or infinity reached CV OUT or GATE OUT");
  if (after < 0.5 * before || before < 0.01) return fail("the note after the broken numbers does not sound as before");
  return 0;
}

/* ---- clk (1.7) ---- */
static double ck_t, ck_next, ck_last = -1.0;
static void clock_run(double secs, double per, int n)  /* blocks of n frames, a pulse on CLK IN every per seconds (0: none) */
{
  double end = ck_t + secs, draw = ck_t;
  while (ck_t < end) {
    while (per > 0.0 && ck_t >= ck_next) {           /* (each pulse due in this block, with its own gap) */
      float v = ck_last < 0.0 ? 0.0f : (float)(ck_next - ck_last);
      vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, v, 0);
      ck_last = ck_next; ck_next += per;
    }
    block(n); ck_t += (double)n / rate;
    if (ck_t >= draw) { vibe_wasm_draw(); vibe_wasm_stage_draw(); draw += 1.0 / 30.0; }   /* (the picture 30 times a second) */
  }
  if (per <= 0.0) { ck_last = -1.0; ck_next = ck_t; }
}
static int t_clk(int n)
{
  union { uint32_t u; float f; } qn = { 0x7FC00000u }, inf = { 0x7F800000u }, ninf = { 0xFF800000u };
  const float BAD[] = { qn.f, inf.f, ninf.f, -1.0f, 0.0f, 1e30f, -1e30f, 1e-30f, 5000.0f, 1e-7f };
  for (int k = 0; k < 10; k++) { vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, BAD[k], 0); clock_run(0.02, 0, n); }
  for (int k = 0; k < 1000; k++) vibe_wasm_event(VIBE_EV_CLOCK, 0, 1, 0.001f, 0);   /* a flood: more than the ring holds */
  clock_run(3.0, 0, n);                              /* (it stops: nothing leads) */
  int quiet0 = fpv_clk;
  ck_next = ck_t;
  clock_run(2.0, 0.125, n);                          /* sixteenths at 120 */
  int lead = fpv_clk; float bpm16 = fpv_clk_bpm;
  button(VB_REC, n);                                 /* a loop of keys, on the clock */
  for (int k = 0; k < 8; k++) { vibe_wasm_event(VIBE_EV_KEY, k % 5, 1, 0.8f, 0); clock_run(0.12, 0.125, n); vibe_wasm_event(VIBE_EV_KEY, k % 5, 0, 0.0f, 0); clock_run(0.13, 0.125, n); }
  button(VB_REC, n);
  clock_run(4.0, 0.125, n);
  int held = fpv_clk;
  button(VB_STOP, n); clock_run(1.0, 0.125, n); button(VB_PLAY, n); clock_run(2.0, 0.125, n);
  int held2 = fpv_clk;
  clock_run(3.0, 0.1245, n);                         /* a little faster: still held */
  int held3 = fpv_clk;
  clock_run(3.0, 0.100, n);                          /* 25 % faster: the loops keep their tempo */
  int far = fpv_clk;
  vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 1, 0, 0); button(VB_STOP, n); button(VB_STOP, n); vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 0, 0, 0);
  clock_run(1.0, 0.100, n);                          /* every loop cleared: it leads again */
  int lead2 = fpv_clk;
  clock_run(2.0, 60.0 / 400.0 / 24.0, n);            /* 24 a quarter at 400 BPM */
  float bpm24 = fpv_clk_bpm;
  clock_run(9.0, 2.0, n);                            /* taps at 30 BPM */
  float bpm30 = fpv_clk_bpm;
  clock_run(6.0, 0, n);                              /* it stops */
  int quiet1 = fpv_clk;
  button(VB_REC, n);                                 /* a loop laid without the clock: 4 s, 8 beats at 120 */
  for (int k = 0; k < 8; k++) { vibe_wasm_event(VIBE_EV_KEY, k % 5, 1, 0.8f, 0); clock_run(0.25, 0, n); vibe_wasm_event(VIBE_EV_KEY, k % 5, 0, 0.0f, 0); clock_run(0.25, 0, n); }
  button(VB_REC, n);
  clock_run(1.0, 0, n);
  double lb = M > 0 && fp_st.beats > 0 ? (double)M / rate / (double)fp_st.beats : 0.5;   /* its beat, as the blocks made it */
  ck_next = ck_t;
  clock_run(3.0, lb / 4.0 * 1.2, n);                 /* sixteenths 20 % slower: 6.7 of its beats, not followed */
  int far2 = fpv_clk;
  clock_run(3.0, lb / 4.0 * 1.004, n);               /* 0.4 % slower: 8 beats, held */
  int held4 = fpv_clk;
  clock_run(3.0, 0, n);
  printf("clk %d: led %d/%d at %.2f BPM, held %d/%d/%d, far %d, 24 a quarter %.2f, taps %.2f, stopped %d/%d, a loop laid before at %.1f: a clock 20 %% slower %d, 0.4 %% slower %d, peak %.3f, samples that are no number %ld\n",
         n, lead, lead2, (double)bpm16, held, held2, held3, far, (double)bpm24, (double)bpm30, quiet0, quiet1, 60.0 / lb, far2, held4, (double)peak, bad_samples);
  if (bad_samples) return fail("CLK IN brought a broken number into the sound");
  if (peak >= 1.0f) return fail("over full level");
  if (quiet0 || quiet1) return fail("CLK IN leads with no pulses");
  if (lead != 1 || lead2 != 1 || fabsf(bpm16 - 120.0f) > 0.5f) return fail("sixteenths at 120 do not lead at 120");
  if (held != 2 || held2 != 2 || held3 != 2) return fail("the loop is not held on the pulses");
  if (far != 3) return fail("a clock 25 % away is followed");
  if (far2 != 3 || held4 != 2) return fail("a loop laid before the clock: held at the wrong tempo, or not at its own");
  if (fabsf(bpm24 - 400.0f) > 4.0f || fabsf(bpm30 - 30.0f) > 0.5f) return fail("24 a quarter at 400 or taps at 30: the wrong tempo");
  return 0;
}

/* ---- sysex ---- */
static uint32_t xs = 0x2545F491u;
static uint32_t rnd(void) { xs ^= xs << 13; xs ^= xs >> 17; xs ^= xs << 5; return xs; }
static int t_sysex(int n)
{
  static const uint8_t ROLI[6] = { 0xF0, 0x00, 0x21, 0x10, 0x77, 0x40 };
  uint8_t *b = vibe_wasm_sysex_buf();
  run(0.1, n);
  for (int len = 0; len <= 4096; len += len < 80 ? 1 : 251) {          /* every short length, then long ones */
    for (int k = 0; k < 6; k++) {
      for (int i = 0; i < len; i++) b[i] = (uint8_t)(rnd() & 127u);
      if (k) for (int i = 0; i < 6 && i < len; i++) b[i] = ROLI[i];    /* ROLI's header on noise */
      if (k > 1 && len > 0) b[len - 1] = 0xF7;
      if (k > 2 && len > 8) {                                           /* ... with its checksum right: the bits are read */
        uint8_t c = (uint8_t)(len - 8);
        for (int i = 6; i < len - 2; i++) c = (uint8_t)(c + c * 2 + b[i]);
        b[len - 2] = c & 0x7F;
      }
      vibe_wasm_sysex_in(len);
      if (!(k & 1)) block(n);
    }
  }
  /* lengths no host should say (the SDK refuses them itself; an event that came past it must not be believed) */
  static const float LEN[] = { -1.0f, 4097.0f, 65536.0f, 1e9f, 3e9f, -3e9f };
  for (unsigned k = 0; k < sizeof LEN / sizeof LEN[0]; k++) {
    for (int i = 0; i < 6; i++) b[i] = ROLI[i];
    vibe_wasm_event(VIBE_EV_SYSEX, 0, 1, LEN[k], 0);
    block(n);
  }
  run(0.5, n);
  printf("sysex: every length taken or refused, nothing read outside the SDK's buffer\n");
  return bad_samples ? fail("a sample that is no number") : 0;
}

/* ---- midiout ---- */
static int t_midiout(int n, int every)
{
  int mo = param("midi_out"), most = 0, wrong = 0, ons = 0, state = 0, demo = 0;
  run(0.2, n);
  button(VB_PLAY, n);
  long total = (long)(27.0 * rate / n);
  for (long b = 0; b < total; b++) {
    if (!(b % every)) { state = !state; vibe_wasm_param_set(mo, state ? (float)(1 + (b / every / 2) % 3) : 0.0f); ons += state; }
    block(n);
    if (!(b % 3)) vibe_wasm_draw();
    if (dm_run) demo++;
    if (mo_n > most) most = mo_n;
    for (int c = 0; c < MO_CHS; c++) {                /* what the host holds on each member channel = what was sent */
      int cnt = 0, which = -1;
      for (int k = 0; k < 128; k++) if (held[c + 1][k]) { cnt += held[c + 1][k]; which = k; }
      if (mo_c[c].slot1 ? (cnt != 1 || which != mo_c[c].note) : cnt != 0) {
        if (wrong++ < 8) printf("  block %ld, channel %d: the host holds %d note(s) (%d), the firmware believes %s %d\n", b, c + 2, cnt, which, mo_c[c].slot1 ? "note" : "none, last", mo_c[c].note);
      }
    }
  }
  vibe_wasm_param_set(mo, 0.0f); run(1.0, n);
  int left = 0; for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) left += held[c][k];
  printf("midiout: blocks of %d, switched on %d times, %d blocks with the demo playing, %ld messages; most in one block %d of %d; blocks where the host and the firmware differ %d; notes left on %d\n",
         n, ons, demo, midi_msgs, most, MO_MAX, wrong, left);
  if (demo < 100) return fail("the demo did not play");
  if (midi_msgs < 1000) return fail("MIDI OUT sent next to nothing");
  if (wrong) return fail("the host does not hold the notes the firmware believes it sent");
  if (left) return fail("a note was left on");
  if (most >= MO_MAX) return fail("a block reached MIDI OUT's limit: a message was dropped");
  return 0;
}

/* ---- demos ---- */
static int t_demos(int n)
{
  static const int STEPS[FP_DEMOS] = { 4, 5, 5 };
  static const double SECS[FP_DEMOS] = { 24.5, 30.5, 22.6 };
  run(0.2, n);
  button(VB_PLAY, n); run(0.9, n);
  for (int k = 2; k <= FP_DEMOS; k++) {
    vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 1, 0, 0); run(0.05, n);
    button(VB_PLAY, n);
    vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 0, 0, 0);
    meter0();
    int last = -1, turned = 0, moved = 0;
    for (long b = 0, total = (long)(SECS[k - 1] * rate / n); b < total; b++) {
      block(n);
      if (!(b & 3)) vibe_wasm_draw();
      int ph = fpv_demo_phase();
      if (ph >= 0 && ph != last) { if (ph != FP_DEMO_DONE && ph != last + 1) turned = 1; if (ph != FP_DEMO_DONE) last = ph; }
      for (int i = 0; i < DM_FINGERS; i++) if (DMF[i].on && DMF[i].sent != 0.0f) moved++;
    }
    int loops = 0; for (int p = 0; p < FP_PARTS; p++) loops += fp_st.state[p] == PS_PLAY;
    double r = rms();
    printf("demos %.0f, blocks of %d: demo %d, last step %d, %s, %d loops, glides in %d finger-blocks, peak %.3f, rms %.4f\n", (double)rate, n, k, last + 1, dm_run ? "STILL PLAYING" : "over", loops, moved, (double)peak, r);
    if (bad_samples) return fail("a sample that is no number");
    if (turned || last != STEPS[k - 1] - 1) return fail("a demo's steps are not all there, one after the other");
    if (dm_run) return fail("a demo does not end");
    if (loops != FP_PARTS) return fail("a demo did not leave a loop in every part");
    if (!moved) return fail("no finger of the demo glided");
    if (peak > 1.0f) return fail("over full level");
    if (r < 0.02) return fail("a demo that is not heard");
  }
  return 0;
}

/* every pack of the folder: each sound looked at, loaded into slot 1 (part 1) with the audio running, notes played */
static void runb(int blocks) { for (int i = 0; i < blocks; i++) { block(128); if (i % 6 == 0) vibe_wasm_draw(); } }
static int slot_sane(int k, char *why, int n)
{
  const fp_pack_info *pi = &fp_pk[k];
  const int32_t lo = (int32_t)(k * (16 * 1024 * 1024 / FP_PACKS)), hi = lo + 16 * 1024 * 1024 / FP_PACKS;
  if (pi->n < 1 || pi->n > FP_PREG) { snprintf(why, (size_t)n, "%d regions", pi->n); return 0; }
  for (int r = 0; r < pi->n; r++) {
    const fp_preg *g = &pi->r[r];
    if (g->len < 1 || g->off < lo || g->off + g->len > hi) { snprintf(why, (size_t)n, "region %d outside its slot (%d+%d)", r, g->off, g->len); return 0; }
    if (!(g->rate > 100 && g->rate < 400000) || !(g->gain == g->gain) || g->gain < 0 || g->gain > 100) { snprintf(why, (size_t)n, "region %d rate %g gain %g", r, g->rate, g->gain); return 0; }
    if (g->loop != PL_NONE && g->loop != PL_ONESHOT && (g->loop0 < 0 || g->loop1 > g->len || g->loop1 <= g->loop0)) { snprintf(why, (size_t)n, "region %d loop %d..%d of %d", r, g->loop0, g->loop1, g->len); return 0; }
    if (g->lokey > g->hikey) { snprintf(why, (size_t)n, "region %d keys %d..%d", r, g->lokey, g->hikey); return 0; }
  }
  return 1;
}
static int t_packs(const char *dir)
{
  media_dir = dir;
  vibe_wasm_init(rate);
  runb(20);
  if (!pk.ready || pk.n < 1) return fail("the media source was not listed");
  pk_enter(0); runb(20);                              /* "card": its folders */
  int folders = pk.n, loaded = 0, refused = 0, sounds = 0, bad = 0;
  for (int f = 0; f < folders; f++) {
    if (pk.e[f].kind != PKE_DIR) continue;
    char fname[PK_NAME]; snprintf(fname, sizeof fname, "%s", pk.e[f].name);
    pk_enter(f);
    for (int w = 0; w < 4000; w++) { runb(1); int all = pk.np > 0; for (int i = 0; i < pk.np; i++) if (pk.p[i].ok == PKS_UNKNOWN) all = 0; if (all) break; }
    printf("packs: %s: %d sounds\n", fname, pk.np);
    for (int i = 0; i < pk.np; i++) {
      sounds++;
      long bad0 = bad_samples; float pk0 = peak; peak = 0;
      if (!pk_load(0, i)) { refused++; printf("  %-24s refused: %s\n", pk.p[i].name, pk.msg); continue; }
      int w = 0; while (pk.busy && w < 40000) { runb(1); w++; }
      if (pk.busy) { printf("  %-24s still loading after %d blocks\n", pk.p[i].name, w); bad++; continue; }
      if (!pk.loaded[0]) { refused++; printf("  %-24s not loaded: %s\n", pk.p[i].name, pk.msg); continue; }
      char why[96] = "";
      runb(12);
      for (int nn = 0; nn < 6; nn++) {                 /* notes on part 1: MIDI channel 2 (and 10 for a kit's pads) */
        int note = 36 + nn * 7, ch = pk.sdrums[0] ? 9 : 1;
        vibe_wasm_event(5, 0, 0, 0, (0x90 | ch) | note << 8 | 100 << 16); runb(40);
        vibe_wasm_event(5, 0, 0, 0, (0x80 | ch) | note << 8 | 64 << 16); runb(10);
      }
      int ok = slot_sane(0, why, sizeof why) && bad_samples == bad0;
      printf("  %-24s %s in %d blocks, %d regions, peak %.3f %s%s\n", pk.p[i].name, pk.msg, w, fp_pk[0].n, peak, ok ? "" : "BAD ", why);
      if (!ok) bad++; else loaded++;
      if (pk0 > peak) peak = pk0;
    }
    pk_up(); runb(20);
  }
  printf("packs: %d sounds, %d loaded, %d refused, %d bad; media calls %ld (%ld not yet); broken numbers %ld\n", sounds, loaded, refused, bad, media_calls, media_pending, bad_samples);
  if (!loaded) return fail("nothing loaded");
  if (bad || bad_samples) return fail("a slot was not sane or the sound broke");
  return 0;
}

int main(int argc, char **argv)
{
  const char *what = argc > 1 ? argv[1] : "";
  int r = 2;
  if (!strcmp(what, "rate") && argc > 3) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_rate(atoi(argv[3])); }
  else if (!strcmp(what, "nan")) { vibe_wasm_init(rate); r = t_nan(128); }
  else if (!strcmp(what, "sysex")) { vibe_wasm_init(rate); r = t_sysex(128); }
  else if (!strcmp(what, "midiout") && argc > 3) { vibe_wasm_init(rate); r = t_midiout(atoi(argv[2]), atoi(argv[3])); }
  else if (!strcmp(what, "demos") && argc > 3) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_demos(atoi(argv[3])); }
  else if (!strcmp(what, "packs") && argc > 2) r = t_packs(argv[2]);
  else if (!strcmp(what, "live") && argc > 3) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_live(atoi(argv[3])); }
  else if (!strcmp(what, "clk") && argc > 3) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_clk(atoi(argv[3])); }
  else printf("usage: host_test rate <Hz> <block> | nan | sysex | midiout <block> <every> | packs <dir> | live <Hz> <block> | clk <Hz> <block>\n");
  if (!r && rear_bad) r = fail("CV OUT or GATE OUT outside 0..5 V (or not a number)");   /* (every case: 1.6's rear) */
  return r;
}
