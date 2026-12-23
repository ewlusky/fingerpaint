/* FINGERPAINT for the FM-1 – Smart Chords and the arp (1.6, see fpm_play.h): ROLI Studio's two note modules, between a
 * touch and the sound engine, as AFTERGLOW plays them (its app/ag_mods.h, made over for FINGERPAINT's touches). Included
 * once, by fpm_play.c, after the touches, the grid and the phrase, whose helpers it uses.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * A touch (a finger, a key, a keyboard's note) is a slot of CT[], and the slot is its name to the engine. Through the
 * modules a touch is one of three: direct (it plays in its own slot, as before 1.6), a chord (the touch is quiet: each
 * of its notes plays in a slot of its own, SRC_TONE, strummed or all at once) or the arp's (the touch is quiet: its
 * notes are held for the part's arp, whose three layers play in slots of their own, SRC_ARPN). PLAY's phrase always
 * plays direct. A loop records what sounds, the chords' notes and the arp's; FIELD paints a chord's notes, and each
 * note the arp holds once, the first time it plays it.
 *
 * Smart Chords: SMART gives every note of the key the key's own chord, stacked in thirds from the scale (a note outside
 * the key: a dominant; CHROMATIC: a major shape); the other kinds give every note the same shape. A pentatonic key takes
 * its chords from the scale it comes from (PENTA MAJ: MAJOR; PENTA MIN and BLUES: MINOR). SIZE: a fifth, a triad .. an
 * eleventh, or DYNAMIC (a triad struck soft, a seventh, a ninth struck hard). VOICING: SMOOTH puts each chord in the
 * inversion nearest the one before it; BASS adds its root an octave under it. A kit plays no chords, a sound of one
 * voice its root alone.
 *
 * The arp: three layers, each a Euclidean rhythm (steps, hits, an offset that turns the pattern later, a step's length)
 * that plays the held notes in a pattern of its own; the second layer an octave down, the third an octave up (a kit:
 * where it is); each note held up to its layer's next hit, 99 % of the way (tied). The ten presets are Studio's own,
 * from its Presets folder. Three of them prove how the offset turns: "2 Part 16ths", "2 Part Linear" and "3 Part
 * Linear" have layers whose hits add up to every step, and they fill the steps exactly once when step i is a hit of
 * E(k, n) turned by o where ((i - o) * k) mod n < k.
 *
 * Its time is the engine's beat clock (fpm_engine.h fp_beat_*), 96 ticks a beat: while loops, a field or a take play,
 * the arp plays on their beat; with nothing else in time its first note begins the clock's bar (C_PHASE), so it starts
 * at the touch. Its own clock runs on from block to block and keeps the beat clock's place in the bar (a first loop
 * that begins on the bar the arp plays in does not move it). Its steps fall inside the block, on the engine's 32-frame
 * steps (FP_AT). SUSTAIN (ARP held) latches what the arp holds: a lifted finger's notes play on, and a new touch once
 * every finger is up takes their place; letting SUSTAIN go drops them.
 *
 * While an arp plays (fp_lock) a first loop is whole bars: REC waits for the next bar line (a press up to a 32nd note
 * after one counts for that bar, and the engine dates the loop's top back to it) and the take closes on 1, 2, 4 or 8
 * bars. The arp's notes go to the engine marked ON_CLOCK: a layer lays them where they fell (a finger's notes go in
 * earlier by the ear's lag, these are not late) and once (held round again, the same note at the same place is not
 * laid twice; nor are a first loop's top notes, when it closes after its last bar line). No `double`, no maths
 * library: everything here runs in the audio interrupt but fpp_chord_name (the screen's). */

/* ================================================================ names ========================================= */
const char *const FPC_TYPE_NAME[FPC_TYPES] = { "SMART", "MAJOR", "MINOR", "DIM", "HALF DIM", "AUG", "SUS2", "SUS4" };
const char *const FPC_SIZE_NAME[FPC_SIZES] = { "FIFTH", "TRIAD", "SEVENTH", "NINTH", "ELEVENTH", "DYNAMIC" };
const char *const FPA_PAT_NAME[FPA_PATS] = { "PRESET", "UP", "DOWN", "UP DOWN", "DOWN UP", "UP UP DOWN", "DOWN DOWN UP",
                                            "AS PLAYED", "RANDOM", "PERMUTE" };
const char *const FPA_PRESET_NAME[FPA_PRESETS] = { "BASIC 16THS", "BASIC TRIPLETS", "2 PART 16THS", "2 PART DOTTED",
  "2 PART LINEAR", "2 PART DESCENDING", "3 PART LINEAR", "MY TRIPLETS", "TRIPLET MARCH", "WONKY RHYTHM" };

/* ================================================================ Studio's presets ============================== */
/* A layer: steps, hits, offset, a step in 96ths of a beat (Studio's timePreset: 7 = a dotted eighth, 72; 8 = an eighth,
   48; 9 = an eighth triplet, 32; 11 = a sixteenth, 24; 12 = a sixteenth triplet, 16), the pattern (Studio's
   patternType + 1). Every layer of every preset: note length 0.99, tied, one octave; the second -12, the third +12. */
typedef struct { uint8_t n, k, off, len, pat; } alayer;
static const alayer APRE[FPA_PRESETS][FPA_LAYERS] = {
  { { 16, 16, 0, 24, FPA_UPDOWN }, { 16, 0, 0, 24, FPA_UPDOWN }, { 16, 0, 0, 24, FPA_UPDOWN } },           /* Basic 16ths */
  { { 24, 24, 0, 32, FPA_UPDOWN }, { 16, 0, 0, 24, FPA_UPDOWN }, { 16, 0, 0, 24, FPA_UPDOWN } },           /* Basic Triplets */
  { { 16, 12, 3, 24, FPA_DOWNUP }, { 16, 4, 0, 24, FPA_UPDOWN }, { 16, 0, 0, 24, FPA_UPDOWN } },           /* 2 Part 16ths */
  { { 16, 16, 0, 72, FPA_UPDOWN }, { 16, 16, 0, 48, FPA_UPDOWN }, { 16, 0, 0, 24, FPA_UPDOWN } },          /* 2 Part Dotted */
  { { 16, 11, 0, 24, FPA_UPDOWN }, { 16, 5, 13, 24, FPA_UPDOWN }, { 16, 0, 8, 24, FPA_UPDOWN } },          /* 2 Part Linear */
  { { 16, 12, 2, 24, FPA_DOWNUP }, { 16, 12, 3, 24, FPA_DOWNUP }, { 16, 0, 2, 24, FPA_DOWNUP } },          /* 2 Part Descending */
  { { 16, 10, 5, 24, FPA_UPDOWN }, { 16, 3, 0, 24, FPA_UPDOWN }, { 16, 3, 8, 24, FPA_UPDOWN } },           /* 3 Part Linear */
  { { 24, 24, 0, 32, FPA_DOWNUP }, { 24, 4, 0, 32, FPA_UPDOWN }, { 24, 6, 1, 16, FPA_PERMUTE } },          /* My Triplets */
  { { 24, 20, 5, 32, FPA_DOWNDOWNUP }, { 24, 4, 0, 16, FPA_UPUPDOWN }, { 24, 0, 8, 32, FPA_DOWNUP } },     /* Triplet March */
  { { 16, 11, 0, 24, FPA_DOWNUP }, { 16, 8, 0, 72, FPA_DOWNUP }, { 24, 8, 2, 32, FPA_DOWN } } };           /* Wonky Rhythm */
static const int8_t ALAYER_TR[FPA_LAYERS] = { 0, -12, 12 };
#define AR_PPQ 96
#define AR_BAR (4 * AR_PPQ)
#define AR_WRAP 147456                                 /* (the arp's clock goes round here: 64 times 2304 ticks, a whole
                                                          number of every layer's whole pattern, so no step moves) */
#define AR_LATE 12                                     /* ticks: a REC this far after a bar line counts for that bar */

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static const fpp_mods_t *mods_of(int t) { return &fpp_set.md[t & 3]; }

/* E(k, n) turned o steps later: bit i set when ((i - o) * k) mod n < k (an accumulator: no divide) */
static uint32_t eu_bits(int n, int k, int o)
{
  if (n < 1 || k <= 0) return 0;
  if (n > 32) n = 32;
  if (k >= n) return n >= 32 ? 0xFFFFFFFFu : (1u << n) - 1u;
  int j = -o; while (j < 0) j += n; while (j >= n) j -= n;
  int acc = 0; for (int i = 0; i < j; i++) { acc += k; if (acc >= n) acc -= n; }
  uint32_t b = 0;
  for (int i = 0; i < n; i++) { if (acc < k) b |= 1u << i; acc += k; if (acc >= n) acc -= n; }
  return b;
}
/* DENSITY: 50 = the preset's hits; under it fewer (the first layer keeps one), over it more, up to every step */
static int arp_hits(int k, int n, int layer, int d)
{
  int h;
  if (d < 50) { h = (int)((float)k * (float)d * 0.02f + 0.5f); if (layer == 0 && k > 0 && h < 1) h = 1; }
  else h = (int)((float)k + (float)(n - k) * (float)(d - 50) * 0.02f + 0.5f);
  return clampi(h, 0, n);
}
static int arp_preset(int t) { return clampi(mods_of(t)->arp - 1, 0, FPA_PRESETS - 1); }
static int arp_wanted(int t) { return mods_of(t)->arp > 0; }
static void arp_layer(int t, int l, int *steps, uint32_t *hits, int *tr, int *len)
{
  const alayer *L = &APRE[arp_preset(t)][clampi(l, 0, FPA_LAYERS - 1)];
  int k = arp_hits(L->k, L->n, l, clampi(mods_of(t)->density, 0, 100));
  *steps = L->n; *hits = eu_bits(L->n, k, L->off); *tr = is_drums(t) ? 0 : ALAYER_TR[l]; *len = L->len;
}
static int arp_pattern(int t, int l)
{
  int pat = mods_of(t)->pattern;
  return pat <= FPA_PRESET || pat >= FPA_PATS ? APRE[arp_preset(t)][clampi(l, 0, FPA_LAYERS - 1)].pat : pat;
}

/* ================================================================ chords ======================================== */
/* a shape's six notes from its root: root, third, fifth, seventh, ninth, eleventh (SMART's row: a note outside the key) */
static const int8_t SHAPE[FPC_TYPES][6] = {
  { 0, 4, 7, 10, 14, 17 },                           /* a dominant */
  { 0, 4, 7, 11, 14, 18 },                           /* MAJOR: maj7, maj9, #11 */
  { 0, 3, 7, 10, 14, 17 },                           /* MINOR */
  { 0, 3, 6, 9, 14, 17 },                            /* DIM: dim7 */
  { 0, 3, 6, 10, 14, 17 },                           /* HALF DIM: m7b5 */
  { 0, 4, 8, 10, 14, 18 },                           /* AUG */
  { 0, 2, 7, 10, 14, 21 },                           /* SUS2 (its ninth: the second again, an octave up) */
  { 0, 5, 7, 10, 14, 21 } };                         /* SUS4 */
#define CH_MAX 7                                     /* a chord's notes, its bass with them */
static int chord_scale(void)                         /* the 7-note scale a key's chords come from (9: none, CHROMATIC) */
{
  int sc = sc_id();
  return sc == 6 ? 0 : sc == 7 || sc == 8 ? 1 : sc;
}
static int scale_deg(int cs, int pc)                 /* pc's degree in the 7-note scale cs, or -1 */
{
  for (int i = 0; i < 7; i++) if (SC_IV[cs][i] == pc) return i;
  return -1;
}
static int stack_iv(int cs, int i, int k)            /* tone k (0 root, 1 third ..) of the chord on degree i, from its root */
{
  int idx = i + 2 * k, o = 0;
  while (idx >= 7) { idx -= 7; o += 12; }
  return SC_IV[cs][idx] + o - SC_IV[cs][i];
}
static int size_tones(int cx, int *tone)             /* the tones a size takes -> how many */
{
  if (cx == FPC_FIFTH) { tone[0] = 0; tone[1] = 2; return 2; }
  int n = clampi(cx, FPC_TRIAD, FPC_ELEVENTH) + 2;
  for (int k = 0; k < n; k++) tone[k] = k;
  return n;
}
/* the chord a note gets on part t: its intervals from the note (ascending) -> how many */
static int chord_ivs(int t, int note, int cx, int *iv)
{
  int type = clampi(mods_of(t)->chord - 1, 0, FPC_TYPES - 1), tone[6], n = size_tones(cx, tone), cs = chord_scale(), i = -1;
  if (type == FPC_SMART && cs < FPP_SCALES - 1) i = scale_deg(cs, mod12(note - fpp_set.key));
  for (int k = 0; k < n; k++)
    iv[k] = i >= 0 ? stack_iv(cs, i, tone[k]) : SHAPE[type == FPC_SMART && cs >= FPP_SCALES - 1 ? FPC_MAJOR : type][tone[k]];
  return n;
}
static uint32_t ivs_pack(const int *iv, int n) { uint32_t p = 0; for (int k = 0; k < n && k < 6; k++) p |= (uint32_t)(iv[k] & 31) << (5 * k); return p; }
static int ivs_get(uint32_t p, int k) { return (int)((p >> (5 * k)) & 31u); }
static void sort_i(int *v, int n) { for (int i = 1; i < n; i++) { int x = v[i], j = i - 1; while (j >= 0 && v[j] > x) { v[j + 1] = v[j]; j--; } v[j + 1] = x; } }
static float f_absf(float x) { return x < 0 ? -x : x; }
static int clamp_note(int n) { return n < 0 ? 0 : n > 127 ? 127 : n; }

/* SMOOTH: of the chord's inversions, an octave either way, the one nearest the chord before (every note to its nearest,
   both ways), kept within nine semitones of where the chord stands as played (its middle) */
static int ch_prev[FP_PARTS][6], ch_prev_n[FP_PARTS];
static void voice_lead(int t, int *v, int m)
{
  int np = ch_prev_n[t];
  if (np <= 0 || m <= 1) return;
  float c0 = 0; for (int j = 0; j < m; j++) c0 += (float)v[j];
  c0 *= 1.0f / (float)m;
  int best[6], have = 0; float bc = 1e9f;
  for (int inv = 0; inv < m; inv++)
    for (int o = -1; o <= 1; o++) {
      int cand[6]; float cc = 0, cost;
      for (int j = 0; j < m; j++) { int q = j + inv, w = q >= m ? q - m : q; cand[j] = v[w] + (q >= m ? 12 : 0) + 12 * o; cc += (float)cand[j]; }
      cc *= 1.0f / (float)m;
      if (cc - c0 > 9.0f || c0 - cc > 9.0f) continue;
      cost = 0.6f * f_absf(cc - c0);
      for (int j = 0; j < m; j++) { int d = 999; for (int k = 0; k < np; k++) { int e = cand[j] - ch_prev[t][k]; if (e < 0) e = -e; if (e < d) d = e; } cost += (float)d; }
      for (int k = 0; k < np; k++) { int d = 999; for (int j = 0; j < m; j++) { int e = cand[j] - ch_prev[t][k]; if (e < 0) e = -e; if (e < d) d = e; } cost += (float)d; }
      if (cost < bc) { bc = cost; for (int j = 0; j < m; j++) best[j] = cand[j]; have = 1; }
    }
  if (!have) return;
  for (int j = 0; j < m; j++) v[j] = best[j];
  sort_i(v, m);
}
/* the notes a touch of note on part t sounds as a chord -> how many (ascending, the bass first); its shape (intervals
   from the note) into iv, how many into *mo */
static int chord_build(int t, int note, float vel, int *out, int *iv, int *mo)
{
  const fpp_mods_t *c = mods_of(t);
  int cx = clampi(c->size, 0, FPC_SIZES - 1), v[6], n = 0, vc = c->voicing;
  if (cx == FPC_DYNAMIC) cx = vel < 0.4f ? FPC_TRIAD : vel < 0.75f ? FPC_SEVENTH : FPC_NINTH;
  int m = chord_ivs(t, note, cx, iv);
  for (int j = 0; j < m; j++) v[j] = note + iv[j];
  *mo = m;
  if (vc & FPC_AUTO) voice_lead(t, v, m);
  for (int j = 0; j < m; j++) ch_prev[t][j] = v[j];
  ch_prev_n[t] = m;
  if (vc & FPC_BASS) out[n++] = note - 12;
  for (int j = 0; j < m; j++) out[n++] = v[j];
  for (int j = 0; j < n; j++) out[j] = clamp_note(out[j]);
  sort_i(out, n);
  int k = 0;                                         /* (no note twice) */
  for (int j = 0; j < n; j++) if (!k || out[j] != out[k - 1]) out[k++] = out[j];
  return k;
}
static void chord_said(int t, int note, const int *iv, int m)   /* the chord heard, for the screen */
{
  fpp_st.ch_part = t; fpp_st.ch_root = note; fpp_st.ch_m = m; fpp_st.ch_ivs = ivs_pack(iv, m);
  fpp_st.ch_n = fpp_st.ch_n + 1u;
}

/* ---- for the screen (the main loop: it only reads) ---------------------------------------------------------------- */
static int key_flats(void)                           /* the key's chords are spelt with flats (C minor: Eb Ab Bb) */
{
  static const int8_t PARENT[FPP_SCALES] = { 0, 3, -2, -4, 5, 3, 0, 3, 3, 0 };   /* the major scale it comes from */
  int k = mod12(fpp_set.key), p = mod12(k + PARENT[sc_id()] + 12);
  if (k == 1 || k == 3 || k == 6 || k == 8 || k == 10) return 0;   /* (a key named with a sharp keeps its sharps) */
  return p == 5 || p == 10 || p == 3 || p == 8 || p == 1;
}
static void s_cat(char *o, int *at, int max, const char *s) { while (*s && *at < max - 1) o[(*at)++] = *s++; o[*at] = 0; }
void fpp_chord_name(int r, uint32_t ivs, int n, char *out)
{
  static const char *const FL[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
  int at = 0, third = n > 1 ? ivs_get(ivs, 1) : 0, fifth = n > 2 ? ivs_get(ivs, 2) : 0, sev = n > 3 ? ivs_get(ivs, 3) : 0;
  int nin = n > 4 ? ivs_get(ivs, 4) : 0, ele = n > 5 ? ivs_get(ivs, 5) : 0;
  const char *q = "";
  r = mod12(r);
  out[0] = 0;
  s_cat(out, &at, 16, key_flats() ? FL[r] : FPP_KEY_NAME[r]);
  if (n == 2) {                                      /* a fifth: two notes (its own name when it is not a plain fifth) */
    s_cat(out, &at, 16, third == 7 ? "5" : third == 6 ? "(b5)" : "(#5)");
    return;
  }
  if (n < 3) return;
  int maj = third == 4, min = third == 3, sus = third == 2 || third == 5;
  if (n == 3) {
    q = maj ? (fifth == 8 ? "aug" : fifth == 6 ? "(b5)" : "") : min ? (fifth == 6 ? "dim" : fifth == 8 ? "m(#5)" : "m")
      : third == 2 ? "sus2" : "sus4";
    s_cat(out, &at, 16, q);
    return;
  }
  /* a seventh and on: the highest plain tone of 7, 9, 11 (13: a sus chord's sixth tone) names it; an altered ninth
     or eleventh is added after it (C7b9, Fmaj9#11) */
  const char *top = "7", *e9 = "", *e11 = "";
  if (n >= 5) e9 = nin == 13 ? "b9" : nin == 15 ? "#9" : "";
  if (n == 5 && nin == 14) top = "9";
  if (n >= 6) {
    if (ele == 21) top = "13";
    else if (ele == 18) { top = nin == 14 ? "9" : "7"; e11 = "#11"; }
    else top = "11";
  }
  if (min && fifth == 6 && sev == 9) { s_cat(out, &at, 16, "dim"); s_cat(out, &at, 16, top); }
  else if (min && fifth == 6) { s_cat(out, &at, 16, "m"); s_cat(out, &at, 16, top); s_cat(out, &at, 16, "b5"); }
  else if (maj && fifth == 8) { s_cat(out, &at, 16, sev == 11 ? "maj" : "aug"); s_cat(out, &at, 16, top); if (sev == 11) s_cat(out, &at, 16, "#5"); }
  else if (maj && fifth == 6) { s_cat(out, &at, 16, sev == 11 ? "maj" : ""); s_cat(out, &at, 16, top); s_cat(out, &at, 16, "b5"); }
  else if (sus) { s_cat(out, &at, 16, top); s_cat(out, &at, 16, third == 2 ? "sus2" : "sus4"); }
  else if (min && sev == 11) { s_cat(out, &at, 16, "m(maj"); s_cat(out, &at, 16, top); s_cat(out, &at, 16, ")"); }
  else { s_cat(out, &at, 16, min ? "m" : sev == 11 ? "maj" : ""); s_cat(out, &at, 16, top); }
  s_cat(out, &at, 16, e9);
  s_cat(out, &at, 16, e11);
}

/* ================================================================ a touch through the modules ================== */
enum { MD_FREE, MD_DIRECT, MD_CHORD, MD_ARP };
typedef struct {
  uint8_t md, n, started, part, autop, paint;
  int16_t root;                                      /* the note the touch played */
  int8_t note[CH_MAX];                               /* a chord's notes (ascending) */
  uint8_t ts[CH_MAX];                                /* the slots they sound in, */
  uint32_t tage[CH_MAX];                             /*   and those slots' ages then (a slot taken since is not theirs) */
  uint32_t at[CH_MAX];                               /* a strum: the player's frame each note starts on */
  float vel, x[3];                                   /* how hard it struck; its glide, press and slide now */
  uint8_t hasx;                                      /* bit k: x[k] has been said */
} mtouch;
static mtouch MT[FP_TOUCH];
static int tone_ok(const mtouch *m, int j) { int s = m->ts[j]; return (m->started >> j & 1u) && CT[s].on && CT[s].src == SRC_TONE && CT[s].age == m->tage[j]; }
static void ex_all(int s, const mtouch *m, int sub)  /* a note just started takes on what its touch does now */
{
  for (int k = 0; k < 3; k++) if (m->hasx >> k & 1u) fp_send_audio(C_BEND + k, s, FP_AT(sub), 0, m->x[k], 0);
}

/* ---- the arp ------------------------------------------------------------------------------------------------------ */
#define AH_N 24                                      /* notes an arp holds */
#define AL_N (AH_N * 4)                              /* and with its octaves */
typedef struct { int8_t note; uint8_t s, up, painted; uint32_t ord; float vel; } aheld;   /* up: its touch let go (latched) */
typedef struct {
  aheld h[AH_N];
  int n, run, first, was_on;                         /* first: it began in this block (its first steps: fpp_mods) */
  int32_t kd[FPA_LAYERS];                            /* the layer's last step played, counted on the arp's clock */
  int wi[FPA_LAYERS], wdir[FPA_LAYERS], wo[FPA_LAYERS], wlast[FPA_LAYERS];   /* the patterns' walkers */
  uint8_t perm[FPA_LAYERS][AL_N]; int pn[FPA_LAYERS], pi[FPA_LAYERS];         /* PERMUTE's order this time round */
  int cur[FPA_LAYERS];                               /* the slot the layer's note sounds in (+1; 0: none), */
  uint32_t cur_age[FPA_LAYERS], off_at[FPA_LAYERS];  /*   its age then, the player's frame it ends on */
  int cur_src[FPA_LAYERS];                           /* the touch whose glide, press and slide it follows (-1: none) */
} atrack;
static atrack AT[FP_PARTS];
static uint32_t ah_ord, ar_rng = 0x2545F491u;
static float ar_T, ar_tpf;                           /* the arp's clock: ticks where this block begins; ticks a frame */
static int ar_live, ar_frames;                       /* it runs (an arp played in the block before); that block's frames */
static float ar_bp_last = -1.0f;                     /* (REC waiting for the bar: where the bar stood the block before) */
static uint32_t ar_rand(void) { uint32_t x = ar_rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; ar_rng = x; return x; }
static int ar_below(int n) { int r = (int)((float)(ar_rand() >> 8) * (1.0f / 16777216.0f) * (float)n); return r >= n ? n - 1 : r; }
static int arp_octaves(int t) { return is_drums(t) ? 1 : clampi(mods_of(t)->octaves, 1, 4); }
/* the notes it plays from, in order (by pitch, or as they came), each once, then again an octave up for each octave */
static int arp_list(int t, int played, int8_t *out, uint8_t *src)
{
  atrack *a = &AT[t];
  int idx[AH_N], n = 0, N = 0, oc = arp_octaves(t);
  for (int i = 0; i < a->n; i++) {
    int j = n;
    while (j > 0 && (played ? a->h[idx[j - 1]].ord > a->h[i].ord : a->h[idx[j - 1]].note > a->h[i].note)) { idx[j] = idx[j - 1]; j--; }
    idx[j] = i; n++;
  }
  int k = 0;                                         /* (a note held twice: once) */
  for (int i = 0; i < n; i++) {
    int dup = 0;
    for (int q = 0; q < k && !dup; q++) dup = a->h[idx[q]].note == a->h[idx[i]].note;
    if (!dup) idx[k++] = idx[i];
  }
  for (int o = 0; o < oc; o++)
    for (int i = 0; i < k && N < AL_N; i++) { out[N] = (int8_t)clamp_note(a->h[idx[i]].note + 12 * o); src[N] = (uint8_t)idx[i]; N++; }
  return N;
}
static void walk_reset(atrack *a)
{
  for (int l = 0; l < FPA_LAYERS; l++) { a->wi[l] = 0; a->wdir[l] = 1; a->wo[l] = 0; a->wlast[l] = -1; a->pn[l] = a->pi[l] = 0; }
}
/* the pattern's next place in a list of N (DOWN, DOWN UP and DOWN DOWN UP are UP, UP DOWN and UP UP DOWN mirrored) */
static int walk(atrack *a, int l, int pat, int N)
{
  int i = a->wi[l], r;
  if (N <= 1) { a->wi[l] = 1; a->wo[l] = 1; a->wdir[l] = 1; a->wlast[l] = 0; return 0; }   /* (one note: the walk goes on
                                                                                           from it when more come) */
  switch (pat) {
  case FPA_UPDOWN: case FPA_DOWNUP:                  /* 0 1 2 3 2 1 0 1 ..: the ends once */
    if (i >= N) { i = N - 1; a->wdir[l] = -1; }
    r = i;
    if (a->wdir[l] > 0) { if (i + 1 < N) i++; else { a->wdir[l] = -1; i--; } }
    else { if (i > 0) i--; else { a->wdir[l] = 1; i++; } }
    a->wi[l] = i;
    break;
  case FPA_UPUPDOWN: case FPA_DOWNDOWNUP:            /* two up, one back: 0 1 2 1 2 3 2 3 .., from the bottom again */
    if (i >= N) { i = 0; a->wo[l] = 0; }
    r = i;
    i += a->wo[l] == 2 ? -1 : 1;
    if (++a->wo[l] >= 3) a->wo[l] = 0;
    if (i >= N || i < 0) { i = 0; a->wo[l] = 0; }
    a->wi[l] = i;
    break;
  case FPA_RANDOM: {                                 /* any, but not the same twice running */
    int wl = a->wlast[l] < N ? a->wlast[l] : -1;
    r = ar_below(wl >= 0 ? N - 1 : N);
    if (wl >= 0 && r >= wl) r++;
    break;
  }
  case FPA_PERMUTE: {                                /* each once a time round, in an order of its own each time */
    if (a->pn[l] != N || a->pi[l] >= N) {
      uint8_t *p = a->perm[l];
      for (int q = 0; q < N; q++) p[q] = (uint8_t)q;
      for (int q = N - 1; q > 0; q--) { int w = ar_below(q + 1); uint8_t x = p[q]; p[q] = p[w]; p[w] = x; }
      if (p[0] == a->wlast[l] && N > 1) { uint8_t x = p[0]; p[0] = p[1]; p[1] = x; }
      a->pn[l] = N; a->pi[l] = 0;
    }
    r = a->perm[l][a->pi[l]++];
    break;
  }
  default:                                           /* UP, DOWN, AS PLAYED */
    if (i >= N) i = 0;
    r = i;
    a->wi[l] = i + 1 >= N ? 0 : i + 1;
    break;
  }
  a->wlast[l] = r;
  if (pat == FPA_DOWN || pat == FPA_DOWNUP || pat == FPA_DOWNDOWNUP) r = N - 1 - r;
  return r;
}
static int arp_cur_ok(const atrack *a, int l) { int s = a->cur[l] - 1; return s >= 0 && CT[s].on && CT[s].src == SRC_ARPN && CT[s].age == a->cur_age[l]; }
static void arp_note_off(atrack *a, int l, int sub)
{
  if (arp_cur_ok(a, l)) { int s = a->cur[l] - 1; CT[s].on = 0; fp_send_audio(C_OFF, s, FP_AT(sub), 0, 0.5f, 0); }
  a->cur[l] = 0; a->cur_src[l] = -1;
}
/* layer l of part t at its step k of the arp's clock: a hit plays the pattern's next note, at the block's step sub */
static void arp_step(int t, int l, int32_t k, int sub, uint32_t t0)
{
  atrack *a = &AT[t];
  int steps, tr, len; uint32_t hits;
  arp_layer(t, l, &steps, &hits, &tr, &len);
  int p = (int)(k % steps);
  if (!(hits >> p & 1u)) return;
  int pat = arp_pattern(t, l), N;
  int8_t notes[AL_N]; uint8_t src[AL_N];
  N = arp_list(t, pat == FPA_PLAYED, notes, src);
  if (N <= 0) return;
  int i = walk(a, l, pat, N);
  aheld *h = &a->h[src[i]];
  const mtouch *hm = h->up ? 0 : &MT[h->s];
  arp_note_off(a, l, sub);
  int s = ct_take(SRC_ARPN, t, l, t, hm ? hm->autop : 1, 0, -1);
  int paint = mode_now == FPM_FIELD && !h->painted;
  h->painted = 1;
  fp_send_audio(C_ON, s, t | FP_AT(sub), clamp_note(notes[i] + tr), f_clamp(h->vel, 0.01f, 1.0f),
                (float)((CT[s].autop ? ON_AUTO : 0) | (paint ? ON_PAINT : 0) | ON_CLOCK));
  if (hm) ex_all(s, hm, sub);
  a->cur[l] = s + 1; a->cur_age[l] = CT[s].age; a->cur_src[l] = hm ? h->s : -1;
  int gap = 1;                                       /* tied: held up to the layer's next hit, 99 % of the way */
  { int q = p + 1; if (q >= steps) q = 0; while (gap < steps && !(hits >> q & 1u)) { gap++; if (++q >= steps) q = 0; } }
  float dur = (float)(gap * len) * 0.99f / (ar_tpf > 1e-6f ? ar_tpf : 1e-6f);
  a->off_at[l] = t0 + (uint32_t)(sub * FP_SUB) + (uint32_t)(dur < 1.0f ? 1.0f : dur);
  fpp_st.arp_n = fpp_st.arp_n + 1u;
}
static void arp_start(int t)                         /* its first steps: at the block's end (fpp_mods), when every note
                                                        that came with the first one is held */
{
  atrack *a = &AT[t];
  walk_reset(a);
  a->run = 1; a->first = 1;
  for (int l = 0; l < FPA_LAYERS; l++) { a->cur[l] = 0; a->cur_src[l] = -1; }
  fpp_st.arp_run = fpp_st.arp_run | 1u << t;
}
static void arp_stop(int t)
{
  atrack *a = &AT[t];
  for (int l = 0; l < FPA_LAYERS; l++) arp_note_off(a, l, 0);
  a->run = 0; a->n = 0; a->first = 0;
  fpp_st.arp_run = fpp_st.arp_run & ~(1u << t);
}
static void arp_add(int t, int s, int note, float vel)
{
  atrack *a = &AT[t];
  int phys = 0;
  for (int i = 0; i < a->n; i++) if (!a->h[i].up) phys = 1;
  if (!phys) a->n = 0;                               /* only latched notes: new ones take their place (the arp plays on) */
  if (a->n >= AH_N) { for (int i = 1; i < AH_N; i++) a->h[i - 1] = a->h[i]; a->n = AH_N - 1; }
  aheld *h = &a->h[a->n++];
  h->note = (int8_t)note; h->s = (uint8_t)s; h->up = 0; h->painted = 0; h->ord = ++ah_ord; h->vel = vel;
  if (!a->run) arp_start(t);
}
static void arp_drop_up(int t)                       /* SUSTAIN let go: what was latched goes */
{
  atrack *a = &AT[t];
  int k = 0;
  for (int i = 0; i < a->n; i++) if (!a->h[i].up) a->h[k++] = a->h[i];
  a->n = k;
  if (!k && a->run) arp_stop(t);
}
static void arp_let_go(int t, int s)                 /* touch s let go: its notes stay latched (SUSTAIN), or go */
{
  atrack *a = &AT[t];
  int k = 0;
  for (int i = 0; i < a->n; i++) {
    aheld h = a->h[i];
    if (h.s == s && !h.up) { if (!sustain) continue; h.up = 1; }
    a->h[k++] = h;
  }
  a->n = k;
  for (int l = 0; l < FPA_LAYERS; l++) if (a->cur_src[l] == s) a->cur_src[l] = -1;
  if (!k && a->run) arp_stop(t);
}

/* ---- a touch ------------------------------------------------------------------------------------------------------ */
static void tone_start(int h, int j, int sub)        /* a chord's note j sounds, in a slot of its own */
{
  mtouch *m = &MT[h];
  int s = ct_take(SRC_TONE, h, j, m->part, m->autop, 0, h);
  m->ts[j] = (uint8_t)s; m->tage[j] = CT[s].age; m->started |= (uint8_t)(1u << j);
  fp_send_audio(C_ON, s, m->part | FP_AT(sub), m->note[j], f_clamp(m->vel, 0.01f, 1.0f),
                (float)((m->autop ? ON_AUTO : 0) | (m->paint ? ON_PAINT : 0)));
  ex_all(s, m, sub);
}
static int tn_quiet(int src, int t)                  /* a touch of src on part t plays through a chord or the arp */
{
  if (src != SRC_KEYS && src != SRC_KEYB && src != SRC_MPE) return 0;
  if (arp_wanted(t)) return 1;
  return !is_drums(t) && mods_of(t)->chord > 0 && !fp_sound_mono(sound_of(t));
}
/* a touch in slot s (its CT is filled in) begins with note: direct, a chord or the arp's */
static void tn_begin(int s, int note, float vel)
{
  ctouch *c = &CT[s];
  mtouch *m = &MT[s];
  int t = c->part & 3, src = c->src, notes[CH_MAX], n = 1, iv[6], mm = 0;
  int mods = src == SRC_KEYS || src == SRC_KEYB || src == SRC_MPE;   /* (the phrase plays as it is) */
  int arp = mods && arp_wanted(t), chords = mods && !c->drums && mods_of(t)->chord > 0;
  m->part = (uint8_t)t; m->root = (int16_t)note; m->vel = vel; m->autop = c->autop; m->n = 0; m->started = 0;
  m->paint = mode_now == FPM_FIELD && src != SRC_PHRASE;
  notes[0] = clamp_note(note);
  if (chords && (arp || !fp_sound_mono(sound_of(t)))) n = chord_build(t, note, vel, notes, iv, &mm);
  if (arp) {
    m->md = MD_ARP; c->quiet = 1;
    for (int j = 0; j < n; j++) arp_add(t, s, notes[j], vel);
    if (n > 1) chord_said(t, note, iv, mm);
    return;
  }
  if (n > 1) {                                       /* a chord: strummed, or all at once */
    int st = clampi(mods_of(t)->strum, -100, 100);
    float gap = (float)(st < 0 ? -st : st) * 0.01f * 0.120f * SR;
    m->md = MD_CHORD; m->n = (uint8_t)n; c->quiet = 1;
    for (int j = 0; j < n; j++) {
      int rank = st >= 0 ? j : n - 1 - j;
      int32_t w = (int32_t)((float)rank * gap);
      m->note[j] = (int8_t)notes[j];
      m->at[j] = blk_t0 + (uint32_t)w;
      if (w <= 0) tone_start(s, j, 0);
    }
    chord_said(t, note, iv, mm);
    return;
  }
  m->md = MD_DIRECT; c->quiet = 0;
  fp_send_audio(C_ON, s, t, notes[0], f_clamp(vel, 0.01f, 1.0f), (float)((c->autop ? ON_AUTO : 0) | (m->paint ? ON_PAINT : 0)));
}
/* the touch in slot s ends (its slot stays taken: the caller frees it) */
static void tn_end(int s, float lift)
{
  mtouch *m = &MT[s];
  if (m->md == MD_CHORD) {
    for (int j = 0; j < m->n; j++) if (tone_ok(m, j)) { CT[m->ts[j]].on = 0; fp_send_audio(C_OFF, m->ts[j], 0, 0, lift, 0); }
  } else if (m->md == MD_ARP) arp_let_go(m->part, s);
  else if (m->md == MD_DIRECT && !CT[s].quiet) fp_send_audio(C_OFF, s, 0, 0, lift, 0);
  m->md = MD_FREE; m->n = 0; m->started = 0; m->hasx = 0;
}
static int tn_is_arp(int s) { return s >= 0 && MT[s].md == MD_ARP; }
static void tn_expr(int s, int k, float v)           /* k: 0 glide (semitones), 1 press, 2 slide */
{
  mtouch *m = &MT[s];
  if (s < 0 || k < 0 || k > 2) return;
  m->x[k] = v; m->hasx |= (uint8_t)(1u << k);
  if (m->md == MD_CHORD) { for (int j = 0; j < m->n; j++) if (tone_ok(m, j)) fp_send_audio(C_BEND + k, m->ts[j], 0, 0, v, 0); }
  else if (m->md == MD_ARP) {
    atrack *a = &AT[m->part & 3];
    for (int l = 0; l < FPA_LAYERS; l++) if (a->cur_src[l] == s && arp_cur_ok(a, l)) fp_send_audio(C_BEND + k, a->cur[l] - 1, 0, 0, v, 0);
  } else fp_send_audio(C_BEND + k, s, 0, 0, v, 0);
}

/* ARP turned on or off under held touches: they go over to it, or come back from it, without being struck again */
static void arp_switch(int t, int on)
{
  if (!on && AT[t].run) arp_stop(t);
  for (int s = 0; s < FP_TOUCH; s++) {
    ctouch *c = &CT[s];
    mtouch *m = &MT[s];
    if (!c->on || c->part != t || m->md == MD_FREE || c->sus) continue;
    if (c->src != SRC_KEYS && c->src != SRC_KEYB && c->src != SRC_MPE) continue;
    if (on == (m->md == MD_ARP)) continue;
    float x[3]; uint8_t hx = m->hasx;
    for (int k = 0; k < 3; k++) x[k] = m->x[k];
    if (m->md != MD_ARP) tn_end(s, 0.5f);
    m->md = MD_FREE;
    tn_begin(s, m->root, m->vel);
    for (int k = 0; k < 3; k++) if (hx >> k & 1u) tn_expr(s, k, x[k]);
  }
}

/* ---- every block ------------------------------------------------------------------------------------------------- */
static int in_time(void)                             /* something plays on the beat clock: the loops, a take, a field */
{
  if (fp_st.running) return 1;
  for (int t = 0; t < FP_PARTS; t++) if (fp_st.f_step[t] >= 0) return 1;   /* (a field with paint, playing) */
  return 0;
}
static int arp_runs(void) { return ar_live; }         /* (1.7.1, PLAY over a field with no loop) */
static void ar_shift(float by)                       /* the arp's clock goes round: its steps' count with it */
{
  ar_T += by;
  for (int t = 0; t < FP_PARTS; t++)
    for (int l = 0; l < FPA_LAYERS; l++) {
      int steps, tr, len; uint32_t hits;
      arp_layer(t, l, &steps, &hits, &tr, &len);
      AT[t].kd[l] += (int32_t)(by / (float)len + (by < 0 ? -0.5f : 0.5f));
    }
}
void fpp_mods(int frames)
{
  uint32_t t0 = blk_t0;                              /* (the player's frame this block begins on) */
  int nsub = frames / FP_SUB, any = 0, jump = 0;
  if (nsub < 1) nsub = 1;
  for (int t = 0; t < FP_PARTS; t++) {               /* ARP turned on or off */
    atrack *a = &AT[t];
    int on = arp_wanted(t);
    if (on != a->was_on) { a->was_on = on; arp_switch(t, on); }
  }
  for (int s = 0; s < FP_TOUCH; s++) {               /* the strums' later notes */
    mtouch *m = &MT[s];
    if (m->md != MD_CHORD || m->started == (uint8_t)((1u << m->n) - 1u)) continue;
    for (int j = 0; j < m->n; j++) {
      if (m->started >> j & 1u) continue;
      int32_t d = (int32_t)(m->at[j] - t0);
      if (d < frames) tone_start(s, j, d <= 0 ? 0 : clampi(d / FP_SUB, 0, nsub - 1));
    }
  }
  for (int t = 0; t < FP_PARTS; t++) {               /* the arps' notes that end in this block, before any starts */
    atrack *a = &AT[t];
    any |= a->run;
    for (int l = 0; l < FPA_LAYERS; l++) {
      if (!a->cur[l]) continue;
      int32_t d = (int32_t)(a->off_at[l] - t0);
      if (d < frames) arp_note_off(a, l, d <= 0 ? 0 : clampi(d / FP_SUB, 0, nsub - 1));
    }
  }
  /* the arp's clock: where the beat clock says this block begins, in the bar, and where the arp's own clock has run
     to; it keeps its own count of bars (a pattern longer than a bar plays on) and takes the beat clock's place in the
     bar (the nearest way round) */
  float bl = fp_beat_len > 64.0f ? fp_beat_len : 64.0f, tpf = (float)AR_PPQ / bl;
  float bp = (float)(fp_beat_n & 3u) * (float)AR_PPQ + fp_beat_pos * tpf;   /* ticks into the bar */
  if (!any) ar_live = 0;
  else if (!ar_live) {                               /* the first arp to play */
    if (!in_time()) { fp_send_audio(C_PHASE, 0, 0, 0, 0, 0); ar_T = 0.0f; bp = 0.0f; }   /* its bar begins here */
    else ar_T = (float)(fp_beat_n % 24u) * (float)AR_PPQ + fp_beat_pos * tpf;   /* (24 beats: 2304 ticks) */
    ar_live = 1; jump = 1;
  } else {
    float e = ar_T + (float)ar_frames * ar_tpf;
    float ph = e - (float)AR_BAR * (float)(int)(e * (1.0f / (float)AR_BAR));
    float d = bp - ph;
    if (d >= 0.5f * (float)AR_BAR) d -= (float)AR_BAR; else if (d < -0.5f * (float)AR_BAR) d += (float)AR_BAR;
    ar_T = e + d;
    jump = d > 2.0f || d < -2.0f;                    /* (the loops began again from their top, ..: the arp goes with them) */
    if (ar_T >= (float)AR_WRAP) ar_shift(-(float)AR_WRAP);
    else if (ar_T < 0.0f) ar_shift((float)AR_WRAP);
  }
  ar_tpf = tpf; ar_frames = frames;
  if (any) {
    float T0 = ar_T, T1 = ar_T + (float)frames * tpf;
    for (int t = 0; t < FP_PARTS; t++) {
      atrack *a = &AT[t];
      if (!a->run) continue;
      for (int l = 0; l < FPA_LAYERS && a->run; l++) {
        int steps, tr, len; uint32_t hits;
        arp_layer(t, l, &steps, &hits, &tr, &len);
        float L = (float)len;
        if (a->first || jump) {                      /* the layer on the clock: a touch up to a quarter of a step late
                                                        (8 ticks at most) plays that step now, a later one waits */
          int32_t kb = (int32_t)(T0 / L);
          float past = T0 - (float)kb * L;
          if (a->first && past > 0.01f && past <= 0.25f * (float)(len < 32 ? len : 32)) { a->kd[l] = kb; arp_step(t, l, kb, 0, t0); }
          else a->kd[l] = past > 0.01f ? kb : kb - 1;
        }
        for (int32_t k = a->kd[l] + 1; a->run && (float)k * L < T1; k++) {
          float at = ((float)k * L - T0) / tpf;      /* frames into the block */
          a->kd[l] = k;
          arp_step(t, l, k, at <= 0.0f ? 0 : clampi((int)at / FP_SUB, 0, nsub - 1), t0);
        }
      }
      a->first = 0;
    }
  }
  /* REC waiting for the bar: the bar line passed in the block before, so REC goes now (the engine dates the loop's top
     back to the line, under a block) */
  if (fpp_st.rec_wait) {
    if (ar_bp_last >= 0.0f && bp < ar_bp_last) {
      int t = fpp_st.rec_wait - 1;
      fpp_st.rec_wait = 0;
      if (fp_prm.part[t].mute) fp_prm.part[t].mute = 0;
      fp_send_audio(C_REC, t, 0, 0, 0, 0);
    }
  }
  ar_bp_last = bp;
  int first_take = fp_st.master_len <= 0;
  if (first_take) { first_take = 0; for (int t = 0; t < FP_PARTS; t++) if (fp_st.state[t] == PS_REC) first_take = 1; }
  fp_lock = any || fpp_st.rec_wait || (fp_lock && first_take);
}
/* REC for a first loop while an arp plays: at once just after a bar line, else at the next one (1 = it waits) */
static int rec_bar(int t)
{
  if (!fp_lock || fp_st.master_len > 0) return 0;
  for (int i = 0; i < FP_PARTS; i++) if (fp_st.state[i] == PS_REC || fp_st.state[i] == PS_DUB) return 0;
  float bl = fp_beat_len > 64.0f ? fp_beat_len : 64.0f;
  float bp = (float)(fp_beat_n & 3u) * (float)AR_PPQ + fp_beat_pos * (float)AR_PPQ / bl;
  if (bp <= (float)AR_LATE) return 0;
  fpp_st.rec_wait = t + 1; ar_bp_last = bp;
  return 1;
}
static void mods_reset(void)                         /* everything stops (the notes: the caller's C_PANIC) */
{
  for (int s = 0; s < FP_TOUCH; s++) { MT[s].md = MD_FREE; MT[s].n = 0; MT[s].started = 0; MT[s].hasx = 0; }
  for (int t = 0; t < FP_PARTS; t++) {
    atrack *a = &AT[t];
    a->n = 0; a->run = 0; a->first = 0;
    for (int l = 0; l < FPA_LAYERS; l++) { a->cur[l] = 0; a->cur_src[l] = -1; }
  }
  fpp_st.arp_run = 0; fpp_st.rec_wait = 0;
  ar_live = 0;
}
