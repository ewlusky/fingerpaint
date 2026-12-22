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
 *   stop <Hz> <what>         STOP is silence (1.9.2): each of the sixteen effects latched over two loops, the FX PAD's zones too,
 *                            then STOP by the button, by a DAW's word, and by a DAW that gives its place while the window is
 *                            shut: nothing sounds a few seconds later, what holds a sound or the tape (REPEAT, RISE, DOUBLE,
 *                            FREEZE, TAPE STOP) has let go, everything else is still latched, and PLAY is heard. A hand's
 *                            FREEZE goes on until the hand lets go; a note that two keyboards hold leaves no effect behind
 *   hands <Hz>               what a hand does in a hurry, and what it left lying (1.9.3): a key, the stage's grid and an
 *                            effect's pad pressed and let go between two blocks, as a tap on a trackpad does, sound as if
 *                            held for 100 ms, and MIDI's notes end where they say; a MIDI note held while MPE is turned
 *                            on or off ends when it is let go; STOP while nothing runs lets every note go; a take that
 *                            STOP closes with nothing in it is no loop, PLAY over loops without a note is the demo, and
 *                            over muted ones says which part is muted
 *   keep project             a DAW's project (1.9.1): what one firmware saves when the host says so, the next one opens (each
 *                            in a process of its own): loops, layers, a loop shorter than the first and a field come back
 *                            stopped, the same notes at the same times; a layer that was open is left out; nothing is lost
 *                            where there is no room, or with a later version's file, or loops too long for the rate. With
 *                            FREEZE and REPEAT latched as it was saved, it is heard at PLAY (1.9.2)
 *   keep rates               the same from sample rate to sample rate, saved at each, and back at the first
 *   keep full                a loop memory that is full to its last move, there and back
 *   keep spoilt              twenty thousand damaged files, most with a checksum that is right: nothing is read or written
 *                            outside its place, and what passes for whole is played with, undone and cleared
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
void *vibe_wasm_transport(void);

/* ---- the host: nothing stored (but in "keep"); media only for "packs": one source, "card", a folder ---- */
#include <dirent.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <strings.h>
#include <unistd.h>
#include "../fp_pack.h"
int live_shown(void);                                /* (fp_view.c) */
int demo_offer(void); extern char toast[48];         /* (main.c) */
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
typedef struct { int32_t t; int note, vel; } heard_t;
typedef struct {                                      /* "keep": what one firmware leaves to the next, in memory they share */
  int n, full, writes; struct { char name[32]; int len; uint8_t d[1 << 21]; } f[6];
  int32_t M, L[FP_PARTS], ntakes[FP_PARTS], nev[FP_PARTS], paint[FP_PARTS];
  int nh; heard_t h[4096];
} store_t;
static store_t *ST;
static int st_find(const char *name) { for (int i = 0; i < ST->n; i++) if (!strcmp(ST->f[i].name, name)) return i; return -1; }
static int st_op(int op, const char *name, int nl, void *data, int len)   /* 0 read, 1 write, 2 size, 3 delete */
{
  char s[32]; snprintf(s, sizeof s, "%.*s", nl, name);
  int i = st_find(s);
  if (op == 1) {
    ST->writes++;
    if (ST->full || len > (int)sizeof ST->f[0].d) return -1;
    if (i < 0) { if (ST->n >= 6) return -1; i = ST->n++; strcpy(ST->f[i].name, s); }
    memcpy(ST->f[i].d, data, (size_t)len); ST->f[i].len = len; return 0;
  }
  if (i < 0) return -1;
  if (op == 0) { int k = ST->f[i].len < len ? ST->f[i].len : len; memcpy(data, ST->f[i].d, (size_t)k); return k; }
  if (op == 2) return ST->f[i].len;
  if (i != --ST->n) ST->f[i] = ST->f[ST->n];
  return 0;
}
int vibe_host_store(int op, const char *name, int nl, void *data, int len)
{
  if (ST && op >= 0 && op <= 3) return st_op(op, name, nl, data, len);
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
static heard_t heard[4096]; static int heard_n = -1; static long heard_t0;   /* "keep": every note-on MIDI OUT sends, while heard_n >= 0 */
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
    if (hi == 0x90 && q[4] && heard_n >= 0 && heard_n < 4096) heard[heard_n++] = (heard_t){ (int32_t)(frames_done - heard_t0) + (q[0] | q[1] << 8), q[3], q[4] };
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

/* ---- keep (1.9.1) ---- a project, saved by one firmware and opened by the next: each in a process of its own (a
 * firmware starts once), the store in memory they share. What a WANT asks is printed with its answer. */
#define KN 128
static int kp_bad;
#define WANT(c, ...) do { int ok_ = !!(c); printf(ok_ ? "  ok    " : "  WRONG "); printf(__VA_ARGS__); putchar('\n'); if (!ok_) kp_bad++; } while (0)
static void apart(void (*f)(void))
{
  int st = 0; fflush(stdout);
  pid_t p = fork();
  if (!p) {
    alarm(300); kp_bad = 0; f();
    if (bad_samples || rear_bad || peak > 1.0f) WANT(0, "a broken number, or over full level (%.3f)", (double)peak);
    fflush(stdout); _exit(kp_bad ? 1 : 0);
  }
  if (p < 0 || waitpid(p, &st, 0) != p || !WIFEXITED(st) || WEXITSTATUS(st)) kp_bad++;
}
static void sel_part(int p) { vibe_wasm_param_set(param("mix_select"), (float)p); block(KN); }
static void tap(int ch, int nn, double secs) { note(ch, nn, 1, 0.8f); run(secs, KN); note(ch, nn, 0, 0.5f); run(0.05, KN); }
static void midi3(int st, int d1, int d2) { vibe_wasm_event(VIBE_EV_MIDI, 0, 0, 0, st | d1 << 8 | d2 << 16); }
static void host_saves(void) { vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0, 0); }

/* ---- stop (1.9.2) ---- */
extern uint32_t fx_latch, xy_latch;                    /* (main.c: what a double tap latched) */
void fx_drop_all(void);
static double loudest(double secs) { meter0(); run(secs, KN); return (double)peak; }
static void pad(int p, int down) { vibe_wasm_event(VIBE_EV_PAD, p, down, down ? 0.8f : 0.0f, 0); run(0.05, KN); }
static void two_loops(void)                            /* a line and a low part, a bar each or so */
{
  sel_part(1); button(VB_REC, KN); tap(1, 60, 0.4); tap(2, 67, 0.4); button(VB_REC, KN);
  sel_part(2); button(VB_REC, KN); tap(1, 40, 0.3); tap(2, 47, 0.5); button(VB_REC, KN); run(0.3, KN);
}
static double daw_at;
static void daw(double secs, int plays)                /* a DAW that gives its place, the plugin's window shut: no event, no picture */
{
  vibe_transport_info *t = vibe_wasm_transport();
  for (long k = (long)(secs * rate / KN + 0.5); k-- > 0; ) {
    t->has = 1; t->playing = plays; t->bpm = 120.0f; t->sig_num = t->sig_den = 4; t->beat = daw_at; t->bar_start = floor(daw_at / 4.0) * 4.0;
    block(KN); if (plays) daw_at += KN / (double)rate * 2.0;
  }
}
static void latched_then_stop(int i, int zone, int way)   /* effect i, or (zone 1) an FX PAD zone of kind i */
{
  const char *nm = zone ? FP_XY_NAME[i] : FP_FX_NAME[i];
  int holds = zone ? i == XY_REPEAT : (int)(FP_FX_HOLDS >> i & 1u), rings = !zone && i == 14, on, left, said;
  double before, after, again;
  if (way == 2) daw(1.0, 1); else { button(VB_PLAY, KN); run(0.5, KN); }
  if (zone) { vibe_wasm_param_set(param("mode"), (float)MODE_FXPAD); vibe_wasm_param_set(param("fxpad_zone1"), (float)i); }
  for (int k = 0; k < 4; k++) {                        /* a double tap */
    if (zone && k & 1) note(3, 48, 0, 0.5f);
    else if (zone) { note(3, 48, 1, 0.8f); midi3(0xD3, 90, 0); midi3(0xB3, 74, 70); }
    else vibe_wasm_event(VIBE_EV_PAD, i, !(k & 1), k & 1 ? 0.0f : 0.8f, 0);
    if (way == 2) daw(0.05, 1); else run(0.05, KN);
  }
  vibe_wasm_param_set(param("mode"), 0.0f);
  on = zone ? xy_latch == 1u && fp_xy[0].on == 2 : fx_latch == 1u << i;
  if (way == 2) {
    daw(0.5, 1); meter0(); daw(0.5, 1); before = peak; daw(2.5, 0); meter0(); daw(0.25, 0); after = peak;
    vibe_wasm_draw(); said = strstr(toast, "STOPPED:") != 0; ((vibe_transport_info *)vibe_wasm_transport())->has = 0;
  } else {
    run(0.5, KN); before = loudest(0.5);
    if (way) vibe_wasm_event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 0, 0, 0); else button(VB_STOP, KN);
    run(0.1, KN); said = strstr(toast, "STOPPED:") != 0; run(rings ? 7.9 : 2.4, KN); after = loudest(0.25);
  }
  left = zone ? (int)xy_latch : (int)fx_latch;
  button(VB_PLAY, KN); run(0.2, KN); again = loudest(0.7); button(VB_STOP, KN);
  WANT(on && after < 0.001 && !fp_st.running && left == (holds ? 0 : zone ? 1 : 1 << i) && said == holds && again > 0.01,
       "%s%s latched, STOP by %s: %.4f %s s later (%.3f before), %s, PLAY is heard again (%.3f)", zone ? "the FX PAD's " : "", nm,
       way == 2 ? "a DAW, the window shut" : way ? "a DAW's word" : "the button", after, rings ? "8" : "2.5", before, left ? "still latched" : "let go", again);
  if (fx_latch || xy_latch) fx_drop_all();
  run(0.2, KN);
}
static int t_stop(const char *what)
{
  kp_bad = 0; run(0.1, KN); two_loops(); button(VB_STOP, KN); run(1.0, KN);
  if (!strcmp(what, "effects")) for (int i = 0; i < FP_FX; i++) latched_then_stop(i, 0, i & 1);
  else if (!strcmp(what, "daw")) {
    for (int i = 0; i < FP_FX; i++) if (FP_FX_HOLDS >> i & 1u) latched_then_stop(i, 0, 2);
    latched_then_stop(XY_REPEAT, 1, 2);
  } else {
    latched_then_stop(XY_REPEAT, 1, 0); latched_then_stop(XY_FILTER, 1, 1);
    /* a hand's own */
    button(VB_PLAY, KN); run(0.8, KN); pad(15, 1); run(0.3, KN); button(VB_STOP, KN); run(2.5, KN);
    double held_ = loudest(0.5), let; pad(15, 0); run(2.5, KN); let = loudest(0.25);
    WANT(held_ > 0.003 && let < 0.001 && !fx_latch, "FREEZE held by a hand over STOP goes on (%.3f) until the hand lets go (%.4f)", held_, let);
    /* TAPE STOP latched while the loops play, and PLAY without a STOP */
    button(VB_PLAY, KN); run(0.5, KN); for (int k = 0; k < 4; k++) pad(FP_FX_TAPE, !(k & 1)); run(2.5, KN);
    double stands = loudest(0.5), runs; button(VB_PLAY, KN); run(0.3, KN); runs = loudest(0.7);
    WANT(stands < 0.001 && runs > 0.01 && !fx_latch, "TAPE STOP latched: the tape stands (%.4f), PLAY sets it going again (%.3f)", stands, runs);
    button(VB_STOP, KN); run(2.0, KN);
    /* the VIBE's own key and a MIDI keyboard's on the same note, which mean two effects in PAINT */
    vibe_wasm_param_set(param("mode"), (float)MODE_PAINT); vibe_wasm_param_set(param("mpe"), 2.0f);
    const int A3 = 57 + 12 * vibe_keys_octave_get(); uint32_t own, both;
    vibe_wasm_event(VIBE_EV_NOTE, A3, 1, 0.8f, VIBE_NOTE_KEYS << 8); run(0.05, KN); own = fpv_fx;
    note(0, A3, 1, 0.8f); run(0.05, KN); both = fpv_fx;
    note(0, A3, 0, 0.0f); run(0.05, KN); vibe_wasm_event(VIBE_EV_NOTE, A3, 0, 0.0f, VIBE_NOTE_KEYS << 8); run(0.05, KN);
    WANT(own && both && own != both && !fpv_fx, "one note from two keyboards, two effects (%x, then %x): none is left once both let go (%x)", (unsigned)own, (unsigned)both, (unsigned)fpv_fx);
  }
  if (bad_samples || peak > 1.0f) return fail("a broken number, or over full level");
  return kp_bad ? fail("something sounds on after STOP, or PLAY is not heard") : 0;
}
/* ---- hands (1.9.3) ---- */
static void clear_all(void);
static int down_now(void) { int n = 0; for (int i = 0; i < FP_TOUCH; i++) n += LT[i].on; return n; }   /* touches the engine holds */
static int gates(void) { int n = 0; for (int i = 0; i < FP_VOICES; i++) n += V[i].r.on && V[i].r.gate; return n; }
static void hand(int what, int down)                   /* 0 the VIBE's key, 1 the stage's grid, 2 a MIDI key, 3 an effect's pad */
{
  if (what == 0) vibe_wasm_event(VIBE_EV_KEY, 12, down, down ? 0.8f : 0.0f, 0);
  else if (what == 1) vibe_wasm_event(VIBE_EV_STAGE, down ? VIBE_STAGE_DOWN : VIBE_STAGE_UP, down, 460.0f * 4096.0f + 90.0f, 0);   /* (off its DEMO button) */
  else if (what == 2) vibe_wasm_event(VIBE_EV_MIDI, 0, 0, 0, (down ? 0x90 : 0x80) | 60 << 8 | (down ? 100 : 0) << 16);
  else vibe_wasm_event(VIBE_EV_PAD, 8, down, down ? 0.8f : 0.0f, 0);
}
static double held_ms(double secs, int fx)             /* how much of the next seconds a touch is down, or (fx) an effect is on */
{
  double ms = 0; meter0();
  for (long k = (long)(secs * rate / KN + 0.5); k-- > 0; ) { block(KN); if (fx ? fp_fx_mask != 0 : down_now() > 0) ms += 1000.0 * KN / rate; }
  return ms;
}
static int t_hands(void)
{
  static const char *const W[4] = { "the VIBE's key", "the stage's grid", "a MIDI key", "an effect's pad" };
  double ms, tapped, held;
  kp_bad = 0; run(0.1, KN);
  for (int w = 0; w < 2; w++) for (int s = w; s < FP_SOUNDS; s += 5) {
    vibe_wasm_param_set(param("p1_sound"), (float)s); run(1.5, KN);
    hand(w, 1); hand(w, 0); ms = held_ms(0.5, 0); tapped = peak; run(1.5, KN);
    meter0(); hand(w, 1); run(0.1, KN); hand(w, 0); run(0.4, KN); held = peak;
    WANT(ms > 90.0 && ms < 110.0 && tapped > 0.7 * held && tapped > 0.001, "%s tapped, %s: %.0f ms, %.3f (held for 100 ms: %.3f)", W[w], fp_sound_name(s), ms, tapped, held);
  }
  vibe_wasm_param_set(param("p1_sound"), 0.0f); run(1.0, KN);
  hand(0, 1); run(0.05, KN); hand(0, 0); ms = held_ms(0.5, 0);
  WANT(ms < 3.0, "a key held for 50 ms ends as it is let go (%.1f ms later)", ms);
  hand(2, 1); ms = held_ms(0.011, 0); hand(2, 0); held = held_ms(0.5, 0);
  WANT(ms > 7.0 && held < 3.0, "a MIDI note of 11 ms has 11 ms (%.1f and %.1f)", ms, held);
  hand(0, 1); hand(0, 0); run(0.04, KN); hand(0, 1); hand(0, 0); ms = held_ms(0.5, 0);
  WANT(ms > 90.0 && ms < 110.0, "a key tapped twice in 40 ms: the second one has its own time (%.0f ms)", ms);
  two_loops(); hand(3, 1); hand(3, 0); ms = held_ms(0.5, 1);
  WANT(ms > 90.0 && ms < 110.0 && !fp_fx_mask, "an effect's pad tapped: on for %.0f ms", ms);
  hand(3, 1); ms = held_ms(0.012, 1); hand(3, 0); ms += held_ms(0.5, 1);
  WANT(ms > 90.0 && ms < 110.0, "and pressed for 12 ms: %.0f", ms);
  hand(3, 1); run(0.05, KN); hand(3, 0); ms = held_ms(0.5, 1);
  WANT(ms < 3.0, "held for 50 ms it ends as it is let go (%.1f ms later)", ms);
  run(0.5, KN); for (int k = 0; k < 2; k++) { hand(3, 1); hand(3, 0); run(0.1, KN); }
  WANT(fx_latch == 1u << 8, "two taps latch it"); fx_drop_all(); run(0.2, KN);
  hand(3, 1); hand(3, 0); block(KN); button(VB_STOP, KN); run(0.2, KN); WANT(!fp_fx_mask, "a STOP right after a tap: off");
  run(1.0, KN);
  /* STOP with a hand on a key while the loops play; again: it lets go */
  button(VB_PLAY, KN); run(0.3, KN); note(1, 64, 1, 0.8f); run(0.1, KN); button(VB_STOP, KN); run(1.0, KN); int one = gates(), two;
  button(VB_STOP, KN); run(0.1, KN); two = gates();
  WANT(one == 1 && !two && !strcmp(toast, "EVERY NOTE LET GO"), "a held note sounds on over STOP (%d), and a second STOP lets it go (%d)", one, two);
  note(1, 64, 0, 0.0f); run(0.5, KN); clear_all();
  /* MPE turned while a note is held, both ways, and the same note begun again the other way */
  for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) for (int ch = 0; ch < 2; ch++) {
    vibe_wasm_param_set(param("mpe"), (float)a); run(0.05, KN); note(ch, 60, 1, 0.8f); run(0.1, KN); one = gates();
    vibe_wasm_param_set(param("mpe"), (float)b); run(0.05, KN); note(ch, 60, 0, 0.0f); run(0.05, KN); two = gates();
    vibe_wasm_param_set(param("mpe"), (float)a); note(ch, 60, 1, 0.8f); run(0.05, KN); vibe_wasm_param_set(param("mpe"), (float)b);
    note(ch, 60, 1, 0.8f); run(0.05, KN); int three = gates(); note(ch, 60, 0, 0.0f); run(0.05, KN);
    if (one != 1 || two || three != 1 || gates() || (a == 2 && b == 1))
      WANT(one == 1 && !two && three == 1 && !gates(), "channel %d, MPE %d turned to %d while a note is held: %d, let go %d; again and again %d, let go %d", ch + 1, a, b, one, two, three, gates());
  }
  vibe_wasm_param_set(param("mpe"), 0.0f); run(1.0, KN);
  /* takes with nothing in them */
  sel_part(1); button(VB_REC, KN); run(0.6, KN); button(VB_STOP, KN); run(0.1, KN);
  WANT(PP[0].state == PS_EMPTY && !M && !strcmp(toast, "NOTHING WAS PLAYED: NO LOOP"), "REC, nothing, STOP: no loop (\"%s\")", toast);
  button(VB_REC, KN); tap(1, 60, 0.3); button(VB_STOP, KN); run(0.1, KN);
  WANT(PP[0].state == PS_PLAY && M && !fpv_hollow, "REC, a note, STOP: a loop");
  sel_part(2); button(VB_REC, KN); run(0.2, KN); button(VB_STOP, KN); run(0.1, KN);
  WANT(PP[1].state == PS_EMPTY && PP[0].state == PS_PLAY && M, "part 2: REC, nothing, STOP: none, and part 1 keeps its own");
  button(VB_PLAY, KN); run(0.05, KN); held = loudest(0.5); WANT(held > 0.01 && fpv_demo_phase() < 0, "PLAY plays it (%.3f), and it is no demo", held);
  /* muted */
  button(VB_STOP, KN); vibe_wasm_param_set(param("mix_1_mute"), 1.0f); run(2.5, KN); button(VB_PLAY, KN); held = loudest(0.5);
  WANT(held < 0.001 && !strcmp(toast, "PART 1 IS MUTED: SHIFT+REC LETS IT PLAY"), "muted: PLAY is silent (%.4f) and says \"%s\"", held, toast);
  vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 1, 0, 0); button(VB_REC, KN); vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 0, 0, 0); held = loudest(0.6);
  WANT(held > 0.01, "and SHIFT + REC does (%.3f)", held);
  button(VB_STOP, KN); clear_all();
  /* a loop somebody closed with nothing in it: kept, and PLAY over it is the demo */
  sel_part(1); button(VB_REC, KN); run(0.6, KN); button(VB_REC, KN); run(0.2, KN);
  WANT(PP[0].state == PS_PLAY && M && fpv_hollow == 1u, "REC, nothing, REC: a loop of that length, without a note");
  button(VB_PLAY, KN); run(1.0, KN); held = loudest(1.0);
  WANT(fpv_demo_phase() >= 0 && held > 0.01, "PLAY: the demo (%.3f)", held);
  if (bad_samples || peak > 1.0f) return fail("a broken number, or over full level");
  return kp_bad ? fail("a hand's tap, note, take or mute is not as it should be") : 0;
}
static void clear_all(void)
{
  vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 1, 0, 0); button(VB_STOP, KN); button(VB_STOP, KN); vibe_wasm_event(VIBE_EV_BUTTON, VB_SHIFT, 0, 0, 0); run(0.05, KN);
}
static void paint(int part, int a, int b)              /* two notes into a part's field, which stays */
{
  char id[16]; snprintf(id, sizeof id, "p%d_stay", part); vibe_wasm_param_set(param(id), (float)(FP_STAYS - 1));
  sel_part(part); vibe_wasm_param_set(param("mode"), 4.0f); tap(3, a, 0.15); tap(4, b, 0.15); vibe_wasm_param_set(param("mode"), 0.0f);
}
static void hear(double secs)                          /* STOP, PLAY, and every note that goes out */
{
  button(VB_STOP, KN); run(0.6, KN);
  heard_n = 0; heard_t0 = frames_done; button(VB_PLAY, KN); run(secs, KN);
}
static void write_down(void)                           /* what stands, for the next firmware to be held against */
{
  ST->M = M; ST->nh = heard_n; memcpy(ST->h, heard, sizeof heard);
  for (int i = 0; i < FP_PARTS; i++) { ST->L[i] = PP[i].L; ST->ntakes[i] = PP[i].ntakes; ST->nev[i] = PP[i].nev; ST->paint[i] = FD[i].n; }
}
static int h_cmp(const void *a, const void *b) { const heard_t *x = a, *y = b; return x->note != y->note ? x->note - y->note : x->t - y->t; }
static int loops_only(heard_t *h, int n) { int k = 0; for (int i = 0; i < n; i++) if (h[i].note < 80) h[k++] = h[i]; return k; }
static int as_heard(double from, double *off)          /* the loops' notes are the same, each as hard, and how far apart in ms at
                                                          most; the field's (from 80 up) are there (they go by the dice's
                                                          phrase, which PLAY does not begin anew: s_keep.mjs holds them to it) */
{
  static heard_t a[4096], b[4096]; int na, nb, same;
  memcpy(a, ST->h, sizeof a); memcpy(b, heard, sizeof b); *off = 0;
  na = loops_only(a, ST->nh); nb = loops_only(b, heard_n); same = na == nb && na > 0 && nb < heard_n;
  if (!same) return 0;
  qsort(a, (size_t)na, sizeof a[0], h_cmp); qsort(b, (size_t)na, sizeof b[0], h_cmp);
  for (int i = 0; i < na; i++) {
    double d = fabs(b[i].t / (double)rate - a[i].t / from) * 1000.0; if (d > *off) *off = d;
    same &= a[i].note == b[i].note && a[i].vel == b[i].vel;
  }
  return same;
}
static float kp_from_rate = 48000.0f, kp_rate = 48000.0f;   /* the rate the notes were written down at, and the next firmware's */
static double kp_ms, kp_secs = 2.6;                    /* how far a note may be from where it was, and seconds to listen */

static void k_play(void)                               /* two loops, a layer, a field; then a layer is open as the host saves */
{
  rate = kp_rate; vibe_wasm_init(rate); vibe_wasm_param_set(param("midi_out"), 1.0f); vibe_wasm_param_set(param("p3_sound"), 2.0f);
  run(0.1, KN); sel_part(1);
  button(VB_REC, KN); tap(1, 60, 0.15); tap(2, 64, 0.1); button(VB_REC, KN);
  run(0.1, KN);
  button(VB_REC, KN); midi3(0xE1, 0, 70); note(1, 72, 1, 0.9f); run(0.1, KN); midi3(0xE1, 0, 74); midi3(0xD1, 90, 0); run(0.1, KN); note(1, 72, 0, 0.5f); button(VB_REC, KN);
  sel_part(2); button(VB_REC, KN); tap(5, 36, 0.2); tap(6, 43, 0.3); tap(5, 41, 0.1); button(VB_REC, KN); run(1.0, KN);
  paint(3, 84, 91);
  hear(kp_secs); write_down();
  WANT(PP[0].ntakes == 2 && PP[1].L == 2 * M && FD[2].n == 2 && heard_n > 20, "played: a loop of %d frames with a layer on it, one of %d, a field of %d notes, %d notes heard", M, PP[1].L, FD[2].n, heard_n);
  sel_part(1); button(VB_REC, KN); note(7, 79, 1, 0.8f); run(0.15, KN);
  WANT(PP[0].state == PS_DUB && PP[0].ntakes == 3, "a third layer is open, its note held");
  host_saves();
  WANT(st_find(KP_NAME) >= 0 && st_find("fingerpaint.state") >= 0 && PP[0].state == PS_DUB && PP[0].ntakes == 3, "the host saves: the loops (%d bytes) and the knobs; the layer goes on", ST->f[st_find(KP_NAME)].len);
  note(7, 79, 0, 0.5f); run(0.2, KN); button(VB_REC, KN); run(0.3, KN);
}
static void k_open(void)                               /* opened: stopped and silent, then all of it again; saved once more */
{
  double off; int ok = 1;
  const double q = (double)kp_rate / kp_from_rate;
  static uint8_t was[1 << 21]; int k = st_find(KP_NAME), len = ST->f[k].len;
  memcpy(was, ST->f[k].d, (size_t)len);
  rate = kp_rate; vibe_wasm_init(rate);
  vibe_wasm_draw(); vibe_wasm_stage_draw();            /* (a window that is open before the first block) */
  for (int i = 0; i < FP_PARTS; i++) ok &= fp_st.state[i] == (ST->L[i] ? PS_PLAY : PS_EMPTY) && fp_st.takes[i] == ST->ntakes[i] && fp_st.f_n[i] == ST->paint[i];
  WANT(ok && !demo_offer(), "at %.0f Hz the screens have it before the first block, and no demo is offered", (double)rate);
  meter0(); heard_n = 0; run(1.0, KN);
  WANT(peak == 0.0f && !heard_n, "nothing sounds or goes out before PLAY");
  ok = 1; for (int i = 0; i < FP_PARTS; i++) ok &= PP[i].ntakes == ST->ntakes[i] && PP[i].nev == ST->nev[i] && FD[i].n == ST->paint[i] && fabs(PP[i].L - ST->L[i] * q) <= 4.0 && (!M || !PP[i].L || PP[i].L % M == 0 || M % PP[i].L == 0);
  WANT(ok && fabs(M - ST->M * q) <= 2.0, "every layer, touch and painted note; the first loop has %d frames (%d at %.0f Hz)", M, ST->M, (double)kp_from_rate);
  heard_n = 0; heard_t0 = frames_done; button(VB_PLAY, KN); run(kp_secs, KN);
  ok = as_heard(kp_from_rate, &off);
  WANT(ok && off <= kp_ms, "PLAY: the loops' notes, the same ones, %.2f ms apart at most, and the field's (%d in all)", off, heard_n);
  button(VB_STOP, KN); run(0.1, KN);
  if (PP[0].ntakes > 1) {
    int n = PP[0].ntakes; sel_part(1); button(VB_F2, KN);
    ok = PP[0].ntakes == n - 1; button(VB_F3, KN); ok &= PP[0].ntakes == n;
    WANT(ok, "UNDO takes the last layer away, REDO brings it back");
  }
  host_saves(); k = st_find(KP_NAME);
  kp_head h; memcpy(&h, was, sizeof h);
  if (h.sr == rate) WANT(k >= 0 && ST->f[k].len == len && !memcmp(was, ST->f[k].d, (size_t)len), "saved again: the same file, byte for byte");
}
static void k_short(void)                              /* over a field: a second part's loop, shorter than the first */
{
  rate = kp_rate; vibe_wasm_init(rate); vibe_wasm_param_set(param("midi_out"), 1.0f); vibe_wasm_param_set(param("tempo"), 148.0f);
  run(0.1, KN); paint(3, 84, 91);
  sel_part(1); button(VB_REC, KN); tap(1, 60, 0.3); tap(1, 64, 0.3); run(1.8, KN); button(VB_REC, KN);   /* it waits for its
                                                          second bar line (a bar has 1.62 s), and meanwhile */
  sel_part(2); button(VB_REC, KN); tap(2, 36, 0.05); button(VB_REC, KN); run(2.0, KN);   /* a loop of one bar is begun */
  hear(kp_secs); write_down();
  WANT(PP[0].L == M && PP[1].L > 0 && PP[1].L * 2 == M && FD[2].n == 2, "a first loop of %d frames, part 2's of %d, a field", M, PP[1].L);
  host_saves();
}
static void k_fill(void)                               /* fifteen fingers that never rest, until the loop memory is full */
{
  rate = kp_rate; vibe_wasm_init(rate); run(0.05, KN); sel_part(1);
  button(VB_REC, KN);
  for (int c = 1; c < 16; c++) note(c, 40 + 3 * c, 1, 0.5f);
  long b = 0;
  for (; fp_st.ev_free > 0 && b < 60000; b++) {
    for (int c = 1; c < 16; c++) { int v = (int)((b * 37 + c * 11) & 127); midi3(0xE0 | c, v, 60 + (v >> 4)); midi3(0xD0 | c, 127 - v, 0); midi3(0xB0 | c, 74, (v * 5) & 127); }
    block(KN);
  }
  for (int c = 1; c < 16; c++) note(c, 40 + 3 * c, 0, 0.5f);
  button(VB_REC, KN); run(0.2, KN); button(VB_STOP, KN); run(0.5, KN);
  heard_n = 0; write_down();
  host_saves();
  int k = st_find(KP_NAME);
  WANT(PP[0].nev > FP_EVMAX - 256 && k >= 0 && ST->f[k].len > (int)(PP[0].nev * sizeof(fp_ev)), "the loop memory full after %ld blocks: %d moves, a file of %d bytes", b, PP[0].nev, k < 0 ? 0 : ST->f[k].len);
}
static void k_fill_open(void)
{
  rate = kp_rate; vibe_wasm_init(rate); meter0(); run(0.2, KN);
  WANT(peak == 0.0f && PP[0].nev == ST->nev[0] && PP[0].ntakes == ST->ntakes[0] && fp_st.ev_free < 256, "all of it is back: %d moves, room for %d more", PP[0].nev, fp_st.ev_free);
  button(VB_PLAY, KN); meter0(); run(1.0, KN); WANT(peak > 0.01f, "and it plays (%.3f)", (double)peak);
  sel_part(1); button(VB_F2, KN); run(0.1, KN);
  WANT(PP[0].ntakes == 0 && !M, "undone, it is gone"); clear_all(); WANT(fp_st.ev_free == FP_EVMAX, "and the whole memory free again (%d)", fp_st.ev_free);
}
static void k_no_room(void)
{
  int k = st_find(KP_NAME), len = ST->f[k].len, w = ST->writes;
  rate = kp_rate; vibe_wasm_init(rate); run(0.1, KN); ST->full = 1; host_saves(); ST->full = 0;
  WANT(ST->writes > w && st_find(KP_NAME) == k && ST->f[k].len == len && strstr(toast, "NO ROOM"), "a store with no room: it says so, the file there stays");
}
static uint32_t kp_fx;
static void k_latched(void)                            /* FREEZE or REPEAT, and CRUSH, latched over a loop that plays, as the host saves */
{
  rate = kp_rate; vibe_wasm_init(rate); run(0.1, KN); two_loops();
  for (int i = 0; i < FP_FX; i++) if (kp_fx >> i & 1u) { pad(i, 1); pad(i, 0); pad(i, 1); pad(i, 0); }
  run(0.4, KN); host_saves(); WANT(fx_latch == kp_fx, "saved with the effects %x latched, which stay so here", (unsigned)fx_latch);
}
static void k_latched_open(void)
{
  rate = kp_rate; vibe_wasm_init(rate); run(0.5, KN); button(VB_PLAY, KN); run(0.3, KN);
  double l = loudest(1.5);
  WANT(l > 0.01 && fx_latch == (kp_fx & ~FP_FX_HOLDS), "opened: PLAY is heard (%.3f), latched now: %x", l, (unsigned)fx_latch);
}
static void put_file(const void *d, int len) { ST->n = 1; strcpy(ST->f[0].name, KP_NAME); memcpy(ST->f[0].d, d, (size_t)len); ST->f[0].len = len; }
static void k_later(void)                              /* a later version's: not opened, not lost, until something new is played */
{
  char f[64]; memset(f, 7, sizeof f); memcpy(f, "FLP2", 4); put_file(f, sizeof f);
  rate = kp_rate; vibe_wasm_init(rate); run(0.2, KN);
  WANT(!M && !PP[0].ntakes && strstr(toast, "LATER VERSION"), "a later version's file is not opened, and it says so");
  host_saves(); int k = st_find(KP_NAME);
  WANT(k >= 0 && ST->f[k].len == (int)sizeof f && !memcmp(ST->f[k].d, f, sizeof f), "the host saves: that file stays as it was");
  sel_part(1); button(VB_REC, KN); tap(1, 60, 0.3); button(VB_REC, KN); host_saves(); k = st_find(KP_NAME);
  WANT(k >= 0 && !memcmp(ST->f[k].d, "FLP1", 4), "a loop played since takes its place");
  clear_all(); host_saves(); WANT(st_find(KP_NAME) < 0, "everything cleared: the file is gone");
}
static int one_loop(uint8_t *b, float sr, int32_t L)   /* a file with one loop of L frames, a note in it */
{
  kp_head h; memset(&h, 0, sizeof h); int at = (int)sizeof h;
  kp_loop r = { L, 1, 1, 2, 0 }; take_t t; memset(&t, 0, sizeof t); t.nlaps = 1; t.nev = 2; kp_lap l = { 0, 2, 0, 0 };
  fp_ev e[2]; memset(e, 0, sizeof e);
  memcpy(b + at, &r, sizeof r); at += (int)sizeof r; memcpy(b + at, &t, sizeof t); at += (int)sizeof t; memcpy(b + at, &l, sizeof l); at += (int)sizeof l;
  memcpy(b + at, e, sizeof e); at += (int)sizeof e;
  h.magic = KP_MAGIC; h.bytes = (uint32_t)at; h.sr = sr; h.len = L; h.parts = 1;
  memcpy(b, &h, sizeof h); memcpy(kp_b, b, (size_t)at); h.sum = kp_sum(at); memcpy(b, &h, sizeof h);
  return at;
}
static void k_long(void)                               /* 187 s at 48 kHz are too many frames at 96 kHz: left alone there */
{
  uint8_t f[512]; int n = one_loop(f, 48000.0f, 9000000); put_file(f, n);
  rate = kp_rate; vibe_wasm_init(rate); run(0.1, KN); int fits = rate < 80000.0f, k;
  WANT(fits ? M == (int32_t)(9000000 * (double)rate / 48000.0 + 0.5) : !M && strstr(toast, "TOO LONG") != 0, "a loop of 187 s at %.0f Hz: %s", (double)rate, fits ? "it is there" : "too long, and it says so");
  host_saves(); k = st_find(KP_NAME);
  WANT(k >= 0 && (rate == 44100.0f) == (memcmp(ST->f[k].d, f, (size_t)n) != 0), "the host saves: %s", rate == 44100.0f ? "in this rate's frames" : "the file stays as it was");
}
static uint32_t kp_seed;
static int kp_spoil(uint8_t *b, int n)                 /* a file spoilt: bytes changed, cut, longer; mostly with its checksum right again */
{
  int how = (int)(rnd() % 10u), k = 1 + (int)(rnd() % 4u);
  if (how == 0) n = (int)(rnd() % (uint32_t)n); else if (how == 1) { int m = (int)(rnd() % 400u); for (int i = 0; i < m; i++) b[n + i] = (uint8_t)rnd(); n += m; }
  else while (k--) {
    int at = how < 5 ? 12 + (int)(rnd() % (sizeof(kp_head) + sizeof(kp_loop) + 60u)) : 12 + (int)(rnd() % (uint32_t)(n - 12));
    if (at >= n) continue;
    if (rnd() & 1u) b[at] = (uint8_t)rnd(); else { static const uint32_t V[8] = { 0, 1, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x7FC00000u, 0x00FFFFF0u, 64 }; if ((at &= ~3) + 4 <= n) memcpy(b + at, &V[rnd() & 7u], 4); }
  }
  if (n >= (int)sizeof(kp_head) && rnd() % 8u) { uint32_t v = (uint32_t)n; memcpy(b + 4, &v, 4); memcpy(kp_b, b, (size_t)n); v = kp_sum(n); memcpy(b + 8, &v, 4); }
  return n;
}
static void k_wild_open(void)                          /* one of them that still passes for whole: it is opened and played with */
{
  rate = 44100.0f; vibe_wasm_init(rate); vibe_wasm_draw(); vibe_wasm_stage_draw(); run(0.05, KN);
  button(VB_PLAY, KN); run(0.4, KN);
  for (int p = 1; p <= FP_PARTS; p++) { sel_part(p); button(VB_REC, KN); tap(p, 50 + p, 0.05); button(VB_REC, KN); }
  run(0.3, KN); host_saves();
  for (int p = 1; p <= FP_PARTS; p++) { sel_part(p); for (int k = 0; k < 3; k++) button(VB_F2, KN); button(VB_F3, KN); }
  button(VB_STOP, KN); button(VB_PLAY, KN); run(0.2, KN); clear_all(); host_saves();
  kp_head h; memset(&h, 0, sizeof h); int k = st_find(KP_NAME); if (k >= 0) memcpy(&h, ST->f[k].d, sizeof h);
  if (h.parts || M) WANT(0, "spoilt file %u: a loop or a field that cannot be cleared (%d)", kp_seed, M);   /* (a latch may be left) */
}
static int t_keep(const char *what)
{
  static uint8_t good[1 << 21], bad[(1 << 21) + 400];
  ST = mmap(0, sizeof *ST, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  if (ST == MAP_FAILED) return fail("no memory to share");
  if (!strcmp(what, "full")) { apart(k_fill); apart(k_fill_open); }
  else apart(k_play);
  int k = st_find(KP_NAME); if (k < 0) return fail("nothing was saved");
  int n = ST->f[k].len; memcpy(good, ST->f[k].d, (size_t)n);
  if (!strcmp(what, "project")) {
    apart(k_open);
    printf("keep: a loop shorter than the first\n"); memset(ST, 0, sizeof *ST); kp_secs = 3.6; apart(k_short); apart(k_open);
    printf("keep: what must not be lost\n"); apart(k_no_room); apart(k_later);
    printf("keep: saved with an effect latched\n");
    static const uint32_t LF[3] = { 1u << 15 | 1u << 12, 1u << 0 | 1u << 12, 1u << 3 | 1u << 7 };
    for (int i = 0; i < 3; i++) { memset(ST, 0, sizeof *ST); kp_fx = LF[i]; apart(k_latched); apart(k_latched_open); }
    static const float LR[3] = { 48000.0f, 96000.0f, 44100.0f };
    for (int i = 0; i < 3; i++) { kp_rate = LR[i]; apart(k_long); }
  } else if (!strcmp(what, "rates")) {
    static const float R[5] = { 44100.0f, 96000.0f, 192000.0f, 22050.0f, 48000.0f };
    for (int i = 0; i < 5; i++) { kp_rate = R[i]; kp_ms = 1010.0 * (KN / kp_rate + KN / 48000.0); apart(k_open); }   /* (MIDI OUT has a
                                                          note at its block's start: a block of either rate) */
  } else if (!strcmp(what, "spoilt")) {
    int whole = 0, opened = 0;
    for (kp_seed = 0; kp_seed < 20000u; kp_seed++) {
      xs = 0x9E3779B9u ^ (kp_seed * 2654435761u); if (!xs) xs = 1;
      memcpy(bad, good, (size_t)n);
      int m = kp_spoil(bad, n); int32_t most; kp_head h;
      if (m < (int)sizeof h) continue;
      memcpy(kp_b, bad, (size_t)m); memcpy(&h, bad, sizeof h);
      if (!kp_whole(&h, m, &most)) continue;
      whole++;
      if (whole % 300 == 0 && opened < 20) { opened++; put_file(bad, m); apart(k_wild_open); }
    }
    printf("keep: 20000 spoilt files, %d of them whole all the same, %d of those opened and played with\n", whole, opened);
    if (opened < 15) return fail("too few of the spoilt files were opened");
  }
  return kp_bad ? fail("a project did not come back as it was left") : 0;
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
  else if (!strcmp(what, "stop") && argc > 3) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_stop(argv[3]); }
  else if (!strcmp(what, "hands") && argc > 2) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_hands(); }
  else if (!strcmp(what, "keep") && argc > 2) r = t_keep(argv[2]);
  else printf("usage: host_test rate <Hz> <block> | nan | sysex | midiout <block> <every> | packs <dir> | live <Hz> <block> | clk <Hz> <block> | stop <Hz> effects, daw or hands | hands <Hz> | keep project, rates, full or spoilt\n");
  if (!r && rear_bad) r = fail("CV OUT or GATE OUT outside 0..5 V (or not a number)");   /* (every case: 1.6's rear) */
  return r;
}
