/* FINGERPAINT – packs: NOISE packs and .sfz sounds read from a folder at run time (fp_pack.h says what and why).
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
 *
 * The control flow only. A sound loads in steps, a few milliseconds of work each vibe_on_draw, never waiting for the
 * host: its .sfz, its colours, its preset, then every sample file whole into a staging buffer and decoded from there
 * (FLAC by dr_flac, WAV here) into the slot's part of the pool, mixed to mono and, where the slot is short of room,
 * at half or a quarter of its rate. The slot's old sound is stopped first (fpm_engine.h's handshake). */
#include "fp_shared.h"
#include "fp_pack.h"
#include "vibe_dsp.h"

/* ---- memory -------------------------------------------------------------------------------------------------- */
#define PK_POOL   (16 * 1024 * 1024)   /* samples, 16 bits, mono: 32 MB for the four slots (4 M each: 95 s at 44.1 kHz) */
#define PK_SLOTN  (PK_POOL / FP_PACKS)
#define PK_FILE   (6 * 1024 * 1024)    /* one sample file whole, as it is on the card (FLAC or WAV) */
#define PK_TEXT   (256 * 1024)         /* a manifest, an .sfz, a preset */
#define PK_ARENA  (1024 * 1024)        /* dr_flac's own memory */
#ifndef PK_SLICE
#define PK_SLICE  32768                /* frames decoded a vibe_on_draw */
#endif
static int16_t pool[PK_POOL];
static uint8_t fbuf[PK_FILE];
static char tbuf[PK_TEXT + 1];
static unsigned char arena[PK_ARENA]; static size_t arena_n;
static void *ar_get(size_t n) { n = (n + 15) & ~(size_t)15; if (arena_n + n > sizeof arena) return 0; void *p = arena + arena_n; arena_n += n; return p; }

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_SIMD
#define DR_FLAC_NO_WCHAR
#define DRFLAC_ASSERT(x) ((void)0)
#define DRFLAC_MALLOC(sz) ar_get(sz)
#define DRFLAC_REALLOC(p, sz) ((void)(p), ar_get(sz))
#define DRFLAC_FREE(p) ((void)(p))
#include "third_party/dr_flac.h"

pk_state pk;

/* ---- text ------------------------------------------------------------------------------------------------------ */
static const char *sstr(const char *h, const char *n) { for (; *h; h++) { int i = 0; while (n[i] && h[i] == n[i]) i++; if (!n[i]) return h; } return 0; }
static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static int mcmp(const void *a, const void *b, size_t n) { const unsigned char *x = a, *y = b; for (size_t i = 0; i < n; i++) if (x[i] != y[i]) return x[i] - y[i]; return 0; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void scpy(char *d, const char *s, int n) { int i = 0; for (; s[i] && i < n - 1; i++) d[i] = s[i]; d[i] = 0; }
static void scat(char *d, const char *s, int n) { int k = slen(d); for (int i = 0; s[i] && k < n - 1; i++) d[k++] = s[i]; d[k] = 0; }
static int lc(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int ends_ci(const char *s, const char *e) { int a = slen(s), b = slen(e); if (a < b) return 0; for (int i = 0; i < b; i++) if (lc(s[a - b + i]) != lc(e[i])) return 0; return 1; }
static int eq_ci(const char *a, const char *b) { while (*a && lc(*a) == lc(*b)) { a++; b++; } return !*a && !*b; }
static int is_sp(int c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static float s2f(const char *s)            /* "-12.5", "3", ".25" (no exponent) */
{
  float v = 0, sc = 1; int neg = 0;
  while (is_sp(*s)) s++;
  if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
  while (*s >= '0' && *s <= '9') { if (v < 1e30f) v = v * 10 + (float)(*s - '0'); s++; }
  if (*s == '.') { s++; while (*s >= '0' && *s <= '9') { sc *= 0.1f; v += (float)(*s++ - '0') * sc; } }
  return neg ? -v : v;
}
static int s2i(const char *s) { float v = s2f(s); return v > 1e8f ? 100000000 : v < -1e8f ? -100000000 : (int)v; }   /* (no cast of a number past int's) */
static int note_of(const char *s)          /* an SFZ key: "60", "c4" (= 60), "c#4", "db4", "C-1" */
{
  while (is_sp(*s)) s++;
  if ((*s >= '0' && *s <= '9') || *s == '-') return s2i(s);
  static const int B[7] = { 9, 11, 0, 2, 4, 5, 7 };   /* a b c d e f g */
  int c = lc(*s);
  if (c < 'a' || c > 'g') return -1;
  int n = B[c - 'a']; s++;
  if (*s == '#') { n++; s++; } else if (*s == 'b' && (s[1] == '-' || (s[1] >= '0' && s[1] <= '9'))) { n--; s++; }
  int o = s2i(s); if (o < -2 || o > 10) return -1;
  return n + 12 * (o + 1);
}
static uint32_t hexv(const char *s, int n) { uint32_t v = 0; for (int i = 0; i < n && s[i]; i++) { int c = lc(s[i]); v = v * 16 + (uint32_t)(c >= 'a' ? c - 'a' + 10 : c - '0'); } return v; }

/* an XML attribute of the element that starts at e: attr(e, "name", out, n) */
static int attr(const char *e, const char *name, char *out, int n)
{
  int k = slen(name);
  for (const char *p = e; *p && *p != '>'; p++) {
    if ((p == e || is_sp(p[-1])) && !mcmp(p, name, (size_t)k) && p[k] == '=' && (p[k + 1] == '"' || p[k + 1] == '\'')) {
      char q = p[k + 1]; const char *v = p + k + 2; int i = 0;
      while (*v && *v != q && i < n - 1) out[i++] = *v++;
      out[i] = 0;
      return 1;
    }
  }
  out[0] = 0; return 0;
}
/* XML text has &amp; and the like */
static void unxml(char *s)
{
  char *d = s;
  while (*s) {
    if (*s == '&') {
      if (!mcmp(s, "&amp;", 5)) { *d++ = '&'; s += 5; continue; }
      if (!mcmp(s, "&apos;", 6)) { *d++ = '\''; s += 6; continue; }
      if (!mcmp(s, "&quot;", 6)) { *d++ = '"'; s += 6; continue; }
      if (!mcmp(s, "&lt;", 4)) { *d++ = '<'; s += 4; continue; }
      if (!mcmp(s, "&gt;", 4)) { *d++ = '>'; s += 4; continue; }
    }
    *d++ = *s++;
  }
  *d = 0;
}

/* ---- paths ------------------------------------------------------------------------------------------------------ */
static char cur[VIBE_MEDIA_PATH];          /* the folder the browser shows ("" = the sources) */
static char packdir[VIBE_MEDIA_PATH];      /* the open pack's folder */
static void join(char *d, const char *dir, const char *rel)   /* dir + "/" + rel, with '\' as '/', "./" and "a/../" taken out */
{
  char t[VIBE_MEDIA_PATH]; scpy(t, dir, sizeof t);
  if (t[0] && t[slen(t) - 1] != '/') scat(t, "/", sizeof t);
  int k = slen(t);
  for (int i = 0; rel[i] && k < VIBE_MEDIA_PATH - 1; i++) t[k++] = rel[i] == '\\' ? '/' : rel[i];
  t[k] = 0;
  /* the parts, "." and ".." resolved (a ".." never goes above the source) */
  int n = 0; d[0] = 0;
  for (char *p = t; *p; ) {
    char *q = p; while (*q && *q != '/') q++;
    int l = (int)(q - p);
    if (l == 0 || (l == 1 && p[0] == '.')) { }
    else if (l == 2 && p[0] == '.' && p[1] == '.') { int j = n; while (j > 0 && d[j - 1] != '/') j--; if (j > 0) { n = j - 1; d[n] = 0; } }
    else { if (n) d[n++] = '/'; for (int i = 0; i < l && n < VIBE_MEDIA_PATH - 1; i++) d[n++] = p[i]; d[n] = 0; }
    p = *q ? q + 1 : q;
  }
}
static void dir_of(char *d, const char *path) { scpy(d, path, VIBE_MEDIA_PATH); int k = slen(d); while (k > 0 && d[k - 1] != '/') k--; d[k > 0 ? k - 1 : 0] = 0; }
static const char *base_of(const char *path) { const char *b = path; for (const char *p = path; *p; p++) if (*p == '/') b = p + 1; return b; }
static void stem(char *d, const char *name, int n) { scpy(d, base_of(name), n); int k = slen(d); while (k > 0 && d[k - 1] != '.') k--; if (k > 1) d[k - 1] = 0; }

/* ---- reading a file whole, a piece at a time (the host never makes us wait) ------------------------------------- */
typedef struct { char path[VIBE_MEDIA_PATH]; uint8_t *buf; int max, got, size, state, part, big; } reader;   /* state: 0 idle 1 reading 2 done -1 gone */
static reader rd;
static void rd_start(const char *path, void *buf, int max) { scpy(rd.path, path, sizeof rd.path); rd.buf = buf; rd.max = max; rd.got = 0; rd.size = -1; rd.state = 1; rd.part = 0; rd.big = 0; }
static void rd_head(const char *path, void *buf, int max) { rd_start(path, buf, max); rd.part = 1; }   /* the first max bytes are enough */
static int rd_step(void)                   /* 1 done, 0 not yet, -1 gone or too big */
{
  if (rd.state != 1) return rd.state == 2 ? 1 : -1;
  if (rd.size < 0) {
    uint64_t b = 0; int64_t t = 0; int r = vibe_media_stat(rd.path, &b, &t);
    if (r == VIBE_MEDIA_PENDING) return 0;
    if (r != 1) { rd.state = -1; return -1; }
    if (b > (uint64_t)rd.max) { if (!rd.part) { rd.state = -1; rd.big = 1; return -1; } b = (uint64_t)rd.max; }
    rd.size = (int)b;
  }
  for (int k = 0; k < 16 && rd.got < rd.size; k++) {   /* (up to 1 MB a frame) */
    int r = vibe_media_read(rd.path, (uint64_t)rd.got, rd.buf + rd.got, rd.size - rd.got);
    if (r == VIBE_MEDIA_PENDING) return 0;
    if (r < 0) { rd.state = -1; return -1; }
    if (r == 0) { rd.size = rd.got; break; }
    rd.got += r;
  }
  if (rd.got < rd.size) return 0;
  rd.state = 2; return 1;
}

/* ---- the browser ----------------------------------------------------------------------------------------------- */
static char lbuf[8192];
static int list_want = 1;                  /* the folder shown is to be read (again) */
static void say(const char *s) { scpy(pk.msg, s, sizeof pk.msg); }
static void list_read(void)
{
  pk.n = 0;
  if (!cur[0]) {                             /* the sources */
    int r = vibe_media_sources(lbuf, sizeof lbuf - 1);
    if (r == VIBE_MEDIA_PENDING) return;
    list_want = 0;
    if (r < 0) { pk.ready = 0; say("NO MEDIA ON THIS HOST"); return; }
    pk.ready = 1; lbuf[r] = 0;
    for (char *l = lbuf; *l && pk.n < PK_LIST; ) {
      char *e = l; while (*e && *e != '\n') e++;
      char key[48] = { 0 }; int i = 0; while (l[i] && l[i] != '\t' && l[i] != '\n' && i < 47) { key[i] = l[i]; i++; }
      key[i] = 0;
      scpy(pk.e[pk.n].name, key, PK_NAME); pk.e[pk.n].kind = PKE_DIR; pk.n++;
      l = *e ? e + 1 : e;
    }
    scpy(pk.where, "SOURCES", sizeof pk.where);
    return;
  }
  int r = vibe_media_list(cur, 0, lbuf, sizeof lbuf - 1);
  if (r == VIBE_MEDIA_PENDING) return;
  list_want = 0;
  if (r < 0) { cur[0] = 0; list_want = 1; return; }
  lbuf[r] = 0;
  pk.e[pk.n].kind = PKE_UP; scpy(pk.e[pk.n].name, "..", PK_NAME); pk.n++;
  int has_manifest = 0;
  for (char *l = lbuf; *l && pk.n < PK_LIST; ) {
    char *e = l; while (*e && *e != '\n') e++;
    char t = l[0]; char *nm = l; int f = 0; while (*nm && *nm != '\n' && f < 2) { if (*nm == '\t') f++; nm++; }
    char name[PK_NAME]; int i = 0; while (nm[i] && nm[i] != '\n' && i < PK_NAME - 1) { name[i] = nm[i]; i++; } name[i] = 0;
    if (t == 'd') { scpy(pk.e[pk.n].name, name, PK_NAME); pk.e[pk.n].kind = PKE_DIR; pk.n++; }
    else if (t == 'f' && ends_ci(name, ".sfz")) { scpy(pk.e[pk.n].name, name, PK_NAME); pk.e[pk.n].kind = PKE_SFZ; pk.n++; }
    else if (t == 'f' && ends_ci(name, ".manifest")) has_manifest = 1;
    l = *e ? e + 1 : e;
  }
  (void)has_manifest;
  scpy(pk.where, base_of(cur), sizeof pk.where);
}

/* ---- the pack: its manifest's sounds ------------------------------------------------------------------------------ */
typedef struct { char sfz[200], colours[200], preset[200]; int kind; } pk_files;   /* (relative to the pack's folder) */
enum { PF_SFZ, PF_EQUATOR, PF_KIT, PF_OTHER };
static pk_files PF[PK_PRESETS];
static int man_state, man_sub;             /* 0 none, 1 find the manifest, 2 read it, 3 look at preset man_i (colours, samples) */
static int man_i;
static char man_path[VIBE_MEDIA_PATH];
static void parse_colours(const char *t, pk_preset *p)
{
  p->ncol = 0;
  for (const char *s = t; (s = sstr(s, "argb=")) && p->ncol < 16; s += 5) {
    const char *v = s + 5; if (*v == '"' || *v == '\'') v++;
    int n = 0; while ((v[n] >= '0' && v[n] <= '9') || (lc(v[n]) >= 'a' && lc(v[n]) <= 'f')) n++;
    if (n >= 6) p->col[p->ncol++] = hexv(v + n - 6, 6);
  }
}
static void parse_manifest(const char *t)
{
  pk.np = 0;
  for (const char *e = t; (e = sstr(e, "<Preset")) && pk.np < PK_PRESETS; e += 7) {
    pk_preset *p = &pk.p[pk.np]; pk_files *f = &PF[pk.np];
    char v[200];
    memset(p, 0, sizeof *p); memset(f, 0, sizeof *f);
    attr(e, "name", v, sizeof v); unxml(v); scpy(p->name, v, PK_NAME);
    attr(e, "path", v, sizeof v); unxml(v); scpy(f->preset, v, sizeof f->preset);
    attr(e, "colours", v, sizeof v); unxml(v); scpy(f->colours, v, sizeof f->colours);
    char eng[32]; attr(e, "engine", eng, sizeof eng);
    p->ok = PKS_UNKNOWN;
    if (attr(e, "sfz", v, sizeof v)) { unxml(v); scpy(f->sfz, v, sizeof f->sfz); f->kind = PF_SFZ; p->ok = PKS_OK; }   /* (a pack of ours may name its .sfz) */
    else if (eq_ci(eng, "Multisynth") || ends_ci(f->preset, ".multisynth")) { f->kind = PF_KIT; p->drums = 1; }
    else if (ends_ci(f->preset, ".equatorpreset")) f->kind = PF_EQUATOR;
    else { f->kind = PF_OTHER; p->ok = PKS_SYNTH; }   /* (SWAM: modelled instruments, no samples) */
    if (p->name[0]) pk.np++;
  }
}
/* an Equator preset's samples: the first sampler module switched on ("Sampler 1Enabled" = <Module_0>), by its set's name */
static int param_on(const char *t, const char *id)
{
  for (const char *e = t; (e = sstr(e, "<PARAM")); e += 6) {
    char v[48]; if (!attr(e, "id", v, sizeof v) || scmp(v, id)) continue;
    char x[32]; return attr(e, "value", x, sizeof x) && s2f(x) > 0.5f;
  }
  return 0;
}
static int equator_sampler(const char *t, char *set, int n)
{
  const char *smp = sstr(t, "<SAMPLER>"); if (!smp) return 0;
  for (int m = 0; m < 2; m++) {
    if (!param_on(t, m ? "Sampler 2Enabled" : "Sampler 1Enabled")) continue;
    const char *mod = sstr(smp, m ? "<Module_1" : "<Module_0"); if (!mod) continue;
    const char *in = sstr(mod, "<Instrument"), *close = sstr(mod, m ? "</Module_1" : "</Module_0");
    if (!in || (close && in > close)) continue;
    if (attr(in, "Name", set, n) && set[0]) { unxml(set); return 1; }
  }
  return 0;
}
static void set_sfz(char *d, int n, const char *set)    /* Equator/Samples/<set>/<set>.sfz */
{
  scpy(d, "Equator/Samples/", n); scat(d, set, n); scat(d, "/", n); scat(d, set, n); scat(d, ".sfz", n);
}
static int is_audio(const char *name) { return ends_ci(name, ".wav") || ends_ci(name, ".flac"); }

/* ---- the load: an .sfz into a slot ------------------------------------------------------------------------------ */
typedef struct { char path[VIBE_MEDIA_PATH]; } spath;
static spath SP[FP_PREG];                  /* each region's sample (a path once: regions share) */
static int sp_n;
static int16_t reg_sp[FP_PREG];            /* region -> its sample */
static struct { int32_t off, len, loop0, loop1, rate, ok; int32_t nfr, nrate, bpf, eff, use, cut; } SI[FP_PREG];   /* each sample, once in the pool
   (nfr, nrate, bpf: its frames, rate and bytes a frame on the card; eff: the frames it needs; use: a region kept plays it) */
static fp_pack_info tmp;                   /* what the slot will hold (fp_pk[slot] is written only when the slot is free) */
static struct { float vol, tune; int transpose, track, loop, l0, l1, ofs, end, seq; float atk, rel; int drop; } RX[FP_PREG];   /* each region's opcodes */

/* SFZ: <control> <global> <master> <group> <region>, opcodes key=value; a value runs to the next " key=" or the end of
   the line (sample= may hold spaces). What a region does not say it takes from its group, master, global. */
typedef struct { char sample[200]; int lokey, hikey, key, center, lovel, hivel, transpose, track, loop, l0, l1, ofs, end, seq, trig;
                 float vol, tune, atk, rel; } sfzops;
static void ops_clear(sfzops *o) { memset(o, 0, sizeof *o); o->lokey = -1; o->hikey = -1; o->key = -1; o->center = -1; o->lovel = 1; o->hivel = 127; o->track = 100; o->loop = -1; o->l0 = -1; o->l1 = -1; o->end = -1; o->seq = 1; o->atk = -1; o->rel = -1; }
static void op_set(sfzops *o, const char *k, const char *v)
{
  if (eq_ci(k, "sample")) scpy(o->sample, v, sizeof o->sample);
  else if (eq_ci(k, "lokey")) o->lokey = note_of(v);
  else if (eq_ci(k, "hikey")) o->hikey = note_of(v);
  else if (eq_ci(k, "key")) o->key = note_of(v);
  else if (eq_ci(k, "pitch_keycenter")) o->center = note_of(v);
  else if (eq_ci(k, "lovel")) o->lovel = s2i(v);
  else if (eq_ci(k, "hivel")) o->hivel = s2i(v);
  else if (eq_ci(k, "transpose")) o->transpose = s2i(v);
  else if (eq_ci(k, "tune")) o->tune = s2f(v);
  else if (eq_ci(k, "volume")) o->vol = s2f(v);
  else if (eq_ci(k, "pitch_keytrack")) o->track = s2i(v);
  else if (eq_ci(k, "loop_mode") || eq_ci(k, "loopmode")) o->loop = eq_ci(v, "one_shot") ? PL_ONESHOT : eq_ci(v, "loop_continuous") ? PL_CONT : eq_ci(v, "loop_sustain") ? PL_SUST : PL_NONE;
  else if (eq_ci(k, "loop_start") || eq_ci(k, "loopstart")) o->l0 = s2i(v);
  else if (eq_ci(k, "loop_end") || eq_ci(k, "loopend")) o->l1 = s2i(v);
  else if (eq_ci(k, "offset")) o->ofs = s2i(v);
  else if (eq_ci(k, "end")) o->end = s2i(v);
  else if (eq_ci(k, "seq_position")) o->seq = s2i(v);
  else if (eq_ci(k, "trigger")) o->trig = !eq_ci(v, "attack");
  else if (eq_ci(k, "ampeg_attack")) o->atk = s2f(v);
  else if (eq_ci(k, "ampeg_release")) o->rel = s2f(v);
}
static void ops_merge(sfzops *d, const sfzops *s)   /* what s says over d (a region over its group) */
{
  sfzops z; ops_clear(&z);
  if (s->sample[0]) scpy(d->sample, s->sample, sizeof d->sample);
#define M(f) if (s->f != z.f) d->f = s->f
  M(lokey); M(hikey); M(key); M(center); M(lovel); M(hivel); M(transpose); M(track); M(loop); M(l0); M(l1); M(ofs); M(end); M(seq); M(trig);
  if (s->vol != 0) d->vol = s->vol; if (s->tune != 0) d->tune = s->tune;
  if (s->atk >= 0) d->atk = s->atk; if (s->rel >= 0) d->rel = s->rel;
#undef M
}
static int parse_sfz(char *t, const char *sfzdir)   /* the regions into tmp.r, their samples into SP; returns how many */
{
  /* comments out first: // to the line's end, and block comments */
  for (char *p = t; *p; p++) {
    if (p[0] == '/' && p[1] == '/') { while (*p && *p != '\n') *p++ = ' '; if (!*p) break; }
    else if (p[0] == '/' && p[1] == '*') { while (*p && !(p[0] == '*' && p[1] == '/')) *p++ = ' '; if (*p) { p[0] = p[1] = ' '; } }
  }
  static sfzops glob, mast, grp, reg; ops_clear(&glob); ops_clear(&mast); ops_clear(&grp); ops_clear(&reg);
  char defpath[160] = { 0 }; int note_ofs = 0;
  int level = 0, inreg = 0, n = 0; sp_n = 0;
  sfzops *curo = &glob;
  char *p = t;
  for (;;) {
    while (is_sp(*p)) p++;
    int end = !*p || *p == '<';
    if (end && inreg) {                         /* a region is complete: what it and its group, master, global say */
      sfzops r; ops_clear(&r); ops_merge(&r, &glob); ops_merge(&r, &mast); ops_merge(&r, &grp); ops_merge(&r, &reg);
      if (r.sample[0] && !r.trig && r.seq <= 1 && n < FP_PREG) {
        char rel[360]; scpy(rel, defpath, sizeof rel); scat(rel, r.sample, sizeof rel);
        char full[VIBE_MEDIA_PATH]; join(full, sfzdir, rel);
        int si = -1; for (int k = 0; k < sp_n; k++) if (eq_ci(SP[k].path, full)) { si = k; break; }
        if (si < 0 && sp_n < FP_PREG) { si = sp_n++; scpy(SP[si].path, full, VIBE_MEDIA_PATH); }
        if (si >= 0) {
          fp_preg *g = &tmp.r[n];
          int lo = r.lokey >= 0 ? r.lokey : r.key >= 0 ? r.key : 0, hi = r.hikey >= 0 ? r.hikey : r.key >= 0 ? r.key : 127;
          int ctr = r.center >= 0 ? r.center : r.key >= 0 ? r.key : 60;
          if (lo > 1000) lo = 1000; if (hi > 1000) hi = 1000; if (ctr > 1000) ctr = 1000;
          lo += note_ofs; hi += note_ofs; ctr += note_ofs;
          g->lokey = (uint8_t)(lo < 0 ? 0 : lo > 127 ? 127 : lo); g->hikey = (uint8_t)(hi < 0 ? 0 : hi > 127 ? 127 : hi);
          g->lovel = (uint8_t)(r.lovel < 0 ? 0 : r.lovel > 127 ? 127 : r.lovel); g->hivel = (uint8_t)(r.hivel < 0 ? 0 : r.hivel > 127 ? 127 : r.hivel);
          g->track = r.track != 0; g->root = (float)ctr - (float)r.transpose - r.tune * 0.01f;
          if (!(g->root > -128.0f)) g->root = -128.0f; if (g->root > 256.0f) g->root = 256.0f;   /* (odd numbers: kept playable) */
          reg_sp[n] = (int16_t)si;
          RX[n].vol = r.vol; RX[n].loop = r.loop; RX[n].l0 = r.l0; RX[n].l1 = r.l1; RX[n].ofs = r.ofs; RX[n].end = r.end;
          RX[n].atk = r.atk; RX[n].rel = r.rel;
          n++;
        }
      }
      inreg = 0; ops_clear(&reg);
    }
    if (!*p) break;
    if (*p == '<') {
      char h[16]; int i = 0; p++; while (*p && *p != '>' && i < 15) h[i++] = (char)lc(*p++); h[i] = 0; if (*p == '>') p++;
      if (!scmp(h, "region")) { inreg = 1; curo = &reg; }
      else if (!scmp(h, "group")) { ops_clear(&grp); curo = &grp; level = 3; }
      else if (!scmp(h, "master")) { ops_clear(&mast); ops_clear(&grp); curo = &mast; level = 2; }
      else if (!scmp(h, "global")) { ops_clear(&glob); ops_clear(&mast); ops_clear(&grp); curo = &glob; level = 1; }
      else if (!scmp(h, "control")) { curo = 0; level = 0; }
      else curo = 0;
      continue;
    }
    /* key=value */
    char k[40]; int i = 0;
    while (*p && *p != '=' && !is_sp(*p) && *p != '<' && i < 39) k[i++] = *p++;
    k[i] = 0;
    if (*p != '=') { while (*p && !is_sp(*p) && *p != '<') p++; continue; }
    p++;
    char v[200]; i = 0;
    while (*p && *p != '\n' && *p != '\r' && *p != '<') {
      if (is_sp(*p)) {                           /* a space ends the value if a key= follows */
        char *q = p; while (*q == ' ' || *q == '\t') q++;
        char *w = q; while (*w && (*w == '_' || (lc(*w) >= 'a' && lc(*w) <= 'z') || (*w >= '0' && *w <= '9'))) w++;
        if (w > q && *w == '=') break;
        if (!*q || *q == '\n' || *q == '\r' || *q == '<') break;
      }
      if (i < 199) v[i++] = *p;
      p++;
    }
    while (i > 0 && is_sp(v[i - 1])) i--;
    v[i] = 0;
    if (!curo) {                                  /* <control> */
      if (eq_ci(k, "default_path")) { scpy(defpath, v, sizeof defpath); for (int j = 0; defpath[j]; j++) if (defpath[j] == '\\') defpath[j] = '/'; }
      else if (eq_ci(k, "note_offset")) { note_ofs += s2i(v); note_ofs = note_ofs < -127 ? -127 : note_ofs > 127 ? 127 : note_ofs; }
      else if (eq_ci(k, "octave_offset")) { int o = s2i(v); note_ofs += 12 * (o < -10 ? -10 : o > 10 ? 10 : o); note_ofs = note_ofs < -127 ? -127 : note_ofs > 127 ? 127 : note_ofs; }
    } else op_set(curo, k, v);
  }
  (void)level;
  return n;
}

/* ---- decoding into the pool ----------------------------------------------------------------------------------- */
static int rdl16(const uint8_t *p) { return p[0] | (p[1] << 8); }
static uint32_t rdl32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
typedef struct { int fmt, ch, bits, rate; const uint8_t *data; int frames; int l0, l1; } wavinfo;
static int wav_info(const uint8_t *b, int n, wavinfo *w)
{
  if (n < 44 || rdl32(b) != 0x46464952u || rdl32(b + 8) != 0x45564157u) return 0;
  memset(w, 0, sizeof *w); w->l0 = w->l1 = -1;
  int ba = 0, dlen = 0;
  for (int p = 12; p + 8 <= n; ) {
    uint32_t id = rdl32(b + p), sz = rdl32(b + p + 4);
    if (id == 0x20746d66u && p + 24 <= n) {      /* "fmt " */
      w->fmt = rdl16(b + p + 8); w->ch = rdl16(b + p + 10); w->rate = (int)rdl32(b + p + 12); ba = rdl16(b + p + 20); w->bits = rdl16(b + p + 22);
      if (w->fmt == 0xFFFE && p + 34 <= n) w->fmt = rdl16(b + p + 32);
    } else if (id == 0x61746164u) {               /* "data" */
      w->data = b + p + 8; dlen = sz > (uint32_t)(n - p - 8) ? n - p - 8 : (int)sz;
    } else if (id == 0x6c706d73u && p + 8 + 36 + 24 <= n && rdl32(b + p + 8 + 28) > 0) {   /* "smpl": its first loop */
      uint32_t a = rdl32(b + p + 8 + 36 + 8), e = rdl32(b + p + 8 + 36 + 12);
      if (a < 0x7ffffff0u && e < 0x7ffffff0u && e > a) { w->l0 = (int)a; w->l1 = (int)e + 1; }
    }
    if (sz >= (uint32_t)(n - p - 8)) break;
    p += 8 + (int)sz + (int)(sz & 1u);
  }
  if (!w->data || !ba || !w->ch || w->ch > 8 || w->rate < 1000 || w->rate > 768000) return 0;
  if (!((w->fmt == 1 && (w->bits == 8 || w->bits == 16 || w->bits == 24 || w->bits == 32)) || (w->fmt == 3 && w->bits == 32))) return 0;
  w->frames = dlen / (w->ch * (w->bits / 8));     /* (by the frame the samples make, whatever block align says) */
  return 1;
}
static float wav_at(const wavinfo *w, int f, int c)   /* one sample, -1..1 */
{
  int bps = w->bits / 8; const uint8_t *p = w->data + ((size_t)f * (size_t)w->ch + (size_t)c) * (size_t)bps;
  if (w->fmt == 3) { union { uint32_t u; float f; } x; x.u = rdl32(p); return x.f; }
  switch (bps) {
  case 1: return ((float)p[0] - 128.0f) * (1.0f / 128.0f);
  case 2: return (float)(int16_t)rdl16(p) * (1.0f / 32768.0f);
  case 3: return (float)((int32_t)(((uint32_t)p[0] << 8) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 24)) >> 8) * (1.0f / 8388608.0f);
  default: return (float)(int32_t)rdl32(p) * (1.0f / 2147483648.0f);
  }
}

/* the decode in progress: a file's frames into the pool, mono, every dec-th (with a small low-pass before) */
static struct { int on, fl, cut; wavinfo w; drflac *f; int frame, frames, ch, dec, out, at, lim, peak; float lp1, lp2; } dc;
static int16_t chunk[4096 * 8];
static inline int16_t q16(float x) { x *= 32767.0f; if (x > 32767.0f) x = 32767.0f; if (x < -32767.0f) x = -32767.0f; return (int16_t)(x + (x >= 0 ? 0.5f : -0.5f)); }
static void dc_put(float m)                    /* one mono frame in: kept every dec-th, after a two-pole low-pass at the new rate's edge */
{
  if (dc.dec > 1) { float a = dc.dec == 2 ? 0.45f : 0.25f; dc.lp1 += (m - dc.lp1) * a; dc.lp2 += (dc.lp1 - dc.lp2) * a; m = dc.lp2; }
  if (dc.frame % dc.dec == 0 && dc.at + dc.out < dc.lim) { int16_t q = q16(m); int a = q < 0 ? -q : q; if (a > dc.peak) dc.peak = a; pool[dc.at + dc.out++] = q; }
}
static int dc_step(int budget)                 /* 1 done, 0 more to do, -1 bad */
{
  if (dc.fl) {
    while (budget > 0 && dc.frame < dc.frames) {
      int want = dc.frames - dc.frame; if (want > 4096) want = 4096;
      int got = (int)drflac_read_pcm_frames_s16(dc.f, (drflac_uint64)want, chunk);
      if (got <= 0) { dc.frames = dc.frame; break; }
      for (int i = 0; i < got; i++) {
        int s = 0; for (int c = 0; c < dc.ch; c++) s += chunk[i * dc.ch + c];
        dc_put((float)s * (1.0f / 32768.0f) / (float)dc.ch); dc.frame++;
      }
      budget -= got;
    }
  } else {
    while (budget-- > 0 && dc.frame < dc.frames) {
      float s = 0; for (int c = 0; c < dc.w.ch; c++) s += wav_at(&dc.w, dc.frame, c);
      dc_put(s / (float)dc.w.ch); dc.frame++;
    }
  }
  return dc.frame >= dc.frames ? 1 : 0;
}
static int dc_start(const uint8_t *b, int n, int at, int dec, int cap, int *rate, int *frames, int *l0, int *l1)
{
  memset(&dc, 0, sizeof dc); dc.at = at; dc.dec = dec < 1 ? 1 : dec; *l0 = *l1 = -1;
  if (n >= 4 && b[0] == 'f' && b[1] == 'L' && b[2] == 'a' && b[3] == 'C') {
    arena_n = 0;
    dc.f = drflac_open_memory(b, (size_t)n, 0);
    if (!dc.f || !dc.f->channels || dc.f->channels > 8) return 0;
    dc.fl = 1; dc.ch = dc.f->channels; dc.frames = (int)dc.f->totalPCMFrameCount; *rate = (int)dc.f->sampleRate;
    if (dc.frames <= 0) dc.frames = 0x7fffffff;      /* (a stream that does not say: read to its end) */
  } else if (wav_info(b, n, &dc.w)) {
    dc.frames = dc.w.frames; *rate = dc.w.rate; *l0 = dc.w.l0; *l1 = dc.w.l1;
  } else return 0;
  if (cap > 0 && dc.frames > cap) { dc.frames = cap; dc.cut = 1; }   /* (shortened to fit: a fade at the cut, dc_fade) */
  *frames = dc.frames;
  dc.on = 1;
  return 1;
}
static void dc_fade(int rate)                  /* the last 40 ms of a shortened sample down to silence */
{
  int n = rate / dc.dec / 25; if (n > dc.out) n = dc.out;
  for (int i = 0; i < n; i++) { int16_t *x = &pool[dc.at + dc.out - n + i]; *x = (int16_t)((float)*x * (float)(n - 1 - i) / (float)n); }
}
/* how many frames a file holds, from its header alone (for planning the room): its rate and bytes a frame too */
static int frames_of(const uint8_t *b, int n, int *rate, int *bpf)
{
  if (n >= 42 && b[0] == 'f' && b[1] == 'L' && b[2] == 'a' && b[3] == 'C') {
    const uint8_t *s = b + 8;                     /* STREAMINFO */
    *rate = (s[10] << 12) | (s[11] << 4) | (s[12] >> 4);
    int ch = ((s[12] >> 1) & 7) + 1, bits = (((s[12] & 1) << 4) | (s[13] >> 4)) + 1;
    *bpf = ch * ((bits + 7) / 8);
    uint32_t lo = ((uint32_t)s[14] << 24) | ((uint32_t)s[15] << 16) | ((uint32_t)s[16] << 8) | s[17];
    return lo > 0x7fffffffu || (s[13] & 15) ? 0 : (int)lo;   /* (a sample never needs the top bits of the 36) */
  }
  if (n < 20 || rdl32(b) != 0x46464952u || rdl32(b + 8) != 0x45564157u) return 0;
  int ba = 0;                                     /* a WAV: its fmt chunk, then the size its data chunk says */
  for (int p = 12; p + 8 <= n; ) {
    uint32_t id = rdl32(b + p), sz = rdl32(b + p + 4);
    if (id == 0x20746d66u && p + 24 <= n) { *rate = (int)rdl32(b + p + 12); ba = rdl16(b + p + 20); }
    else if (id == 0x61746164u) { *bpf = ba; return ba ? (int)(sz / (uint32_t)ba) : 0; }
    if (sz >= (uint32_t)(n - p - 8)) break;       /* (a chunk past what was read: nothing more to find) */
    p += 8 + (int)sz + (int)(sz & 1u);
  }
  return 0;
}

/* ---- the load's steps ------------------------------------------------------------------------------------------ */
enum { L_IDLE, L_PRESET, L_SFZ, L_KDIR, L_KXML, L_COLOURS, L_FREE, L_SIZE, L_FILE, L_DECODE };
static struct { int step, slot, si, dec, cap, used, nreg, kind, drums, ksize; uint32_t blocks, wait; float lift;
                char dir[VIBE_MEDIA_PATH], sfz[VIBE_MEDIA_PATH], col[VIBE_MEDIA_PATH], pre[VIBE_MEDIA_PATH], fit[48], name[PK_NAME];
                int ncol, peak; uint32_t colv[16]; } L;
static uint32_t gen_next = 1, sgen[FP_PACKS];
uint32_t pk_gen(int slot) { return slot >= 0 && slot < FP_PACKS ? sgen[slot] : 0; }
static void lv_forget(int slot);               /* (LIVE, at the end) */
static void lv_tick(void);
static void lv_init(float sample_rate);
static int  lv_working(void);

/* Equator's five dimensions -> the engine's (fp_sound's meaning): the preset's connections, by where they go */
static void parse_equator(const char *t)
{
  float sf = 0, pa = 0, pf = 0, vf = 0, lr = 0; int any = 0;
  for (const char *c = t; (c = sstr(c, "<CONNECTION")); c += 11) {
    char src[48], dst[64], wv[24];
    if (!attr(c, "source", src, sizeof src) || !attr(c, "dest", dst, sizeof dst) || !attr(c, "weight", wv, sizeof wv)) continue;
    float w = s2f(wv); int filt = sstr(dst, "Cutoff") != 0, amp = sstr(dst, "Amp") || sstr(dst, "Gain") || sstr(dst, "Level");
    if (!mcmp(src, "Slide", 5) && filt) { sf += w; any = 1; }
    else if (!mcmp(src, "Press", 5)) { if (filt) pf += w; else if (amp) pa += w > 0 ? w : -w; any = 1; }
    else if (!mcmp(src, "Strike", 6) && filt) { vf += w; any = 1; }
    else if (!mcmp(src, "Lift", 4)) { lr += w > 0 ? w : -w; any = 1; }
  }
  if (!any) return;
  float cl = 1.0f;
  tmp.scut = sf > cl ? 36 : sf < -cl ? -36 : 12 + 24 * (sf > 0 ? sf : -sf) * (sf < 0 ? -1.0f : 1.0f);
  if (sf == 0) tmp.scut = 18;
  tmp.pcut = pf * 18.0f; if (tmp.pcut > 24) tmp.pcut = 24; if (tmp.pcut < -24) tmp.pcut = -24;
  tmp.pamp = pa > 0.8f ? 0.8f : pa < 0.2f ? 0.2f : pa;
  tmp.vcut = vf * 24.0f; if (tmp.vcut > 30) tmp.vcut = 30; if (tmp.vcut < -30) tmp.vcut = -30;
  L.lift = lr;                                    /* (Lift lengthens the release: applied once the .sfz's own is known) */
}

/* ---- a kit: a .Multisynth's patches, a pad each, and the samples of its .resources folder ------------------------- */
#define PK_KF 64
typedef struct { char name[128], stem[32]; int nnn, lo, hi, grp; } kfile;
static kfile KF[PK_KF];   /* the folder's samples, by number */
static int kf_n, kf_groups;
static void kit_file(const char *name)                  /* "007 Tabla GAE B-109-127.wav": number 7, velocities 109-127 */
{
  if (kf_n >= PK_KF || !is_audio(name)) return;
  kfile *f = &KF[kf_n];
  scpy(f->name, name, sizeof f->name);
  const char *p = name; int nnn = -1;
  if (*p >= '0' && *p <= '9') { nnn = 0; while (*p >= '0' && *p <= '9') { if (nnn < 10000000) nnn = nnn * 10 + (*p - '0'); p++; } while (*p == ' ' || *p == '_' || *p == '-') p++; }
  char st[128]; scpy(st, p, sizeof st);
  int k = slen(st); while (k > 0 && st[k - 1] != '.') k--; if (k > 1) st[k - 1] = 0;   /* the extension off */
  f->lo = 0; f->hi = 127;
  k = slen(st);                                         /* a velocity range at the end: "-lo-hi" */
  int e = k; while (e > 0 && st[e - 1] >= '0' && st[e - 1] <= '9') e--;
  if (e < k && e > 1 && st[e - 1] == '-') {
    int m = e - 1; while (m > 0 && st[m - 1] >= '0' && st[m - 1] <= '9') m--;
    if (m < e - 1 && m > 0 && st[m - 1] == '-') {
      int a = s2i(st + m), b = s2i(st + e);
      if (a >= 0 && b <= 127 && a <= b) { f->lo = a; f->hi = b; st[m - 1] = 0; }
    }
  }
  scpy(f->stem, st, sizeof f->stem); f->nnn = nnn;
  kf_n++;
}
static void kit_sort(void)                               /* by number, then name; one group per stem (its velocity layers) */
{
  for (int a = 1; a < kf_n; a++) {
    kfile x = KF[a]; int b = a - 1;
    while (b >= 0 && (KF[b].nnn > x.nnn || (KF[b].nnn == x.nnn && scmp(KF[b].name, x.name) > 0))) { KF[b + 1] = KF[b]; b--; }
    KF[b + 1] = x;
  }
  kf_groups = 0;
  for (int i = 0; i < kf_n; i++) {
    KF[i].grp = -1;
    for (int j = 0; j < i; j++) if (eq_ci(KF[j].stem, KF[i].stem)) { KF[i].grp = KF[j].grp; break; }
    if (KF[i].grp < 0) KF[i].grp = kf_groups++;
  }
}
static int kit_squares(int j, int S, int *sq)            /* the grid squares (4 x 4, 0 = bottom left) of the kit's sound j */
{
  if (S == 4) { sq[0] = j; return 1; }
  int rb = j / 2, c = j % 2, n = 0;                      /* a 2 x 2 kit: each sound a quarter of the pad, as NOISE showed it */
  for (int dr = 0; dr < 2; dr++) for (int dc = 0; dc < 2; dc++) sq[n++] = (2 * rb + dr) * 4 + 2 * c + dc;
  return n;
}
static int kit_build(const char *xml, const char *name)
{
  /* the patches, a pad each, in order (the first = the lowest note = bottom left); each one's sample:
     SampContext KitFolder and SampIndex = the folder's file of that number (patches of the Factory library: silent) */
  int nb = 0, idx[16], kit[16];
  for (const char *b = sstr(xml, "<SynthStringState"); b && nb < 16; nb++) {
    const char *nx = sstr(b + 17, "<SynthStringState");
    idx[nb] = -1; kit[nb] = 0;
    const char *q = sstr(b, "name=\"SampIndex\""); char v[40];
    if (q && (!nx || q < nx) && attr(q, "val", v, sizeof v)) idx[nb] = s2i(v);
    q = sstr(b, "name=\"SampContext\"");
    if (q && (!nx || q < nx) && attr(q, "val", v, sizeof v)) kit[nb] = sstr(v, "Kit") != 0;
    b = nx;
  }
  int S = nb > 4 ? 4 : nb > 0 ? 2 : sstr(name, "2x2") ? 2 : 4;
  L.ksize = S;
  /* SampIndex = the file's number, as it is in every one of the 22 sample kits of Evan's twenty NOISE packs (checked 12-10:
     most count from 001, the Groove kits from 000; a SampIndex with no such file, as pad 15 of Happy Clap Drum Kit, is silent) */
  int best = 0;
  for (int j = 0; j < nb; j++) if (kit[j] && idx[j] >= 0) for (int i = 0; i < kf_n; i++) if (KF[i].nnn == idx[j]) { best++; break; }
  int grp[16];
  for (int j = 0; j < S * S; j++) {
    grp[j] = -1;
    if (best) { if (j < nb && kit[j] && idx[j] >= 0) for (int i = 0; i < kf_n; i++) if (KF[i].nnn == idx[j]) { grp[j] = KF[i].grp; break; } }
    else if (j < kf_groups) grp[j] = j;                  /* (no patch says: the folder's sounds in their order) */
  }
  /* the regions: each sound's samples (its velocity layers) on each of its squares */
  int n = 0; sp_n = 0;
  for (int i = 0; i < 16; i++) tmp.pad[i][0] = 0;
  for (int j = 0; j < S * S; j++) {
    if (grp[j] < 0) continue;
    int sq[4], ns = kit_squares(j, S, sq);
    for (int i = 0; i < kf_n; i++) {
      if (KF[i].grp != grp[j] || sp_n >= FP_PREG) continue;
      int si = sp_n++; join(SP[si].path, L.sfz, KF[i].name);
      for (int k = 0; k < ns && n < FP_PREG; k++) {
        fp_preg *g = &tmp.r[n]; memset(g, 0, sizeof *g);
        g->lokey = g->hikey = (uint8_t)(36 + sq[k]); g->lovel = (uint8_t)KF[i].lo; g->hivel = (uint8_t)KF[i].hi;
        g->track = 0; g->root = (float)(36 + sq[k]);
        reg_sp[n] = (int16_t)si;
        memset(&RX[n], 0, sizeof RX[n]); RX[n].loop = PL_ONESHOT; RX[n].l0 = RX[n].l1 = -1; RX[n].end = -1; RX[n].atk = RX[n].rel = -1;
        if (!tmp.pad[sq[k]][0]) { int c = 0; for (; KF[i].stem[c] && c < 11; c++) { int ch = KF[i].stem[c]; tmp.pad[sq[k]][c] = (char)(ch >= 'a' && ch <= 'z' ? ch - 32 : ch); } tmp.pad[sq[k]][c] = 0; }
        n++;
      }
    }
  }
  return n;
}

/* ---- the plan: what of a sound fits its slot (one velocity layer, shorter samples, half the rate, fewer zones) --- */
static void mark_use(void)
{
  for (int s = 0; s < sp_n; s++) { SI[s].use = 0; SI[s].eff = SI[s].nfr > 0 ? SI[s].nfr : 2 * 44100; }
  for (int s = 0; s < sp_n; s++) {                /* a sample every region of which loops needs only up to its loop's end */
    int all = 1, l1 = 0, any = 0;
    for (int r = 0; r < L.nreg; r++) {
      if (RX[r].drop || reg_sp[r] != s) continue;
      any = 1; SI[s].use = 1;
      int lm = RX[r].loop; if (lm < 0) lm = L.drums ? PL_ONESHOT : RX[r].l1 > RX[r].l0 + 4 && RX[r].l0 >= 0 ? PL_CONT : PL_NONE;
      if (lm == PL_CONT && RX[r].l1 > 0) { if (RX[r].l1 > l1) l1 = RX[r].l1; } else all = 0;
    }
    if (any && all && l1 > 0 && l1 + 2 < SI[s].eff) SI[s].eff = l1 + 2;
  }
}
static int64_t need_at(int cap) { int64_t t = 0; for (int s = 0; s < sp_n; s++) if (SI[s].use) t += cap > 0 && SI[s].eff > cap ? cap : SI[s].eff; return t; }
static int find_cap(int64_t room)                /* the longest a sample may be for all to fit (0x7fffffff: no limit) */
{
  if (need_at(0) <= room) return 0x7fffffff;
  int lo = 1, hi = 1; for (int s = 0; s < sp_n; s++) if (SI[s].use && SI[s].eff > hi) hi = SI[s].eff;
  while (lo < hi) { int m = lo + (hi - lo + 1) / 2; if (need_at(m) <= room) lo = m; else hi = m - 1; }
  return lo;
}
static void one_layer(void)                      /* each zone keeps the layer that holds velocity 96 (else its loudest) */
{
  for (int r = 0; r < L.nreg; r++) {
    if (RX[r].drop) continue;
    int lo = tmp.r[r].lokey, hi = tmp.r[r].hikey, best = r, bs = -1;
    for (int q = r; q < L.nreg; q++) {
      const fp_preg *g = &tmp.r[q]; if (RX[q].drop || g->lokey != lo || g->hikey != hi) continue;
      int sc = g->lovel <= 96 && g->hivel >= 96 ? 1000 : g->hivel; if (sc > bs) { bs = sc; best = q; }
    }
    for (int q = r; q < L.nreg; q++) { const fp_preg *g = &tmp.r[q]; if (q != best && !RX[q].drop && g->lokey == lo && g->hikey == hi) RX[q].drop = 1; }
    tmp.r[best].lovel = 0; tmp.r[best].hivel = 127;
  }
}
static int thin(void)                            /* every other zone goes; the rest share its keys, by their roots */
{
  int ix[FP_PREG], n = 0;
  for (int r = 0; r < L.nreg; r++) if (!RX[r].drop) ix[n++] = r;
  if (n < 6) return 0;
  for (int a = 1; a < n; a++) { int x = ix[a], b = a - 1; while (b >= 0 && tmp.r[ix[b]].root > tmp.r[x].root) { ix[b + 1] = ix[b]; b--; } ix[b + 1] = x; }
  int k = 0;
  for (int i = 0; i < n; i++) { if (i % 2 && i != n - 1) RX[ix[i]].drop = 1; else ix[k++] = ix[i]; }
  for (int j = 0; j < k; j++) {
    fp_preg *g = &tmp.r[ix[j]];
    int lo = j ? (int)((tmp.r[ix[j - 1]].root + g->root) * 0.5f) + 1 : 0, hi = j < k - 1 ? (int)((g->root + tmp.r[ix[j + 1]].root) * 0.5f) : 127;
    g->lokey = (uint8_t)(lo < 0 ? 0 : lo > 127 ? 127 : lo); g->hikey = (uint8_t)(hi < g->lokey ? g->lokey : hi > 127 ? 127 : hi);
  }
  return 1;
}
static void fit_say(const char *w) { if (L.fit[0]) scat(L.fit, ", ", sizeof L.fit); scat(L.fit, w, sizeof L.fit); }
static void plan(void)
{
  const int64_t B = PK_SLOTN - 64;               /* (a little for the decimation's rounding) */
  int rate = 44100; for (int s = 0; s < sp_n; s++) if (SI[s].nrate > 0) { rate = SI[s].nrate; break; }
  L.dec = 1; L.cap = 0; L.fit[0] = 0;
  mark_use(); if (need_at(0) <= B) return;
  int multi = 0; for (int r = 0; r < L.nreg; r++) if (tmp.r[r].lovel > 1 || tmp.r[r].hivel < 127) { multi = 1; break; }
  if (multi) { one_layer(); mark_use(); fit_say("1 LAYER"); if (need_at(0) <= B) return; }
  int looped = 0, used = 0;                       /* a sustained set (its samples loop): its loops stay whole */
  for (int s = 0; s < sp_n; s++) if (SI[s].use) { used++; if (SI[s].nfr > 0 && SI[s].eff < SI[s].nfr) looped++; }
  int c, thinned = 0;
  if (looped * 2 > used && !L.drums) {
    L.dec = 2; fit_say("HALF RATE");
    while (need_at(0) > 2 * B && thin()) { mark_use(); thinned = 1; }
    if (thinned) fit_say("FEWER ZONES");
    if (need_at(0) <= 2 * B) return;
    c = find_cap(2 * B);
    if (c >= rate / 2) { L.cap = c; fit_say("SHORTER"); return; }
  } else {
    c = find_cap(B);
    if (c >= 4 * rate) { L.cap = c; fit_say("SHORTER"); return; }
    L.dec = 2; fit_say("HALF RATE");
    c = find_cap(2 * B);
    if (c >= 2 * rate) { L.cap = c == 0x7fffffff ? 0 : c; if (L.cap) fit_say("SHORTER"); return; }
    while (!L.drums && find_cap(2 * B) < rate * 3 / 2 && thin()) { mark_use(); thinned = 1; }
    if (thinned) fit_say("FEWER ZONES");
    c = find_cap(2 * B);
    if (c >= rate / 2) { L.cap = c == 0x7fffffff ? 0 : c; if (L.cap) fit_say("SHORTER"); return; }
  }
  L.dec = 4; c = find_cap(4 * B); L.cap = c == 0x7fffffff ? 0 : c;
  L.fit[0] = 0; if (multi) fit_say("1 LAYER"); fit_say("QUARTER RATE"); if (thinned) fit_say("FEWER ZONES"); if (L.cap) fit_say("SHORTER");
}

static void load_begin(int slot, int kind, const char *sfz, const char *col, const char *pre, int drums, const char *name)
{
  memset(&L, 0, sizeof L);
  L.slot = slot; L.kind = kind; L.drums = drums; scpy(L.dir, packdir, sizeof L.dir);
  scpy(L.sfz, sfz, sizeof L.sfz); scpy(L.col, col, sizeof L.col); scpy(L.pre, pre, sizeof L.pre);
  memset(&tmp, 0, sizeof tmp);
  for (int r = 0; r < FP_PREG; r++) RX[r].drop = 0;
  scpy(tmp.name, name, sizeof tmp.name); scpy(L.name, name, sizeof L.name);   /* (tmp.name: the screen's 23; L.name: whole, to find it again) */
  tmp.cat = CAT_KEYS; tmp.drums = drums; tmp.cut = 132; tmp.scut = 18; tmp.pcut = 6; tmp.vcut = 10; tmp.pamp = 0.4f; tmp.atk = 0.002f; tmp.rel = 0.35f; tmp.gain = 0.9f;
  pk.busy = 1; pk.slot = slot; pk.progress = 0; say("LOADING");
  if (kind == PF_EQUATOR) { rd_start(L.pre, tbuf, PK_TEXT); L.step = L_PRESET; }
  else if (kind == PF_KIT) { kf_n = 0; L.step = L_KDIR; }
  else { rd_start(L.sfz, tbuf, PK_TEXT); L.step = L_SFZ; }
}
static void load_fail(const char *why) { L.step = L_IDLE; pk.busy = 0; say(why); }
static int cat_from(const char *s)              /* a sound's kind, from its name or tags */
{
  char t[64]; int i = 0; for (; s[i] && i < 63; i++) t[i] = (char)lc(s[i]); t[i] = 0;
  if (sstr(t, "bass")) return CAT_BASS;
  if (sstr(t, "pad") || sstr(t, "string") || sstr(t, "choir")) return CAT_PAD;
  if (sstr(t, "lead") || sstr(t, "solo")) return CAT_LEAD;
  return CAT_KEYS;
}
static void ps_remember(int slot);
static void after_regions(void)                 /* the colours next, then the slot is freed */
{
  if (L.col[0]) { rd_start(L.col, tbuf, PK_TEXT); L.step = L_COLOURS; } else L.step = L_FREE;
}
static void finish(void)
{
  fp_pack_info *pi = &fp_pk[L.slot];
  /* loudness: the loudest sample at 0.9 (velocity layers keep their difference), then each region's own volume */
  int peak = L.peak > 0 ? L.peak : 1;           /* (each decode kept its own: no pass over the slot here) */
  float norm = 0.9f * 32767.0f / (float)peak; if (norm > 8.0f) norm = 8.0f;
  int lo = 127, hi = 0;
  for (int r = 0; r < L.nreg; r++) {
    fp_preg *g = &tmp.r[r]; int s = reg_sp[r];
    if (RX[r].drop || !SI[s].ok) { g->len = 0; continue; }
    float d = (float)L.dec;
    int ofs = RX[r].ofs > 0 ? (int)((float)RX[r].ofs / d) : 0, len = SI[s].len;
    if (RX[r].end > 0 && (int)((float)RX[r].end / d) < len) len = (int)((float)RX[r].end / d);
    if (ofs >= len) ofs = 0;
    g->off = SI[s].off + ofs; g->len = len - ofs; g->rate = (float)SI[s].rate / d;
    int l0 = RX[r].l0 >= 0 ? (int)((float)RX[r].l0 / d) : SI[s].loop0, l1 = RX[r].l1 >= 0 ? (int)((float)RX[r].l1 / d) + 1 : SI[s].loop1;
    g->loop0 = l0 - ofs; g->loop1 = l1 - ofs;
    int lm = RX[r].loop;
    if (lm < 0) lm = (L.drums ? PL_ONESHOT : (g->loop1 > g->loop0 + 4 && g->loop0 >= 0 ? PL_CONT : PL_NONE));   /* (SFZ: a file's own loop loops) */
    if ((lm == PL_CONT || lm == PL_SUST) && (g->loop0 < 0 || g->loop1 > g->len || g->loop1 <= g->loop0 + 4)) lm = PL_NONE;   /* (a loop cut off by the fit) */
    g->loop = (uint8_t)lm;
    float vol = RX[r].vol; if (vol > 12) vol = 12; if (vol < -60) vol = -60;
    g->gain = norm * vd_exp2(vol * (1.0f / 6.0206f));
    if (RX[r].atk >= 0) tmp.atk = RX[r].atk;
    if (RX[r].rel >= 0 && !L.drums) tmp.rel = RX[r].rel < 0.03f ? 0.03f : RX[r].rel > 6 ? 6 : RX[r].rel;
    if (g->lokey < lo) lo = g->lokey; if (g->hikey > hi) hi = g->hikey;
  }
  if (L.lift > 0 && !L.drums) { tmp.rel *= 1.0f + L.lift; if (tmp.rel > 6) tmp.rel = 6; }
  /* drop the regions with no sample, keep the order */
  int k = 0; for (int r = 0; r < L.nreg; r++) if (tmp.r[r].len > 0) tmp.r[k++] = tmp.r[r];
  tmp.n = k;
  if (!k) { load_fail("NO SAMPLES FOUND"); return; }
  int S = 0;
  if (L.drums && L.kind == PF_KIT) S = L.ksize;  /* (a .Multisynth kit: its regions are on their squares already) */
  else if (L.drums) {                             /* an .sfz kit: its regions onto the 16 pads, lowest note first (pad 0 bottom left) */
    fp_preg sorted[FP_PREG]; int ns = 0;
    for (int r = 0; r < k; r++) sorted[ns++] = tmp.r[r];
    for (int a = 1; a < ns; a++) { fp_preg x = sorted[a]; int b = a - 1; while (b >= 0 && sorted[b].lokey > x.lokey) { sorted[b + 1] = sorted[b]; b--; } sorted[b + 1] = x; }
    int pad = 0, last = -1; tmp.n = 0;
    for (int r = 0; r < ns && pad < 16; r++) {
      if (sorted[r].lokey != last) { if (last >= 0) pad++; last = sorted[r].lokey; }
      if (pad >= 16) break;
      fp_preg g = sorted[r]; g.lokey = g.hikey = (uint8_t)(36 + pad); g.track = 0; tmp.r[tmp.n++] = g;
    }
    for (int i = 0; i < 16; i++) tmp.pad[i][0] = 0;
    S = 4;
  } else {
    tmp.cat = cat_from(tmp.name);
    int mid = (lo + hi) / 2;                      /* the grid's middle (C4) into the sound's: whole octaves */
    int sh = mid - 60; tmp.shift = (sh >= 0 ? (sh + 6) / 12 : -((-sh + 6) / 12)) * 12;
  }
  /* the slot is free (its voices stopped when this began): in it goes, with its colours */
  *pi = tmp;
  fp_pk_pcm = pool;
  int sl = L.slot;
  pk.sncol[sl] = L.ncol; for (int i = 0; i < L.ncol; i++) pk.scol[sl][i] = L.colv[i];
  pk.ksize[sl] = S;
  /* a kit: each square's colour (NOISE's list: entry 0 = top left). 16 colours: one a square; 4: one a quarter (a 2 x 2 kit,
     also the ones whose .Multisynth has 16 patches, played as 16 squares) */
  int CS = !S ? 0 : L.ncol >= 16 ? 4 : L.ncol >= 4 ? 2 : 0;
  for (int sq = 0; sq < 16; sq++) {
    int j = CS == 4 ? sq : (sq / 8) * 2 + (sq % 4) / 2, ci = CS ? (CS - 1 - j / CS) * CS + j % CS : 0;
    pk.sqcol[sl][sq] = CS ? L.colv[ci] & 0xffffffu : 0;
  }
  scpy(pk.fit[sl], L.fit, sizeof pk.fit[sl]);
  sgen[sl] = gen_next++;
  fp_pack_ready(sl, sgen[sl]);
  pk.loaded[sl] = 1; scpy(pk.sname[sl], L.name, PK_NAME); pk.sdrums[sl] = L.drums;
  ps_remember(sl);
  L.step = L_IDLE; pk.busy = 0; pk.progress = 1;
  char m[64]; scpy(m, "LOADED", sizeof m); if (L.fit[0]) { scat(m, " (", sizeof m); scat(m, L.fit, sizeof m); scat(m, ")", sizeof m); }
  say(m);
}
static void load_step(void)
{
  switch (L.step) {
  case L_PRESET: {                                /* an Equator preset: its five dimensions, and which sample set it plays */
    int r = rd_step(); if (!r) return;
    if (r < 0) { load_fail("CANNOT READ THE PRESET"); return; }
    tbuf[rd.got] = 0; parse_equator(tbuf);
    char set[160];
    if (!equator_sampler(tbuf, set, sizeof set)) { load_fail("SYNTH ONLY: NO SAMPLES"); return; }
    char rel[VIBE_MEDIA_PATH]; set_sfz(rel, sizeof rel, set); join(L.sfz, L.dir, rel);
    rd_start(L.sfz, tbuf, PK_TEXT); L.step = L_SFZ;
    return; }
  case L_SFZ: {
    int r = rd_step(); if (!r) return;
    if (r < 0) { load_fail(rd.big ? "ITS .SFZ IS TOO BIG" : L.kind == PF_EQUATOR ? "SAMPLES NOT IN THIS PACK" : "NO .SFZ FOR THIS SOUND"); return; }
    tbuf[rd.got] = 0;
    char d[VIBE_MEDIA_PATH]; dir_of(d, L.sfz);
    L.nreg = parse_sfz(tbuf, d);
    if (!L.nreg) { load_fail("NO SAMPLES IN THE .SFZ"); return; }
    after_regions();
    return; }
  case L_KDIR: {                                  /* a kit: the samples of its .resources folder */
    int r = vibe_media_list(L.sfz, 0, lbuf, sizeof lbuf - 1);
    if (r == VIBE_MEDIA_PENDING) return;
    if (r < 0) { load_fail("SYNTH KIT: NO SAMPLES"); return; }
    lbuf[r] = 0; kf_n = 0;
    for (char *l = lbuf; *l; ) {
      char *e = l; while (*e && *e != '\n') e++;
      if (l[0] == 'f') {
        char *nm = l; int f = 0; while (*nm && *nm != '\n' && f < 2) { if (*nm == '\t') f++; nm++; }
        char name[128]; int i = 0; while (nm[i] && nm[i] != '\n' && i < 127) { name[i] = nm[i]; i++; } name[i] = 0;
        kit_file(name);
      }
      l = *e ? e + 1 : e;
    }
    if (!kf_n) { load_fail("SYNTH KIT: NO SAMPLES"); return; }
    kit_sort();
    rd_start(L.pre, fbuf, PK_FILE - 1); L.step = L_KXML;
    return; }
  case L_KXML: {
    int r = rd_step(); if (!r) return;
    if (r > 0) fbuf[rd.got] = 0; else fbuf[0] = 0;
    L.nreg = kit_build((const char *)fbuf, L.name);
    if (!L.nreg) { load_fail("NO SAMPLES IN THIS KIT"); return; }
    after_regions();
    return; }
  case L_COLOURS: {
    int r = rd_step(); if (!r) return;
    L.ncol = 0;
    if (r > 0) { tbuf[rd.got] = 0; pk_preset p; parse_colours(tbuf, &p); L.ncol = p.ncol; for (int i = 0; i < p.ncol; i++) L.colv[i] = p.col[i]; }
    L.step = L_FREE; return; }
  case L_FREE:                                    /* the slot's old sound goes: the engine stops its voices, then the room is ours */
    if (!L.wait) { fp_pk_gen[L.slot] = 0; pk.loaded[L.slot] = 0; lv_forget(L.slot); L.blocks = (uint32_t)fp_st.blocks; }
    L.wait++;
    if (fp_pk_ack[L.slot] != 0 && !(L.wait > 30 && (uint32_t)fp_st.blocks == L.blocks)) return;   /* (no audio running: nothing plays it) */
    for (int s2 = 0; s2 < sp_n; s2++) { SI[s2].nrate = 0; SI[s2].nfr = 0; SI[s2].bpf = 0; SI[s2].ok = 0; }
    L.si = 0; L.step = L_SIZE;
    return;
  case L_SIZE: {                                  /* each sample's length from its header: how much room the sound wants */
    int left = 0;
    for (int s = 0, asked = 0; s < sp_n && asked < 48; s++) {   /* (all asked side by side: the host fetches them together) */
      if (SI[s].nrate < 0) continue;              /* (nrate -1: this one is answered) */
      asked++;
      uint64_t b = 0; int64_t t = 0; int st = vibe_media_stat(SP[s].path, &b, &t);
      if (st == VIBE_MEDIA_PENDING) { left++; continue; }
      int rate = 0, bpf = 0, fr = 0;
      if (st == 1) {
        int want = b < 4096 ? (int)b : 4096;
        int r = vibe_media_read(SP[s].path, 0, fbuf, want);
        if (r == VIBE_MEDIA_PENDING) { left++; continue; }
        fr = r > 0 ? frames_of(fbuf, r, &rate, &bpf) : 0;
      }
      SI[s].nfr = fr; SI[s].bpf = bpf; SI[s].nrate = -1; SI[s].ok = rate;   /* (the rate waits in ok until all are in) */
    }
    int done = 0; for (int s = 0; s < sp_n; s++) if (SI[s].nrate < 0) done++;
    pk.progress = 0.1f * (float)done / (float)(sp_n ? sp_n : 1);
    if (left || done < sp_n) return;
    for (int s = 0; s < sp_n; s++) { SI[s].nrate = SI[s].ok; SI[s].ok = 0; }
    plan();
    L.si = 0; L.used = 0; L.step = L_FILE;
    while (L.si < sp_n && !SI[L.si].use) SI[L.si++].ok = 0;
    if (L.si < sp_n) goto file_next;
    return; }
  case L_FILE: {
    if (L.si >= sp_n) { finish(); return; }
    int r = rd_step(); if (!r) return;
    SI[L.si].ok = 0;
    if (r > 0) {
      int rate = 0, fr = 0, l0 = -1, l1 = -1, s = L.si;
      int lim = SI[s].nfr > 0 ? SI[s].eff : 0; SI[s].cut = 0;
      if (L.cap > 0 && SI[s].nfr > 0 && lim > L.cap) { lim = L.cap; SI[s].cut = 1; }
      if (dc_start(fbuf, rd.got, L.slot * PK_SLOTN + L.used, L.dec, lim, &rate, &fr, &l0, &l1)) {
        dc.lim = (L.slot + 1) * PK_SLOTN; dc.cut = SI[s].cut;
        SI[s].off = L.slot * PK_SLOTN + L.used; SI[s].rate = rate;
        SI[s].loop0 = l0 >= 0 ? l0 / L.dec : -1; SI[s].loop1 = l1 >= 0 ? l1 / L.dec : -1;
        L.step = L_DECODE; return;
      }
    }
    L.si++;
    while (L.si < sp_n && !SI[L.si].use) SI[L.si++].ok = 0;
    goto file_next; }
  case L_DECODE: {
    int r = dc_step(PK_SLICE);
    if (!r) return;
    if (dc.cut) dc_fade(SI[L.si].rate);
    if (dc.peak > L.peak) L.peak = dc.peak;
    SI[L.si].len = dc.out; SI[L.si].ok = dc.out > 0; L.used += dc.out;
    L.si++; pk.progress = 0.1f + 0.9f * (float)L.si / (float)(sp_n ? sp_n : 1);
    if (L.used >= PK_SLOTN - 16) { while (L.si < sp_n) SI[L.si++].ok = 0; }
    while (L.si < sp_n && !SI[L.si].use) SI[L.si++].ok = 0;
    L.step = L_FILE;
    if (L.si < sp_n) goto file_next;
    return; }
  default: return;
  }
  return;
file_next:                                      /* the next sample's file: only as much of it as the plan keeps */
  if (L.si < sp_n) {
    int s = L.si; int64_t want = PK_FILE;
    if (SI[s].nfr > 0 && SI[s].bpf > 0) { int f = L.cap > 0 && SI[s].eff > L.cap ? L.cap : SI[s].eff; int64_t w = 16384 + (int64_t)f * SI[s].bpf * 9 / 8; if (w < want) want = w; }
    rd_head(SP[s].path, fbuf, (int)want);
  }
}

/* ---- the pack's manifest (opened from the browser), then each sound looked at: its colours, whether it has samples - */
static void man_next(void) { man_i++; man_sub = 0; }
static void man_step(void)
{
  if (man_state == 1) {                        /* the folder's .manifest */
    int r = vibe_media_list(packdir, 0, lbuf, sizeof lbuf - 1);
    if (r == VIBE_MEDIA_PENDING) return;
    man_state = 0; if (r < 0) return;
    lbuf[r] = 0;
    for (char *l = lbuf; *l; ) {
      char *e = l; while (*e && *e != '\n') e++;
      if (l[0] == 'f') {
        char *nm = l; int f = 0; while (*nm && *nm != '\n' && f < 2) { if (*nm == '\t') f++; nm++; }
        char name[200]; int i = 0; while (nm[i] && nm[i] != '\n' && i < 199) { name[i] = nm[i]; i++; } name[i] = 0;
        if (ends_ci(name, ".manifest")) { join(man_path, packdir, name); rd_start(man_path, tbuf, PK_TEXT); man_state = 2; stem(pk.pack, name, PK_NAME); return; }
      }
      l = *e ? e + 1 : e;
    }
    return;
  }
  if (man_state == 2) {
    int r = rd_step(); if (!r) return;
    man_state = 0; if (r < 0) { say("CANNOT READ THE MANIFEST"); return; }
    tbuf[rd.got] = 0; parse_manifest(tbuf);
    man_i = 0; man_sub = 0; man_state = pk.np ? 3 : 0;
    return;
  }
  if (man_state != 3) return;
  if (L.step != L_IDLE) return;                /* (a load uses the reader: the look waits) */
  if (man_i >= pk.np) { man_state = 0; return; }
  pk_preset *p = &pk.p[man_i]; pk_files *f = &PF[man_i];
  char path[VIBE_MEDIA_PATH];
  switch (man_sub) {
  case 0:
    if (f->colours[0]) { join(path, packdir, f->colours); rd_start(path, tbuf, PK_TEXT); man_sub = 1; } else man_sub = 2;
    return;
  case 1: {
    int r = rd_step(); if (!r) return;
    if (r > 0) { tbuf[rd.got] = 0; parse_colours(tbuf, p); if (p->ncol >= 4) p->drums = 1; }
    man_sub = 2; return; }
  case 2:
    if (p->ok != PKS_UNKNOWN) { man_next(); return; }
    if (f->kind == PF_EQUATOR) { join(path, packdir, f->preset); rd_start(path, tbuf, PK_TEXT); man_sub = 3; }
    else if (f->kind == PF_KIT) man_sub = 5;
    else { p->ok = PKS_SYNTH; man_next(); }
    return;
  case 3: {                                    /* an Equator preset: the sampler switched on names its set */
    int r = rd_step(); if (!r) return;
    char set[160];
    if (r > 0) { tbuf[rd.got] = 0; if (equator_sampler(tbuf, set, sizeof set)) { set_sfz(f->sfz, sizeof f->sfz, set); man_sub = 4; return; } p->ok = PKS_SYNTH; }
    else p->ok = PKS_ELSEWHERE;
    man_next(); return; }
  case 4: {                                    /* is the set in the pack? (some name Equator's own library) */
    join(path, packdir, f->sfz); uint64_t b = 0; int64_t t = 0;
    int st = vibe_media_stat(path, &b, &t); if (st == VIBE_MEDIA_PENDING) return;
    p->ok = st == 1 ? PKS_OK : PKS_ELSEWHERE; man_next(); return; }
  case 5: {                                    /* a kit: samples in <kit>.resources, or synth patches only */
    join(path, packdir, f->preset); scat(path, ".resources", sizeof path);
    int r = vibe_media_list(path, 0, lbuf, sizeof lbuf - 1); if (r == VIBE_MEDIA_PENDING) return;
    p->ok = PKS_SYNTH;
    if (r > 0) {
      lbuf[r] = 0;
      for (char *l = lbuf; *l && p->ok != PKS_OK; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char *nm = l; int fq = 0; while (*nm && *nm != '\n' && fq < 2) { if (*nm == '\t') fq++; nm++; }
        char name[128]; int i = 0; while (nm[i] && nm[i] != '\n' && i < 127) { name[i] = nm[i]; i++; } name[i] = 0;
        if (l[0] == 'f' && is_audio(name)) p->ok = PKS_OK;
        l = *e ? e + 1 : e;
      }
    }
    man_next(); return; }
  default: man_next(); return;
  }
}

/* ---- each slot's sound again after a restart: fingerpaint.packs (the pack's folder and the sound's name, or an .sfz) - */
#define PS_MAGIC 0x31534B50u                      /* "PKS1" */
#define PS_PATH  320
typedef struct { char dir[PS_PATH], name[PK_NAME], sfz[PS_PATH]; } pk_saved;
static struct { uint32_t magic, sum; pk_saved s[FP_PACKS]; } ps;
static int rs_slot = FP_PACKS, rs_state;           /* the restore: the slot it is at (FP_PACKS: none), 1 the pack opening, 2 loading */
static uint32_t ps_sum(void) { uint32_t h = 2166136261u; const uint8_t *b = (const uint8_t *)ps.s; for (size_t i = 0; i < sizeof ps.s; i++) { h ^= b[i]; h *= 16777619u; } return h; }
static void ps_save(void) { ps.magic = PS_MAGIC; ps.sum = ps_sum(); vibe_store_write("fingerpaint.packs", &ps, (int)sizeof ps); }
static void ps_remember(int slot)                  /* (a sound just loaded into slot) */
{
  pk_saved *e = &ps.s[slot]; memset(e, 0, sizeof *e);
  if (L.kind == PF_SFZ && pk.preset < 0) { if (slen(L.sfz) < PS_PATH) scpy(e->sfz, L.sfz, PS_PATH); }
  else if (slen(L.dir) < PS_PATH) { scpy(e->dir, L.dir, PS_PATH); scpy(e->name, L.name, PK_NAME); }
  ps_save();
}
int pk_saved_slot(int slot) { return slot >= 0 && slot < FP_PACKS && (ps.s[slot].name[0] || ps.s[slot].sfz[0] || pk.live[slot]); }
static void restore_step(void)
{
  if (rs_state == 1) {                              /* the pack is open and its sounds looked at: the one by its name */
    if (man_state) return;
    rs_state = 0;
    for (int i = 0; i < pk.np; i++) if (!scmp(pk.p[i].name, ps.s[rs_slot].name)) { if (pk_load(rs_slot, i)) rs_state = 2; break; }
    if (rs_state != 2) rs_slot++;
    return;
  }
  if (rs_state == 2) { if (!pk.busy) { rs_state = 0; rs_slot++; } return; }
  while (rs_slot < FP_PACKS && (pk.loaded[rs_slot] || !pk_saved_slot(rs_slot))) rs_slot++;
  if (rs_slot >= FP_PACKS) return;
  pk_saved *e = &ps.s[rs_slot];
  if (e->sfz[0]) {
    char c[VIBE_MEDIA_PATH]; scpy(c, e->sfz, sizeof c); int k = slen(c); if (k > 3) { c[k - 3] = 0; scat(c, "colours", sizeof c); }
    char nm[PK_NAME]; stem(nm, e->sfz, PK_NAME);
    pk.preset = -1; load_begin(rs_slot, PF_SFZ, e->sfz, c, "", 0, nm); rs_state = 2;
    return;
  }
  scpy(packdir, e->dir, sizeof packdir); scpy(cur, e->dir, sizeof cur); list_want = 1;
  pk.np = 0; pk.pack[0] = 0; man_state = 1; rs_state = 1;
}

/* ---- what the rest of the firmware calls ----------------------------------------------------------------------- */
void pk_init(float sample_rate)
{
  memset(&pk, 0, sizeof pk); cur[0] = 0; list_want = 1; fp_pk_pcm = pool; char b[8]; vibe_media_sources(b, 0);
  int got = vibe_store_read("fingerpaint.packs", &ps, (int)sizeof ps);
  if (got != (int)sizeof ps || ps.magic != PS_MAGIC || ps.sum != ps_sum()) memset(&ps, 0, sizeof ps);
  for (int k = 0; k < FP_PACKS; k++) { ps.s[k].dir[PS_PATH - 1] = ps.s[k].sfz[PS_PATH - 1] = ps.s[k].name[PK_NAME - 1] = 0; }
  rs_slot = 0; rs_state = 0;                        /* (it starts once the host has its sources) */
  lv_init(sample_rate);                             /* LIVE: its rate, and the takes kept in the store */
}
void pk_media_event(int id)
{
  if (id == VIBE_MEDIA_EV_SOURCES) { if (!cur[0]) list_want = 1; if (rs_slot >= FP_PACKS) { rs_slot = 0; rs_state = 0; } }   /* (a card came: what is still missing loads) */
}
void pk_tick(void)
{
  if (L.step != L_IDLE) {                      /* a load: a few quick steps and one decode slice a frame (draw_max_ms stays low) */
    for (int k = 0, d = 0; k < 8 && L.step != L_IDLE; k++) { if (L.step == L_DECODE && d++ == 1) break; load_step(); }
    return;
  }
  lv_tick(); if (lv_working()) return;           /* (LIVE: a take found and put in, a step a frame) */
  if (list_want) { list_read(); if (list_want) return; }   /* (the folder shows first, then the pack's sounds are looked at) */
  if (man_state) for (int k = 0; k < 8 && man_state && L.step == L_IDLE; k++) man_step();
  if (pk.ready && rs_slot < FP_PACKS && L.step == L_IDLE) restore_step();
}
void pk_enter(int row)
{
  if (row < 0 || row >= pk.n || pk.busy) return;
  pk_entry *e = &pk.e[row];
  if (e->kind == PKE_UP) { pk_up(); return; }
  if (e->kind == PKE_SFZ) return;
  char d[VIBE_MEDIA_PATH];
  if (!cur[0]) scpy(d, e->name, sizeof d); else join(d, cur, e->name);
  scpy(cur, d, sizeof cur); list_want = 1;
  /* a pack? its manifest is read (the browser still shows the folder's own .sfz files) */
  scpy(packdir, cur, sizeof packdir); pk.np = 0; pk.pack[0] = 0; man_state = 1;
}
void pk_up(void)
{
  if (pk.np || man_state) { pk.np = 0; pk.pack[0] = 0; man_state = 0; }   /* out of the pack, back to its folder's folder */
  if (!cur[0]) return;
  int k = slen(cur); while (k > 0 && cur[k - 1] != '/') k--;
  cur[k > 0 ? k - 1 : 0] = 0; list_want = 1;
}
int pk_load(int slot, int preset)
{
  if (pk.busy || slot < 0 || slot >= FP_PACKS || preset < 0 || preset >= pk.np) return 0;
  const pk_preset *pp = &pk.p[preset]; const pk_files *f = &PF[preset];
  if (pp->ok == PKS_SYNTH) { say(pp->drums ? "SYNTH KIT: NO SAMPLES" : "SYNTH ONLY: NO SAMPLES"); return 0; }
  if (pp->ok == PKS_ELSEWHERE) { say("SAMPLES NOT IN THIS PACK"); return 0; }
  char s[VIBE_MEDIA_PATH] = { 0 }, c[VIBE_MEDIA_PATH] = { 0 }, p[VIBE_MEDIA_PATH] = { 0 };
  if (f->colours[0]) join(c, packdir, f->colours);
  if (f->preset[0]) join(p, packdir, f->preset);
  if (f->kind == PF_KIT) { scpy(s, p, sizeof s); scat(s, ".resources", sizeof s); }
  else if (f->kind == PF_SFZ) join(s, packdir, f->sfz);
  else if (f->kind != PF_EQUATOR) { say("NO SAMPLES"); return 0; }
  pk.preset = preset;
  load_begin(slot, f->kind, s, c, p, f->kind == PF_KIT, pp->name);
  return 1;
}
int pk_load_sfz(int slot, int row)
{
  if (pk.busy || slot < 0 || slot >= FP_PACKS || row < 0 || row >= pk.n || pk.e[row].kind != PKE_SFZ) return 0;
  char s[VIBE_MEDIA_PATH], nm[PK_NAME]; join(s, cur, pk.e[row].name); stem(nm, pk.e[row].name, PK_NAME);
  /* a NOISE-style neighbour: <name>.colours beside it */
  char c[VIBE_MEDIA_PATH]; scpy(c, s, sizeof c); c[slen(c) - 3] = 0; scat(c, "colours", sizeof c);
  pk.preset = -1;
  load_begin(slot, PF_SFZ, s, c, "", 0, nm);
  return 1;
}

/* ---- LIVE (1.5): a take from IN 1 into a slot -----------------------------------------------------------------------
 * The audio flow (pk_live_audio) listens: a take begins when IN 1 rises over three times what it heard before it (and
 * over -38 dBFS), with the 60 ms before that; it ends after 0.6 s under -28 dB of its loudest, at 8 s, or when asked.
 * It is kept as it came, at up to 64 kHz (a faster host: every 2nd or 4th frame, averaged). The control flow (pk_tick,
 * a step a frame) then trims it, finds its pitch (YIN: the median of the windows sure of one) and, where it holds one
 * note, loops a whole number of its periods in its steady part with a cross-fade baked in, so a held key holds it.
 * Normalised, it goes into the slot the way a pack's sound goes in (the handshake in fpm_engine.h), and into the store.
 * The audio flow writes lv_buf only while it takes; the control flow reads it only once the take is done (lv_done). */
#define LV_RMAX  64000                  /* the take's rate at most */
#define LV_MAX   (LV_SECS * LV_RMAX)
#define LV_PRE   4096                   /* the ring before a take (60 ms of it are kept) */
#define LV_HOP   200                    /* the envelope's frames a second (5 ms each) */
#define LV_WAVE  112                    /* columns of the take's outline */
static float lv_buf[LV_MAX + LV_PRE], lv_ring[LV_PRE];
/* the control flow writes these, the audio flow reads them: a command and its number (only the newest counts) */
static volatile int lv_cmd; static volatile uint32_t lv_seq;
/* the audio flow writes these, the control flow reads them */
static volatile uint32_t lv_ack, lv_done;   /* the last command it took; +1 for each take it finished */
static volatile int lv_st, lv_why, lv_noin;
static volatile int32_t lv_n;
static volatile float lv_lvl, lv_thr;
/* the audio flow's own */
static uint32_t la_seq; static int la_dec = 1, la_k, la_rate = 48000;
static float la_sr = 48000.0f, la_acc, la_floor, la_maxp, la_line, la_fall;
static int32_t la_w, la_t, la_quiet, la_noin, la_cap, la_hear;
enum { LW_NONE, LW_QUIET, LW_FULL, LW_ASKED, LW_NOTHING, LW_CANCEL, LW_GONE };

static void la_done(int why) { lv_why = why; lv_st = LV_OFF; __atomic_thread_fence(__ATOMIC_RELEASE); lv_done = lv_done + 1u; }   /* (every
                                                        end: a take, nothing heard, called off) */
void pk_live_audio(const float *in, int frames)
{
  if (frames <= 0) return;
  float bp = 0.0f;
  if (in) for (int i = 0; i < frames; i++) { float a = in[i] < 0.0f ? -in[i] : in[i]; if (a > bp && a <= 4.0f) bp = a; }   /* (a
                                                        host's NaN or infinity counts as nothing: it starts no take) */
  { float f = 1.0f - (float)frames * la_fall; f = lv_lvl * (f > 0.0f ? f : 0.0f); lv_lvl = bp > f ? bp : f; }
  uint32_t s = lv_seq;
  if (s != la_seq) {                                 /* a command: listen, or stop (or call it off) */
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    la_seq = s;
    int c = lv_cmd;
    if (c == 1 && lv_st == LV_OFF) { la_w = 0; la_k = 0; la_acc = 0.0f; la_t = 0; la_noin = 0; lv_noin = 0; la_floor = 0.0f; la_hear = 0; lv_n = 0; lv_why = LW_NONE; lv_st = LV_LISTEN; }
    else if (c == 2) { if (lv_st == LV_LISTEN) la_done(LW_CANCEL); else if (lv_st == LV_TAKE) la_done(LW_ASKED); }
    lv_ack = s;
  }
  int st = lv_st;
  if (st != LV_LISTEN && st != LV_TAKE) return;
  la_t += frames;
  if (!in) {                                         /* no IN 1 (a browser waiting for its permission, a DAW's empty sidechain) */
    la_noin += frames; lv_noin = la_noin > (int32_t)(0.5f * la_sr);
    la_hear = 0; la_floor = 0.0f;                   /* (when it comes: the room heard again first) */
    if (st == LV_TAKE) la_done(LW_GONE);
    else if (la_t > (int32_t)(30.0f * la_sr)) la_done(LW_NOTHING);
    return;
  }
  la_noin = 0; lv_noin = 0;
  int32_t n = lv_n;
  for (int i = 0; i < frames; i++) {
    la_acc += in[i];
    if (++la_k < la_dec) continue;
    float y = la_acc / (float)la_dec; la_acc = 0.0f; la_k = 0;
    if (!(y >= -4.0f && y <= 4.0f)) y = 0.0f;
    if (st == LV_LISTEN) lv_ring[(uint32_t)la_w++ % LV_PRE] = y;
    else if (n < la_cap) lv_buf[n++] = y;
  }
  if (st == LV_LISTEN) {
    la_hear += frames;
    if (la_hear <= (int32_t)(0.1f * la_sr)) { if (bp > la_floor) la_floor = bp < 0.05f ? bp : 0.05f; return; }   /* (what the
                                                        room sounds like first: IN 1's first 100 ms take nothing, also
                                                        when a browser lets the microphone in later) */
    float thr = 3.0f * la_floor; if (thr < 0.012f) thr = 0.012f; if (thr > 0.3f) thr = 0.3f;
    lv_thr = thr;
    if (bp > thr) {                                  /* it hears you: the take begins, with what came just before */
      int32_t pre = (int32_t)(0.06f * (float)la_rate) + frames / la_dec + 1;
      if (pre > LV_PRE) pre = LV_PRE; if (pre > la_w) pre = la_w;
      n = 0; for (int32_t j = la_w - pre; j < la_w; j++) lv_buf[n++] = lv_ring[(uint32_t)j % LV_PRE];
      la_cap = n + LV_SECS * la_rate; if (la_cap > LV_MAX + LV_PRE) la_cap = LV_MAX + LV_PRE;
      la_maxp = bp; la_line = thr; la_quiet = 0; la_t = 0; lv_n = n; lv_st = LV_TAKE;
      return;
    }
    la_floor += (bp - la_floor) * (float)frames / (0.5f * la_sr);
    if (la_t > (int32_t)(30.0f * la_sr)) la_done(LW_NOTHING);
    return;
  }
  lv_n = n;
  if (bp > la_maxp) la_maxp = bp;
  float q = la_line * 0.6f; if (la_maxp * 0.04f > q) q = la_maxp * 0.04f;
  la_quiet = bp < q ? la_quiet + frames : 0;
  if (n >= la_cap) la_done(LW_FULL);
  else if (la_quiet > (int32_t)(0.6f * la_sr) && la_t > (int32_t)(0.3f * la_sr)) la_done(LW_QUIET);
}

/* ---- the control flow's part: what it says, the take found and shaped, into the slot -------------------------------- */
static int lv_asked;
static uint32_t lv_seen;                             /* the takes it has looked at */
static void lv_say(const char *s) { scpy(pk.lmsg, s, sizeof pk.lmsg); pk.lmsg_seq++; }
static void lv_send(int c) { lv_cmd = c; __atomic_thread_fence(__ATOMIC_RELEASE); lv_seq = lv_seq + 1u; }
enum { LS_IDLE, LS_ENV, LS_PITCH, LS_SHAPE, LS_FREE, LS_FILL };
#define LV_NWIN 24                     /* the windows its pitch is asked in (1.7.2: 8 were too few for a singer's vibrato) */
static struct { int step, slot, n, rate, H, nE, s0, s1, B0, B1, nw, wi, good, tmin, tmax; float emax, f0[LV_NWIN], cf[LV_NWIN];
                uint32_t blocks, wait; } LV;
static struct { int len, l0, l1, loop, cat, shift; float root, atk, rel, gain; char name[24]; } LT;   /* the take as it goes in */
static float lv_E[LV_SECS * LV_HOP + 16];
static uint8_t lv_wave[LV_WAVE];
static float lv_d[LV_RMAX / 50 + 8], lv_w[2 * (LV_RMAX / 50) + 8];   /* (YIN's difference; a window at half the rate) */

static const char *const NOTE_NM[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static void note_text(char *d, int n, int note) { scpy(d, NOTE_NM[((note % 12) + 12) % 12], n); char o[4] = { 0 }; int oc = note / 12 - 1; if (oc < 0) { scat(d, "-", n); oc = -oc; } o[0] = (char)('0' + oc % 10); scat(d, o, n); }

/* YIN (de Cheveigne & Kawahara 2002) on one window of the take: its period's frequency, and how sure (the cumulative
   mean normalised difference at the dip: 0 = sure) */
static float yin(const float *x, int W, int tmin, int tmax, float rate, float *conf)
{
  float run = 0.0f;
  lv_d[0] = 1.0f;
  for (int t = 1; t <= tmax; t++) {
    float s = 0.0f; const float *a = x, *b = x + t;
    for (int j = 0; j < W; j++) { float d = a[j] - b[j]; s += d * d; }
    run += s; lv_d[t] = run > 1e-12f ? s * (float)t / run : 1.0f;
  }
  int best = -1;
  for (int t = tmin; t < tmax; t++) if (lv_d[t] < 0.15f) { while (t + 1 < tmax && lv_d[t + 1] < lv_d[t]) t++; best = t; break; }
  if (best < 0) { best = tmin; for (int t = tmin; t < tmax; t++) if (lv_d[t] < lv_d[best]) best = t; }
  *conf = lv_d[best];
  float off = 0.0f;
  if (best > 1 && best < tmax) { float a = lv_d[best - 1], b = lv_d[best], c = lv_d[best + 1], den = a - 2.0f * b + c; if (den > 1e-9f) off = vd_clamp(0.5f * (a - c) / den, -1.0f, 1.0f); }
  return rate / ((float)best + off);
}

static void lv_fail(const char *why) { LV.step = LS_IDLE; pk.busy = 0; lv_say(why); }
static void lv_env(void)                             /* the envelope: where the take is, and its steadiest stretch */
{
  int H = LV.rate / LV_HOP; if (H < 1) H = 1;
  int nE = LV.n / H; if (nE > LV_SECS * LV_HOP + 15) nE = LV_SECS * LV_HOP + 15;
  float emax = 0.0f;
  for (int k = 0; k < nE; k++) {
    const float *x = lv_buf + k * H; float s = 0.0f;
    for (int i = 0; i < H; i++) s += x[i] * x[i];
    float e = __builtin_sqrtf(s / (float)H); lv_E[k] = e; if (e > emax) emax = e;
  }
  LV.H = H; LV.nE = nE; LV.emax = emax;
  if (nE < 8 || emax < 0.002f) { lv_fail("LIVE: TOO QUIET, NOTHING TAKEN"); return; }
  int k0 = 0; while (k0 < nE && lv_E[k0] < 0.1f * emax) k0++;
  int k1 = nE - 1; while (k1 > k0 && lv_E[k1] < 0.02f * emax) k1--;
  LV.s0 = (k0 - 2) * H; if (LV.s0 < 0) LV.s0 = 0;
  LV.s1 = (k1 + 3) * H; if (LV.s1 > LV.n) LV.s1 = LV.n;
  /* the steady stretch: the longest run over -10 dB of the loudest (gaps of 15 ms go along) */
  int rs = -1, last = -1, gap = 0, b0 = k0, b1 = k0 + 1, best = 0;
  for (int k = k0; k <= k1 + 1; k++) {
    int on = k <= k1 && lv_E[k] >= 0.3f * emax;
    if (on) { if (rs < 0) rs = k; last = k; gap = 0; continue; }
    if (rs >= 0 && (++gap > 3 || k > k1)) { if (last + 1 - rs > best) { best = last + 1 - rs; b0 = rs; b1 = last + 1; } rs = -1; gap = 0; }
  }
  LV.B0 = b0 * H; LV.B1 = b1 * H; if (LV.B1 > LV.s1) LV.B1 = LV.s1;
  /* where its pitch is asked: up to LV_NWIN windows over the steady stretch, about 40 ms apart in a second of it */
  LV.tmin = LV.rate / 4000; LV.tmax = LV.rate / 50;   /* 50 Hz to 4 kHz: a low voice to a whistle (in the take's frames;
                                                        the pitch is asked at half its rate, a quarter of the work) */
  int span = 2 * LV.tmax + 2, room = LV.B1 - LV.B0 - span;
  LV.nw = room <= 0 ? 1 : 1 + room / (LV.tmax > 0 ? LV.tmax : 1); if (LV.nw > LV_NWIN) LV.nw = LV_NWIN;
  LV.wi = 0; LV.good = 0; LV.step = LS_PITCH;
}
static int lv_win_at(int w)                          /* where window w starts */
{
  int span = 2 * LV.tmax + 2, room = LV.B1 - LV.B0 - span;
  if (room <= 0) { int c = (LV.B0 + LV.B1) / 2 - span / 2; if (c + span > LV.s1) c = LV.s1 - span; return c < LV.s0 ? LV.s0 : c; }
  return LV.B0 + (LV.nw > 1 ? (int)((float)room * (float)w / (float)(LV.nw - 1)) : room / 2);
}
static int cmpf(float a, float b) { return a < b ? -1 : a > b; }
static void lv_pitch(void)                           /* three windows a frame; then: one note, a phrase, or no pitch */
{
  for (int k = 0; k < 3 && LV.wi < LV.nw; k++, LV.wi++) {
    int p = lv_win_at(LV.wi);
    if (p < 0 || p + 2 * LV.tmax + 4 > LV.n) { LV.cf[LV.wi] = 1.0f; LV.f0[LV.wi] = 0.0f; continue; }
    int t2 = LV.tmax / 2, n2 = 2 * t2 + 2;
    for (int i = 0; i < n2; i++) lv_w[i] = 0.5f * (lv_buf[p + 2 * i] + lv_buf[p + 2 * i + 1]);
    float c; LV.f0[LV.wi] = yin(lv_w, t2, LV.tmin / 2 > 2 ? LV.tmin / 2 : 2, t2, 0.5f * (float)LV.rate, &c); LV.cf[LV.wi] = c;
  }
  if (LV.wi < LV.nw) return;
  float st[LV_NWIN]; int g = 0;
  for (int w = 0; w < LV.nw; w++) if (LV.cf[w] < 0.25f && LV.f0[w] > 40.0f) st[g++] = 69.0f + 12.0f * vd_log2(LV.f0[w] / 440.0f);
  for (int a = 1; a < g; a++) { float v = st[a]; int b = a - 1; while (b >= 0 && cmpf(st[b], v) > 0) { st[b + 1] = st[b]; b--; } st[b + 1] = v; }
  LT.root = 0.0f; LV.good = 0;
  if (g > 0 && 2 * g >= LV.nw) {
    float m = g & 1 ? st[g / 2] : 0.5f * (st[g / 2 - 1] + st[g / 2]);
    int off = 0; for (int i = 0; i < g; i++) if (vd_absf(st[i] - m) > 1.0f) off++;
    LT.root = m; LV.good = 3 * off <= g ? 2 : 1;    /* 2: it holds one note; 1: a phrase (it moves) */
    if (LV.good == 2) {                              /* one note: where it sits is the mean of what it sings, not the
                                                        middle window: a singer's vibrato swings the windows round it
                                                        (1.7.2: a 0.3-semitone vibrato put the median 0.24 sharp) */
      double sum = 0.0; int nm = 0;
      for (int i = 0; i < g; i++) if (vd_absf(st[i] - m) <= 1.5f) { sum += st[i]; nm++; }
      if (nm > 0) LT.root = (float)(sum / (double)nm);
    }
  }
  LV.step = LS_SHAPE;
}
static void lv_shape(void)                           /* trimmed, looped where it holds a note, faded, normalised (in place) */
{
  float *x = lv_buf; int s0 = LV.s0, s1 = LV.s1, rate = LV.rate;
  double m = 0.0; for (int i = s0; i < s1; i++) m += x[i];   /* (a microphone's offset out) */
  float dc = (float)(m / (double)(s1 > s0 ? s1 - s0 : 1));
  for (int i = s0; i < s1; i++) x[i] -= dc;
  int fin = rate / 333; if (fin > s1 - s0) fin = s1 - s0;   /* 3 ms in */
  for (int i = 0; i < fin; i++) x[s0 + i] *= (float)i / (float)fin;
  LT.loop = PL_NONE; LT.l0 = LT.l1 = 0; int end = s1;
  if (LV.good == 2) {                                /* one note: a loop of whole periods in its steady part */
    float P = (float)rate / (440.0f * vd_exp2((LT.root - 69.0f) * (1.0f / 12.0f)));
    int Lb = LV.B1 - LV.B0, ls = LV.B0 + Lb / 4, le = LV.B1 - Lb / 10;
    if (le - ls >= (int)(0.12f * (float)rate) && (float)(le - ls) >= 8.0f * P && ls - s0 > fin + 16) {
      for (int i = ls; i < ls + (int)P && i < le; i++) if (x[i - 1] < 0.0f && x[i] >= 0.0f) { ls = i; break; }   /* (at a rising zero) */
      int mm = (int)((float)(le - ls) / P), l1 = ls + (int)((float)mm * P + 0.5f);
      /* the end that sounds most like the start: the samples before each, side by side (half a period either way) */
      int M = (int)(2.0f * P); if (M > 1024) M = 1024; if (M > ls - s0 - fin) M = ls - s0 - fin; if (M < 8) M = 8;
      float e1 = 0.0f; for (int i = 1; i <= M; i++) e1 += x[ls - i] * x[ls - i];
      int hw = (int)(0.5f * P) + 1, bd = 0; float bc = -2.0f;
      for (int d = -hw; d <= hw; d++) {
        int e = l1 + d; if (e - M < ls + 4 || e > s1) continue;
        float c = 0.0f, e2 = 0.0f;
        for (int i = 1; i <= M; i++) { float v = x[e - i]; c += x[ls - i] * v; e2 += v * v; }
        float r = c / (__builtin_sqrtf(e1 * e2) + 1e-12f);
        if (r > bc) { bc = r; bd = d; }
      }
      l1 += bd; if (l1 > s1) l1 = s1;
      int X = (int)(0.1f * (float)rate); if (X > (l1 - ls) / 2) X = (l1 - ls) / 2; if (X > ls - s0 - fin) X = ls - s0 - fin;
      for (int i = 0; i < X; i++) { float w = (float)(i + 1) / (float)X; x[l1 - X + i] = x[l1 - X + i] * (1.0f - w) + x[ls - X + i] * w; }
      if (l1 - ls > 4) { LT.loop = PL_CONT; LT.l0 = ls - s0; LT.l1 = l1 - s0; end = l1; }
    }
  }
  if (LT.loop == PL_NONE) {                          /* no loop: it fades out at its end */
    int fo = rate / 50; if (fo > (end - s0) / 2) fo = (end - s0) / 2;
    for (int i = 0; i < fo; i++) x[end - 1 - i] *= (float)i / (float)fo;
    if (LV.good == 0 && end - s0 < rate) LT.loop = PL_ONESHOT;   /* a short hit plays whole, however short the tap */
  }
  LT.len = end - s0;
  float pk2 = 0.0f; for (int i = s0; i < end; i++) { float a = vd_absf(x[i]); if (a > pk2) pk2 = a; }
  LT.gain = pk2 > 1e-6f ? 0.9f * 32767.0f / pk2 : 1.0f;
  /* its outline for the LIVE tab */
  for (int c = 0; c < LV_WAVE; c++) {
    int a = s0 + (int)((int64_t)LT.len * c / LV_WAVE), b = s0 + (int)((int64_t)LT.len * (c + 1) / LV_WAVE);
    float p = 0.0f; for (int i = a; i < b; i++) { float v = vd_absf(x[i]); if (v > p) p = v; }
    int q = (int)(p / (pk2 > 1e-6f ? pk2 : 1.0f) * 255.0f + 0.5f); lv_wave[c] = (uint8_t)(q > 255 ? 255 : q);
  }
  char nm[12];
  if (LV.good) { note_text(nm, sizeof nm, (int)(LT.root + 0.5f)); scpy(LT.name, "LIVE ", sizeof LT.name); scat(LT.name, nm, sizeof LT.name); }
  else scpy(LT.name, LT.loop == PL_ONESHOT ? "LIVE HIT" : "LIVE TAKE", sizeof LT.name);
  LT.cat = LV.good ? CAT_LEAD : CAT_KEYS;
  LT.shift = 0;                                      /* (the key you sang plays it as you sang it: the part's OCT moves it) */
  LT.atk = LV.good ? 0.004f : 0.001f; LT.rel = LV.good ? 0.3f : 0.12f;
  LV.wait = 0; LV.step = LS_FREE;
}
static void lv_store_name(char *d, int slot) { scpy(d, "fingerpaint.live1", 24); d[16] = (char)('1' + slot); }
#define LV_MAGIC 0x31564C46u                         /* "FLV1" */
typedef struct { uint32_t magic, bytes; int32_t len, l0, l1, loop, rate, cat, shift; float root, atk, rel, secs; char name[24];
                 uint8_t wave[LV_WAVE]; uint32_t sum; } lv_head;
static uint32_t lv_sum(const uint8_t *b, int n) { uint32_t h = 2166136261u; for (int i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; } return h; }
/* how loud a take plays (1.7.2): it is kept peak-normalised, and a sung note fills its samples far more than a pluck
   or a hit does, so it played 6 LU over the built-in leads. Its held part (the loop, else its loudest 100 ms) is brought
   down to LV_HELD RMS, a held note at about -20 LUFS as SYNC HERO's; never up. Takes kept before 1.7.2 come back the same. */
#define LV_HELD 0.2f
static float lv_level(const int16_t *d, int len, int l0, int l1, int loop, int rate)
{
  int a = 0, b = len;
  if ((loop == PL_CONT || loop == PL_SUST) && l0 >= 0 && l1 <= len && l1 - l0 > 16) { a = l0; b = l1; }
  else if (len > 0) {
    int w = rate / 10; if (w > len) w = len; if (w < 1) w = 1;
    double s = 0.0, best = -1.0; int bi = 0;
    for (int i = 0; i < len; i++) {
      s += (double)d[i] * (double)d[i];
      if (i >= w) s -= (double)d[i - w] * (double)d[i - w];
      if (i >= w - 1 && s > best) { best = s; bi = i - w + 1; }
    }
    a = bi; b = bi + w;
  }
  if (b <= a) return 1.0f;
  double s = 0.0; for (int i = a; i < b; i++) s += (double)d[i] * (double)d[i];
  float rms = (float)__builtin_sqrt(s / (double)(b - a)) * (1.0f / 32768.0f);
  return rms > LV_HELD ? LV_HELD / rms : 1.0f;
}
static void lv_put(int sl, const lv_head *h)         /* the take is in the pool: the slot's sound made of it */
{
  fp_pack_info *pi = &fp_pk[sl];
  memset(pi, 0, sizeof *pi);
  scpy(pi->name, h->name, sizeof pi->name);
  pi->cat = h->cat; pi->drums = 0; pi->n = 1; pi->shift = h->shift;
  pi->atk = h->atk; pi->rel = h->rel; pi->cut = 132; pi->scut = 18; pi->pcut = 6; pi->vcut = 10; pi->pamp = 0.4f; pi->gain = 0.9f;
  fp_preg *g = &pi->r[0];
  g->off = sl * PK_SLOTN; g->len = h->len; g->loop0 = h->l0; g->loop1 = h->l1; g->rate = (float)h->rate;
  g->root = h->root > 0.0f ? h->root : 60.0f;
  g->gain = lv_level(pool + sl * PK_SLOTN, h->len, h->l0, h->l1, h->loop, h->rate);
  g->lokey = 0; g->hikey = 127; g->lovel = 1; g->hivel = 127; g->loop = (uint8_t)h->loop; g->track = 1;
  fp_pk_pcm = pool;
  pk.sncol[sl] = 0; pk.ksize[sl] = 0; for (int q = 0; q < 16; q++) pk.sqcol[sl][q] = 0; pk.fit[sl][0] = 0;
  sgen[sl] = gen_next++;
  fp_pack_ready(sl, sgen[sl]);
  pk.loaded[sl] = 1; scpy(pk.sname[sl], h->name, PK_NAME); pk.sdrums[sl] = 0;
  pk.live[sl] = 1; pk.lroot[sl] = h->root; pk.lsecs[sl] = h->secs; pk.lloop[sl] = h->loop;
  pk.lls[sl] = h->len > 0 ? (float)h->l0 / (float)h->len : 0.0f; pk.lle[sl] = h->len > 0 ? (float)h->l1 / (float)h->len : 0.0f;
  for (int c = 0; c < LV_WAVE; c++) pk.lwave[sl][c] = h->wave[c];
}
static void lv_step(void)
{
  switch (LV.step) {
  case LS_ENV: lv_env(); return;
  case LS_PITCH: lv_pitch(); return;
  case LS_SHAPE: lv_shape(); return;
  case LS_FREE:                                      /* the slot's old sound goes (as a pack's load frees it) */
    if (!LV.wait) { fp_pk_gen[LV.slot] = 0; pk.loaded[LV.slot] = 0; LV.blocks = (uint32_t)fp_st.blocks; }
    LV.wait++;
    if (fp_pk_ack[LV.slot] != 0 && !(LV.wait > 30 && (uint32_t)fp_st.blocks == LV.blocks)) return;
    LV.step = LS_FILL; return;
  case LS_FILL: {
    int sl = LV.slot, len = LT.len < PK_SLOTN ? LT.len : PK_SLOTN;
    int16_t *d = pool + sl * PK_SLOTN; const float *x = lv_buf + LV.s0;
    for (int i = 0; i < len; i++) d[i] = q16(x[i] * LT.gain * (1.0f / 32767.0f));
    lv_head h; memset(&h, 0, sizeof h);
    h.magic = LV_MAGIC; h.len = len; h.l0 = LT.l0; h.l1 = LT.l1 <= len ? LT.l1 : len; h.loop = LT.loop; h.rate = LV.rate;
    h.cat = LT.cat; h.shift = LT.shift; h.root = LT.root; h.atk = LT.atk; h.rel = LT.rel; h.secs = (float)len / (float)LV.rate;
    scpy(h.name, LT.name, sizeof h.name); for (int c = 0; c < LV_WAVE; c++) h.wave[c] = lv_wave[c];
    if (ps.s[sl].name[0] || ps.s[sl].sfz[0]) { memset(&ps.s[sl], 0, sizeof ps.s[sl]); ps_save(); }   /* (not the pack's sound again after a restart) */
    lv_put(sl, &h);
    /* into the store: the header, then the samples (fbuf: a staging buffer no load uses now) */
    int bytes = (int)sizeof h + len * 2;
    h.bytes = (uint32_t)bytes; h.sum = lv_sum((const uint8_t *)d, len * 2);
    char nm[24]; lv_store_name(nm, sl);
    if (bytes <= PK_FILE) { memcpy(fbuf, &h, sizeof h); memcpy(fbuf + sizeof h, d, (size_t)len * 2); if (vibe_store_write(nm, fbuf, bytes) != 0) vibe_store_delete(nm); }
    char m[48]; scpy(m, LT.name, sizeof m);
    scat(m, LT.loop == PL_CONT ? " · HOLD A NOTE, IT HOLDS" : LT.loop == PL_ONESHOT ? " · TAP IT ANYWHERE" : " · PLAY IT ON ANY KEY", sizeof m);
    LV.step = LS_IDLE; pk.busy = 0; lv_say(m);
    return; }
  default: return;
  }
}
static void lv_restore(void)                         /* vibe_on_init: the takes kept in the store, back in their slots */
{
  for (int sl = 0; sl < FP_PACKS; sl++) {
    char nm[24]; lv_store_name(nm, sl);
    int size = vibe_store_size(nm);
    if (size < (int)sizeof(lv_head) || size > PK_FILE) continue;
    if (vibe_store_read(nm, fbuf, size) != size) continue;
    lv_head h; memcpy(&h, fbuf, sizeof h);
    int ok = h.magic == LV_MAGIC && (int)h.bytes == size && h.len > 0 && h.len <= PK_SLOTN && (int)sizeof h + h.len * 2 == size
          && h.rate >= 8000 && h.rate <= LV_RMAX && h.loop >= PL_NONE && h.loop <= PL_SUST && h.root >= 0.0f && h.root < 140.0f;
    if (ok && h.loop == PL_CONT) ok = h.l0 >= 0 && h.l1 > h.l0 + 4 && h.l1 <= h.len;
    if (!ok || lv_sum(fbuf + sizeof h, h.len * 2) != h.sum) { vibe_store_delete(nm); continue; }
    h.name[sizeof h.name - 1] = 0;
    memcpy(pool + sl * PK_SLOTN, fbuf + sizeof h, (size_t)h.len * 2);
    lv_put(sl, &h);
  }
}
static void lv_init(float sample_rate)
{
  /* the take's rate: up to 64 kHz (a faster host's frames averaged in twos or threes) */
  la_sr = sample_rate > 1000.0f ? sample_rate : 48000.0f;
  la_dec = 1; while (la_sr / (float)la_dec > (float)LV_RMAX + 0.5f) la_dec++;
  la_rate = (int)(la_sr / (float)la_dec + 0.5f);
  la_fall = 1.0f / (0.3f * la_sr);
  pk.lkind = 1;                                     /* (a microphone: what LIVE asks for first) */
  lv_restore();
}
static void lv_forget(int sl)                        /* the slot takes another sound: its take is no more */
{
  if (sl < 0 || sl >= FP_PACKS || !pk.live[sl]) return;
  pk.live[sl] = 0; char nm[24]; lv_store_name(nm, sl); vibe_store_delete(nm);
}
static void lv_tick(void)
{
  if (LV.step != LS_IDLE) { lv_step(); return; }
  if (lv_done != lv_seen) {                          /* a take is done: why, and if there is one, to work */
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    lv_seen = lv_done;
    int why = lv_why;
    LV.n = lv_n; LV.rate = la_rate;
    if (why == LW_CANCEL) return;
    if (why == LW_NOTHING) { lv_say("LIVE: NOTHING HEARD ON IN 1"); return; }
    if (why == LW_GONE && LV.n < LV.rate / 4) { lv_say("LIVE: IN 1 WENT AWAY"); return; }
    if (pk.busy) { lv_say("LIVE: A SOUND WAS LOADING, TAKE AGAIN"); return; }
    pk.busy = 1; pk.progress = 0.0f; LV.step = LS_ENV;
    return;
  }
}
int pk_live_state(void)
{
  if (LV.step != LS_IDLE || lv_done != lv_seen) return LV_WORK;
  if (lv_seq != lv_ack && lv_cmd == 1) return LV_LISTEN;   /* (asked, and the audio flow has not seen it yet) */
  return lv_st == LV_LISTEN ? LV_LISTEN : lv_st == LV_TAKE ? LV_TAKE : LV_OFF;
}
int pk_live_toggle(int slot)
{
  int st = pk_live_state();
  if (st == LV_LISTEN || st == LV_TAKE) { lv_send(2); if (st == LV_LISTEN) lv_say("LIVE: OFF"); return 1; }
  if (st == LV_WORK) return 0;
  if (slot < 0 || slot >= FP_PACKS) return 0;
  if (pk.busy) { lv_say("LIVE: WAIT, A SOUND IS LOADING"); return 0; }
  if (!lv_asked) { vibe_request(VIBE_REQ_AUDIO_INPUT); lv_asked = 1; }
  vibe_input_mode(0, pk.lkind == 1 ? VIBE_IN_MIC : pk.lkind == 2 ? VIBE_IN_HIZ : VIBE_IN_LINE);
  LV.slot = slot;
  lv_send(1);
  lv_say("LIVE: SING OR PLAY ONE NOTE INTO IN 1");
  return 1;
}
static int lv_working(void) { return LV.step != LS_IDLE; }
int   pk_live_slot(void) { return LV.slot; }
float pk_live_level(void) { return lv_lvl; }
float pk_live_line(void) { return lv_thr > 0.0f ? lv_thr : 0.012f; }
float pk_live_secs(void) { int n = lv_n; return la_rate > 0 ? (float)n / (float)la_rate : 0.0f; }
int   pk_live_noinput(void) { return pk_live_state() == LV_LISTEN && lv_noin; }
void  pk_live_kind(int d)
{
  pk.lkind = ((pk.lkind + d) % 3 + 3) % 3;
  vibe_input_mode(0, pk.lkind == 1 ? VIBE_IN_MIC : pk.lkind == 2 ? VIBE_IN_HIZ : VIBE_IN_LINE);
}

/* ---- for tools/packs/packcheck.mjs (a whole folder of packs through this loader, on a computer, no screen): what the
   loader is doing as text, and its three moves. Nothing in the firmware calls these. */
#ifdef __wasm__
#define PK_TOOL(n) __attribute__((export_name(#n)))
#else
#define PK_TOOL(n)
#endif
static char rep[16384]; static int rep_n;
static void rp(const char *a) { while (*a && rep_n < (int)sizeof rep - 1) rep[rep_n++] = *a++; rep[rep_n] = 0; }
static void rpi(long v) { char b[24]; int k = 0, neg = v < 0; unsigned long u = neg ? (unsigned long)(-v) : (unsigned long)v; do { b[k++] = (char)('0' + u % 10); u /= 10; } while (u); if (neg) b[k++] = '-'; while (k) { char c[2] = { b[--k], 0 }; rp(c); } }
PK_TOOL(fp_pack_report) const char *fp_pack_report(void)
{
  rep_n = 0; rep[0] = 0;
  rp("ready "); rpi(pk.ready); rp(" busy "); rpi(pk.busy); rp(" step "); rpi(L.step); rp(" scan "); rpi(man_state); rp(" restore "); rpi(rs_slot);
  rp("\nmsg "); rp(pk.msg); rp("\nwhere "); rp(pk.where); rp("\npack "); rp(pk.pack); rp("\n");
  for (int i = 0; i < pk.n; i++) { rp("row "); rpi(i); rp(" "); rpi(pk.e[i].kind); rp(" "); rp(pk.e[i].name); rp("\n"); }
  for (int i = 0; i < pk.np; i++) { rp("sound "); rpi(i); rp(" "); rpi(pk.p[i].ok); rp(" "); rpi(pk.p[i].drums); rp(" "); rpi(pk.p[i].ncol); rp(" "); rp(pk.p[i].name); rp("\n"); }
  for (int k = 0; k < FP_PACKS; k++) {
    rp("slot "); rpi(k); rp(" "); rpi(pk.loaded[k]); rp(" "); rpi(fp_pk[k].n); rp(" "); rpi(pk.ksize[k]); rp(" "); rpi((long)(fp_pk[k].shift)); rp(" ");
    rp(pk.fit[k][0] ? pk.fit[k] : "-"); rp(" | "); rp(pk.sname[k]); rp("\n");
    if (pk.live[k]) { rp("live "); rpi(k); rp(" root "); rpi((long)(pk.lroot[k] * 100.0f)); rp(" ms "); rpi((long)(pk.lsecs[k] * 1000.0f)); rp(" loop "); rpi(pk.lloop[k]);
      rp(" "); rpi((long)(pk.lls[k] * 1000.0f)); rp("-"); rpi((long)(pk.lle[k] * 1000.0f)); rp("\n"); }
  }
  if (pk.loaded[0] && pk.ksize[0]) for (int q = 0; q < 16; q++) { rp("pad "); rpi(q); rp(" "); rp(fp_pk[0].pad[q][0] ? fp_pk[0].pad[q] : "-"); rp("\n"); }
  if (pk.loaded[0]) {                              /* slot 1's regions: keys, velocities, root, length, rate, loop */
    for (int r = 0; r < fp_pk[0].n && r < 40; r++) {
      const fp_preg *g = &fp_pk[0].r[r];
      rp("reg "); rpi(g->lokey); rp("-"); rpi(g->hikey); rp(" v"); rpi(g->lovel); rp("-"); rpi(g->hivel); rp(" root "); rpi((long)g->root);
      rp(" len "); rpi(g->len); rp(" rate "); rpi((long)g->rate); rp(" loop "); rpi(g->loop); rp("\n");
    }
  }
  return rep;
}
PK_TOOL(fp_pack_cmd) int fp_pack_cmd(int op, int a, int b)   /* 1 open row a, 2 up, 3 load sound a into slot b */
{
  if (op == 1) { pk_enter(a); return 1; }
  if (op == 2) { pk_up(); return 1; }
  if (op == 3) return pk_load(b, a);
  return 0;
}
