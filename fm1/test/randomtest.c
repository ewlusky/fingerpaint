/* FINGERPAINT for the FM-1 - random hands on the player and the engine: what nobody thought of asking.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 *   randomtest FIRST HOWMANY SECONDS      (the VIBE edition's test/random_test.c, for this panel)
 *
 * A seed is one player, who does three to twenty things a second for so many seconds: keys (struck, leaned on, let go),
 * the buttons, FX held under them, SUSTAIN, the knobs and the pages behind them, fingers on a linked pad that glide,
 * press and slide, or on one that is only being linked, its side button, a keyboard on MIDI, the link lost and found.
 * Then everything is let go and PLAY pressed until the instrument says that it stopped. It fails when a sanitizer finds
 * something, when the sound has a number that is none or far too big, when the loop memory's count is off, when a player
 * takes longer than two minutes (a hang), when a fill goes on past its bar, when the loops as SAVE held would keep them
 * are refused at the next power-on or come back other than they were (1.7.1), and when STOP is not silence: when
 * anything still sounds 14 seconds later.
 *
 * A field that is painted while there is no loop plays by itself: PLAY stops it too (1.7.1; before, the fields were
 * cleared here after STOP). A seed plays the same every time. SAY=17 prints what seed 17 does. */
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/fpm_engine.h"
#include "../app/fpm_play.h"

int fp_test_pool(void);                      /* (fpm_engine.c, the bench's: the loop memory's count is right) */
void fp_test_note(int part, int note, float vel, uint32_t own, int sub);
void fp_test_note(int part, int note, float vel, uint32_t own, int sub) { (void)part; (void)note; (void)vel; (void)own; (void)sub; }

typedef struct { double peak, sounds; } shared_t;
static shared_t *S;

/* ---- the dice (mulberry32) ---- */
static uint32_t dice;
static double roll(void)                     /* 0 to 1 */
{
    uint32_t t;
    dice += 0x6D2B79F5u;
    t = (dice ^ dice >> 15) * (1u | dice);
    t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
    return (double)(t ^ t >> 14) / 4294967296.0;
}
static int upto(int n) { return (int)(roll() * n); }             /* 0 to n - 1 */

/* ---- the player ---- */
#define RATE 44100
static int seed, say, block = 128;
static double now;                           /* seconds of sound so far */
static uint8_t key_down[FPP_KEYS], btn_down[PB_COUNT], side_down, sus_down, note_down[16][128];
static uint8_t mq[256][4];                   /* MIDI for this block; [3]: from the linked pad */
static int mqn;

static void post(const char *what, int ev, int a, int b)
{
    if (say)
        printf("%8.3f s  %-9s %d %d\n", now, what, a, b);
    fpp_post(ev, a, b);
}
static void midi(int st, int a, int b)       /* (as the app has it: a linked pad's messages come marked as its own) */
{
    int pad = fpp_set.pad_link && fpp_set.mpe != 2;
    if (say)
        printf("%8.3f s  midi      %02x %d %d%s\n", now, (unsigned)st, a, b, pad ? "  (the pad)" : "");
    if (mqn < 256) {
        mq[mqn][0] = (uint8_t)st; mq[mqn][1] = (uint8_t)a; mq[mqn][2] = (uint8_t)b; mq[mqn++][3] = (uint8_t)pad;
    }
}
static void key(int k) { key_down[k] = !key_down[k]; post("key", PE_KEY, k, key_down[k] ? 1 + upto(127) : 0); }
static void btn(int b)
{
    static const char *const N[PB_COUNT] = {"FX", "PART 1", "PART 2", "PART 3", "PART 4", "REC", "PLAY", "SEQ"};
    btn_down[b] = !btn_down[b];
    post(N[b], PE_BTN, b, btn_down[b]);
}
static void note(int ch, int n)
{
    note_down[ch][n] = !note_down[ch][n];
    if (note_down[ch][n]) midi(0x90 | ch, n, 1 + upto(127)); else midi(0x80 | ch, n, upto(128));
}
static void link_lost(void)                  /* a pad or a computer goes: its notes' ends will not come */
{
    memset(note_down, 0, sizeof note_down);
    if (side_down)
        post("side", PE_SIDE_HOLD, side_down = 0, 255);
    post("link lost", PE_LINK_LOST, 0, 0);
}
static void all_up(void)
{
    for (int k = 0; k < FPP_KEYS; k++) if (key_down[k]) key(k);
    for (int b = 0; b < PB_COUNT; b++) if (btn_down[b]) btn(b);
    for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) if (note_down[c][n]) note(c, n);
    if (side_down) post("side", PE_SIDE_HOLD, side_down = 0, 255);
    if (sus_down) post("sustain", PE_SUSTAIN, sus_down = 0, 0);
}
static void setting(void)                    /* the pages behind the knobs, as the app writes them */
{
    int p = upto(FP_PARTS), r = upto(24);
    fp_part_prm *q = &fp_prm.part[p];
    fpp_mods_t *m = &fpp_set.md[p];
    float x = (float)roll();
    if (say)
        printf("%8.3f s  setting   %d of part %d\n", now, r, p + 1);
    switch (r) {
    case 0: case 1: case 2: fpp_set.mode = upto(FPM_MODES); break;
    case 3: case 4: q->sound = upto(FP_SOUNDS); break;
    case 5: q->oct = upto(5) - 2; break;
    case 6: q->tone = x; q->space = (float)roll(); break;
    case 7: q->attack = x; q->release = 0.7f * (float)roll(); break;   /* (all the way up some sounds take a minute to go) */
    case 8: q->density = x; q->drift = (float)roll(); break;
    case 9: q->rate = upto(FP_RATES); q->stay = upto(FP_STAYS); q->dice = 1 + upto(FP_DICE); break;
    case 10: q->porta = x; q->vib = (float)roll(); q->trem = (float)roll(); break;
    case 11: q->mac[upto(FP_MACROS)] = x; q->mwander = (float)roll(); break;
    case 12: m->chord = upto(FPC_TYPES + 1); m->size = upto(FPC_SIZES); m->strum = upto(201) - 100; m->voicing = upto(4); break;
    case 13: case 14: m->arp = roll() < 0.4 ? 0 : 1 + upto(FPA_PRESETS); m->pattern = upto(FPA_PATS); break;
    case 15: m->density = upto(101); m->octaves = 1 + upto(4); break;
    case 16: fpp_set.key = upto(12); fpp_set.scale = upto(FPP_SCALES); break;
    case 17: fpp_set.keys_part = upto(5); fpp_set.key_press = upto(2); fpp_set.octave = upto(5) - 2; break;
    case 18: fpp_set.mpe = upto(3); fpp_set.bend = upto(6); fpp_set.slide_abs = upto(2); break;
    case 19: fpp_set.grid = upto(LY_N + 1); fpp_set.grid_oct = upto(5) - 2; fpp_set.pad_notes = upto(2); break;
    case 20: { int f = upto(FP_FX); fp_prm.fxp[f][0] = x; fp_prm.fxp[f][1] = (float)roll(); fp_prm.fxp[f][2] = (float)roll(); break; }
    case 21: fp_prm.xy_kind[upto(4)] = upto(XY_KINDS); break;
    case 22: fp_prm.drive = x; fp_prm.echo = (float)roll(); fp_prm.reverb = (float)roll(); fp_prm.after = upto(2); break;
    default:                                 /* the pad is linked and set up (every channel a finger from here on), or it goes */
        if (fpp_set.pad_link) link_lost();
        fpp_set.pad_link = !fpp_set.pad_link;
        fpp_set.slide_rel = fpp_set.pad_link;
        break;
    }
}
static void finger(void)                     /* a finger on the pad: it lands, moves, lifts; now and then a keyboard's key */
{
    int c = roll() < 0.8 ? 1 + upto(15) : 0, n;
    double r = roll();
    if (r < 0.45) {
        for (n = 0; n < 128 && !note_down[c][n]; n++) {}
        note(c, n < 128 && roll() < 0.7 ? n : 36 + upto(40));
    } else if (r < 0.6) midi(0xE0 | c, upto(128), upto(128));
    else if (r < 0.8) midi(0xD0 | c, upto(128), 0);
    else if (r < 0.95) midi(0xB0 | c, 74, upto(128));
    else if (r < 0.98) midi(0xB0 | c, roll() < 0.5 ? 1 : 64, upto(128));
    else midi(0xA0 | c, 36 + upto(40), upto(128));
}
static void something(void)
{
    double r = roll();
    if (r < 0.3) key(upto(FPP_KEYS));
    else if (r < 0.36) post("kpress", PE_KPRESS, upto(FPP_KEYS), upto(128));
    else if (r < 0.5) btn(PB_FX + upto(PB_COUNT));
    else if (r < 0.58) btn(PB_REC);
    else if (r < 0.62) btn(PB_PLAY);
    else if (r < 0.65) btn(PB_FX);
    else if (r < 0.83) finger();
    else if (r < 0.93) setting();
    else if (r < 0.945) post("sustain", PE_SUSTAIN, sus_down = !sus_down, 0);
    else if (r < 0.96) { side_down = !side_down; post("side", PE_SIDE_HOLD, side_down, side_down ? 0 : upto(256)); }
    else if (r < 0.965) post("side", PE_SIDE, 0, 0);
    else if (r < 0.97) post("fill", PE_FILL, 0, 0);
    else if (r < 0.98) post("section", PE_SECTION, upto(FP_SECS), 0);
    else if (r < 0.985) { if (fpp_st.fx_edit >= 0) post("lock", PE_FX_LOCK, fpp_st.fx_edit, upto(2)); }
    else if (r < 0.99) link_lost();
    else all_up();
}

/* ---- some seconds of sound, with so many things done a second; back comes the loudest of it ---- */
static double fill_for;                      /* frames a fill has been on */
static double play(double seconds, double hands)
{
    static float l[FP_BLOCK], r[FP_BLOCK];
    double peak = 0;
    int n = (int)ceil(seconds * RATE / block);
    for (int b = 0; b < n; b++) {
        if (hands > 0 && roll() < hands * block / RATE)
            something();
        fpp_block(block);
        for (int i = 0; i < mqn; i++)
            if (mq[i][3]) fpp_midi_pad(mq[i][0], mq[i][1], mq[i][2]);
            else fpp_midi(mq[i][0], mq[i][1], mq[i][2]);
        mqn = 0;
        fpp_mods(block);
        fp_block_begin(block);
        fp_block_voices(0, FP_SPLIT, 0);
        fp_block_voices(FP_SPLIT, FP_VOICES, 1);
        fp_block_end(l, r);
        for (int i = 0; i < block; i++) {
            double a = fabs((double)l[i]), c = fabs((double)r[i]);
            if (!(a < 8 && c < 8)) {
                printf("seed %d: a broken number in the sound at %.2f s\n", seed, now);
                exit(1);
            }
            peak = fmax(peak, fmax(a, c));
        }
        now += (double)block / RATE;
        if (fp_st.fill && fp_st.master_len > 0) {    /* a fill: to the next bar line, or the one after it */
            double bar = (double)fp_st.master_len / (fp_st.beats >= 4 ? fp_st.beats / 4 : 1);
            fill_for += block;
            if (fill_for > 2 * bar + RATE) {
                printf("seed %d: a fill is still on %.1f s after it began (a bar is %.1f s), at %.2f s\n", seed, fill_for / RATE, bar / RATE, now);
                exit(1);
            }
        } else
            fill_for = 0;
    }
    if (!fp_test_pool()) {
        printf("seed %d: the loop memory's count is off at %.2f s\n", seed, now);
        exit(1);
    }
    return peak;
}
static double db(double x) { return 20 * log10(x + 1e-10); }
static void tap(int b) { btn(b); play(0.05, 0); btn(b); play(0.05, 0); }
static void sounds(void)                     /* what is still on, for a failed seed */
{
    printf("  mode %d, running %d, first loop %d, phrase %d, effects on %04x (latched %04x, FX PAD %x), sustain %d, voices:",
           (int)fpp_set.mode, (int)fp_st.running, (int)fp_st.master_len, (int)fpp_st.phrase, (unsigned)fp_fx_mask, (unsigned)fpp_st.fx_latch, (unsigned)fpp_st.xy_latch, sus_down);
    for (int i = 0; i < FP_VOICES; i++)
        if (fp_st.v_part[i] >= 0)
            printf(" part %d note %d%s", (int)fp_st.v_part[i] + 1, (int)fp_st.v_note[i], fp_st.v_loop[i] ? " (a loop's)" : "");
    for (int i = 0; i < FP_PARTS; i++)
        printf(" | part %d state %d events %d paint %d", i + 1, (int)fp_st.state[i], (int)fp_st.events[i], (int)fp_st.f_n[i]);
    printf("\n");
}
static uint8_t kept[1 << 17];
static void keep_trip(void)                  /* the loops as SAVE held keeps them (they are stopped), and as the next power-on finds them */
{
    int size = fp_keep_size(), off = 0, n, len[FP_PARTS], takes[FP_PARTS], events[FP_PARTS], m = fp_st.master_len, sec = fp_st.sec, has = fp_st.sec_has;
    if (size <= 0 || size > (int)sizeof kept) {
        printf("seed %d: the kept loops are %d bytes\n", seed, size);
        exit(1);
    }
    while (off < size && (n = fp_keep_read((uint32_t)off, kept + off, size - off > 256 ? 256 : size - off)) > 0)
        off += n;
    for (int i = 0; i < FP_PARTS; i++) {
        int k = fp_st.takes[i] > 0 && fp_st.len[i] > 0;      /* (a layer taken off is not kept, nor a part without a loop) */
        len[i] = k ? fp_st.len[i] : 0; takes[i] = k ? fp_st.takes[i] : 0; events[i] = k ? fp_st.events[i] : 0;
    }
    if (off != size || !fp_keep_check(kept, size) || !fp_keep_load(kept, size)) {
        printf("seed %d: the loops that SAVE held keeps (%d bytes, %d read) are refused at power-on\n", seed, size, off);
        sounds();
        exit(1);
    }
    play(0.05, 0);
    for (int i = 0; i < FP_PARTS; i++)
        if (fp_st.len[i] != len[i] || fp_st.takes[i] != takes[i] || fp_st.events[i] != events[i] || (has && fp_st.master_len != m) || fp_st.sec_has != has
            || (size > 16 && fp_st.sec != sec)) {
            printf("seed %d: the kept loops come back other than they were: part %d was %d frames, %d layers, %d touches (first loop %d, section %d, loops in %x)\n",
                   seed, i + 1, len[i], takes[i], events[i], m, sec, (unsigned)has);
            sounds();
            exit(1);
        }
}
static int goes(void)                        /* the loops, a take, the phrase, or with no loop a field: what PLAY stops */
{
    int take = fpp_st.rec_wait, field = 0;
    for (int i = 0; i < FP_PARTS; i++) {
        take |= fp_st.state[i] == PS_REC || fp_st.state[i] == PS_DUB;
        field |= fp_st.master_len <= 0 && fp_st.f_step[i] >= 0;
    }
    return fpp_st.phrase || take || field || (fp_st.running && fp_st.master_len > 0);
}
static void visit(double seconds)
{
    double left;
    int bare;
    alarm(120);
    dice = (uint32_t)seed;
    block = 64 << upto(3);
    fp_engine_init(RATE);
    fpp_set.key_press = 1;
    fpp_set.scale = 7;
    for (int i = 0; i < FP_PARTS; i++) {
        fpp_set.md[i].size = FPC_TRIAD; fpp_set.md[i].voicing = FPC_AUTO; fpp_set.md[i].density = 50; fpp_set.md[i].octaves = 1;
    }
    fp_prm.latency = 2 * block;
    fpp_init(RATE);
    for (int i = 0; i < 4; i++) {
        static const double HANDS[3] = {3, 8, 20};
        S->peak = fmax(S->peak, play(seconds / 4, HANDS[upto(3)]));
    }
    all_up();                                /* hands off */
    play(0.1, 0);
    bare = !goes() || fpp_st.rec_wait;       /* (PLAY calls off a REC that waits for the bar: that is no STOP) */
    for (int i = 0; i < 3 && goes(); i++)    /* (a first take: PLAY closes it and it plays; once more, and it stops) */
        tap(PB_PLAY);
    if (bare && (fpp_st.fx_latch || fpp_st.xy_latch))
        tap(PB_FX);                          /* nothing to stop: what is locked goes with FX alone */
    if (goes()) {
        printf("seed %d: PLAY does not stop it\n", seed);
        sounds();
        exit(1);
    }
    play(0.05, 0);
    keep_trip();
    play(14, 0);
    left = db(play(1, 0));
    if (left > -60) {
        printf("seed %d: %.0f dB still sounds 15 s after STOP\n", seed, left);
        sounds();
        exit(1);
    }
    if (fp_st.voices) {
        printf("seed %d: silent, but %d voices play\n", seed, (int)fp_st.voices);
        exit(1);
    }
}

int main(int argc, char **argv)
{
    int first, n, bad = 0;
    double seconds;
    const char *s = getenv("SAY");
    if (argc != 4) {
        fprintf(stderr, "usage: randomtest FIRST HOWMANY SECONDS\n");
        return 2;
    }
    first = atoi(argv[1]);
    n = atoi(argv[2]);
    seconds = atof(argv[3]);
    S = mmap(0, sizeof *S, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (S == MAP_FAILED) {
        perror("mmap");
        return 2;
    }
    for (seed = first; seed < first + n; seed++) {
        int status = 0;
        pid_t p;
        fflush(stdout);
        p = fork();                          /* (a process each: the engine and the player start once) */
        if (p == 0) {
            say = s && atoi(s) == seed;
            visit(seconds);
            exit(0);
        }
        if (p < 0 || waitpid(p, &status, 0) < 0) {
            perror("fork");
            return 2;
        }
        if (status) {
            bad++;
            printf("seed %d: FAILED%s\n", seed, WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM ? " (it hangs)" : "");
        }
    }
    printf("random hands, seeds %d to %d, %g s each: %d failed; loudest %.2f\n", first, first + n - 1, seconds, bad, S->peak);
    return bad != 0;
}
