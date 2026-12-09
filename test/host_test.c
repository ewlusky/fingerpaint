/* FINGERPAINT for the VIBE FM – the checks that need the firmware's own C under a host written here (the SDK's C
 * linked in and called as a host calls it), built with the address and undefined sanitizers: what the scenarios
 * beside this file (fptest.mjs, the .wasm) cannot see, since a write past a buffer's end inside a .wasm's memory
 * stops nothing.
 *
 *   rate <Hz> <block>        the demo and held notes at that sample rate and block size: the sound is there, whole
 *                            numbers only, under full level; the room's eight lines lie inside its memory (above
 *                            209 kHz the engine's own layout does not fit: fp_host.c lays them again), and up to
 *                            192 kHz they are the engine's own
 *   nan                      a host's broken numbers: a note, a key and a pad with a NaN and an infinite velocity,
 *                            the same on an encoder, the pedal and the wheel: the next note sounds as it should
 *   sysex                    SysEx of every length the SDK can hand over, ROLI's header on noise, and lengths no
 *                            host should say: nothing is read outside the SDK's buffer
 *   midiout <block> <every>  MIDI OUT switched off and on every <every> blocks while the demo plays (each "on" sends
 *                            the 95 messages of the MPE set-up, then every sounding note): the host holds exactly the
 *                            notes the firmware believes it sent, and none is left on at the end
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

/* ---- the host: nothing stored, no media ---- */
void vibe_host_log(const char *s, int len) { (void)s; (void)len; }
void vibe_host_request(int what) { (void)what; }
int vibe_host_store(int op, const char *name, int nl, void *data, int len) { (void)op; (void)name; (void)nl; (void)data; (void)len; return -1; }

static float rate = 48000.0f;
static long frames_done, bad_samples;
static float peak;
static double sum2;
static uint8_t held[16][128];                         /* MIDI out, as a host hears it: the notes that are on */
static long midi_msgs;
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
  printf("rate %.0f, blocks of %d: peak %.3f, rms %.4f, room %d of %d samples%s\n", (double)rate, n, (double)peak, r, end, FP_ROOM_N, own ? "" : " (laid out again: the engine's own does not fit)");
  if (bad_samples) return fail("a sample that is no number");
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
  if (after < 0.5 * before || before < 0.01) return fail("the note after the broken numbers does not sound as before");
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

int main(int argc, char **argv)
{
  const char *what = argc > 1 ? argv[1] : "";
  int r = 2;
  if (!strcmp(what, "rate") && argc > 3) { rate = (float)atof(argv[2]); vibe_wasm_init(rate); r = t_rate(atoi(argv[3])); }
  else if (!strcmp(what, "nan")) { vibe_wasm_init(rate); r = t_nan(128); }
  else if (!strcmp(what, "sysex")) { vibe_wasm_init(rate); r = t_sysex(128); }
  else if (!strcmp(what, "midiout") && argc > 3) { vibe_wasm_init(rate); r = t_midiout(atoi(argv[2]), atoi(argv[3])); }
  else printf("usage: host_test rate <Hz> <block> | nan | sysex | midiout <block> <every>\n");
  return r;
}
