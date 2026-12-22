/* Random hands on a Vibe: what nobody thought of asking. The firmware's own C on the VIBE FM SDK's C, called as a host
 * calls it, with the sanitizers under it. A seed is one visitor, who presses, holds, turns and drags whatever there is,
 * three to twenty things a second: pads, keys, buttons, encoders, the display and the stage with a mouse, the pedals, a
 * DAW's parameters, transport and saving, MIDI, a clock at CLK IN, a signal at IN 1 and IN 2 (now and then with a number
 * in it that is none), at 44.1, 48 or 96 kHz in blocks of 64 to 256. Then everything is let go and STOP pressed twice.
 *
 *   random_test <first seed> <how many> <seconds each plays>
 *
 * It fails when a sanitizer finds something, when the sound has a number that is none or far too big, when a visitor
 * takes longer than two minutes (a hang), and when STOP is not silence: when anything still sounds 15 seconds later.
 * It also says how many heard nothing in the eight seconds after the next PLAY: that can be right (every part turned
 * down), so it is only told.
 *
 * A seed plays the same every time. An odd one starts with the files the even one before it left, as a project that is
 * opened again: to see 17 fail once more, play 16 and 17. SAY=17 prints what it does.
 *
 * The same file in PIKOVIBE, FMLOOP and FINGERPAINT: it knows nothing of the firmware it plays.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "vibe.h"

/* the SDK's side of the host, by name (sdk/src/vibe_sdk.c) */
float *vibe_wasm_io(void);
void vibe_wasm_init(float rate);
void vibe_wasm_event(int type, int id, int down, float value, int midi);
void vibe_wasm_audio(int frames, int inputs);
void *vibe_wasm_transport(void);
uint16_t *vibe_wasm_draw(void);
uint16_t *vibe_wasm_stage_draw(void);
void *vibe_wasm_stage_info(void);
void *vibe_wasm_midi_out(void);
int vibe_wasm_param_count(void);

/* what a visitor leaves behind, in memory the visitors share (each is a process of its own: a firmware starts once) */
#define FILES 16
#define FILE_MAX (4 << 20)
typedef struct { char name[48]; int len; uint8_t data[FILE_MAX]; } file_t;      /* len < 0: none */
typedef struct { file_t file[FILES]; double after_stop, after_play, peak; } shared_t;
static shared_t *S;

/* ---- the host's storage ---- */
static file_t *file(const char *name, int nl, int make)
{
    int i;
    for (i = 0; i < FILES; i++)
        if (S->file[i].len >= 0 && (int)strlen(S->file[i].name) == nl && !memcmp(S->file[i].name, name, (size_t)nl))
            return &S->file[i];
    if (!make || nl >= (int)sizeof S->file[0].name)
        return 0;
    for (i = 0; i < FILES; i++)
        if (S->file[i].len < 0) {
            memcpy(S->file[i].name, name, (size_t)nl);
            S->file[i].name[nl] = 0;
            return &S->file[i];
        }
    return 0;
}
static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int list(char *to, int room)
{
    char *name[FILES];
    int i, n = 0, len = 0;
    for (i = 0; i < FILES; i++)
        if (S->file[i].len >= 0)
            name[n++] = S->file[i].name;
    qsort(name, (size_t)n, sizeof *name, by_name);
    for (i = 0; i < n; i++) {
        int l = (int)strlen(name[i]);
        if (len + l + 1 > room)
            break;
        memcpy(to + len, name[i], (size_t)l);
        to[len + l] = '\n';
        len += l + 1;
    }
    return len;
}
int vibe_host_store(int op, const char *name, int nl, void *data, int len)
{
    file_t *f = op >= 0 && op <= 3 ? file(name, nl, op == 1) : 0;
    switch (op) {
    case 0:                                                      /* read */
        if (!f)
            return -1;
        if (len > f->len)
            len = f->len;
        memcpy(data, f->data, (size_t)len);
        return len;
    case 1:                                                      /* write */
        if (!f || len > FILE_MAX)
            return -1;
        memcpy(f->data, data, (size_t)len);
        f->len = len;
        return 0;
    case 2:                                                      /* how long is it */
        return f ? f->len : -1;
    case 3:                                                      /* away with it */
        if (!f)
            return -1;
        f->len = -1;
        return 0;
    case 4:
        return list(data, len);
    }
    return -1;                                                   /* no media, no pictures: a visitor with nothing to drop */
}
void vibe_host_log(const char *s, int len) { (void)s; (void)len; }
void vibe_host_request(int what) { (void)what; }

/* ---- the dice (mulberry32) ---- */
static uint32_t dice;
static double roll(void)                                         /* 0 to 1 */
{
    uint32_t t;
    dice += 0x6D2B79F5u;
    t = (dice ^ dice >> 15) * (1u | dice);
    t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
    return (double)(t ^ t >> 14) / 4294967296.0;
}
static int upto(int n) { return (int)(roll() * n); }             /* 0 to n - 1 */
#define ONE_OF(...) (((const double[]){__VA_ARGS__})[upto((int)(sizeof((const double[]){__VA_ARGS__}) / sizeof(double)))])

/* ---- the visitor ---- */
static int seed, say, rate, block, stage_w, stage_h;
static double now;                                               /* seconds of sound so far */
static struct { int type, id; } held[256];
static int n_held, inputs, broken_in;
static struct { int on; double bpm, beat; } daw;

static void event(int type, int id, int down, double value, int midi)
{
    if (say)
        printf("%8.3f s  type %2d  id %3d  %s  %.3f  %06x\n", now, type, id, down ? "down" : "up  ", value, (unsigned)midi);
    vibe_wasm_event(type, id, down, (float)value, midi);
}
static void midi(int status, int a, int b) { event(VIBE_EV_MIDI, 0, 0, 0, status | a << 8 | b << 16); }
static void up(int type, int id)
{
    if (type == VIBE_EV_MIDI)
        midi(0x80 | id >> 8, id & 127, 0);
    else
        event(type, id, 0, 0, 0);
}
static void press(int type, int id, double value)                /* pressed and held; held already: let go */
{
    int i;
    for (i = 0; i < n_held; i++)
        if (held[i].type == type && held[i].id == id) {
            held[i] = held[--n_held];
            up(type, id);
            return;
        }
    if (n_held < 256) {
        held[n_held].type = type;
        held[n_held++].id = id;
    }
    if (type == VIBE_EV_MIDI)
        midi(0x90 | id >> 8, id & 127, 1 + (int)(value * 126));
    else
        event(type, id, 1, value, 0);
}
static void all_up(void)
{
    while (n_held) {
        n_held--;
        up(held[n_held].type, held[n_held].id);
    }
}
static int stage_at(void) { int y = upto(stage_h); return y * 4096 + upto(stage_w); }
static void stage(void)                                          /* a click, a drag, the wheel */
{
    double r = roll();
    if (r < 0.1) {
        event(VIBE_EV_STAGE, VIBE_STAGE_WHEEL, 0, ONE_OF(-1, 1, 0.3, -0.2), 0);
        return;
    }
    if (r < 0.6)
        event(VIBE_EV_STAGE, VIBE_STAGE_DOWN, 1, stage_at(), 0);
    if (r > 0.3)
        event(VIBE_EV_STAGE, VIBE_STAGE_MOVE, 1, stage_at(), 0);
    if (r < 0.9)
        event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, stage_at(), 0);
}
static void display(void)
{
    int at = upto(320) * 512 + upto(480);
    event(VIBE_EV_TOUCH, VIBE_TOUCH_DOWN, 1, at, 0);
    if (roll() < 0.5)
        event(VIBE_EV_TOUCH, VIBE_TOUCH_MOVE, 1, at = upto(320) * 512 + upto(480), 0);
    event(VIBE_EV_TOUCH, VIBE_TOUCH_UP, 0, at, 0);
}
static void transport(void)                                      /* a DAW starts, changes its tempo, jumps, stops */
{
    if (daw.on && roll() < 0.5) {
        daw.on = 0;
        event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 0, 0, 0);
        return;
    }
    daw.bpm = 40 + roll() * 200;
    event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_TEMPO, 0, daw.bpm, 0);
    if (!daw.on) {
        daw.on = 1;
        daw.beat = 0;
        event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 1, 0, 0);
    } else if (roll() < 0.3)
        daw.beat = upto(64);
}
static void any_midi(void)
{
    int ch = roll() < 0.7 ? 0 : upto(16);
    double r = roll();
    if (r < 0.6)
        press(VIBE_EV_MIDI, ch << 8 | (24 + upto(80)), roll());
    else if (r < 0.75)
        midi(0xE0 | ch, upto(128), upto(128));                   /* bend */
    else if (r < 0.85)
        midi(0xD0 | ch, upto(128), 0);                           /* pressure */
    else
        midi(0xB0 | ch, roll() < 0.5 ? 74 : upto(120), upto(128));       /* a controller: slide, most of all */
}
static void something(void)
{
    double r = roll();
    int i;
    if (r < 0.18)
        press(VIBE_EV_PAD, upto(16), 0.1 + 0.9 * roll());
    else if (r < 0.32)
        press(VIBE_EV_KEY, upto(25), 0.1 + 0.9 * roll());
    else if (r < 0.52) {
        if ((i = upto(VB_COUNT)) != VB_STOP || roll() < 0.5)
            press(VIBE_EV_BUTTON, i, 0);
    } else if (r < 0.68)
        event(VIBE_EV_ENCODER, upto(VE_COUNT), 0, ONE_OF(-1, 1, -3, 3, 0.25, -0.5, 12, -12), 0);
    else if (r < 0.74) {
        if (vibe_wasm_param_count())
            event(VIBE_EV_PARAM, upto(vibe_wasm_param_count()), 0, roll() * ONE_OF(1, 1, 10, 127), 0);
    } else if (r < 0.86)
        stage();
    else if (r < 0.89)
        display();
    else if (r < 0.91)
        event(VIBE_EV_PEDAL, upto(2), upto(2), roll(), 0);
    else if (r < 0.93)
        transport();
    else if (r < 0.96)
        any_midi();
    else if (r < 0.97)
        for (i = 0; i < 4; i++)
            event(VIBE_EV_CLOCK, 0, 0, i ? 0.02 + roll() * 0.2 : 0, 0);
    else if (r < 0.98) {
        inputs = (int)ONE_OF(0, 1, 3);
        broken_in = inputs && roll() < 0.2;
    } else if (r < 0.99)
        event(VIBE_EV_SAVE, 0, 0, 0, 0);
    else
        all_up();
}

/* ---- some seconds of sound, with so many things done a second; back comes the loudest of it ---- */
static double play(double seconds, double hands)
{
    double peak = 0;
    int b, i, n = (int)ceil(seconds * rate / block), frame = (int)lround(0.032 * rate / block);
    for (b = 0; b < n; b++) {
        vibe_transport_info *t = vibe_wasm_transport();
        float *io = vibe_wasm_io();                              /* IN 1, OUT 1, OUT 2, IN 2: 256 frames each */
        uint32_t *out;
        if (hands > 0 && roll() < hands * block / rate)
            something();
        if (inputs) {
            for (i = 0; i < block; i++)
                io[i] = io[768 + i] = (float)(0.3 * sin(2 * M_PI * 220 * (now + (double)i / rate)));
            if (broken_in)
                io[3] = NAN;
            broken_in = 0;
        }
        t->has = t->playing = daw.on;
        if (daw.on) {
            t->bpm = (float)daw.bpm;
            t->sig_num = t->sig_den = 4;
            t->beat = daw.beat;
            t->bar_start = floor(daw.beat / 4) * 4;
            daw.beat += (double)block / rate * daw.bpm / 60;
        }
        vibe_wasm_audio(block, inputs);
        out = vibe_wasm_midi_out();                              /* (what it sends is taken: written, read) */
        out[1] = out[0];
        io = vibe_wasm_io();
        for (i = 0; i < block; i++) {
            double l = fabs(io[256 + i]), r = fabs(io[512 + i]);
            if (!(l < 8 && r < 8)) {
                printf("seed %d: a broken number in the sound at %.2f s (%d Hz)\n", seed, now, rate);
                exit(1);
            }
            peak = fmax(peak, fmax(l, r));
        }
        now += (double)block / rate;
        if (b % frame == 0) {                                    /* a picture about 30 times a second */
            vibe_wasm_draw();
            if (roll() < 0.3)
                vibe_wasm_stage_draw();
        }
    }
    return peak;
}
static double db(double x) { return 20 * log10(x + 1e-10); }
static void button(int id, double after)
{
    event(VIBE_EV_BUTTON, id, 1, 0, 0);
    play(0.05, 0);
    event(VIBE_EV_BUTTON, id, 0, 0, 0);
    play(after, 0);
}
static void visit(double seconds)
{
    static const int RATE[3] = {44100, 48000, 96000};
    uint16_t *info;
    int i;
    alarm(120);
    dice = (uint32_t)seed;
    rate = RATE[seed % 3];
    block = (int)ONE_OF(64, 128, 128, 256);
    vibe_wasm_init((float)rate);
    info = vibe_wasm_stage_info();
    stage_w = info && info[0] ? info[0] : 960;
    stage_h = info && info[1] ? info[1] : 540;
    for (i = 0; i < 4; i++)
        S->peak = fmax(S->peak, play(seconds / 4, ONE_OF(3, 8, 20)));
    /* hands off, everything unplugged, STOP, STOP */
    all_up();
    event(VIBE_EV_STAGE, VIBE_STAGE_UP, 0, 0, 0);
    event(VIBE_EV_PEDAL, VIBE_PEDAL_SWITCH, 0, 0, 0);
    if (daw.on)
        event(VIBE_EV_TRANSPORT, VIBE_TRANSPORT_PLAY, 0, 0, 0);
    daw.on = inputs = 0;
    button(VB_STOP, 0.5);
    button(VB_STOP, 14);
    S->after_stop = db(play(1, 0));
    event(VIBE_EV_SAVE, 0, 0, 0, 0);
    button(VB_PLAY, 0);
    S->after_play = db(play(8, 0));
    if (S->after_stop > -60) {
        printf("seed %d: %.0f dB still sounds 15 s after STOP (%d Hz)\n", seed, S->after_stop, rate);
        exit(1);
    }
}

int main(int argc, char **argv)
{
    int first, n, i, bad = 0, quiet = 0;
    double seconds;
    const char *s = getenv("SAY");
    if (argc != 4) {
        fprintf(stderr, "usage: random_test <first seed> <how many> <seconds each plays>\n");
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
        if (seed == first || seed % 2 == 0)
            for (i = 0; i < FILES; i++)
                S->file[i].len = -1;
        S->after_play = 0;
        fflush(stdout);
        p = fork();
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
        } else if (S->after_play < -50) {
            quiet++;
            printf("seed %d: PLAY gives no sound afterwards (%.0f dB)\n", seed, S->after_play);
        }
    }
    printf("random hands, seeds %d to %d, %g s each: %d failed; loudest %.2f; %d without sound after the last PLAY\n",
           first, first + n - 1, seconds, bad, S->peak, quiet);
    return bad != 0;
}
