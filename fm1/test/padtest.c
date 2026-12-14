/* FINGERPAINT for the FM-1 - the pad's settings on the bench: fpm_pad.c's bytes against messages captured from real
 * ROLI devices, and what it sends and hears over a link. Prints "ok NAME" / "FAIL NAME detail", a line each.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky). */
#include <stdio.h>
#include <string.h>
#include "../app/fpm_pad.h"

static int fails;
static void ok(int c, const char *name, const char *detail)
{
    printf("%s %s%s%s\n", c ? "ok" : "FAIL", name, c ? "" : "  ", c ? "" : detail);
    if (!c) fails++;
}
static int same(const uint8_t *a, int n, const char *hex)
{
    uint8_t b[64]; int m = 0; unsigned v;
    while (*hex && sscanf(hex, "%2x", &v) == 1) { b[m++] = (uint8_t)v; hex += 2; while (*hex == ' ') hex++; }
    return m == n && !memcmp(a, b, (size_t)n);
}
static char hx[200];
static const char *hexs(const uint8_t *a, int n) { int k = 0; for (int i = 0; i < n; i++) k += sprintf(hx + k, "%02X ", a[i]); return hx; }

/* a reply as the pad sends it: 32-bit time, a config message (type 0x18, cmd 4, item, value, min, max), type 0 */
typedef struct { uint8_t b[64]; int n, bits; } bw;
static void put(bw *w, unsigned v, int n)
{
    while (n > 0) {
        if (!w->bits) w->b[w->n++] = 0;
        int take = 7 - w->bits; if (take > n) take = n;
        w->b[w->n - 1] |= (uint8_t)((v & ((1u << take) - 1u)) << w->bits);
        v >>= take; n -= take; w->bits = (w->bits + take) % 7;
    }
}
static int reply(int item, int value, uint8_t *out)
{
    bw w; memset(&w, 0, sizeof w);
    put(&w, 1234, 32); put(&w, 0x18, 7); put(&w, 4, 4); put(&w, (unsigned)item, 8); put(&w, (unsigned)value, 32);
    put(&w, 0, 32); put(&w, 18, 32); put(&w, 0, 7);
    uint8_t c = (uint8_t)w.n; for (int i = 0; i < w.n; i++) c = (uint8_t)(c + c * 2 + w.b[i]);
    int n = 0; const uint8_t H[6] = { 0xF0, 0, 0x21, 0x10, 0x77, 0x40 };
    for (int i = 0; i < 6; i++) out[n++] = H[i];
    for (int i = 0; i < w.n; i++) out[n++] = w.b[i];
    out[n++] = c & 0x7F; out[n++] = 0xF7;
    return n;
}

/* ROLI's topology as a block sends it (roli_HostPacketDecoder): 32-bit time, type 0x01, protocol version 1, the blocks
 * (each a 16-letter serial, 7 bits a letter, its index, battery level and charging), the joins (24 bits each), then
 * more messages if asked (an ACK), type 0 */
static int topo(const char *const *serial, int nd, int joins, int ack, uint8_t *out)
{
    bw w; memset(&w, 0, sizeof w);
    put(&w, 4321, 32); put(&w, 0x01, 7); put(&w, 1, 8); put(&w, (unsigned)nd, 7); put(&w, (unsigned)joins, 8);
    for (int d = 0; d < nd; d++) {
        const char *s = serial[d];
        for (int i = 0; i < 16; i++) put(&w, (unsigned)s[i] & 127u, 7);    /* (the serials here are all 16 letters) */
        put(&w, (unsigned)d, 7); put(&w, 25, 5); put(&w, 0, 1);
    }
    for (int j = 0; j < joins; j++) { put(&w, 0, 7); put(&w, 3, 5); put(&w, 1, 7); put(&w, 9, 5); }
    if (ack >= 0) { put(&w, 0x02, 7); put(&w, (unsigned)ack, 10); }
    put(&w, 0, 7);
    uint8_t c = (uint8_t)w.n; for (int i = 0; i < w.n; i++) c = (uint8_t)(c + c * 2 + w.b[i]);
    int n = 0; const uint8_t H[6] = { 0xF0, 0, 0x21, 0x10, 0x77, 0x41 };
    for (int i = 0; i < 6; i++) out[n++] = H[i];
    for (int i = 0; i < w.n; i++) out[n++] = w.b[i];
    out[n++] = c & 0x7F; out[n++] = 0xF7;
    return n;
}
static int is_topo(const uint8_t *m, int n) { return same(m, n, "F0 00 21 10 77 00 01 01 00 5D F7"); }
static const char *const LPM[1] = { "LPM0123456789ABC" }, *const LKB[1] = { "LKB0123456789ABC" };
static uint32_t hook_ack = 0xFFFFFFFFu;
static void hook(int type, uint32_t a, uint32_t b, uint32_t c, uint32_t ms) { (void)b; (void)c; (void)ms; if (type == 0x02) hook_ack = a; }
/* a link run for a while against a block that answers its topology with these serials (nd 0: it answers nothing) and
   every ask with what it was set to: what went out besides topology requests */
static int cfg[256];
static int run_block(const char *const *serial, int nd, uint32_t t0, uint32_t ms, int *topo_n)
{
    uint8_t m[64], r[96]; int n, rn, else_n = 0;
    *topo_n = 0;
    for (uint32_t t = t0; t < t0 + ms; t += 5) {
        n = fpad_next(t, m);
        if (!n) continue;
        if (is_topo(m, n)) { (*topo_n)++; if (nd) { rn = topo(serial, nd, nd - 1, -1, r); fpad_rx(r, rn, t + 3); } continue; }
        else_n++;
        if (n == 16 && m[6] == 0x10 && (m[7] & 15) == 0) cfg[((m[7] >> 4) | ((m[8] & 0x1F) << 3)) & 255] = (m[8] >> 5) | (m[9] << 2);
        else if (n == 16 && m[6] == 0x10 && (m[7] & 15) == 1) { int item = (m[12] >> 1) | ((m[13] & 3) << 6); rn = reply(item, cfg[item & 255], r); fpad_rx(r, rn, t + 3); }
    }
    return else_n;
}

int main(void)
{
    uint8_t m[32]; int n;
    /* captured on hardware (GRAB, a Seaboard Block; the owner's Lightpad): the payload and checksum do not depend on the index */
    n = fpad_enc_set(13, 64, m); ok(n == 16 && same(m + 6, 10, "10 50 01 10 00 00 00 00 0B F7"), "pad: setConfig 13 = 64 as captured on a ROLI block", hexs(m, n));
    n = fpad_enc_set(13, 0, m);  ok(n == 16 && same(m + 6, 10, "10 50 01 00 00 00 00 00 7B F7"), "pad: setConfig 13 = 0 as captured", hexs(m, n));
    n = fpad_enc_cmd(3, m);      ok(same(m, n, "F0 00 21 10 77 00 01 03 00 63 F7"), "pad: ping as captured", hexs(m, n));
    n = fpad_enc_cmd(1, m);      ok(same(m, n, "F0 00 21 10 77 00 01 01 00 5D F7"), "pad: topology request as the owner's pad answered it", hexs(m, n));
    /* the worked examples of the research (ROLI's packet builder) */
    n = fpad_enc_set(22, 1, m);  ok(same(m, n, "F0 00 21 10 77 00 10 60 22 00 00 00 00 00 5E F7"), "pad: scale minor", hexs(m, n));
    n = fpad_enc_set(5, -3, m);  ok(same(m, n, "F0 00 21 10 77 00 10 50 20 7F 7F 7F 7F 03 73 F7"), "pad: a negative key", hexs(m, n));
    n = fpad_enc_set(20, 4, m);  ok(same(m, n, "F0 00 21 10 77 00 10 40 02 01 00 00 00 00 2F F7"), "pad: grid 4x4", hexs(m, n));
    n = fpad_enc_ask(22, m);     ok(same(m, n, "F0 00 21 10 77 00 10 01 00 00 00 00 2C 00 15 F7"), "pad: ask for the scale", hexs(m, n));
    n = reply(22, 1, m);         ok(same(m, n, "F0 00 21 10 77 40 52 09 00 00 00 43 2C 04 00 00 00 00 00 00 00 00 10 01 00 00 00 00 61 F7"), "pad: the reply the bench builds is ROLI's", hexs(m, n));

    /* a link: first only ROLI's topology request, until the block says it is a Lightpad; then every setting goes out
       once, paced; then the read-backs; nothing before the link has settled */
    for (int i = 0; i < FPAD_N; i++) fpad_want(i, 0);
    fpad_want(FPAD_SCALE, 1); fpad_want(FPAD_KEY, 9); fpad_want(FPAD_GRID, 5); fpad_want(FPAD_HIDE, 0); fpad_want(FPAD_OCTAVE, 0);
    fpad_link(1, 1000);
    int sets = 0, asks = 0, first = -1, last_set = 0, gaps_ok = 1, prev = -100, mpe_ok = 0, grid_ok = 0, api = 0, tq = 0, tq_else = 0;
    uint32_t t;
    uint8_t r[96]; int rn;
    rn = reply(20, 4, r); fpad_rx(r, rn, 1100);                  /* (a settings reply before it said who it is: not believed) */
    ok(fpad.answers == FPAD_ASK_NOT_YET && fpad.got[FPAD_GRID] == FPAD_UNKNOWN, "pad: nothing it says counts before it says who it is", "");
    for (t = 1000; t < 2500; t += 5) {
        n = fpad_next(t, m);
        if (!n) continue;
        if (first < 0) first = (int)t;
        if (is_topo(m, n)) tq++; else tq_else++;
    }
    ok(first >= 1600 && tq >= 3 && !tq_else && fpad.who == FPAD_WHO_ASKING, "pad: until it says who it is, only ROLI's topology request goes out (a question: nothing on it changes)", "");
    rn = topo(LPM, 1, 0, -1, r);
    ok(rn == 36, "pad: a Lightpad M's topology (one block, no joins) is 36 bytes", hexs(r, rn));
    fpad_rx(r, rn, 2500);
    ok(fpad.who == FPAD_WHO_PAD && !strcmp(fpad.model, "LPM"), "pad: a Lightpad M says so (its serial starts LPM)", fpad.model);
    first = -1; prev = -100;
    for (t = 2500; t < 5500; t += 5) {
        n = fpad_next(t, m);
        if (!n) continue;
        if (first < 0) first = (int)t;
        if ((int)t - prev < 25) gaps_ok = 0;
        prev = (int)t;
        if (n == 16 && m[6] == 0x10 && (m[7] & 15) == 0) {
            sets++; last_set = (int)t;
            int item = (m[7] >> 4) | ((m[8] & 0x1F) << 3), v = (m[8] >> 5) | (m[9] << 2);
            if (item == 2 && v == 1) mpe_ok = 1;
            if (item == 20 && v == 5) grid_ok = 1;
        } else if (n == 16 && m[6] == 0x10 && (m[7] & 15) == 1) asks++;
        else if (same(m, n, "F0 00 21 10 77 00 01 00 00 5A F7")) api = (int)t;
    }
    ok(first >= 2500 && first < 2600, "pad: its settings right after it said so", "");
    ok(sets == FPAD_N && mpe_ok && grid_ok, "pad: every setting once, MPE on and the grid among them", "");
    ok(gaps_ok, "pad: at least 25 ms between messages", "");
    ok(last_set - first < 600, "pad: all of it within 0.6 s", "");
    ok(asks >= 6, "pad: then it asks what the pad has", "");
    ok(api > 0 && fpad.answers == FPAD_ASK_NOT_YET, "pad: a pad that answers nothing gets ROLI's API mode", "");

    /* a pad that answers: the replies are read, a grid we did not set is the side button, and the grid goes back */
    fpad_link(0, 6000); fpad_link(1, 6000);
    int resent = 0, pad_grid = 5;                                    /* the pad as a pad: it keeps what it is sent */
    for (t = 6000; t < 10000; t += 5) {
        if (t == 8000) pad_grid = 1;                                 /* the side button: 5 -> 1 */
        n = fpad_next(t, m);
        if (n && is_topo(m, n)) { rn = topo(LPM, 1, 0, -1, r); fpad_rx(r, rn, t + 3); }
        else if (n == 16 && m[6] == 0x10 && (m[7] & 15) == 1) {    /* an ask: answer with what it has */
            int item = (m[12] >> 1) | ((m[13] & 3) << 6);
            int v = item == 20 ? pad_grid : item == 2 ? 1 : item == 7 ? 2 : 48;
            uint8_t r[40]; int rn = reply(item, v, r);
            fpad_rx(r, rn, t + 3);
        } else if (n == 16 && m[6] == 0x10 && (m[7] & 15) == 0) {
            int item = (m[7] >> 4) | ((m[8] & 0x1F) << 3), v = (m[8] >> 5) | (m[9] << 2);
            if (item == 20) { pad_grid = v; if (t > 8000) resent++; }
        }
    }
    ok(fpad.answers == FPAD_ASK_YES && fpad.got[FPAD_MPE] == 1 && fpad.got[FPAD_SLIDE_MODE] == 2, "pad: its answers are read (MPE on, slide from the touch)", "");
    ok(fpad.side_n == 1, "pad: a grid that changes by itself counts as one press of the side button", "");
    ok(resent >= 1, "pad: and the grid FINGERPAINT wants is sent again", "");

    /* 1.6: a ROLI device that is not a Lightpad (a LUMI Keys / ROLI Piano M, LKB) keeps what it is sent in its own memory:
       it is only ever asked who it is, now and then, and nothing it says is read as a pad's */
    int tn, sent_else;
    memset(cfg, 0, sizeof cfg); cfg[5] = 3;                         /* (its own transpose: must stay 3) */
    fpad_link(0, 20000); fpad_link(1, 20000);
    sent_else = run_block(LKB, 1, 20000, 12000, &tn);
    ok(!sent_else && cfg[5] == 3 && fpad.who == FPAD_WHO_OTHER && !strcmp(fpad.model, "LKB"), "pad: a ROLI Piano M (LKB) gets no setting at all, its transpose stays", fpad.model);
    ok(tn >= 4 && tn <= 8 && fpad.answers == FPAD_ASK_NOT_YET && !fpad.set_done, "pad: it is asked who it is every 2 s, and is no pad that answers", "");
    {
        static const char *const SB_LP[2] = { "SBB0000000000000", "LPM0123456789ABC" }, *const LP_LP[2] = { "LPM0123456789ABC", "LPB0000000000000" };
        fpad_link(0, 40000); fpad_link(1, 40000);
        sent_else = run_block(SB_LP, 2, 40000, 4000, &tn);
        ok(!sent_else && fpad.who == FPAD_WHO_OTHER && !strcmp(fpad.model, "SBB"), "pad: a Seaboard Block on the cable with a Lightpad joined to it: the block on the cable decides, nothing sent", fpad.model);
        fpad_link(0, 50000); fpad_link(1, 50000);
        sent_else = run_block(LP_LP, 2, 50000, 4000, &tn);
        ok(sent_else >= FPAD_N && fpad.who == FPAD_WHO_PAD && fpad.answers == FPAD_ASK_YES, "pad: two Lightpads joined, the M on the cable: set up", "");
    }
    /* a device that answers nothing (any USB or Bluetooth MIDI device): asked 6 times, then every 4 s; a late answer counts */
    fpad_link(0, 60000); fpad_link(1, 60000);
    sent_else = run_block(LPM, 0, 60000, 20000, &tn);
    ok(!sent_else && fpad.who == FPAD_WHO_SILENT && tn >= 9 && tn <= 12, "pad: a device that answers nothing gets only the question, 6 times, then every 4 s", "");
    rn = topo(LPM, 1, 0, 77, r); hook_ack = 0xFFFFFFFFu; fpad_hook = hook;
    fpad_rx(r, rn, 80000);
    ok(fpad.who == FPAD_WHO_PAD && hook_ack == 77u, "pad: a late answer is believed, and a message after the topology in the same packet is still read", "");
    n = 0; for (t = 80005; t < 81000 && !n; t += 5) n = fpad_next(t, m);
    ok(n == 16 && m[6] == 0x10 && (m[7] & 15) == 0, "pad: then its settings go out", hexs(m, n));
    fpad_hook = 0;
    printf("padtest: %d failed\n", fails);
    return fails ? 1 : 0;
}
