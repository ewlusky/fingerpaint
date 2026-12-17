// SPDX-License-Identifier: MIT
// FINGERPAINT FM-1 as an .rfm1 (fm1/build.sh rfm1), played the way a host app (RemoteFM1 on an iPad, an AUv3 in AUM)
// plays it when an MPE pad is on its MIDI input. There is no Bluetooth and no USB host inside a host app, so the pad
// is not linked and set up by FINGERPAINT there: its notes come in as MIDI, a finger a channel, and this checks that
// they are played as fingers all the same: a note sounds at its pitch, the finger's glide bends that note alone,
// lifting it ends it, and a keyboard on channel 1 plays as the keys do.
//   node fm1/test/rfm1_pad.mjs FILE.rfm1
// The module is driven as RemoteFM1's docs/RFM1-FORMAT.md, section 7, says (fm1-base's own tests/rfm1_test.mjs checks
// the format itself: the manifest, the descriptor, the screen, the flash kept).
import { readFileSync } from "node:fs";

const file = process.argv[2];
if (!file) { console.error("usage: node rfm1_pad.mjs FILE.rfm1"); process.exit(2); }
let fails = 0;
const ok = (c, what) => { console.log(`  ${c ? "ok  " : "FAIL"} ${what}`); if (!c) fails++; };

const mod = new WebAssembly.Module(readFileSync(file));
let mem;
const wasi = {
    fd_write: (fd, iov, n, nw) => {
        const v = new DataView(mem.buffer);
        let t = 0;
        for (let i = 0; i < n; i++) t += v.getUint32(iov + 8 * i + 4, true);
        v.setUint32(nw, t, true);
        return 0;
    },
    fd_read: () => 8, fd_close: () => 8, fd_seek: () => 8,
    clock_time_get: (id, prec, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
    proc_exit: (c) => { throw new Error(`proc_exit ${c}`); },
};
const x = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: wasi }).exports;
mem = x.memory;
if (x._initialize) x._initialize();

// a boot from a fresh flash (the format's section 7, step 4)
const u8 = () => new Uint8Array(mem.buffer);
const dv = () => new DataView(mem.buffer);
const L = (i) => x.rfm1_layout(i);
const desc = x.rfm1_get(6);
const panel = dv().getUint32(desc + L(30), true);
x.rfm1_flash_stage(0, 0);
const str = x.rfm1_alloc(32);
u8().set(new TextEncoder().encode("fm1core:staged\0"), str);
x.rfm1_options(str, 0, 0, 1);
x.rfm1_boot_options(-1, 0, -1);
u8()[panel + L(16)] = 2;
x.rfm1_init(0);

// the clock: a tick every millisecond, a frame every 15, the audio in blocks of 128 as they fall due
const SR = 44100, clock = { now: 0, due: 0 }, block = x.rfm1_alloc(128 * 4);
function run(ms, keep) {
    const out = [];
    for (let i = 0; i < ms; i++, clock.now++) {
        x.rfm1_tick(clock.now);
        if (clock.now % 15 === 0) x.rfm1_frame(); else x.rfm1_idle();
        while (clock.due <= clock.now) {
            x.rfm1_audio(block, 128);
            if (keep) {
                const b = new Int16Array(mem.buffer, block, 256);
                for (let k = 0; k < 128; k++) out.push((b[2 * k] + b[2 * k + 1]) / 65536);
            }
            clock.due += 128 * 1000 / SR;
        }
    }
    return Float64Array.from(out);
}
const midi = (st, d1, d2) => x.rfm1_midi_in(((st >> 4) | (st << 8) | (d1 << 16) | (d2 << 24)) >>> 0);
const rms = (a) => Math.sqrt(a.reduce((s, v) => s + v * v, 0) / Math.max(1, a.length));
// the pitch: the lag at which the sound best repeats, between 90 Hz and 1100 Hz
function pitch(a) {
    const n = Math.min(a.length, 8192), s = a.subarray(a.length - n);
    let best = 0, lag = 0;
    const ac = (l) => { let c = 0, e = 0; for (let i = 0; i + l < n; i++) { c += s[i] * s[i + l]; e += s[i] * s[i] + s[i + l] * s[i + l]; } return e > 0 ? 2 * c / e : 0; };
    for (let l = Math.floor(SR / 1100); l <= Math.ceil(SR / 90); l++) {
        const c = ac(l);
        if (c > best + 0.02) { best = c; lag = l; }                 // (the first clear peak, not one of its multiples)
    }
    if (!lag) return 0;
    const a0 = ac(lag - 1), a1 = ac(lag), a2 = ac(lag + 1), d = a0 - 2 * a1 + a2;
    return SR / (lag + (d ? 0.5 * (a0 - a2) / d : 0));
}
const semis = (f, ref) => 12 * Math.log2(f / ref);

run(2000);
ok(x.rfm1_halted() === 0, "booted and running");

// part 3 (LFO), SAW HERO: a lead with one clear pitch
const btnId = u8().subarray(panel + L(13), panel + L(13) + 14);
dv().setUint32(panel + L(4), 1 << btnId[3], true);
run(60);
dv().setUint32(panel + L(4), 0, true);
run(300);

// the pad says how far its glide reaches (RPN 0 on the finger's channel: 48 semitones, a Lightpad's), then a finger
// on channel 2: C4, struck firmly
midi(0xB1, 101, 0); midi(0xB1, 100, 0); midi(0xB1, 6, 48);
midi(0xD1, 40, 0);                                   // (a light finger: SAW HERO's pressure is its vibrato)
midi(0x91, 60, 100);
run(250);
const held = run(350, true), f0 = pitch(held);
ok(rms(held) > 0.002, `a finger on channel 2 sounds (rms ${rms(held).toFixed(4)})`);
ok(Math.abs(semis(f0, 261.63)) < 0.3, `at its note: ${f0.toFixed(1)} Hz, ${semis(f0, 261.63).toFixed(2)} semitones from C4`);

// a second finger on channel 3, G4, then the first finger glides up five semitones: only its note moves
midi(0xD2, 90, 0);
midi(0x92, 67, 100);
run(300);
midi(0x82, 67, 0);
run(600);
midi(0xE1, (8192 + Math.round(8192 * 5 / 48)) & 127, (8192 + Math.round(8192 * 5 / 48)) >> 7);
run(500);
const bent = run(350, true), f1 = pitch(bent);
ok(Math.abs(semis(f1, f0) - 5) < 0.5, `its glide bends it: ${f1.toFixed(1)} Hz, ${semis(f1, f0).toFixed(2)} semitones up (5 asked)`);

// the finger lifts: the note ends
midi(0x81, 60, 0);
run(2500);
const after = run(400, true);
ok(rms(after) < 0.15 * rms(held), `lifted, it ends (rms ${rms(after).toFixed(5)})`);

// a keyboard on channel 1 plays as the FM-1's keys do
midi(0x90, 64, 100);
run(200);
const keyb = run(300, true), f2 = pitch(keyb);
ok(rms(keyb) > 0.002 && Math.abs(semis(f2, 329.63)) < 0.5, `a keyboard's E4 on channel 1: ${f2.toFixed(1)} Hz`);
midi(0x80, 64, 0);
run(300);
ok(x.rfm1_halted() === 0, "still running");
console.log(fails ? `rfm1_pad: ${fails} FAILED` : "rfm1_pad: all ok");
process.exit(fails ? 1 : 0);
