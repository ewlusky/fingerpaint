/* FINGERPAINT for the FM-1 – the player: what a finger on the pad, a key and a loop button mean in each way to play.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * The same rules as the VIBE FM firmware's control flow, for the FM-1's panel: an MPE pad gives a finger a MIDI channel
 * (its glide is the channel's pitch bend, its pressure the channel pressure, its slide controller 74); the keys play
 * notes or, in PAINT and while FX is held, are the loop pedal (black keys) and the sixteen effects (white keys).
 * In FIELD the pad and the keys play as in DUO, and every note they play is painted into its part's field.
 * 1.6: a touch goes through Smart Chords and the arp on its way to the engine (fpm_mods.h).
 * No hardware, no `double`, no maths library. See fpm_play.h for who calls what. */
#include "fpm_play.h"

fpp_set_t fpp_set;
fpp_state_t fpp_st;
const char *const FPP_MODE_NAME[FPM_MODES] = { "DUO", "PAINT", "SHAPE", "SHAPE FX", "FIELD", "FX PAD", "LOOPS" };
const char *const FPP_KEY_NAME[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char *const FPP_SCALE_NAME[FPP_SCALES] = { "MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "MIXOLYD", "HARM MIN", "PENTA MAJ", "PENTA MIN", "BLUES", "CHROMATIC" };
const char *const FPP_LAYOUT_NAME[LY_N] = { "5x5 IN KEY", "5x5 ALL NOTES", "4x4", "2x2", "1x1" };
static const uint8_t SC_N[FPP_SCALES] = { 7, 7, 7, 7, 7, 7, 5, 5, 6, 12 };
static const uint8_t SC_IV[FPP_SCALES][12] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 },
  { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 4, 7, 9 }, { 0, 3, 5, 7, 10 }, { 0, 3, 5, 6, 7, 10 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };

static float SR = 44100.0f;
static uint32_t now;                                 /* frames since the start; it goes round, only differences count */
static uint32_t blk_t0;                              /* (1.6) the frame this block begins on (now is where it ends) */
static int mode_now, sel, fxbtn, fx_used;
static int fx_layer, fx_layer_used;                  /* 1.4: the pad's side button held (PE_SIDE_HOLD): its squares are the effects */
static uint32_t fx_t0;
static int lay_now = LY_KEY, lay5 = LY_KEY, follow_off, grid_prev, mpe_prev;
static float bend_learned = 48.0f;

static float f_clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ================================================================ messages for the screen ======================== */
static void say(int code, int arg) { fpp_st.say_arg = arg; fpp_st.say = code; fpp_st.say_n = fpp_st.say_n + 1u; }
void fpp_say_text(int code, int arg, const char **a, const char **b)
{
  static const char *const PART[FP_PARTS] = { "PART 1", "PART 2", "PART 3", "PART 4" };
  static const char *const T[SAY_COUNT][2] = {
    { "", "" }, { 0, "MUTED" }, { 0, "ON" }, { "LOOP MEMORY", "FULL" }, { "8 LAYERS", "TAKE ONE OFF" }, { "NO LAYER", "TO TAKE OFF" },
    { "TAKE", "CANCELLED" }, { "LAYER", "TAKEN OFF" }, { "LAYER", "BACK" }, { "NOTHING", "TO BRING BACK" }, { 0, "CLEARED" },
    { 0, "IS EMPTY" }, { "CLEAR ALL?", "FX+PLAY AGAIN" }, { "ALL LOOPS", "CLEARED" }, { 0, "LOCKED" }, { 0, "LET GO" },
    { "EFFECTS", "OFF" }, { "MEMORY FULL", "LOOP CLOSED" }, { "PAD GRID", 0 }, { "PAD GRID", "SET IT IN SETUP" }, { "LOOPS", "PLAY" },
    { "LOOPS", "STOP" }, { "NO LOOPS", "YET" }, { 0, "FIELD CLEARED" }, { 0, 0 }, { "SUSTAIN", 0 }, { 0, "LATCHED" }, { 0, "LET GO" },
    { "PHRASE", 0 }, { 0, "REC AT THE BAR" }, { "", "" }, { "FILL", 0 }, { "FIELD", 0 } };
  if (code < 0 || code >= SAY_COUNT) code = SAY_NONE;
  *a = T[code][0]; *b = T[code][1];
  if (code == SAY_SECTION) {                         /* (1.6) arg: the section, and above its two bits how it comes */
    static const char *const SEC[FP_SECS] = { "SECTION A", "SECTION B", "SECTION C", "SECTION D" };
    static const char *const HOW[10] = { "", "AT THE BAR", "STAYS", "COPY AT THE BAR", "COPY OF A", "COPY OF B", "COPY OF C", "COPY OF D",
                                         "EMPTY AT THE BAR", "EMPTY" };
    int h = arg >> 2 & 15;
    *a = SEC[arg & 3]; *b = HOW[h < 10 ? h : 0]; return;
  }
  if (code == SAY_FILL) {                            /* (1.7) arg: how it went */
    static const char *const HOW[4] = { "TO THE BAR", "CALLED OFF", "PRESS PLAY FIRST", "NEEDS A KIT LOOP" };
    *b = HOW[arg & 3]; return;
  }
  if (code == SAY_XY_LATCHED || code == SAY_XY_OFF) { int k = fp_prm.xy_kind[arg & 3]; *a = FP_XY_NAME[k < 0 || k >= XY_KINDS ? 0 : k]; return; }
  if (!*a) *a = code == SAY_LATCHED || code == SAY_LATCH_OFF ? FP_FX_NAME[arg & (FP_FX - 1)] : PART[arg & 3];
  if (code == SAY_SIDE) *b = fp_sound_name(fp_prm.part[arg & 3].sound);
  else if (code == SAY_SUSTAIN) *b = arg ? "HELD" : "OFF";
  else if (code == SAY_PHRASE || code == SAY_FIELD) *b = arg ? "PLAYS" : "STOPS";   /* (SAY_FIELD 1.7.1: PLAY over a field, no loop) */
  else if (!*b) *b = FPP_LAYOUT_NAME[arg < 0 || arg >= LY_N ? 0 : arg];
}

/* ================================================================ the panel's events (main loop -> here) ========= */
#define PQN 128
static volatile uint32_t pq[PQN];
static volatile uint32_t pqw, pqr;
void fpp_post(int ev, int a, int b)
{
  uint32_t w = pqw, used = w - pqr;
  if (used >= PQN || (ev == PE_KPRESS && used >= PQN / 2)) return;   /* (nearly full: a lean may be lost, a key never) */
  pq[w % PQN] = (uint32_t)(ev & 255) | (uint32_t)(a & 255) << 8 | (uint32_t)(b & 255) << 16;
  pqw = w + 1u;
}

/* ================================================================ parts and sounds ================================ */
static int sound_of(int part) { return fp_prm.part[part & 3].sound; }
static int is_drums(int part) { return fp_sound_is_drums(sound_of(part)); }
static void select_part(int t) { sel = t < 0 ? 0 : t >= FP_PARTS ? FP_PARTS - 1 : t; fp_sel = sel; }
int fpp_keys_part(void) { int k = fpp_set.keys_part; return k >= 1 && k <= FP_PARTS ? k - 1 : sel; }

/* ================================================================ the punch-in effects ============================ */
enum { FS_KEYS, FS_SURF, FS_COUNT };                 /* held by: the keys, the pad's squares */
static uint32_t fx_src[FS_COUNT], fx_latch;
/* how deep the effects go while a finger or a key presses on them: each from its own DEPTH up, the harder the deeper
   (a light touch is its DEPTH itself: an effect is always heard). 1.6: the engine is given the press, and which effects
   are under a key or a finger (fp_fx_touch): one that is only locked stays at its own DEPTH */
static float fx_live_of(float p) { return f_clamp(p, 0.0f, 1.0f); }
static int fx_new = -1;                              /* 1.6: the effect held last (its settings are on the knobs), -1: none held */
static void fx_publish(void)
{
  uint32_t held = fx_src[FS_KEYS] | fx_src[FS_SURF];
  if (fx_new >= 0 && !(held >> fx_new & 1u)) {       /* (it was let go: the one still held, if any) */
    fx_new = -1;
    for (int i = 0; i < FP_FX; i++) if (held >> i & 1u) fx_new = i;
  }
  fp_fx_touch = held; fp_fx_mask = fx_latch | held; fpp_st.fx_latch = fx_latch; fpp_st.fx_edit = fx_new;
}
/* a double tap on an effect's key latches it, like a pocket operator's held punch; again: it lets go */
static uint32_t fx_t_dn[FP_FX], fx_t_up[FP_FX];
static uint8_t fx_was_up[FP_FX];
static void fx_tap(int i, int down)
{
  uint32_t win = (uint32_t)(int32_t)(SR * 0.3f);
  if (down) {
    if (fx_was_up[i] && now - fx_t_up[i] < win && fx_t_up[i] - fx_t_dn[i] < win) {
      fx_latch ^= 1u << i; say((fx_latch >> i) & 1u ? SAY_LATCHED : SAY_LATCH_OFF, i);
      fx_was_up[i] = 0;
    }
    fx_t_dn[i] = now;
  } else { fx_t_up[i] = now; fx_was_up[i] = 1; }
}
static void fx_hold(int src, int i, int down)
{
  if (i < 0 || i >= FP_FX) return;
  if (down) { fx_src[src] |= 1u << i; fx_new = i; } else fx_src[src] &= ~(1u << i);
  if (src == FS_KEYS) fx_tap(i, down);
  if (!fx_src[FS_KEYS] && !fx_src[FS_SURF]) fp_fx_live = -1.0f;
  fx_publish();
}

/* (1.7.1) A locked effect that holds a piece of sound went on with it after STOP, for as long as it was locked: the three
   REPEATs, RISE, DOUBLE and FREEZE, and the FX PAD's REPEAT. STOP is silence: it lets go of those, unless a hand holds
   them. The others (a filter, CRUSH, GATE ..) stay on for the next PLAY. TAPE STOP stands, and PLAY after it was silent:
   PLAY lets the tape run. */
#define FX_TAPE 5
#define FX_HOLDS (1u << 0 | 1u << 1 | 1u << 2 | 1u << 3 | 1u << 7 | 1u << 15)
static void xz_unlatch(uint32_t which);
static void latches_go(uint32_t fx, int zones)       /* zones: the FX PAD's REPEATs too */
{
  uint32_t was = fx_latch, z = 0;
  fx_latch &= ~fx;
  for (int i = 0; i < FP_FX; i++) if (was >> i & 1u && fx >> i & 1u) fx_was_up[i] = 0;   /* (its key's next tap is a first one) */
  for (int i = 0; zones && i < FP_XY; i++) if (fp_prm.xy_kind[i] == XY_REPEAT) z |= 1u << i;
  if (z) xz_unlatch(z);
  if (fx_latch != was) fx_publish();
}

/* ================================================================ the loop buttons ================================ */
static int memory_short(void) { return fp_st.ev_free < 2 * FP_EV_CHUNK; }
static void mute_toggle(int t) { int m = !fp_prm.part[t].mute; fp_prm.part[t].mute = m; say(m ? SAY_MUTED : SAY_UNMUTED, t); }
static int phrase_on;                                /* 1.6: PLAY's phrase (below, with the touches) */
static void phrase_go(void);
static void phrase_stop(void);
static int rec_bar(int t);                           /* (1.6, fpm_mods.h) a first loop while an arp plays: wait for the bar */
static void part_cycle(int t)
{
  int st = fp_st.state[t];
  if (phrase_on) phrase_stop();                      /* (a take begins: the phrase gives the part up) */
  if (st == PS_PLAY && fp_st.takes[t] >= FP_TAKES) { say(SAY_8_LAYERS, t); return; }
  if ((st == PS_PLAY || st == PS_EMPTY) && memory_short()) { say(SAY_MEMORY_FULL, t); return; }   /* a new layer: is there room for one? */
  if (fpp_st.rec_wait) {                             /* REC waits for the bar: again, it does not; another part's, that one does */
    int same = fpp_st.rec_wait == t + 1;
    fpp_st.rec_wait = same ? 0 : t + 1;
    say(same ? SAY_TAKE_CANCELLED : SAY_REC_BAR, t);
    return;
  }
  if (st == PS_EMPTY && rec_bar(t)) { say(SAY_REC_BAR, t); return; }
  if (fp_prm.part[t].mute) fp_prm.part[t].mute = 0;
  if (!fp_st.running) latches_go(1u << FX_TAPE, 0);  /* (1.7.1: the loops begin: the tape runs again) */
  fp_send_audio(C_REC, t, 0, 0, 0, 0);
}
static void part_undo(int t)
{
  int st = fp_st.state[t];
  if (!fp_st.takes[t]) { say(SAY_NOTHING_OFF, t); return; }
  fp_send_audio(C_UNDO, t, 0, 0, 0, 0);
  say(st == PS_REC || st == PS_DUB ? SAY_TAKE_CANCELLED : SAY_LAYER_OFF, t);
}
static void part_redo(int t)
{
  if (fp_st.redo[t] > 0) { fp_send_audio(C_REDO, t, 0, 0, 0, 0); say(SAY_LAYER_BACK, t); } else say(SAY_NOTHING_BACK, t);
}
static void part_clear(int t)                          /* the field first, when it has one: what plays by dice goes, what was recorded stays */
{
  int paint = fp_st.f_n[t] > 0, loop = fp_st.state[t] != PS_EMPTY;
  if (!paint && !loop) { say(SAY_PART_EMPTY, t); return; }
  fp_send_audio(C_CLEAR, t, paint && loop, 0, 0, 0);
  say(paint ? SAY_FIELD_CLEARED : SAY_PART_CLEARED, t);
}
static int nothing_in(void)                            /* (1.7.1) no loop has a note in it, and no field is painted. (In an
                                                         emptied section, with loops in another, PLAY runs their clock) */
{
  if (fp_st.sec_has & ~(1 << (fp_st.sec & 3))) return 0;
  for (int t = 0; t < FP_PARTS; t++) if (fp_st.events[t] > 0 || fp_st.f_n[t] > 0) return 0;
  return 1;
}
static int arp_runs(void);                             /* (fpm_mods.h) an arp plays, on the beat clock */
static int field_alone(void)                           /* (1.7.1) there is no loop, and a field is painted: it plays by
                                                         itself on SETUP's tempo, and PLAY is its stop and start */
{
  if (fp_st.master_len > 0) return 0;
  for (int t = 0; t < FP_PARTS; t++) if (fp_st.f_n[t] > 0) return 1;
  return 0;
}
static void play_stop(void)                            /* PLAY: the phrase stops; the loops stop, or play from the top;
                                                         with no loop, a painted field stops, or plays from its
                                                         phrase's top (1.7.1), and with no field the phrase plays (1.6) */
{
  int take = -1, closing = 0;                          /* (1.7.1) the first loop is being recorded: there is none to stop yet, */
  if (fp_st.master_len <= 0)
    for (int t = 0; t < FP_PARTS; t++) if (fp_st.state[t] == PS_REC) { if (fp_st.target[t] > 0) closing = 1; else take = t; }
  if (phrase_on) {                                     /* (a field painted meanwhile stops with it: STOP is silence) */
    phrase_stop(); latches_go(FX_HOLDS, 1);
    if (field_alone() && take < 0 && !closing) fp_send_audio(C_REST, 1, 0, 0, 0, 0);
    say(SAY_PHRASE, 0);
  }
  else if (fpp_st.rec_wait) { int t = fpp_st.rec_wait - 1; fpp_st.rec_wait = 0; say(SAY_TAKE_CANCELLED, t); }
  else if (take >= 0) {                                /*   and the phrase began, and went into the loop. PLAY closes the
                                                         take, as its own button does, and it plays (at its bar's end
                                                         over a field or an arp; PLAY before that: it stops); with
                                                         nothing played yet there is no loop */
    if (fp_st.events[take]) { fp_send_audio(C_REC, take, 0, 0, 0, 0); say(SAY_PLAY, 0); }
    else { fp_send_audio(C_UNDO, take, 0, 0, 0, 0); latches_go(FX_HOLDS, 1); say(SAY_TAKE_CANCELLED, take); }
  }
  else if (closing || (fp_st.running && fp_st.master_len > 0)) { fp_send_audio(C_STOP, 0, 0, 0, 0, 0); latches_go(FX_HOLDS, 1); say(SAY_STOP, 0); }
  else if (fp_st.master_len > 0 && !nothing_in()) { latches_go(1u << FX_TAPE, 0); fp_send_audio(C_PLAY, 0, 0, 0, 0, 0); say(SAY_PLAY, 0); }
  else if (field_alone() && !fp_st.f_rest) { fp_send_audio(C_REST, 1, 0, 0, 0, 0); latches_go(FX_HOLDS, 1); say(SAY_FIELD, 0); }
  else if (field_alone()) {                            /* (from its phrase's top, unless an arp counts the bar) */
    latches_go(1u << FX_TAPE, 0);
    if (!arp_runs()) fp_send_audio(C_PHASE, 0, 0, 0, 0, 0);
    fp_send_audio(C_REST, 0, 0, 0, 0, 0); say(SAY_FIELD, 1);
  }
  else { latches_go(1u << FX_TAPE, 0); phrase_go(); say(SAY_PHRASE, 1); }
}
/* (1.6) the loops' section, A to D: at once while the loops are stopped, at the next bar line while they play. One that
   never had a loop starts as a copy of the one that is on; one that was emptied stays empty (the screen says which).
   The one that is on, asked for again: what was asked for is not */
static void section_go(int s)
{
  int cur = fp_st.sec & 3, wait = fp_st.running && fp_st.master_len > 0;
  if (s < 0 || s >= FP_SECS) return;
  fp_send_audio(C_SECTION, s, 1, sel, 0, 0);         /* (1.7: with a fill up to its bar line, when a kit plays) */
  if (s == cur) { say(SAY_SECTION, s | (fp_st.sec_next >= 0 ? 2 << 2 : 0)); return; }
  int bare = !(fp_st.sec_has >> s & 1) && (fp_st.sec_has >> cur & 1), copy = bare && !(fp_st.sec_own >> s & 1);
  say(SAY_SECTION, s | (wait ? (copy ? 3 : bare ? 8 : 1) : copy ? 4 + cur : bare ? 9 : 0) << 2);
}
/* (1.7) FX + SEQ, or in LOOPS the square of the section that is on: a fill. While the loops play, a kit (the selected
   part's, when it is one that plays a loop or a field and is not muted; else the first part's that does) plays a fill
   from here to the next bar line, in place of what it would have played, and the bar line gets a crash. A section
   that is asked for brings one along; asked for while a fill is on, the fill is called off (the section still comes) */
static int kit_plays(void)
{
  for (int i = 0; i < FP_PARTS; i++)
    if (fp_sound_is_drums(fp_prm.part[i].sound) && !fp_prm.part[i].mute && (fp_st.len[i] > 0 || fp_st.f_n[i] > 0)) return 1;
  return 0;
}
static void fill_go(void)
{
  if (!(fp_st.running && fp_st.master_len > 0)) { say(SAY_FILL, 2); return; }
  if (fp_st.fill) { fp_send_audio(C_FILL, sel, 1, 0, 0, 0); say(SAY_FILL, 1); return; }
  if (!kit_plays()) { say(SAY_FILL, 3); return; }
  fp_send_audio(C_FILL, sel, 0, 0, 0, 0); say(SAY_FILL, 0);
}
/* tap = record / play / a new layer; held a second = take the last layer off. A playing part waits for the button to
   come up before it starts a layer, so a hold never records one. */
typedef struct { uint8_t down, fired, defer; uint32_t t0; } holdk;
static holdk hold_part[FP_PARTS];
static void part_button(int t, int down)
{
  if (t < 0 || t >= FP_PARTS) return;
  holdk *h = &hold_part[t];
  if (down) {
    select_part(t);
    h->down = 1; h->fired = 0; h->t0 = now;
    h->defer = fp_st.state[t] == PS_PLAY;
    if (!h->defer) part_cycle(t);
  } else if (h->down) {
    if (h->defer && !h->fired) part_cycle(t);
    h->down = 0;
  }
}
static uint32_t clear_all_t; static int clear_all_arm;
static void hold_tick(void)
{
  static uint8_t open[FP_PARTS];
  for (int t = 0; t < FP_PARTS; t++) {
    holdk *h = &hold_part[t];
    if (h->down && !h->fired && now - h->t0 >= (uint32_t)(int32_t)SR) { h->fired = 1; part_undo(t); }
    int o = fp_st.state[t] == PS_REC || fp_st.state[t] == PS_DUB;       /* a layer that ran out of room closed itself */
    if (open[t] && !o && memory_short()) say(SAY_FULL_CLOSED, t);
    open[t] = (uint8_t)o;
  }
  if (clear_all_arm && now - clear_all_t > (uint32_t)(int32_t)(SR * 2.5f)) clear_all_arm = 0;
}

/* ---- LOOPS (1.6): the pad is the loop pedal, as Studio's drum grid shows its slots ------------------------------- */
/* 25 squares, every note from C3 (fpp_pad_wants asks the pad for key 0, octave 0): a column a part, from the top LOOP
   (as the FM-1's loop button: record / play / a new layer; held a second, the last layer off), MUTE, LAYER OFF, LAYER
   BACK and the part the keys play; the fifth column's top square PLAY / STOP, under it the sections A to D. What a held
   square does is kept in sfx_note (SFX_LOOP + the square) so that its finger's lift reaches it. */
#define SFX_LOOP 64                                  /* (sfx_note: SFX_LOOP + the square a finger holds on LOOPS) */
static uint8_t loop_pad[FP_PARTS];                   /* fingers on a part's LOOP square */
static void sfx_set(int ch, int note, int v);
static int sfx_note_of(int ch, int note);
static void loops_touch(int ch, int note, int down)
{
  int sq;
  if (down) {
    sq = note - FPP_LOOPS_BASE;
    if (sq < 0 || sq >= 25) { sfx_set(ch, note, 255); return; }   /* (held, doing nothing) */
    sfx_set(ch, note, SFX_LOOP + sq);
  } else {
    sq = sfx_note_of(ch, note) - SFX_LOOP;
    if (sq < 0 || sq >= 25) return;
  }
  int row = sq >= 20 ? 4 : sq >= 15 ? 3 : sq >= 10 ? 2 : sq >= 5 ? 1 : 0, col = sq - 5 * row;   /* (no divide here) */
  if (down) fpp_st.loops_held |= 1u << sq; else fpp_st.loops_held &= ~(1u << sq);
  if (col == 4) {                                    /* (1.6: below PLAY / STOP, the sections A to D; 1.7: the one that is on, a fill) */
    if (down) {
      int sc = FPP_LQ_MUTE - row;
      if (row == FPP_LQ_LOOP) play_stop();
      else if (sc == (fp_st.sec & 3) && fp_st.sec_next < 0) fill_go();
      else section_go(sc);
    }
    return;
  }
  if (row == FPP_LQ_LOOP) {                           /* (two fingers on it: one press, let go with the last) */
    if (down && !loop_pad[col]++) part_button(col, 1);
    else if (!down && loop_pad[col] && !--loop_pad[col]) part_button(col, 0);
    return;
  }
  if (!down) return;
  if (row == FPP_LQ_MUTE) mute_toggle(col);
  else if (row == FPP_LQ_OFF) part_undo(col);
  else if (row == FPP_LQ_BACK) part_redo(col);
  else { select_part(col); say(SAY_SIDE, col); }
}
static void loops_reset(void)                        /* the pad went (or the way to play changed): a LOOP square still held
                                                        lets go without starting anything (no layer, no "layer off") */
{
  for (int t = 0; t < FP_PARTS; t++) if (loop_pad[t]) { loop_pad[t] = 0; hold_part[t].down = 0; }
  fpp_st.loops_held = 0;
}

/* ================================================================ touches ========================================= */
/* A touch is one finger on the pad or one key. Each gets a slot; the engine is told when it begins, how it moves and
   when it ends. */
enum { SRC_KEYS = 1, SRC_KEYB, SRC_MPE, SRC_PHRASE,   /* the FM-1's keys, a keyboard on MIDI, a finger on the pad,
                                                         PLAY's phrase; */
       SRC_TONE, SRC_ARPN };                         /* (1.6, fpm_mods.h) a chord's note (ch: the touch's slot, key: which
                                                         note), the arp's (ch: the part, key: the layer) */
typedef struct { uint8_t on, src, ch, key, part, autop, drums, sus, quiet; uint32_t age; float lift; } ctouch;   /* quiet: the
                                                         touch plays through a chord or the arp, not in its own slot */
static ctouch CT[FP_TOUCH];
static uint32_t ct_age;
static int sustain;                                  /* ARP held: what lets go rings on until ARP comes up */

static int ct_find(int src, int ch, int key)
{
  for (int i = 0; i < FP_TOUCH; i++) if (CT[i].on && CT[i].src == src && CT[i].ch == ch && CT[i].key == key) return i;
  return -1;
}
/* (1.6, fpm_mods.h) a touch through Smart Chords and the arp: it begins, ends, moves */
static int tn_quiet(int src, int part);
static void tn_begin(int s, int note, float vel);
static void tn_end(int s, float lift);
static void tn_expr(int s, int k, float v);
static int tn_is_arp(int s);
static void arp_drop_up(int t);
static void mods_reset(void);
/* a slot for a touch: its own (it plays again), a free one, or the oldest but avoid's (whatever had it ends). quiet: the
   engine is to hear nothing in it */
static int ct_take(int src, int ch, int key, int part, int autop, int quiet, int avoid)
{
  int s = ct_find(src, ch, key);
  if (s < 0) {
    for (int i = 0; i < FP_TOUCH && s < 0; i++) if (!CT[i].on) s = i;
    if (s < 0) {
      uint32_t old = 0; s = avoid == 0 ? 1 : 0;
      for (int i = 0; i < FP_TOUCH; i++) if (i != avoid && ct_age - CT[i].age > old) { old = ct_age - CT[i].age; s = i; }
    }
  }
  ctouch *t = &CT[s];
  if (t->on) {
    if (t->quiet) tn_end(s, 0.5f);                   /* a chord's notes go, or the arp lets the touch go */
    else if (quiet) fp_send_audio(C_OFF, s, 0, 0, 0.5f, 0);   /* (a note of its own: a new one in the slot takes it over) */
  }
  t->on = 1; t->sus = 0; t->quiet = (uint8_t)quiet; t->src = (uint8_t)src; t->ch = (uint8_t)ch; t->key = (uint8_t)key;
  t->part = (uint8_t)part; t->autop = (uint8_t)autop; t->drums = (uint8_t)is_drums(part); t->age = ++ct_age;
  return s;
}
static void ct_off(int s, float lift)
{
  if (s < 0 || !CT[s].on) return;
  tn_end(s, lift);
  CT[s].on = 0; CT[s].sus = 0; CT[s].quiet = 0;
}
static void ct_let_go(int s, float lift)             /* a finger or a key lets go: under SUSTAIN the note rings on (the
                                                        arp's: SUSTAIN latches them, fpm_mods.h arp_let_go) */
{
  if (s < 0 || !CT[s].on) return;
  if (sustain && !tn_is_arp(s)) { CT[s].sus = 1; CT[s].lift = lift; return; }
  ct_off(s, lift);
}
static void sustain_set(int on)
{
  sustain = on;
  if (!on) {
    for (int i = 0; i < FP_TOUCH; i++) if (CT[i].on && CT[i].sus) ct_off(i, CT[i].lift);
    for (int t = 0; t < FP_PARTS; t++) arp_drop_up(t);
  }
}
/* a touch begins (key: who it is; note: what it plays): direct, a chord or the arp's (FIELD: what is played is painted as
   well, into the field of the part it plays) */
static int ct_on(int src, int ch, int key, int note, int part, float vel, int autop)
{
  int s = ct_take(src, ch, key, part, autop, tn_quiet(src, part), -1);
  tn_begin(s, note, vel);
  return s;
}

/* ---- PLAY's phrase (1.6) ------------------------------------------------------------------------------------------ */
/* What a sound is, heard without a pad (AFTERGLOW's): PLAY with no loop and the selected part plays a phrase of its
   kind, two bars of eighths at the tempo, in the key and the scale, round and round until PLAY again (or REC, which
   takes the part). Chords from the scale's degrees I vi IV V; a pad swells as it is pressed; a kit plays a beat. The
   engine puts the part's and the sound's octave on (a bass an octave down). The keys play along. */
static int phrase_step, phrase_left[6], phrase_t;
static int sc_id(void);
static int deg_note(int d, int base)                  /* a degree of the scale (0 = the root) from base (no integer divide) */
{
  int sc = sc_id(), N = SC_N[sc];
  int o = (int)((float)(d + 40 * N) / (float)N + 0.0001f) - 40, i = d - o * N;
  if (i < 0) { i += N; o--; }
  if (i >= N) { i -= N; o++; }
  return base + 12 * o + SC_IV[sc][i];
}
static void phrase_play(int k, int note, int len, float vel, int autop)
{
  if (phrase_left[k] > 0) ct_let_go(ct_find(SRC_PHRASE, 0, k), 0.5f);
  ct_on(SRC_PHRASE, 0, k, note, sel, vel, autop);
  phrase_left[k] = len;
}
static void phrase_go(void) { phrase_on = 1; phrase_step = 0; phrase_t = 0; fpp_st.phrase = 1; }
static void phrase_stop(void)
{
  for (int k = 0; k < 6; k++) if (phrase_left[k] > 0) { ct_off(ct_find(SRC_PHRASE, 0, k), 0.5f); phrase_left[k] = 0; }
  phrase_on = 0; fpp_st.phrase = 0;
}
static void phrase_tick(void)                         /* an eighth: the notes that end, then the step's notes */
{
  static const int8_t ROOT[4] = { 0, 5, 3, 4 };       /* I vi IV V */
  static const int8_t LEAD[16] = { 7, 6, 4, 2, 4, 5, 4, 2, 0, 1, 2, 4, 2, 1, 0, -1 };
  int st = phrase_step & 15, r = ROOT[st >> 2], cat = fp_sound_cat(sound_of(sel)), base = 60 + fpp_set.key;
  for (int k = 0; k < 6; k++) if (phrase_left[k] > 0 && --phrase_left[k] == 0) ct_let_go(ct_find(SRC_PHRASE, 0, k), 0.5f);
  if (is_drums(sel)) {                                /* (the kit's drums from 36: KICK, RIM, SNARE, CLAP, SNARE 2, .. HAT 42, OPEN HAT 46) */
    if (st == 0 || st == 8 || st == 10) phrase_play(0, 36, 1, st == 10 ? 0.55f : 0.8f, 1);
    if (st == 4 || st == 12) phrase_play(1, 38, 1, 0.75f, 1);
    if (st == 12) phrase_play(2, 39, 1, 0.5f, 1);
    if (st == 14) phrase_play(3, 46, 2, 0.5f, 1);
    else if (!(st & 1)) phrase_play(4, 42, 1, st & 2 ? 0.35f : 0.5f, 1);
    if (st == 15) phrase_play(5, 40, 1, 0.45f, 1);
  } else if (cat == CAT_BASS) {                       /* (the engine takes a bass an octave down) */
    if ((st & 3) == 0) phrase_play(0, deg_note(r, base - 12), 2, 0.75f, 1);
    if ((st & 3) == 2) phrase_play(1, deg_note(r + 7, base - 12), 1, 0.55f, 1);
    if ((st & 3) == 3) phrase_play(2, deg_note(r + 4, base - 12), 1, 0.6f, 1);
  } else if (cat == CAT_LEAD) {                       /* (each note overlaps the next: legato) */
    phrase_play(st & 1, deg_note(LEAD[st], base), 2, st & 1 ? 0.5f : 0.65f, 1);
  } else if (cat == CAT_PAD) {                        /* a chord a bar, swelling as it is pressed */
    if ((st & 7) == 0) for (int k = 0; k < 3; k++) phrase_play(k, deg_note((st >> 3 ? 3 : 0) + 2 * k, base), 8, 0.45f, 0);
    for (int k = 0; k < 3; k++) {
      int s = phrase_left[k] > 0 ? ct_find(SRC_PHRASE, 0, k) : -1;
      if (s >= 0) fp_send_audio(C_PRESS, s, 0, 0, 0.3f + (float)(st & 7) * 0.09f, 0);
    }
  } else {                                            /* keys: the chord, then its top note again */
    if ((st & 3) == 0) for (int k = 0; k < 3; k++) phrase_play(k, deg_note(r + 2 * k, base), 3, 0.6f, 1);
    if ((st & 3) == 3) phrase_play(3, deg_note(r + 7, base), 1, 0.4f, 1);
  }
  phrase_step++;
}
static void phrase_block(int frames)
{
  if (!phrase_on) return;
  float bpm = fp_st.bpm > 30.0f ? fp_st.bpm : (float)fp_prm.tempo;
  int step = (int)(SR * 30.0f / (bpm < 40.0f ? 40.0f : bpm > 240.0f ? 240.0f : bpm));   /* an eighth, in frames */
  phrase_t -= frames;
  if (phrase_t <= 0) { phrase_t += step; if (phrase_t <= 0) phrase_t = step; phrase_tick(); }
}

/* ---- the FM-1's keys ---------------------------------------------------------------------------------------------- */
/* The keys as the loop pedal (PAINT, or FX held): the sixteen white keys are the sixteen effects, in their order; the
   black keys, from the left: the four parts' loop buttons, their four mutes, take a layer off, bring it back, play /
   stop. */
static const uint8_t WHITE[16] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 };
static const uint8_t BLACK[11] = { 1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25 };
int fpp_key_job(int k)
{
  for (int i = 0; i < 16; i++) if (WHITE[i] == k) return JOB_FX + i;
  for (int i = 0; i < 11; i++) if (BLACK[i] == k) return i;
  return JOB_PLAY;
}
int fpp_keys_are_jobs(void) { return mode_now == FPM_PAINT || fxbtn; }
int fpp_key_note(int k)
{
  int n = is_drums(fpp_keys_part()) ? 36 + k : 53 + k + 12 * fpp_set.octave;   /* a kit: the lowest key is its first drum */
  return n < 0 ? 0 : n > 127 ? 127 : n;
}
static uint8_t key_job[FPP_KEYS];                    /* what a held key is doing: 0 a note, else its job + 1 */
static float key_rest(const ctouch *t) { return t->drums ? 0.2f : 0.72f; }   /* how hard a key that only rests is pressed */
static void key_event(int k, int vel)
{
  if (k < 0 || k >= FPP_KEYS) return;
  if (!vel) {
    int j = key_job[k]; key_job[k] = 0;
    if (j) {
      j--;
      if (j < JOB_MUTE) part_button(j, 0); else if (j >= JOB_FX) fx_hold(FS_KEYS, j - JOB_FX, 0);
      return;
    }
    ct_let_go(ct_find(SRC_KEYS, 0, k), 0.5f);
    return;
  }
  if (fpp_keys_are_jobs()) {
    int j = fpp_key_job(k);
    key_job[k] = (uint8_t)(j + 1); fx_used = 1;
    if (j < JOB_MUTE) part_button(j, 1);
    else if (j < JOB_UNDO) mute_toggle(j - JOB_MUTE);
    else if (j == JOB_UNDO) part_undo(sel);
    else if (j == JOB_REDO) part_redo(sel);
    else if (j == JOB_PLAY) play_stop();
    else fx_hold(FS_KEYS, j - JOB_FX, 1);
    return;
  }
  int kp = fpp_keys_part(), autop = mode_now == FPM_SHAPE || !fpp_set.key_press;   /* SHAPE: the pad's finger shapes them */
  float v = (float)vel * (1.0f / 127.0f);
  int s = ct_on(SRC_KEYS, 0, k, fpp_key_note(k), kp, v, autop);
  if (!autop) tn_expr(s, 1, key_rest(&CT[s]));
  fpp_st.tm[TM_STRIKE] = v;
}
static void key_press(int k, int p)                  /* a held key leans in: louder, brighter, a roll on a kit */
{
  if (k >= 0 && k < FPP_KEYS && key_job[k] > JOB_FX) { fp_fx_live = fx_live_of((float)p * (1.0f / 127.0f)); return; }   /* (an effect's key: deeper) */
  int s = ct_find(SRC_KEYS, 0, k);
  if (s < 0 || CT[s].autop) return;
  float x = (float)p * (1.0f / 127.0f), r = key_rest(&CT[s]);
  tn_expr(s, 1, CT[s].drums ? r + 0.6f * x : r + (1.0f - r) * x);
}

/* ---- a keyboard on MIDI (channel 1, or every channel with MPE off) ------------------------------------------------ */
static void keyb_note(int ch, int note, int down, float vel)
{
  if (!down) { ct_let_go(ct_find(SRC_KEYB, ch, note), 0.5f); return; }
  ct_on(SRC_KEYB, ch, note, note, fpp_keys_part(), vel, 1);
  fpp_st.tm[TM_STRIKE] = vel;
}

/* ---- the pad (MPE: a channel a finger) ----------------------------------------------------------------------------- */
typedef struct { float bend, press, braw; int cc74, origin; uint8_t fb, fp, fs, rpn_m, rpn_l; int nheld; float ph[8]; uint32_t pt[8]; int pn; } mchan;
static mchan MC[16];
static uint8_t sfx_note[16][128];                    /* what a held pad does: 1..16 the effect it punches (+1, SHAPE FX
                                                        and the side button's effects), SFX_LOOP + its square on LOOPS,
                                                        255 held for neither (SHAPE) */
static int sfx_fx(int v) { return v >= 1 && v <= FP_FX; }
static void sfx_set(int ch, int note, int v) { sfx_note[ch & 15][note & 127] = (uint8_t)v; }
static int sfx_note_of(int ch, int note) { return sfx_note[ch & 15][note & 127]; }
static int sfx_held(int ch) { for (int n = 0; n < 128; n++) if (sfx_fx(sfx_note[ch][n])) return 1; return 0; }
static int xp_ch = -1, xp_part;                      /* SHAPE: the channel whose finger shapes the keys' notes */
static int fingers;
/* the fingers on the pad now, a bit a channel's note: what PAD CHECK counts and a channel's expression belongs to. Not
   the notes that sound: under SUSTAIN a lifted finger's note rings on in its touch, a finger landing on it again is a
   finger again, and a touch taken for a newer note (all of them held) still has its finger down */
static uint8_t fdown[16][16];
static int fdown_set(int ch, int note, int on)        /* its bit set or cleared; what it was */
{
  uint8_t *b = &fdown[ch][note >> 3], m = (uint8_t)(1u << (note & 7));
  int was = (*b & m) != 0;
  if (on) *b |= m; else *b &= (uint8_t)~m;
  return was;
}
/* the grid: set by hand in SETUP; with a pad FINGERPAINT set up, the part's own (a kit 4 x 4, the rest 5 x 5, as NOISE
   lays its drums and its instruments out); else what the notes that come in tell (grid_follow) */
static int layout(void)
{
  int g = fpp_set.grid;
  if (fx_layer) return LY_4;
  if (mode_now == FPM_FXPAD) return LY_1;            /* (FX PAD: the pad is one surface; where a finger is says the zone) */
  if (mode_now == FPM_LOOPS) return LY_ALL;          /* (LOOPS: 25 squares, every note from C3: FPP_LOOPS_BASE) */
  if (g >= FPG_SET && g < FPG_SET + LY_N) return g - FPG_SET;
  if (fpp_set.pad_link) return is_drums(sel) ? LY_4 : fpp_set.pad_notes ? LY_KEY : LY_ALL;
  return lay_now;
}
void fpp_pad_wants(int32_t *grid, int32_t *hide, int32_t *key, int32_t *oct)
{
  static const int8_t G[LY_N] = { 5, 5, 4, 2, 1 };
  int ly = layout(), small = ly >= LY_4 || (mode_now == FPM_LOOPS && !fx_layer);   /* (LOOPS: from C3 whatever the key) */
  *grid = G[ly]; *hide = ly == LY_KEY;
  *key = small ? 0 : fpp_set.key; *oct = small ? 0 : fpp_set.grid_oct;
}
static float bend_range(void)
{
  static const float ST[5] = { 2.0f, 12.0f, 24.0f, 48.0f, 96.0f };
  int b = fpp_set.bend;
  return b >= 1 && b <= 5 ? ST[b - 1] : bend_learned;
}
static int surf_pad(int note);
static void grid_follow(int note, int cc);

/* ---- FX PAD (1.5): the pad is four XY zones, the keys play ------------------------------------------------------- */
/* A finger lands in a zone and stays in it: X and Y are where it is in the zone, Z how hard it presses. A double tap on
   a zone latches it (it stays where the finger leaves it, as hard as it was pressed); a double tap again lets it go,
   and so does FX alone. Two fingers in one zone: the newer leads, and when it lifts the other does again. With the pad
   FINGERPAINT set up (1 x 1, glide 48), the pad says where a finger is: its glide (+-12 of 48 semitones across) is X,
   its slide (0..127, bottom to top) is Y. Another MPE controller: its note picks the zone (C, C#, D, D# = 1..4, and on
   up), its glide (an octave each way) and its slide are X and Y. */
static int8_t xz_of[16], xz_own[FP_XY];              /* a channel's zone, a zone's leading channel (-1: none) */
static uint8_t xz_note[16], xz_wasup[FP_XY];
static uint32_t xz_latch, xz_dn[FP_XY], xz_up[FP_XY];
static float xz_zp[FP_XY];                           /* the press a zone keeps when it latches */
static void xz_where(int ch, int z, float *zx, float *zy)
{
  const mchan *m = &MC[ch];
  if (fpp_set.pad_link) {
    float u = f_clamp(0.5f + 2.0f * (m->fb ? m->braw : 0.0f), 0.0f, 1.0f), v = m->fs ? (float)m->cc74 * (1.0f / 127.0f) : 0.5f;
    fp_xy_in(z, u, v, zx, zy);
  } else {
    *zx = f_clamp(0.5f + (m->fb ? m->bend : 0.0f) * (1.0f / 24.0f), 0.0f, 1.0f);
    *zy = m->fs ? (float)m->cc74 * (1.0f / 127.0f) : 0.5f;
  }
}
static void xz_move(int ch)
{
  int z = xz_of[ch];
  if (z < 0 || xz_own[z] != ch) return;
  float zx, zy, p = MC[ch].fp ? MC[ch].press : 0.0f;
  xz_where(ch, z, &zx, &zy);
  fp_xy[z].x = zx; fp_xy[z].y = zy; fp_xy[z].z = p;
  xz_zp[z] = p > xz_zp[z] ? p : xz_zp[z] + (p - xz_zp[z]) * 0.05f;   /* (a lift's last moment, the press falling, is not kept) */
}
static void xz_down(int ch, int note)
{
  const mchan *m = &MC[ch];
  int z = note & 3;
  if (fpp_set.pad_link) {
    float zx, zy, u = f_clamp(0.5f + 2.0f * (m->fb ? m->braw : 0.0f), 0.0f, 1.0f), v = m->fs ? (float)m->cc74 * (1.0f / 127.0f) : 0.5f;
    z = fp_xy_zone(u, v, &zx, &zy);
  }
  uint32_t win = (uint32_t)(int32_t)(SR * 0.3f);
  if (xz_wasup[z] && now - xz_up[z] < win && xz_up[z] - xz_dn[z] < win) {
    xz_latch ^= 1u << z; xz_wasup[z] = 0;
    say((xz_latch >> z) & 1u ? SAY_XY_LATCHED : SAY_XY_OFF, z);
  }
  xz_dn[z] = now;
  xz_of[ch] = (int8_t)z; xz_note[ch] = (uint8_t)note; xz_own[z] = (int8_t)ch; xz_zp[z] = 0.0f;
  xz_move(ch);
  fp_xy[z].on = 1;
  fpp_st.xy_latch = xz_latch;
}
static void xz_lift(int ch)
{
  int z = xz_of[ch];
  if (z < 0) return;
  xz_of[ch] = -1; xz_up[z] = now; xz_wasup[z] = 1;
  if (xz_own[z] != ch) return;
  for (int c = 0; c < 16; c++) if (xz_of[c] == z) { xz_own[z] = (int8_t)c; xz_move(c); return; }
  xz_own[z] = -1;
  if ((xz_latch >> z) & 1u) { fp_xy[z].z = xz_zp[z]; fp_xy[z].on = 2; } else fp_xy[z].on = 0;
}
static void xz_unlatch(uint32_t which)               /* FX alone, or everything let go hard: no zone stays (1.7.1: STOP, some) */
{
  for (int z = 0; z < FP_XY; z++) if ((xz_latch & which) >> z & 1u) { xz_latch &= ~(1u << z); if (xz_own[z] < 0) fp_xy[z].on = 0; }
  fpp_st.xy_latch = xz_latch;
}
/* (from where the finger landed: a pad of the 5 x 5 is about 25 steps of the slide controller high; a little more than
   one is all the way) */
static float slide_of(const mchan *m)
{
  /* (the pad set up to measure from the touch: 64 where it landed, full scale about a pad away, so 56 steps is all the
     way; a pad that sends where the finger is on its whole surface: about 25 steps a pad, 36 is all the way) */
  float s = fpp_set.slide_abs ? (float)(m->cc74 - 64) * (1.0f / 63.0f) : m->origin < 0 ? 0.0f
          : (float)(m->cc74 - m->origin) * (fpp_set.slide_rel ? 1.0f / 56.0f : 1.0f / 36.0f);
  return s > 1 ? 1 : s < -1 ? -1 : s;
}
static void surf_note(int ch, int note, int down, float vel)
{
  mchan *m = &MC[ch];
  float *tm = (float *)fpp_st.tm;
  if (down) {
    fpp_st.mpe_seen |= 1u << ch;
    if (mode_now != FPM_FXPAD && mode_now != FPM_LOOPS) grid_follow(note, m->fs ? m->cc74 : -1);
    if (!fdown_set(ch, note, 1)) { m->nheld++; fingers++; }   /* (a note-on again for a finger down: still one) */
    m->origin = m->fs ? m->cc74 : -1;
    tm[TM_STRIKE] = vel; tm[TM_PRESS] = m->fp ? m->press : 0; tm[TM_GLIDE] = m->fb ? m->bend : 0; tm[TM_SLIDE] = slide_of(m);
    if (mode_now == FPM_SHAPEFX || fx_layer) {           /* the pad's squares, from the bottom left: the effects in their order */
      int i = surf_pad(note) % FP_FX;
      if (sfx_fx(sfx_note[ch][note])) fx_hold(FS_SURF, sfx_note[ch][note] - 1, 0);
      sfx_note[ch][note] = (uint8_t)(i + 1); fx_hold(FS_SURF, i, 1); fx_layer_used |= fx_layer;
      fp_fx_live = fx_live_of(m->fp ? m->press : 0.0f);
      return;
    }
    if (mode_now == FPM_FXPAD) { if (xz_of[ch] >= 0) xz_lift(ch); xz_down(ch, note); return; }
    if (mode_now == FPM_LOOPS) { loops_touch(ch, note, 1); return; }
    if (mode_now == FPM_SHAPE) {
      if (xp_ch >= 0 && xp_ch != ch) fp_send_audio(C_GLOBAL, xp_part, 3, 0, 0, 0);
      xp_ch = ch; xp_part = fpp_keys_part(); fpp_st.shaping = 1;
      sfx_note[ch][note] = 255;                          /* (held, but neither a note nor an effect) */
      fp_send_audio(C_GLOBAL, xp_part, 1, 0, m->fp ? m->press : 0.3f, 0);
      if (m->fb) fp_send_audio(C_GLOBAL, xp_part, 0, 0, m->bend, 0);
      return;
    }
    int play = is_drums(sel) ? 36 + surf_pad(note) : note;   /* a kit: the pad's corner is its first drum */
    int s = ct_on(SRC_MPE, ch, note, play, sel, vel, 0);
    if (m->fb) tn_expr(s, 0, m->bend);
    if (m->fp) tn_expr(s, 1, m->press);
    if (m->fs) tn_expr(s, 2, slide_of(m));
    return;
  }
  /* LIFT: how fast the finger left. A pad that does not say (a note off without its speed) is read from the pressure:
     how hard the finger still pressed a moment (60 ms) before it left. A finger that leaves slowly has let go by then. */
  float lift = vel > 0.001f ? vel : 0.5f;
  if (vel <= 0.001f && m->pn > 0) {
    uint32_t back = (uint32_t)(int32_t)(SR * 0.06f);
    float ref = -1;
    for (int k = 0; k < 8 && k < m->pn; k++) { int i = (m->pn - 1 - k) & 7; ref = m->ph[i]; if (now - m->pt[i] >= back) break; }
    if (ref >= 0) lift = f_clamp(0.2f + 1.5f * ref, 0.0f, 1.0f);
  }
  int xzh = xz_of[ch] >= 0 && xz_note[ch] == note;
  tm[TM_LIFT] = lift; tm[TM_PRESS] = 0;
  if (xzh) xz_lift(ch);
  if (sfx_fx(sfx_note[ch][note])) {
    fx_hold(FS_SURF, sfx_note[ch][note] - 1, 0);
    if (!fx_src[FS_SURF]) fp_fx_live = -1.0f;
  } else if (sfx_note[ch][note] >= SFX_LOOP && sfx_note[ch][note] < SFX_LOOP + 25) {
    loops_touch(ch, note, 0);
  }
  sfx_note[ch][note] = 0;
  if (ch == xp_ch && m->nheld <= 1) { fp_send_audio(C_GLOBAL, xp_part, 3, 0, 0, 0); xp_ch = -1; fpp_st.shaping = 0; }
  ct_let_go(ct_find(SRC_MPE, ch, note), lift);
  if (fdown_set(ch, note, 0)) { if (m->nheld > 0) m->nheld--; if (fingers > 0) fingers--; }   /* (a note-off with no finger: none) */
  if (!m->nheld) { m->fb = m->fp = m->fs = 0; m->bend = 0; m->press = 0; m->pn = 0; }   /* what the channel said belongs to that finger only */
}
static void surf_expr(int ch, int k, float v)        /* k: 0 glide (semitones), 1 press 0..1, 2 slide -1..1 */
{
  if (MC[ch].nheld > 0) fpp_st.tm[k == 0 ? TM_GLIDE : k == 1 ? TM_PRESS : TM_SLIDE] = v;
  if (mode_now == FPM_SHAPEFX || (fx_layer && sfx_held(ch))) { if (k == 1 && fx_src[FS_SURF]) fp_fx_live = fx_live_of(v); return; }
  if (xz_of[ch] >= 0) { xz_move(ch); return; }
  if (mode_now == FPM_SHAPE) { if (ch == xp_ch) fp_send_audio(C_GLOBAL, xp_part, k, 0, v, 0); return; }
  for (int s = 0; s < FP_TOUCH; s++) if (CT[s].on && !CT[s].sus && CT[s].src == SRC_MPE && CT[s].ch == ch) tn_expr(s, k, v);
}

/* nothing may hang when the way to play changes, a controller says "all notes off" or the pad goes away */
static void surface_reset(void)
{
  for (int c = 0; c < 16; c++) if (xz_of[c] >= 0) xz_lift(c);   /* (a latched zone stays) */
  loops_reset();
  for (int c = 0; c < 16; c++) { MC[c].nheld = 0; MC[c].pn = 0; MC[c].fb = MC[c].fp = MC[c].fs = 0; for (int n = 0; n < 128; n++) sfx_note[c][n] = 0; for (int n = 0; n < 16; n++) fdown[c][n] = 0; }
  fingers = 0; fx_src[FS_SURF] = 0; fp_fx_live = -1.0f;
  fx_publish();                                      /* (1.6: an effect a square held is off with the pad, not at the next effect) */
  if (xp_ch >= 0) { fp_send_audio(C_GLOBAL, xp_part, 3, 0, 0, 0); xp_ch = -1; }
  fpp_st.shaping = 0;
}
static void release_all(int hard)
{
  fp_send_audio(C_PANIC, hard, 0, 0, 0, 0);
  for (int i = 0; i < FP_TOUCH; i++) CT[i].on = CT[i].sus = CT[i].quiet = 0;
  mods_reset();
  sustain = 0;
  for (int k = 0; k < FPP_KEYS; k++) key_job[k] = 0;
  for (int t = 0; t < FP_PARTS; t++) hold_part[t].down = 0;
  xp_ch = -1;
  surface_reset();
  fx_src[FS_KEYS] = 0;
  if (hard) { fx_latch = 0; xz_unlatch(~0u); }
  fx_publish();
}
static void link_lost(void)
{
  for (int i = 0; i < FP_TOUCH; i++)                 /* (a chord's and the arp's notes: through their touches) */
    if (CT[i].on && (CT[i].src == SRC_KEYB || CT[i].src == SRC_MPE || CT[i].src == SRC_PHRASE)) ct_off(i, 0.5f);
  for (int t = 0; t < FP_PARTS; t++) fp_send_audio(C_GLOBAL, t, 3, 0, 0, 0);
  surface_reset();
  fx_publish();
}

/* ---- MIDI ---------------------------------------------------------------------------------------------------------- */
static int from_pad;                                 /* (fpp_midi_pad: this message came from the linked pad) */
static int is_surface(int ch) { int m = fpp_set.mpe; return from_pad || m == 1 ? 1 : m == 2 ? 0 : ch >= 1; }
/* Everything the linked pad sends is a finger, whatever its channel: a Lightpad left in single-channel mode by another
   app sends every finger on channel 1, and that must still glide, press and slide (its glide, press and slide then
   move every note it holds). FINGERPAINT asks it for MPE anyway (fpm_pad.c). */
void fpp_midi_pad(int status, int d1, int d2) { from_pad = 1; fpp_midi(status, d1, d2); from_pad = 0; }
/* (1.7.1) A note ends the way it began. A finger that was down on a pad in single-channel mode while the link was still
   asking the pad who it is began as a keyboard's note; its end came as a finger's, found no finger, and the note hung */
static int note_surf(int ch, int note, int down)
{
  int surf = is_surface(ch), finger = fdown[ch][note >> 3] >> (note & 7) & 1;
  if (down || finger == surf) return surf;
  return finger ? 1 : ct_find(SRC_KEYB, ch, note) < 0;
}
void fpp_midi(int status, int d1, int d2)
{
  int st = status & 0xF0, ch = status & 15;
  if (st < 0x80 || st == 0xF0) return;
  d1 &= 127; d2 &= 127;
  mchan *m = &MC[ch];
  fpp_st.midi_n = fpp_st.midi_n + 1u;
  if (is_surface(ch)) fpp_st.surf_n = fpp_st.surf_n + 1u;
  if (st == 0x90 || st == 0x80) {
    int down = st == 0x90 && d2 > 0;
    float vel = (float)d2 * (1.0f / 127.0f);
    if (note_surf(ch, d1, down)) surf_note(ch, d1, down, down ? vel : st == 0x80 ? vel : 0.0f);
    else keyb_note(ch, d1, down, vel);
    fpp_st.fingers = fingers;
    return;
  }
  if (st == 0xB0) {
    /* 123 ALL NOTES OFF (a DAW sends it on every channel when it stops) lets the held notes go and nothing else: the
       painted fields and the latched effects are the player's. 120 ALL SOUND OFF silences those too */
    if (d1 == 120 || d1 == 123) { release_all(d1 == 120); fpp_st.fingers = 0; return; }
    if (d1 == 101) { m->rpn_m = (uint8_t)d2; return; }
    if (d1 == 100) { m->rpn_l = (uint8_t)d2; return; }
    if (d1 == 6 && m->rpn_m == 0 && m->rpn_l == 0) {     /* the pad says how far its glide reaches (on its fingers' channels) */
      if (ch >= 1 && d2 >= 1 && d2 <= 96) bend_learned = (float)d2;
      return;
    }
  }
  if (!is_surface(ch)) {                             /* a keyboard's wheels: for every note the keys play */
    int kp = fpp_keys_part();
    if (st == 0xE0) fp_send_audio(C_GLOBAL, kp, 0, 0, (float)((d1 | (d2 << 7)) - 8192) * (2.0f / 8192.0f), 0);
    else if (st == 0xB0 && d1 == 1) fp_send_audio(C_GLOBAL, kp, 2, 0, (float)d2 * (1.0f / 127.0f), 0);
    else if (st == 0xD0) fp_send_audio(C_GLOBAL, kp, 1, 0, 0.72f + 0.28f * (float)d1 * (1.0f / 127.0f), 0);
    return;
  }
  if (st == 0xE0) { m->braw = (float)((d1 | (d2 << 7)) - 8192) * (1.0f / 8192.0f); m->bend = m->braw * bend_range(); m->fb = 1; surf_expr(ch, 0, m->bend); }
  else if (st == 0xD0) { m->press = (float)d1 * (1.0f / 127.0f); m->fp = 1; m->ph[m->pn & 7] = m->press; m->pt[m->pn & 7] = now; m->pn++; surf_expr(ch, 1, m->press); }
  else if (st == 0xA0) { int s = ct_find(SRC_MPE, ch, d1); if (s >= 0) tn_expr(s, 1, (float)d2 * (1.0f / 127.0f)); }
  else if (st == 0xB0 && d1 == 74) {
    m->cc74 = d2; m->fs = 1;
    if (m->nheld > 0 && m->origin < 0) m->origin = d2;
    surf_expr(ch, 2, slide_of(m));
  }
}

/* ================================================================ the pad's grid =================================== */
/* A grid like the pad's own. 5 x 5: from the key's C3 up, five pads a row; IN KEY every pad is the next note of the
   scale (with a five-note scale a row is an octave), ALL NOTES every pad is the next semitone, as the pad comes. 4 x 4,
   2 x 2, 1 x 1: the pad's small grids, every note from C2 (36) – sixteen drum pads, four big ones, one. A kit starts at
   its first drum in the bottom left corner. */
int fpp_grid_n(void) { static const int G[LY_N] = { 5, 5, 4, 2, 1 }; return G[layout()]; }
static int sc_id(void) { int sc = fpp_set.scale; return sc < 0 || sc >= FPP_SCALES ? FPP_SCALES - 1 : sc; }
static int lay_scale(void) { return layout() == LY_KEY ? sc_id() : FPP_SCALES - 1; }   /* the scale the pads are laid out in */
static int big_base(void) { return 48 + 12 * fpp_set.grid_oct + fpp_set.key; }
static int key_base(void) { return fpp_grid_n() < 5 ? 36 : big_base(); }
static float deg_to_pitch(float d)                   /* a place on the grid, in pads from the bottom left one -> a pitch */
{
  int sc = lay_scale(), N = SC_N[sc], D = (int)d;
  if ((float)D > d) D--;
  float fr = d - (float)D;
  int o = D / N, i = D % N; if (i < 0) { i += N; o--; }
  int a = SC_IV[sc][i], b = i + 1 < N ? SC_IV[sc][i + 1] : 12;
  return (float)(key_base() + 12 * o + a) + fr * (float)(b - a);
}
static float pitch_to_deg(float p)
{
  int sc = lay_scale(), N = SC_N[sc];
  float r = p - (float)key_base();
  int o = (int)(r * (1.0f / 12.0f)); if ((float)o * 12.0f > r) o--;
  r -= 12.0f * (float)o;
  int i = N - 1; while (i > 0 && (float)SC_IV[sc][i] > r) i--;
  int a = SC_IV[sc][i], b = i + 1 < N ? SC_IV[sc][i + 1] : 12;
  return (float)(o * N + i) + (r - (float)a) / (float)(b - a);
}
static int mod12(int r)                              /* r within an octave, for r > -240 (through a float: no integer divide) */
{
  int o = (int)((float)(r + 240) * (1.0f / 12.0f) + 0.01f) - 20;
  return r - 12 * o;
}
int fpp_in_scale(int note)
{
  int sc = sc_id(), r = mod12(note - fpp_set.key);
  for (int i = 0; i < SC_N[sc]; i++) if (SC_IV[sc][i] == r) return 1;
  return 0;
}
int fpp_is_root(int note) { return mod12(note - fpp_set.key) == 0; }
int fpp_grid_note(int part, int col, int row)
{
  int g = fpp_grid_n();
  int n = is_drums(part) ? 36 + col + row * g : (int)(deg_to_pitch((float)(col + row * g)) + 0.5f);
  return n < 0 ? 0 : n > 127 ? 127 : n;
}
void fpp_note_pos(int part, int note, float pitch, float *u, float *v)   /* where a sounding note sits on the grid, and where its glide took it */
{
  int g = fpp_grid_n();
  if (is_drums(part)) {
    int rel = note - 36, n = g * g < 16 ? g * g : 16;
    if (rel < 0 || rel >= g * g) rel = (rel % n + n) % n;
    *u = (float)(rel % g) + 0.5f + pitch - (float)note; *v = (float)(rel / g) + 0.5f;
    return;
  }
  float oct = 12.0f * (float)fp_prm.part[part & 3].oct + (float)fp_sound_oct(sound_of(part));
  float dn = pitch_to_deg((float)note - oct), dp = pitch_to_deg(pitch - oct);
  int N = SC_N[lay_scale()], D = (int)(dn + 0.5f); if ((float)D > dn + 0.5f) D--;
  float x = dp - (float)D;
  while (D < 0) D += N;
  while (D >= g * g) D -= N;
  if (D < 0) D = 0;
  *u = (float)(D % g) + 0.5f + x; *v = (float)(D / g) + 0.5f;
}
static int surf_pad(int note)                        /* which of the pad's squares plays this note (0 = the bottom left one) */
{
  float d = pitch_to_deg((float)note);
  int i = (int)(d + (d < 0 ? -0.5f : 0.5f)), g = fpp_grid_n();
  if (i < 0 || i >= g * g) i = ((note - 36) % 16 + 16) % 16;
  return i;
}
/* The picture follows the pad. A note that the grid cannot play changes it at once: the small grids are notes from 36,
   the big one starts at 48, and a note outside the scale says the pad shows every note. The pad also says where the
   finger landed: its slide controller comes just before the note and is the height on the whole pad (127 at the top
   edge). A row and a note together tell the layouts apart: two touches in a row that do not fit the picture and agree
   on another layout, and the picture changes. A grid set by hand (SETUP) stays as it is. */
static int key_index(int note)                       /* the 5 x 5 IN KEY: the pad that plays this note, or -1 */
{
  int sc = sc_id(), N = SC_N[sc], r = note - big_base();
  int o = (int)((float)(r + 240) * (1.0f / 12.0f) + 0.01f) - 20;       /* the octave, rounded down (no integer divide in the audio interrupt) */
  r -= 12 * o;
  for (int i = 0; i < N; i++) if (SC_IV[sc][i] == r) return o * N + i;
  return -1;
}
/* can layout k play this note (1), and did the finger land in that pad's row (3)? cc < 0: where it landed is not known */
static int lay_fit(int k, int note, int cc)
{
  static const int G[LY_N] = { 5, 5, 4, 2, 1 };
  int g = G[k], idx = k == LY_KEY ? key_index(note) : k == LY_ALL ? note - big_base() : note - 36;
  if (idx < 0 || idx >= g * g) return 0;
  if (cc < 0) return 3;
  float r = (float)cc * (1.0f / 127.0f) * (float)g - (float)(idx / g);
  return r > -0.12f && r < 1.12f ? 3 : 1;
}
static void grid_follow(int note, int cc)            /* cc: the slide value the touch began with, or -1 */
{
  static int n_miss, mask, osc, was = -1, flipped; static uint32_t flip_t;
  if (fpp_set.grid != FPG_FOLLOW || follow_off || fpp_set.pad_link) return;
  if (cc == 0 || cc == 64) cc = -1;                  /* (a slide that starts there on every touch says nothing) */
  int cur = lay_now, lay = lay5, to = -1;
  int ord[LY_N] = { cur < LY_4 ? !cur : LY_4, cur < LY_4 ? LY_4 : cur == LY_2 ? LY_4 : LY_2, cur < LY_4 ? LY_2 : cur == LY_1 ? LY_4 : LY_1, cur < LY_4 ? LY_1 : lay, cur < LY_4 ? cur : !lay };
  int fit[LY_N], fc = lay_fit(cur, note, cc);
  for (int k = 0; k < LY_N; k++) fit[k] = lay_fit(k, note, cc);
  if (!fc) {                                         /* not a note of this grid: the best of the others, now */
    for (int i = 0; i < LY_N && to < 0; i++) if (ord[i] != cur && fit[ord[i]] == 3) to = ord[i];
    for (int i = 0; i < LY_N && to < 0; i++) if (ord[i] != cur && fit[ord[i]]) to = ord[i];
    if (to < 0 && note > 51 && cur >= LY_4) to = lay;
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
  osc = to == was && flipped && now - flip_t < (uint32_t)(int32_t)(SR * 5.0f) ? osc + 1 : 0;      /* back and forth: a pad laid out some other way */
  was = cur; flip_t = now; flipped = 1;
  if (osc >= 2) { follow_off = 1; lay_now = lay5; fpp_st.layout = layout(); say(SAY_GRID_SET, 0); return; }
  lay_now = to; if (to < LY_4) lay5 = to;
  fpp_st.layout = layout();
  say(SAY_GRID, to);
}

/* ================================================================ Smart Chords and the arp (1.6) ================== */
#include "fpm_mods.h"

/* ================================================================ the block ========================================= */
static int rec_part, rec_skip;
static void button(int b, int down)
{
  switch (b) {
  case PB_FX:
    if (down) { fxbtn = 1; fx_used = 0; fx_t0 = now; }
    else {
      fxbtn = 0;
      if (!fx_used && now - fx_t0 < (uint32_t)(int32_t)(SR * 0.5f) && (fx_latch || xz_latch)) { fx_latch = 0; xz_unlatch(~0u); fx_publish(); say(SAY_FX_OFF, 0); }   /* FX alone: the latched effects go (the FX PAD's too) */
    }
    fpp_st.fx_shift = fxbtn;
    break;
  case PB_PART1: case PB_PART2: case PB_PART3: case PB_PART4:
    if (!down) break;
    if (fxbtn) { fx_used = 1; mute_toggle(b - PB_PART1); } else select_part(b - PB_PART1);
    break;
  case PB_REC:
    if (down && fxbtn) { fx_used = 1; rec_skip = 1; part_clear(sel); break; }
    if (!down && rec_skip) { rec_skip = 0; break; }
    if (down) rec_part = sel;
    part_button(rec_part, down);
    break;
  case PB_PLAY:
    if (!down) break;
    if (fxbtn) {
      fx_used = 1;
      if (clear_all_arm) { fp_send_audio(C_CLEAR_ALL, 0, 0, 0, 0, 0); say(SAY_ALL_CLEARED, 0); clear_all_arm = 0; }
      else { clear_all_arm = 1; clear_all_t = now; say(SAY_CLEAR_ALL_ASK, 0); }
      break;
    }
    play_stop();
    break;
  case PB_REDO:
    if (!down) break;
    if (fxbtn) { fx_used = 1; fill_go(); } else part_redo(sel);   /* (1.7: FX + SEQ, a fill) */
    break;
  default: break;
  }
}

void fpp_init(float sr)
{
  SR = sr > 8000.0f ? sr : 44100.0f;
  fp_fx_live = -1.0f; fp_fx_mask = 0; fp_fx_touch = 0; fx_new = -1; fpp_st.fx_edit = -1; select_part(0);
  for (int c = 0; c < 16; c++) xz_of[c] = -1;
  for (int z = 0; z < FP_XY; z++) xz_own[z] = -1;
  fpp_st.layout = lay_now; fpp_st.bend_st = (int32_t)bend_learned;
  mode_now = fpp_set.mode; grid_prev = fpp_set.grid; mpe_prev = fpp_set.mpe;
  mods_reset();                                      /* (no chord before the first: it sounds as played) */
  for (int t = 0; t < FP_PARTS; t++) { ch_prev_n[t] = 0; AT[t].was_on = arp_wanted(t); }
  fpp_st.ch_root = -1;
}

void fpp_block(int frames)
{
  blk_t0 = now;
  now += (uint32_t)frames;
  fpp_st.sel = sel; fpp_st.fx_layer = fx_layer;
  int m = fpp_set.mode;
  if (m < 0 || m >= FPM_MODES) m = FPM_DUO;
  if (m != mode_now) { release_all(0); mode_now = m; fpp_st.fingers = 0; }
  if (fpp_set.grid != grid_prev) { grid_prev = fpp_set.grid; follow_off = 0; }   /* set to FOLLOW again: it follows again */
  /* MPE changed (SETUP) while a note is held: its note-off would go the other way (pad <-> keyboard) and miss it, and
     the note would hang. What the pad and a keyboard hold is let go now, as when the link is lost */
  if (fpp_set.mpe != mpe_prev) { mpe_prev = fpp_set.mpe; link_lost(); fpp_st.fingers = 0; }
  fpp_st.layout = layout();
  fpp_st.bend_st = (int32_t)bend_range();
  uint32_t w = pqw;
  for (uint32_t k = pqr; k != w; k++) {
    uint32_t e = pq[k % PQN];
    int ev = (int)(e & 255u), a = (int)((e >> 8) & 255u), b = (int)((e >> 16) & 255u);
    if (ev == PE_KEY) key_event(a, b);
    else if (ev == PE_KPRESS) key_press(a, b);
    else if (ev == PE_BTN) button(a, b);
    else if (ev == PE_SELECT) select_part(a);
    else if (ev == PE_LINK_LOST) { link_lost(); fpp_st.fingers = 0; }
    else if (ev == PE_FX_USED) fx_used = 1;
    else if (ev == PE_SECTION) { fx_used = 1; section_go(a); }   /* 1.6: FX + PRESETS */
    else if (ev == PE_FILL) fill_go();                 /* 1.7 (the bench) */
    else if (ev == PE_FX_LOCK && a < FP_FX) {          /* 1.6, KNOB 4 while an effect is held: it stays on, or lets go */
      uint32_t was = fx_latch;
      if (b) fx_latch |= 1u << a; else fx_latch &= ~(1u << a);
      fx_used = 1; fx_layer_used |= fx_layer; fx_was_up[a] = 0;
      if (fx_latch != was) { fx_publish(); say(b ? SAY_LATCHED : SAY_LATCH_OFF, a); }
    }
    else if (ev == PE_SIDE) {                          /* (ROLI's own program: a press, the next part; twice: app.c) */
      fpp_st.side_from = sel; select_part((sel + 1) & (FP_PARTS - 1)); say(SAY_SIDE, sel);
      fpp_st.side_taps = fpp_st.side_taps + 1u;
    }
    else if (ev == PE_SIDE_HOLD && a) { if (!fx_layer) { fx_layer = 1; fx_layer_used = 0; } }   /* (notes held ring on) */
    else if (ev == PE_SIDE_HOLD && fx_layer) {
      fx_layer = 0;
      if (mode_now != FPM_SHAPEFX) {                     /* the effects the squares held let go */
        for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++)
          if (sfx_fx(sfx_note[c][n])) { fx_hold(FS_SURF, sfx_note[c][n] - 1, 0); sfx_note[c][n] = 0; }
        if (!fx_src[FS_SURF]) fp_fx_live = -1.0f;
      }
      if (b < FPP_SIDE_TAP && !fx_layer_used) {      /* a quick press: the next part (a second one right after: app.c) */
        fpp_st.side_from = sel; select_part((sel + 1) & (FP_PARTS - 1)); say(SAY_SIDE, sel);
        fpp_st.side_taps = fpp_st.side_taps + 1u;
      }
    }
    else if (ev == PE_SUSTAIN) { sustain_set(a); say(SAY_SUSTAIN, a); }
  }
  pqr = w;
  hold_tick();
  phrase_block(frames);
}
