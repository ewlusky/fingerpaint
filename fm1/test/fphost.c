/* FINGERPAINT for the FM-1 - the engine and the player on the bench: plays a script through fpm_play.c and
 * fpm_engine.c, as the app's audio interrupt does, and writes what came out.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
 *
 *   fphost SCRIPT [-o out.wav] [-t trace.txt] [-f out.f32] [-b BLOCK] [-r RATE] [-q]
 *
 * -f: what comes out as the engine gave it, 32-bit floats, left and right by turns and no header (1.7: a room's tail
 * is heard far under 16 bits' last step).
 *
 * A script is one command a line ('#' starts a comment):
 *   set NAME VALUE          a setting. A part's, with the part's number 0..3 at its end: sound tone attack release
 *                           space press slide glide level pan porta vib vdelay trem (as the engine takes them: 0..1, pan -1..1), oct, mute,
 *                           density drift (0..1), rate stay (their steps), dice (1..99). The whole instrument's: fx_depth drive echo
 *                           reverb volume after latency tempo. The player's: mode keys_part key_press octave mpe bend
 *                           slide_abs grid key scale grid_oct; a part's Smart Chords and arp (1.6, fpp_mods_t, with the
 *                           part's number): chord csize strum voicing arp pattern adensity octaves; its sound's three
 *                           macros (1.6, 0..1): maca macb macc, mwander (WANDER)
 *   key K VEL               the FM-1's key K (0..26) goes down with VEL 1..127; VEL 0: it comes up
 *   kpress K P              a held key leans in, P 0..127
 *   btn NAME 0|1            FX PART1 PART2 PART3 PART4 REC PLAY REDO: down, up
 *   tap NAME                a button down and up (two blocks apart)
 *   sel N                   the part 0..3
 *   midi ST D1 D2           a MIDI message as the pad or a keyboard sends it (numbers, 0x.. for hex)
 *   pad ST D1 D2            the same from the pad FINGERPAINT linked to (the app's BLE or USB pad: every channel a finger)
 *   side                    the pad's side button was pressed (the app sees it in fpm_pad.c)
 *   fxk FX K V              (1.6) effect FX's (0..15) own setting K (1..3), as its knob has it: 0..100, or a place
 *   lock FX 0|1             (1.6) KNOB 4 turned while effect FX is held: it is locked on, or lets go
 *   section N               (1.6) the loops' section 0..3 (A to D), as FX + PRESETS asks for it
 *   keep                    (1.6) the loops kept and loaded again, as SAVE held and a power-on do: every kept byte read
 *                           (fp_keep_read, 256 at a time), checked (fp_keep_check) and loaded (fp_keep_load); a trace
 *                           line "keep FRAME size N ver V check C load L"
 *   keepfuzz N SEED         (1.6) N times: the kept bytes with a few of them changed, or cut short, checked; what the
 *                           check lets through is loaded and played for a moment. Then the loops as they were are
 *                           loaded again. A trace line "keepfuzz FRAME n N passed P"
 *   sustain 0|1             ARP held down, let go
 *   wait X                  let time pass: 250 (milliseconds), 2.5s, 4b (beats at the tempo now), 10k (blocks)
 *   wav FILE | wavstop      what comes out from here on, 16 bits stereo
 *   mark TEXT               a line in the trace
 *   print WHAT              a line in the trace: st (the loops), sec (1.6: the section that is on, the one asked for,
 *                           a bit a section with a loop, the loop memory free, and 1 while every piece of it is counted right), voices, field N (part N's paint), fx (the effects on,
 *                           and those latched), time, grid N (part N's grid: pads a side, what the pad is asked to
 *                           show, the notes from the bottom left), macros (each sound's three, by name)
 * The trace also has a line for every note that starts: "on FRAME PART NOTE VEL OWN" (OWN: 1.. a touch, L a loop's
 * note, F a field's). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../app/fpm_engine.h"
#include "../app/fpm_play.h"

int fp_test_pool(void);                      /* (fpm_engine.c, the bench's: the loop memory's count is right) */
static FILE *wav, *trace, *f32;
static uint32_t frames, wav_frames;
static int block = 256, quiet;
static float rate = 44100.0f;
static uint32_t blk0;                        /* the frame the block being worked out starts at */

void fp_test_note(int part, int note, float vel, uint32_t own, int sub)
{
    if (trace)
        fprintf(trace, "on %u %d %d %.3f %s\n", blk0 + (uint32_t)sub * FP_SUB, part, note, (double)vel,
                own & 0x80000000u ? "L" : own & 0x40000000u ? "F" : own & 0x20000000u ? "I" : "T");   /* (I: a fill's hit) */
}

static void die(const char *a, const char *b)
{
    fprintf(stderr, "fphost: %s %s\n", a, b ? b : "");
    exit(2);
}

static void wav_head(FILE *f, uint32_t n)
{
    uint32_t v;
    uint16_t s;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); v = 36 + n * 4; fwrite(&v, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f);
    s = 1; fwrite(&s, 2, 1, f); s = 2; fwrite(&s, 2, 1, f);
    v = (uint32_t)(rate + 0.5f); fwrite(&v, 4, 1, f); v *= 4; fwrite(&v, 4, 1, f);
    s = 4; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); v = n * 4; fwrite(&v, 4, 1, f);
}
static void wav_stop(void)
{
    if (!wav)
        return;
    wav_head(wav, wav_frames);
    fclose(wav);
    wav = 0;
}

/* the stems (the FM-1's more channels of USB audio): "stems FILE" takes them into a WAV of FP_STEMS channels. The
   frames are handed out a run of at most 100 at a time, as a ring that wraps inside a block would */
static FILE *stw;
static uint32_t stw_frames;
static int16_t st_buf[FP_BLOCK][FP_STEMS];
static int16_t *st_get(uint32_t off, uint32_t *run)
{
    if (!stw || off >= FP_BLOCK) { *run = 0; return 0; }
    *run = 100u - off % 100u;
    if (*run > FP_BLOCK - off) *run = FP_BLOCK - off;
    return st_buf[off];
}
static void stw_head(FILE *f, uint32_t n)
{
    uint32_t v;
    uint16_t c;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); v = 36 + n * 2 * FP_STEMS; fwrite(&v, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f);
    c = 1; fwrite(&c, 2, 1, f); c = FP_STEMS; fwrite(&c, 2, 1, f);
    v = (uint32_t)(rate + 0.5f); fwrite(&v, 4, 1, f); v *= 2 * FP_STEMS; fwrite(&v, 4, 1, f);
    c = 2 * FP_STEMS; fwrite(&c, 2, 1, f); c = 16; fwrite(&c, 2, 1, f);
    fwrite("data", 1, 4, f); v = n * 2 * FP_STEMS; fwrite(&v, 4, 1, f);
}
static void stw_stop(void)
{
    if (!stw)
        return;
    stw_head(stw, stw_frames);
    fclose(stw);
    stw = 0;
}

/* MIDI is read between the player's block and the engine's, as the app does */
static uint8_t mq[256][4];                   /* [3]: 1 = from the linked pad */
static int mqn;
static void run_block(void)
{
    static float l[FP_BLOCK], r[FP_BLOCK];
    blk0 = frames;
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
    if (stw) {
        fwrite(st_buf, sizeof st_buf[0], (size_t)block, stw);
        stw_frames += (uint32_t)block;
    }
    if (f32)
        for (int i = 0; i < block; i++) {
            fwrite(&l[i], sizeof l[i], 1, f32);
            fwrite(&r[i], sizeof r[i], 1, f32);
        }
    if (wav) {
        int16_t o[2 * FP_BLOCK];
        for (int i = 0; i < block; i++) {
            float a = l[i] * 32767.0f, b = r[i] * 32767.0f;
            o[2 * i] = (int16_t)(a > 32767 ? 32767 : a < -32767 ? -32767 : a);
            o[2 * i + 1] = (int16_t)(b > 32767 ? 32767 : b < -32767 ? -32767 : b);
        }
        fwrite(o, 4, (size_t)block, wav);
        wav_frames += (uint32_t)block;
    }
    frames += (uint32_t)block;
}

/* (1.6) the loops as SAVE held keeps them: every byte, a flash page at a time */
static uint8_t kbuf[1 << 17], kmut[1 << 17];
static int keep_take(void)
{
    int size = fp_keep_size(), off = 0, n;
    if (size <= 0 || size > (int)sizeof kbuf)
        die("keep", "too big");
    while (off < size && (n = fp_keep_read((uint32_t)off, kbuf + off, size - off > 256 ? 256 : size - off)) > 0)
        off += n;
    if (off != size)
        die("keep", "short");
    return size;
}
static void keep_trip(void)
{
    int size = keep_take(), ck = fp_keep_check(kbuf, size), ld = fp_keep_load(kbuf, size);
    if (trace)
        fprintf(trace, "keep %u size %d ver %d check %d load %d head %u\n", frames, size, (int)kbuf[4], ck, ld,   /* (head: the header's parts) */
                (unsigned)kbuf[12] | (unsigned)kbuf[13] << 8 | (unsigned)kbuf[14] << 16 | (unsigned)kbuf[15] << 24);
}
static uint32_t krnd;
static uint32_t krand(void) { krnd ^= krnd << 13; krnd ^= krnd >> 17; krnd ^= krnd << 5; return krnd; }
static void keep_fuzz(int rounds, uint32_t seed)
{
    int size = keep_take(), passed = 0;
    int np = kbuf[4] == 2 ? kbuf[15] : 0, rec0 = 16 + np * FP_EV_CHUNK * 8;   /* (format 2: where the parts' records begin) */
    krnd = seed ? seed : 1u;
    for (int k = 0; k < rounds; k++) {
        int n = size, m = 1 + (int)(krand() % 4u);
        memcpy(kmut, kbuf, (size_t)size);
        while (m--) {
            uint32_t r = krand(), where = r >> 8 & 3u;
            int pos = where == 0 ? (int)(krand() % 16u)                         /* the header */
                    : where == 3 || rec0 >= size ? (int)(krand() % (uint32_t)size)   /* anywhere */
                    : rec0 + (int)(krand() % (uint32_t)(size - rec0));          /* the records */
            uint8_t v = (uint8_t)krand();
            kmut[pos] = (r & 7u) == 0 ? 0xFF : (r & 7u) == 1 ? 0 : (r & 7u) == 2 ? (uint8_t)(kmut[pos] + 1) : (r & 7u) == 3 ? (uint8_t)(kmut[pos] ^ (1u << (v & 7))) : v;
        }
        if ((krand() & 15u) == 0)
            n = (int)(krand() % (uint32_t)(size + 1));
        if (!fp_keep_check(kmut, n))
            continue;
        passed++;
        if (!fp_keep_load(kmut, n))
            die("keepfuzz", "checked, not loaded");
        for (int sc = 0; sc < FP_SECS; sc++) {       /* each section played for a moment, with a layer begun and undone */
            fp_send(C_SECTION, sc, 0, 0, 0, 0);
            run_block();
            fp_send(C_PLAY, 0, 0, 0, 0, 0);
            for (int b = 0; b < 3; b++)
                run_block();
            fp_send(C_REC, (int)(krand() & 3u), 0, 0, 0, 0);
            run_block();
            fp_send(C_STOP, 0, 0, 0, 0, 0);
            run_block();
            if (!fp_test_pool())
                die("keepfuzz", "the loop memory's count is off");
        }
    }
    if (!fp_keep_load(kbuf, size))
        die("keepfuzz", "the loops as they were did not load");
    run_block();
    if (trace)
        fprintf(trace, "keepfuzz %u n %d passed %d\n", frames, rounds, passed);
}

static void wait_for(const char *s)
{
    char *e;
    double v = strtod(s, &e), fr;
    if (*e == 'k')
        fr = v * block;
    else if (*e == 's')
        fr = v * (double)rate;
    else if (*e == 'b')
        fr = v * 60.0 / (double)fp_st.bpm * (double)rate;
    else
        fr = v * 0.001 * (double)rate;
    uint32_t end = frames + (uint32_t)(fr + 0.5);
    while ((int32_t)(end - frames) > 0)
        run_block();
}

static int set_part(const char *n, double v)
{
    size_t len = strlen(n);
    int i = n[len - 1] - '0';
    if (len < 2 || i < 0 || i >= FP_PARTS)
        return 0;
    fp_part_prm *p = &fp_prm.part[i];
    fpp_mods_t *md = &fpp_set.md[i];
#define M(nm, fld) if (!strncmp(n, nm, len - 1) && strlen(nm) == len - 1) { md->fld = (int32_t)v; return 1; }
    M("chord", chord) M("csize", size) M("strum", strum) M("voicing", voicing) M("arp", arp) M("pattern", pattern)
    M("adensity", density) M("octaves", octaves)
#undef M
    /* (1.6) the sound's three macros, 0..1: maca, macb, macc */
    if (len == 5 && !strncmp(n, "mac", 3) && n[3] >= 'a' && n[3] < 'a' + FP_MACROS) { p->mac[n[3] - 'a'] = (float)v; return 1; }
#define F(nm, fld) if (!strncmp(n, nm, len - 1) && strlen(nm) == len - 1) { p->fld = (float)v; return 1; }
#define I(nm, fld) if (!strncmp(n, nm, len - 1) && strlen(nm) == len - 1) { p->fld = (int32_t)v; return 1; }
    I("sound", sound) I("oct", oct) I("mute", mute)
    F("tone", tone) F("attack", attack) F("release", release) F("space", space) F("press", press) F("slide", slide)
    F("glide", glide) F("level", level) F("pan", pan) F("mwander", mwander)
    F("density", density) F("drift", drift) I("rate", rate) I("stay", stay) I("dice", dice)
    F("porta", porta) F("vib", vib) F("vdelay", vdelay) F("trem", trem)
#undef F
#undef I
    return 0;
}
static void set(const char *n, double v)
{
#define F(nm, var) if (!strcmp(n, nm)) { var = (float)v; return; }
#define I(nm, var) if (!strcmp(n, nm)) { var = (int32_t)v; return; }
    if (!strcmp(n, "fx_depth"))                  /* (1.6: the FX page's DEPTH is every effect's own DEPTH at once, as the app has it) */
        for (int i = 0; i < FP_FX; i++)
            fp_prm.fxp[i][0] = (float)v;
    F("fx_depth", fp_prm.fx_depth) F("drive", fp_prm.drive) F("echo", fp_prm.echo) F("reverb", fp_prm.reverb)
    F("volume", fp_prm.volume) I("after", fp_prm.after) I("latency", fp_prm.latency) I("tempo", fp_prm.tempo) I("feel", fp_prm.feel)
    I("mode", fpp_set.mode) I("keys_part", fpp_set.keys_part) I("key_press", fpp_set.key_press)
    I("octave", fpp_set.octave) I("mpe", fpp_set.mpe) I("bend", fpp_set.bend) I("slide_abs", fpp_set.slide_abs)
    I("grid", fpp_set.grid) I("key", fpp_set.key) I("scale", fpp_set.scale) I("grid_oct", fpp_set.grid_oct)
    I("pad_link", fpp_set.pad_link) I("pad_notes", fpp_set.pad_notes) I("slide_rel", fpp_set.slide_rel)
    I("limit", fp_voice_limit)
    I("xy0", fp_prm.xy_kind[0]) I("xy1", fp_prm.xy_kind[1]) I("xy2", fp_prm.xy_kind[2]) I("xy3", fp_prm.xy_kind[3])
#undef F
#undef I
    if (!set_part(n, v))
        die("no setting", n);
}

static int button(const char *n)
{
    static const char *const B[PB_COUNT] = {"FX", "PART1", "PART2", "PART3", "PART4", "REC", "PLAY", "REDO"};
    for (int i = 0; i < PB_COUNT; i++)
        if (!strcmp(n, B[i]))
            return i;
    die("no button", n);
    return 0;
}

static void print(const char *what, const char *arg)
{
    if (!trace)
        return;
    if (!strcmp(what, "time")) {
        fprintf(trace, "time %u\n", frames);
    } else if (!strcmp(what, "st")) {
        fprintf(trace, "st %u run %d len %d beats %d bpm %.2f", frames, fp_st.running, fp_st.master_len, fp_st.beats,
                (double)fp_st.bpm);
        for (int i = 0; i < FP_PARTS; i++)
            fprintf(trace, " | %d %d %d %d %d", fp_st.state[i], fp_st.len[i], fp_st.takes[i], fp_st.events[i],
                    fp_prm.part[i].mute);
        fprintf(trace, "\n");
    } else if (!strcmp(what, "sec")) {
        fprintf(trace, "sec %u on %d next %d has %d free %d pool %d own %d\n", frames, (int)fp_st.sec, (int)fp_st.sec_next,
                (int)fp_st.sec_has, (int)fp_st.ev_free, fp_test_pool(), (int)fp_st.sec_own);
    } else if (!strcmp(what, "fill")) {              /* (1.7) 0, or 1 + the kit's part + 4 * the figure */
        fprintf(trace, "fill %u %d at %d\n", frames, (int)fp_st.fill, (int)fp_st.m_pos);   /* (at: where the first loop's clock is) */
    } else if (!strcmp(what, "voices")) {
        fprintf(trace, "voices %u %d", frames, fp_st.voices);
        for (int i = 0; i < FP_VOICES; i++)
            if (fp_st.v_part[i] >= 0)
                fprintf(trace, " | %d %d %d %.3f %.3f %.3f %.4f", fp_st.v_part[i], fp_st.v_note[i], fp_st.v_loop[i],
                        (double)fp_st.v_pitch[i], (double)fp_st.v_press[i], (double)fp_st.v_slide[i],
                        (double)fp_st.v_amp[i]);
        fprintf(trace, "\n");
    } else if (!strcmp(what, "fx")) {
        fprintf(trace, "fx %u mask %x latch %x edit %d touch %x\n", frames, (unsigned)fp_fx_mask, (unsigned)fpp_st.fx_latch,
                (int)fpp_st.fx_edit, (unsigned)fp_fx_touch);
    } else if (!strcmp(what, "xy")) {            /* the FX PAD's zones: on, x, y, z, how far in each effect is */
        fprintf(trace, "xy %u", frames);
        for (int i = 0; i < FP_XY; i++)
            fprintf(trace, " | %d %d %.3f %.3f %.3f %.3f", (int)fp_prm.xy_kind[i], (int)fp_xy[i].on, (double)fp_xy[i].x,
                    (double)fp_xy[i].y, (double)fp_xy[i].z, (double)fp_xy_level(i));
        fprintf(trace, "\n");
    } else if (!strcmp(what, "field")) {
        int p = arg ? atoi(arg) & 3 : 0;
        fprintf(trace, "field %u %d dice %d step %d n %d", frames, p, fp_st.f_dice[p], fp_st.f_step[p], fp_st.f_n[p]);
        for (int i = 0; i < fp_st.f_n[p]; i++)
            fprintf(trace, " | %d %.3f", fp_st.f_note[p][i], (double)fp_st.f_w[p][i]);
        fprintf(trace, "\n");
    } else if (!strcmp(what, "grid")) {          /* part N's grid as the picture lays it: its notes, row 0 first */
        int p = arg ? atoi(arg) & 3 : 0, g = fpp_grid_n();
        int32_t pg, ph, pk, po;
        fpp_pad_wants(&pg, &ph, &pk, &po);
        fprintf(trace, "grid %u %d %d pad %d %d %d %d |", frames, p, g, (int)pg, (int)ph, (int)pk, (int)po);
        for (int r = 0; r < g; r++)
            for (int c = 0; c < g; c++)
                fprintf(trace, " %d", fpp_grid_note(p, c, r));
        fprintf(trace, "\n");
    } else if (!strcmp(what, "macros")) {        /* (1.6) each sound's three macros, by name */
        for (int i = 0; i < FP_SOUNDS; i++)
            fprintf(trace, "macros %d %s|%s|%s|%s\n", i, fp_sound_name(i), fp_macro_name(i, 0), fp_macro_name(i, 1),
                    fp_macro_name(i, 2));
    } else {
        die("print what?", what);
    }
}

int main(int argc, char **argv)
{
    const char *script = 0, *out = 0, *tr = 0, *fl = 0;
    char line[256];
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) tr = argv[++i];
        else if (!strcmp(argv[i], "-f") && i + 1 < argc) fl = argv[++i];
        else if (!strcmp(argv[i], "-b") && i + 1 < argc) block = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-r") && i + 1 < argc) rate = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "-q")) quiet = 1;
        else script = argv[i];
    }
    if (!script)
        die("usage: fphost SCRIPT [-o out.wav] [-t trace.txt] [-f out.f32] [-b BLOCK] [-r RATE] [-q]", 0);
    if (block < FP_SUB || block > FP_BLOCK || block % FP_SUB)
        die("a block is a multiple of 32 frames, at most 256", 0);
    FILE *f = strcmp(script, "-") ? fopen(script, "r") : stdin;
    if (!f)
        die("cannot read", script);
    if (tr && !(trace = fopen(tr, "w")))
        die("cannot write", tr);
    if (fl && !(f32 = fopen(fl, "wb")))
        die("cannot write", fl);
    if (out) {
        if (!(wav = fopen(out, "wb")))
            die("cannot write", out);
        wav_head(wav, 0);
    }
    fp_engine_init(rate);
    fp_stems(st_get, FP_STEMS, FP_STEMS);
    fpp_set.key_press = 1;
    fpp_set.scale = 7;
    for (int i = 0; i < FP_PARTS; i++) {               /* (the chords and the arp off, as the app's defaults set them) */
        fpp_set.md[i].size = FPC_TRIAD; fpp_set.md[i].voicing = FPC_AUTO; fpp_set.md[i].density = 50; fpp_set.md[i].octaves = 1;
    }
    fp_prm.latency = 2 * block;
    fpp_init(rate);
    while (fgets(line, sizeof line, f)) {
        char *a[5] = {0, 0, 0, 0, 0};
        int n = 0;
        char *h = strchr(line, '#');
        if (h)
            *h = 0;
        for (char *t = strtok(line, " \t\r\n"); t && n < 5; t = strtok(0, " \t\r\n"))
            a[n++] = t;
        if (!n)
            continue;
        if (!strcmp(a[0], "set") && n >= 3) set(a[1], atof(a[2]));
        else if (!strcmp(a[0], "key") && n >= 3) fpp_post(PE_KEY, atoi(a[1]), atoi(a[2]));
        else if (!strcmp(a[0], "kpress") && n >= 3) fpp_post(PE_KPRESS, atoi(a[1]), atoi(a[2]));
        else if (!strcmp(a[0], "btn") && n >= 3) fpp_post(PE_BTN, button(a[1]), atoi(a[2]));
        else if (!strcmp(a[0], "tap") && n >= 2) {
            fpp_post(PE_BTN, button(a[1]), 1);
            run_block();
            run_block();
            fpp_post(PE_BTN, button(a[1]), 0);
        }
        else if (!strcmp(a[0], "sel") && n >= 2) fpp_post(PE_SELECT, atoi(a[1]), 0);
        else if (!strcmp(a[0], "side")) fpp_post(PE_SIDE, 0, 0);
        else if (!strcmp(a[0], "fxk") && n >= 4)         /* fxk FX K V: effect FX's own setting K (1..3) as its knob has it */
            fp_prm.fxp[atoi(a[1]) & 15][(atoi(a[2]) - 1) % FP_FXK] = fp_fx_val(atoi(a[1]) & 15, (atoi(a[2]) - 1) % FP_FXK, atoi(a[3]));
        else if (!strcmp(a[0], "lock") && n >= 3) fpp_post(PE_FX_LOCK, atoi(a[1]), atoi(a[2]));   /* lock FX 0|1: KNOB 4 on a held effect */
        else if (!strcmp(a[0], "sustain") && n >= 2) fpp_post(PE_SUSTAIN, atoi(a[1]), 0);
        else if (!strcmp(a[0], "xy") && n >= 5) {        /* xy ZONE X Y Z: a finger on the FX PAD's zone (the engine's own) */
            fp_xy_t *z = &fp_xy[atoi(a[1]) & 3];
            z->x = (float)atof(a[2]); z->y = (float)atof(a[3]); z->z = (float)atof(a[4]); z->on = 1;
        }
        else if (!strcmp(a[0], "xyoff") && n >= 2) fp_xy[atoi(a[1]) & 3].on = 0;
        else if (!strcmp(a[0], "xylatch") && n >= 2) fp_xy[atoi(a[1]) & 3].on = 2;
        else if ((!strcmp(a[0], "midi") || !strcmp(a[0], "pad")) && n >= 4) {
            if (mqn < 256) {
                mq[mqn][3] = a[0][0] == 'p';
                mq[mqn][0] = (uint8_t)strtol(a[1], 0, 0);
                mq[mqn][1] = (uint8_t)strtol(a[2], 0, 0);
                mq[mqn][2] = (uint8_t)strtol(a[3], 0, 0);
                mqn++;
            }
        }
        else if (!strcmp(a[0], "wait") && n >= 2) wait_for(a[1]);
        else if (!strcmp(a[0], "wav") && n >= 2) {
            wav_stop();
            if (!(wav = fopen(a[1], "wb")))
                die("cannot write", a[1]);
            wav_frames = 0;
            wav_head(wav, 0);
        }
        else if (!strcmp(a[0], "wavstop")) wav_stop();
        else if (!strcmp(a[0], "stems") && n >= 2) {
            stw_stop();
            if (!(stw = fopen(a[1], "wb")))
                die("cannot write", a[1]);
            stw_frames = 0;
            stw_head(stw, 0);
        }
        else if (!strcmp(a[0], "stemsstop")) stw_stop();
        else if (!strcmp(a[0], "section") && n >= 2) fpp_post(PE_SECTION, atoi(a[1]), 0);
        else if (!strcmp(a[0], "fill")) fpp_post(PE_FILL, 0, 0);          /* (1.7) as FX + SEQ */
        else if (!strcmp(a[0], "keep")) keep_trip();
        else if (!strcmp(a[0], "keepfuzz") && n >= 3) keep_fuzz(atoi(a[1]), (uint32_t)strtoul(a[2], 0, 0));
        else if (!strcmp(a[0], "mark")) { if (trace) fprintf(trace, "mark %u %s\n", frames, a[1] ? a[1] : ""); }
        else if (!strcmp(a[0], "print") && n >= 2) print(a[1], a[2]);
        else die("what is", a[0]);
    }
    wav_stop();
    stw_stop();
    if (trace)
        fclose(trace);
    if (f32)
        fclose(f32);
    if (!quiet)
        fprintf(stderr, "fphost: %u frames, %.2f s\n", frames, (double)frames / (double)rate);
    return 0;
}
