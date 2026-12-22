/* FINGERPAINT – what was played stays with the project (1.9.1).
 *
 * A host that keeps the firmware's state (a DAW saving its project or a preset) says so right before it does
 * (VIBE_EV_SAVE; no block runs meanwhile), and what lies in the store then is there again before the next vibe_on_init.
 * main.c's fingerpaint.state has the knobs, fp_pack.c's files the packs and LIVE's takes; this one, fingerpaint.loops,
 * has what was played: every part's finished layers, the fields' paint, where the first loop lies in the host's song,
 * and what main.c adds (fp_kept). Not what could still be redone, and not a take that is open: the layers under it are.
 *
 * It all comes back stopped, and nothing sounds until PLAY, the host's start or a note (field_rest, fp_host.c).
 *
 * The file: a kp_head (its length and a checksum in it), then for each part with a loop a kp_loop, its layers, its laps
 * and its touches as they are in memory, then for each part with paint a kp_field. Times are frames at the head's
 * sample rate; on another one they are worked out anew, every loop still a whole number of times the first. No number
 * in it is trusted: kp_whole looks at all of them before anything is loaded.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * Included by fp_host.c. The control flow calls it, and only while no block runs: in VIBE_EV_SAVE and in vibe_on_init. */

#define KP_NAME  "fingerpaint.loops"
#define KP_MAGIC 0x31504C46u                         /* "FLP1": its last letter is the format, a later one is left alone */
#define KP_LONGEST 0xFFFFF0                          /* frames a loop may have (an event's time has 24 bits) */
typedef struct {
  uint32_t magic, bytes, sum;                        /* the file's length; a checksum of everything after these three */
  float sr;                                          /* the sample rate its times are in */
  int32_t len, parts;                                /* the first loop's length (0: no loop); bit i: part i's loop, 4 + i: its field */
  int64_t song;                                      /* the first loop's top in the host's song, frames (host: it has one) */
  int32_t host, rsv;
  fp_kept k;
} kp_head;
typedef struct { int32_t L, ntakes, nlaps, nev; uint32_t top; } kp_loop;    /* top: from the first loop's start, < L */
typedef struct { int32_t start, count; uint32_t at, take; } kp_lap;         /* at: where its round starts, from there, < L */
typedef struct { int32_t n, sn; float w[FP_FIELD]; uint8_t note[FP_FIELD], seq[F_SEQ], sp[F_SEQ], sq[F_SEQ]; } kp_field;
#define KP_MOST (sizeof(kp_head) + FP_PARTS * (sizeof(kp_loop) + FP_TAKES * sizeof(take_t) + FP_LAPS * sizeof(kp_lap) + sizeof(kp_field)) + FP_EVMAX * sizeof(fp_ev))
static uint8_t kp_b[KP_MOST];
static int kp_n;
static int kp_aside;                                 /* the store has loops this one cannot play (a later version's, or too long for
                                                        this sample rate): they stay there until there is something to keep */
static uint32_t kp_sum(int n) { uint32_t h = 2166136261u; for (int i = 12; i < n; i++) { h ^= kp_b[i]; h *= 16777619u; } return h; }
static void kp_put(const void *p, int n) { memcpy(kp_b + kp_n, p, (size_t)n); kp_n += n; }
static uint32_t kp_from(uint32_t t, int32_t L) { int32_t d = (int32_t)(t - origin) % L; return (uint32_t)(d < 0 ? d + L : d); }
static int kp_done(const part_t *p, kp_loop *r)      /* a part's finished layers: 0 = it has none */
{
  r->L = p->L; r->ntakes = p->ntakes; r->nlaps = p->nlaps; r->nev = p->nev; r->top = 0;
  if (rec_open(p) && p->ntakes > 0) { const take_t *tk = &p->takes[p->ntakes - 1]; r->ntakes--; r->nlaps = tk->lap0; r->nev = tk->ev0; }
  return p->L > 0 && r->ntakes > 0;
}

int fpv_keep_save(const fp_kept *k)
{
  kp_head h; kp_loop r;
  memset(&h, 0, sizeof h);
  VIBE_ACQUIRE();
  if (k) {
    h.k = *k;
    for (int i = 0; i < FP_PARTS; i++) { if (kp_done(&PP[i], &r)) h.parts |= 1 << i; if (FD[i].n > 0) h.parts |= 16 << i; }
  }
  if (!h.parts && kp_aside) return 0;
  kp_aside = 0;
  if (!h.parts && !h.k.fx && !h.k.xy) { vibe_store_delete(KP_NAME); return 0; }
  kp_n = (int)sizeof h;
  for (int i = 0; i < FP_PARTS; i++) {
    const part_t *p = &PP[i];
    if (!(h.parts >> i & 1)) continue;
    kp_done(p, &r);
    r.top = kp_from(p->top, p->L);
    kp_put(&r, sizeof r);
    kp_put(p->takes, r.ntakes * (int)sizeof(take_t));
    for (int j = 0; j < r.nlaps; j++) {
      const lap_t *lp = &p->laps[j];
      kp_lap l = { lp->start, lp->count, kp_from(lp->cs, p->L), lp->take };
      kp_put(&l, sizeof l);
    }
    for (int left = r.nev, c = 0; left > 0; left -= FP_EV_CHUNK, c++) kp_put(EVP[p->chunk[c]], (left > FP_EV_CHUNK ? FP_EV_CHUNK : left) * (int)sizeof(fp_ev));
  }
  for (int i = 0; i < FP_PARTS; i++) {
    const field_t *f = &FD[i]; kp_field x;
    if (!(h.parts >> (4 + i) & 1)) continue;
    memset(&x, 0, sizeof x);
    x.n = f->n; x.sn = f->sn;
    for (int j = 0; j < f->n; j++) { x.note[j] = f->note[j]; x.w[j] = f->w[j]; }
    for (int j = 0; j < f->sn; j++) { x.seq[j] = f->seq[j]; x.sp[j] = f->sp[j]; x.sq[j] = f->sq[j]; }
    kp_put(&x, sizeof x);
  }
  if (h.parts & 15) { h.len = M; h.host = org_host; h.song = org_song; }
  h.magic = KP_MAGIC; h.sr = SR; h.bytes = (uint32_t)kp_n;
  memcpy(kp_b, &h, sizeof h);
  h.sum = kp_sum(kp_n);
  memcpy(kp_b, &h, sizeof h);
  return vibe_store_write(KP_NAME, kp_b, kp_n) == 0 ? 0 : -1;
}

/* is the file whole, and does every number in it fit the others and this engine's memory? (n bytes in kp_b; nothing is
   changed) 0, or the shortest loop's length (1 without a loop): the first loop and every other are whole numbers of it
   (a part that was closed onto fewer bars than the first loop has is shorter than it) */
static int32_t kp_whole(const kp_head *h, int n, int32_t *longest)
{
  int at = (int)sizeof *h, chunks = 0; int32_t unit = (h->parts & 15) ? h->len : 1, len[FP_PARTS] = { 0 };
  uint32_t sr;
  memcpy(&sr, &h->sr, 4);                            /* (-ffast-math: 1,000 to 4,000,000 by the bits, so never a NaN) */
  if (h->magic != KP_MAGIC || h->bytes != (uint32_t)n || h->sum != kp_sum(n) || (h->parts & ~255) || sr < 0x447A0000u || sr > 0x4A742400u) return 0;
  if ((h->parts & 15) && (h->len < 64 || h->len > KP_LONGEST)) return 0;
  *longest = unit;
  for (int i = 0; i < FP_PARTS; i++) {
    kp_loop r;
    if (!(h->parts >> i & 1)) continue;
    if (at + (int)sizeof r > n) return 0;
    memcpy(&r, kp_b + at, sizeof r); at += (int)sizeof r;
    if (r.L < 64 || r.L > KP_LONGEST || r.ntakes < 1 || r.ntakes > FP_TAKES || r.nlaps < 1 || r.nlaps > FP_LAPS
        || r.nev < 0 || r.nev > FP_EVMAX || r.top >= (uint32_t)r.L) return 0;
    len[i] = r.L; if (r.L < unit) unit = r.L; if (r.L > *longest) *longest = r.L;
    if (at + r.ntakes * (int)sizeof(take_t) + r.nlaps * (int)sizeof(kp_lap) + r.nev * (int)sizeof(fp_ev) > n) return 0;
    chunks += (r.nev + FP_EV_CHUNK - 1) / FP_EV_CHUNK;
    if (chunks > FP_EV_CHUNKS) return 0;
    for (int t = 0; t < r.ntakes; t++, at += (int)sizeof(take_t)) {
      take_t k;
      memcpy(&k, kp_b + at, sizeof k);
      if (k.lap0 < 0 || k.nlaps < 1 || k.nlaps > r.nlaps || k.lap0 > r.nlaps - k.nlaps || k.ev0 < 0 || k.nev < 0 || k.nev > r.nev || k.ev0 > r.nev - k.nev) return 0;
    }
    for (int j = 0; j < r.nlaps; j++, at += (int)sizeof(kp_lap)) {
      kp_lap l;
      memcpy(&l, kp_b + at, sizeof l);
      if (l.start < 0 || l.count < 0 || l.count > r.nev || l.start > r.nev - l.count || l.at >= (uint32_t)r.L || l.take >= (uint32_t)r.ntakes) return 0;
    }
    at += r.nev * (int)sizeof(fp_ev);
  }
  for (int i = 0; i < FP_PARTS; i++) {
    kp_field x;
    if (!(h->parts >> (4 + i) & 1)) continue;
    if (at + (int)sizeof x > n) return 0;
    memcpy(&x, kp_b + at, sizeof x); at += (int)sizeof x;
    if (x.n < 1 || x.n > FP_FIELD || x.sn < 0 || x.sn > F_SEQ) return 0;
    for (int j = 0; j < x.n; j++) {
      union { float f; uint32_t u; } w; w.f = x.w[j];   /* (-ffast-math: a NaN, an infinity or a minus by the bits) */
      if (w.u > 0x3F800000u || x.note[j] > 127 || (j && x.note[j] <= x.note[j - 1])) return 0;
    }
    for (int j = 0; j < x.sn; j++) if (x.seq[j] > 127 || x.sp[j] > 2 || x.sq[j] > 1) return 0;
  }
  for (int i = 0; i < FP_PARTS; i++) if (len[i] % unit) return 0;
  return at == n && ((h->parts & 15) == 0 || h->len % unit == 0) ? unit : 0;
}

int fpv_keep_load(fp_kept *k)
{
  kp_head h; int n = vibe_store_read(KP_NAME, kp_b, (int)sizeof kp_b), at = (int)sizeof h;
  if (n < 4) return 0;
  memcpy(&h.magic, kp_b, 4);
  if ((h.magic & 0xFFFFFFu) == (KP_MAGIC & 0xFFFFFFu) && h.magic > KP_MAGIC) { kp_aside = 1; return -2; }
  if (n < at) return 0;
  memcpy(&h, kp_b, sizeof h);
  int32_t most, unit = kp_whole(&h, n, &most), u1 = unit;
  if (!unit) return 0;
  const double q = (double)SR / (double)h.sr;        /* another sample rate: every time times this */
  const int same = h.sr == SR;
  if (!same && (h.parts & 15)) {
    u1 = (int32_t)((double)unit * q + 0.5);
    if (u1 < 64 || u1 > KP_LONGEST / (most / unit)) { kp_aside = 1; return -1; }
  }
  origin = clk;
  for (int i = 0; i < FP_PARTS; i++) {
    part_t *p = &PP[i]; kp_loop r;
    if (!(h.parts >> i & 1)) continue;
    memcpy(&r, kp_b + at, sizeof r); at += (int)sizeof r;
    const int32_t L = u1 * (r.L / unit);
#define KP_TIME(t) (same ? (uint32_t)(t) : (uint32_t)((double)(t) * q) < (uint32_t)L ? (uint32_t)((double)(t) * q) : (uint32_t)L - 1u)
    memcpy(p->takes, kp_b + at, (size_t)r.ntakes * sizeof(take_t)); at += r.ntakes * (int)sizeof(take_t);
    for (int j = 0; j < r.nlaps; j++, at += (int)sizeof(kp_lap)) {
      kp_lap l; lap_t *lp = &p->laps[j];
      memcpy(&l, kp_b + at, sizeof l);
      lp->start = l.start; lp->count = l.count; lp->cur = 0; lp->open = 0; lp->take = (uint8_t)l.take; lp->round = 0;
      lp->cs = origin + KP_TIME(l.at);
    }
    for (int e = 0; e < r.nev; e++, at += (int)sizeof(fp_ev)) {
      if (e % FP_EV_CHUNK == 0) p->chunk[p->nchunk++] = CH_TAKE();
      fp_ev *x = &EVP[p->chunk[e / FP_EV_CHUNK]][e % FP_EV_CHUNK];
      memcpy(x, kp_b + at, sizeof *x);
      x->w0 = (x->w0 & 0xFF000000u) | KP_TIME(EV_T(*x));
    }
    p->L = p->Lsave = L; p->ntakes = r.ntakes; p->nlaps = r.nlaps; p->nev = r.nev; p->nredo = 0; p->target = 0; p->serial = 0;
    p->top = origin + KP_TIME(r.top) - (uint32_t)L;  /* (before the clock, as a top always is) */
#undef KP_TIME
    p->state = PS_PLAY;
    fp_st.state[i] = p->state; fp_st.len[i] = L; fp_st.takes[i] = p->ntakes; fp_st.events[i] = p->nev;
  }
  if (h.parts & 15) { M = u1 * (h.len / unit); org_host = h.host != 0; org_song = same ? h.song : (int64_t)((double)h.song * q); }
  for (int i = 0; i < FP_PARTS; i++) {
    field_t *f = &FD[i]; kp_field x;
    if (!(h.parts >> (4 + i) & 1)) continue;
    memcpy(&x, kp_b + at, sizeof x); at += (int)sizeof x;
    f->n = x.n; f->sn = (uint8_t)x.sn;
    for (int j = 0; j < x.n; j++) { f->note[j] = x.note[j]; f->w[j] = x.w[j]; fp_st.f_note[i][j] = x.note[j]; fp_st.f_w[i][j] = x.w[j]; }
    for (int j = 0; j < x.sn; j++) { f->seq[j] = x.seq[j]; f->sp[j] = x.sp[j]; f->sq[j] = x.sq[j]; }
    fp_st.f_n[i] = x.n; fp_st.f_step[i] = -1;
  }
  /* (the screen has it all before the first block: an unplayed browser, a DAW that sleeps) */
  tempo_set();
  fp_st.master_len = M; fp_st.ev_free = ch_nfree * FP_EV_CHUNK;
  field_rest = 1;
  *k = h.k;
  return h.parts ? 1 : 0;
}
