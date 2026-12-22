// FINGERPAINT's own test bench (Node, no browser): plays scripted touches into the .wasm, renders the sound to a WAV,
// the display and the stage to PNG. SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
//   node test/fptest.mjs <fingerpaint.wasm> <scenario.mjs> <outdir> [rate] [latency frames] [block]
// A scenario exports default (S) => { ... } and uses S.* to lay events on a timeline, and `seconds`. It may export
// check({ L, R, sr, S }) -> { name: true/false or a value }: printed with the result; any false makes the exit code 1.
// store() -> { name: bytes }: the firmware's store as a last run left it (read when the firmware starts).
// input(t, frames, sr) -> Float32Array | null: IN 1 for the block at time t (null: the host gives none, as before the
// browser's permission). S.restart(t): the firmware starts afresh there, with the store as it is (as after a power-off).
// S.requests: what the firmware asked the host for (vibe_request: 2 = IN 1/IN 2 on).
// held(S, k): before the timeline begins the host draws pictures (60, some two seconds) and runs no sound, as a browser
// does until the first click; called after picture k.
import fs from 'fs';
import zlib from 'zlib';
import { pathToFileURL } from 'url';
import { MediaHost } from './media-host.mjs';   // (the VIBE FM SDK's own, unchanged: Apache-2.0, Sven Trogus)
const [, , wasmFile, scenFile, outDir = '.', rateArg, latArg, blockArg] = process.argv;
const sr = rateArg ? +rateArg : 48000, block = blockArg ? +blockArg : 128, lat = latArg ? +latArg : 0;
fs.mkdirSync(outDir, { recursive: true });
const files = new Map();
const scen = await import(pathToFileURL(fs.realpathSync(scenFile)).href);   // (first: its store() is there before the firmware starts)
if (scen.store) for (const [k, v] of Object.entries(scen.store())) files.set(k, Buffer.from(v));   // what a last run left in the store
const media = new MediaHost({ fw: 'fingerpaint', sources: {}, pending: 1 });   // SDK 13 media: S.media(t, key, { dir } | { files })
let inst, e;
const requests = [];
const wmod = new WebAssembly.Module(fs.readFileSync(wasmFile));
function boot() {
inst = new WebAssembly.Instance(wmod, { env: {
  vibe_host_log: () => {}, vibe_host_request: (what) => { requests.push(what); },
  vibe_host_store: (op, np, nl, dp, len) => {
    if (op >= 6 && op <= 12) return media.store(op, inst.exports.memory.buffer, np, nl, dp, len);
    const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1;
    if (op === 3) { const had = files.delete(name); return had ? 0 : -1; }
    return -1;
  } } });
e = inst.exports;
e.vibe_wasm_init(sr);
}
boot();
const steps = [];
// the parameters by their ids (README "Parameters"): S.param(t, 'p1_sound', 12)
const pid = {};
{ const n = e.vibe_wasm_param_count(), dv = new DataView(e.memory.buffer);
  for (let i = 0; i < n; i++) { const a = e.vibe_wasm_param_info(i); let q = dv.getUint32(a, true), id = ''; while (dv.getUint8(q)) id += String.fromCharCode(dv.getUint8(q++)); pid[id] = i; } }
const EV = { PAD: 1, KEY: 2, BUTTON: 3, ENCODER: 4, MIDI: 5, PEDAL: 6, TOUCH: 16, STAGE: 19 };
const VB = { F1: 0, F2: 1, F3: 2, F4: 3, F5: 4, F6: 5, SHIFT: 6, ENTER: 9, K1: 10, K2: 11, K3: 12, K4: 13, K5: 14, K6: 15, RETURN: 16, HOME: 17, LEFT: 18, MENU: 19, RIGHT: 20, REC: 21, STOP: 22, PLAY: 23, DATA: 24 };
const S = {
  sr, EV, VB, mediaHost: media, requests, files,
  restart: (t) => steps.push({ t, restart: true }),
  packReport: () => { if (!e.fp_pack_report) return ''; const m = new Uint8Array(e.memory.buffer); let q = e.fp_pack_report(), r = ''; while (m[q]) r += String.fromCharCode(m[q++]); return r; },
  media: (t, key, src) => steps.push({ t, fn: () => media.add(key, src) }),   // a source comes (a stick, a folder picked)
  ev: (t, type, id, down, value = 0, midi = 0) => steps.push({ t, ev: [type, id, down, value, midi] }),
  midi: (t, st, d1 = 0, d2 = 0) => S.ev(t, EV.MIDI, 0, 0, 0, st | (d1 << 8) | (d2 << 16)),
  button: (t, id, len = 0.08) => { S.ev(t, EV.BUTTON, id, 1); S.ev(t + len, EV.BUTTON, id, 0); },
  down: (t, id) => S.ev(t, EV.BUTTON, id, 1), up: (t, id) => S.ev(t, EV.BUTTON, id, 0),
  key: (t, k, len = 0.3, vel = 0.8) => { S.ev(t, EV.KEY, k, 1, vel); S.ev(t + len, EV.KEY, k, 0, 0); },
  pad: (t, p, len = 0.3, vel = 0.9) => { S.ev(t, EV.PAD, p, 1, vel); S.ev(t + len, EV.PAD, p, 0, 0); },
  enc: (t, id, det) => S.ev(t, EV.ENCODER, id, 0, det),
  // encoder k (0-3 = 1-4, 4 = A, 5 = B) pushed, as the hosts send it: VB_X1 + k down and up at once (a click on the web
  // player's knob); for a firmware that does not take the extra buttons (vibe_extras_own) 1-4 are pads 1-4, A and B nothing
  push: (t, k) => steps.push({ t, fn: () => { for (const down of [1, 0]) {
    if (e.vibe_wasm_extras && e.vibe_wasm_extras()) e.vibe_wasm_event(EV.BUTTON, 64 + k, down, 0, 0);
    else if (k < 4) e.vibe_wasm_event(EV.PAD, k, down, down ? 0.9 : 0, 0); } } }),
  padLight: (p) => new Float32Array(e.memory.buffer, e.vibe_wasm_leds() + 64, 16)[p],   // 0..1, as last drawn (an effect that sounds: 1)
  buttonLight: (b) => new Float32Array(e.memory.buffer, e.vibe_wasm_leds() + 128 + 4 * 25, 25)[b],   // (a button's: S.VB)
  // one finger on an MPE surface: channel ch (1..15 = MIDI 2..16), bend range 48; press / bend / slide: numbers or f(x 0..1)
  touch: (t, ch, note, len, o = {}) => {
    const f = (v, x, d) => (typeof v === 'function' ? v(x) : v === undefined ? d : v);
    const pb = (st) => { const v = Math.max(0, Math.min(16383, Math.round(8192 + st / 48 * 8192))); return [v & 127, v >> 7]; };
    const send = (tt, x) => {
      const b = pb(f(o.bend, x, 0)); S.midi(tt, 0xE0 | ch, b[0], b[1]);
      S.midi(tt, 0xB0 | ch, 74, Math.max(0, Math.min(127, Math.round(64 + 63 * f(o.slide, x, 0)))));
      S.midi(tt, 0xD0 | ch, Math.max(0, Math.min(127, Math.round(127 * f(o.press, x, 0.5)))));
    };
    send(t - 0.0005, 0);
    S.midi(t, 0x90 | ch, note, Math.round(127 * (o.vel ?? 0.8)));
    for (let tt = t + 0.01; tt < t + len; tt += 0.01) send(tt, (tt - t) / len);
    S.midi(t + len, 0x80 | ch, note, Math.round(127 * (o.lift ?? 0.5)));
  },
  // one finger on the real pad's own note grid (what ROLI's Note Grid program sends): pad (col, row) from the bottom
  // left of a g x g grid; o.dx / o.dy: how far it moves, in pads (numbers or f(x)); o.z: pressure 0..1; o.hide: the
  // scale's notes only (major). Channels go round 2..16; like the web player, notes 36-51 on channel 10 arrive as pads.
  pad_ch: 0,
  finger: (t, col, row, len, o = {}) => {
    const g = o.g ?? 5, f = (v, x, d) => (typeof v === 'function' ? v(x) : v === undefined ? d : v);
    const MAJ = [0, 2, 4, 5, 7, 9, 11], idx = col + row * g;
    const note = g === 5 ? 48 + (o.hide ? 12 * Math.floor(idx / 7) + MAJ[idx % 7] : idx) : 36 + idx;
    const ch = 1 + (S.pad_ch++ % 15);
    const x0 = (col + 0.5 + (o.x0 ?? 0)) * 2 / g, y0 = (g - 1 - row + 0.5 - (o.y0 ?? 0)) * 2 / g;      // 0..2, y from the top
    const expr = (tt, x, first) => {
      const X = x0 + f(o.dx, x, 0) * 2 / g, Y = y0 - f(o.dy, x, 0) * 2 / g;
      const semis = first ? 0 : (g / 2.1) * (X - x0), pb = Math.max(0, Math.min(16383, Math.round(8192 + semis / 48 * 8191)));
      if (!first) S.midi(tt, 0xD0 | ch, Math.max(0, Math.min(127, Math.round(127 * f(o.z, x, 0.5)))));
      S.midi(tt, 0xB0 | ch, 74, Math.max(0, Math.min(127, 127 - Math.floor(Y * 63.5))));
      S.midi(tt, 0xE0 | ch, pb & 127, pb >> 7);
      if (first) S.midi(tt, 0xD0 | ch, Math.max(0, Math.min(127, Math.round(127 * f(o.z, 0, 0.5) * 0.4))));
    };
    const quirk = ch === 9 && note >= 36 && note <= 51;
    expr(t - 0.0002, 0, true);
    if (quirk) S.ev(t, EV.PAD, note - 36, 1, o.vel ?? 0.8); else S.midi(t, 0x90 | ch, note, Math.round(127 * (o.vel ?? 0.8)));
    for (let tt = t + 0.008; tt < t + len; tt += 0.008) expr(tt, (tt - t) / len, false);
    if (quirk) S.ev(t + len, EV.PAD, note - 36, 0, 0); else S.midi(t + len, 0x80 | ch, note, Math.round(127 * (o.lift ?? 0.5)));
    return note;
  },
  note: (t, ch, note, len, vel = 0.8) => { S.midi(t, 0x90 | ch, note, Math.round(127 * vel)); S.midi(t + len, 0x80 | ch, note, 64); },
  stage: (t, kind, x, y, ptr = 0, mod = 0) => S.ev(t, EV.STAGE, kind, kind === 2 ? 0 : 1, kind === 3 ? x : y * 4096 + x, ptr | (mod << 8)),
  // a mouse stroke on the stage's canvas: from (u0, v0) to (u1, v1) in pads (v from the bottom)
  stroke: (t, u0, v0, u1, v1, len, ptr = 0) => {
    const X = (u) => Math.round(20 + u * 100), Y = (v) => Math.round(14 + (5 - v) * 100);
    S.stage(t, 0, X(u0), Y(v0), ptr);
    for (let tt = t + 0.016; tt < t + len; tt += 0.016) { const x = (tt - t) / len; S.stage(tt, 1, X(u0 + (u1 - u0) * x), Y(v0 + (v1 - v0) * x), ptr); }
    S.stage(t + len, 2, X(u1), Y(v1), ptr);
  },
  touchscreen: (t, kind, x, y) => S.ev(t, EV.TOUCH, kind, kind === 2 ? 0 : 1, y * 512 + x),
  shot: (t, name) => steps.push({ t, shot: name }),
  stageShot: (t, name) => steps.push({ t, sshot: name }),
  mark: (t, name) => steps.push({ t, mark: name }),
  param: (t, id, v) => { if (!(id in pid)) throw new Error('no parameter ' + id); steps.push({ t, fn: () => e.vibe_wasm_param_set(pid[id], v) }); },
  value: (id) => e.vibe_wasm_param_value(pid[id]),
  at: (t, fn) => steps.push({ t, fn }),
  log: {},
  // a ROLI Lightpad on the MIDI out and in (what fpm_pad.c talks to): S.lightpad({ cfg }) – it takes setConfig, answers
  // requestConfig a block later, and its side button steps its own grid (S.side(t)); S.lp.mute = true: it falls silent
  // S.lightpad({ grid: true }): it also takes ROLI's API mode, pings and program uploads (a 7,200-byte memory), runs
  // FINGERPAINT GRID once its checksum holds (PING -> PONG) and keeps the program events it gets (lp.events: { t, name,
  // b, c }); S.lpButton(t, down): its side button in API mode. It answers ROLI's topology request with its serial (1.8.1:
  // FINGERPAINT sets up only a block whose serial starts LPB or LPM): S.lightpad({ serial: 'LKB...' }) is a LUMI Keys /
  // ROLI Piano M, which answers everything the same and must be left as it is (lp.topos: topology requests heard)
  lightpad: (o = {}) => {
    S.lp = { cfg: { 2: 1, 0: 1, 1: 1, 3: 48, 6: 74, 7: 2, 15: 0, 10: 50, 11: 100, 12: 127, 13: 64, 14: 127, 22: 0, 23: 0, 5: 0, 4: 0, 20: 4, ...(o.cfg || {}) },
      sets: [], asks: 0, out: [], mute: false, t0: 0, grid: !!o.grid, mem: new Uint8Array(7200), api: 0, apiBegun: 0, lastPk: 0,
      packets: 0, events: [], saved: 0, ran: false, serial: (o.serial || 'LPM0123456789ABC').padEnd(16, '0').slice(0, 16), topos: 0 };
    return S.lp;
  },
  lpButton: (t, down) => steps.push({ t, fn: () => { const w = bitsOut(); w.put(Math.round(t * 1000) >>> 0, 32); w.put(down ? 0x20 : 0x21, 7); w.put(0, 5); w.put(0, 12); w.put(0, 7); S.lp.out.push([0xF0, 0, 0x21, 0x10, 0x77, 0x41, ...w.b, cks(w.b), 0xF7]); } }),
  lpHeapWord: (pad) => { const lp = S.lp, n = lp.mem[2] | lp.mem[3] << 8, a = n + 124 + pad * 4; return (lp.mem[a] | lp.mem[a + 1] << 8 | lp.mem[a + 2] << 16 | lp.mem[a + 3] << 24) >>> 0; },
  side: (t) => steps.push({ t, fn: () => { const G = [1, 2, 4, 5], g = S.lp.cfg[20], i = G.indexOf(g); S.lp.cfg[20] = G[(i + 1) % 4]; } }),
  sysex_out: [],
  midi_out: [],                                       // every other message the firmware sent: { t, st, d1, d2 } (t: its frame's time)
  rear: [],                                           // 1.6: CV OUT and GATE OUT where they changed: { t, cv, gate } (volts, after the block at t)
};
// ROLI's BLOCKS bit stream (roli_blocks_basics: 7 bits a byte, low bits first) and checksum, for the pretend Lightpad
function bitsOut() { const b = []; let bits = 0; return { put(v, n) { while (n > 0) { if (!bits) b.push(0); const take = Math.min(7 - bits, n); b[b.length - 1] |= (v & ((1 << take) - 1)) << bits; v = Math.floor(v / (1 << take)); n -= take; bits += take; if (bits >= 7) bits = 0; } }, b }; }
function bitsIn(d) { let i = 0, bit = 0; return { get(n) { let v = 0, s = 0; while (n > 0 && i < d.length) { const take = Math.min(7 - bit, n); v += ((d[i] >> bit) & ((1 << take) - 1)) * 2 ** s; s += take; n -= take; bit += take; if (bit >= 7) { bit = 0; i++; } } return v; }, left: () => (d.length - i) * 7 - bit }; }
function cks(p) { let c = p.length & 255; for (const x of p) c = (c + c * 2 + x) & 255; return c & 0x7F; }
function lpHear(m, t) {                               // a SysEx FINGERPAINT sent: the pad takes it
  S.sysex_out.push({ t, m });
  const lp = S.lp; if (!lp || m.length < 9 || m[1] !== 0 || m[2] !== 0x21 || m[3] !== 0x10 || m[4] !== 0x77 || (m[5] & 0x40)) return;
  const body = m.slice(6, m.length - 2); if (cks(body) !== m[m.length - 2]) { lp.bad = (lp.bad || 0) + 1; return; }
  const r = bitsIn(body), type = r.get(7);
  if (type === 0x01) {                               // ROLI's topology request: any block answers it, in API mode or not
    const rr = bitsIn(body); rr.get(7);
    if (rr.get(9) === 1) {
      lp.topos++;
      if (!lp.mute) lpSay(lp, t, [[0x01, 7], [1, 8], [1, 7], [0, 8], ...[...lp.serial].map((ch) => [ch.charCodeAt(0) & 127, 7]), [0, 7], [25, 5], [0, 1]]);
      return;
    }
  }
  if (type !== 0x10) { if (lp.grid && !lp.mute) lpGrid(lp, type, r, t); return; }
  const cmd = r.get(4);
  if (cmd === 0) { const id = r.get(8), v = r.get(32) | 0; lp.cfg[id] = v; lp.sets.push({ t, id, v }); }
  else if (cmd === 1) { r.get(32); const id = r.get(8); lp.asks++; if (!lp.mute) lp.out.push(lpReply(id, lp.cfg[id] ?? 0, t)); }
}
function lpSay(lp, t, parts) {                       // a device -> host packet: [[value, bits], ...]
  const w = bitsOut(); w.put(Math.round(t * 1000) >>> 0, 32); for (const [v, n] of parts) w.put(v >>> 0, n); w.put(0, 7);
  lp.out.push([0xF0, 0x00, 0x21, 0x10, 0x77, 0x41, ...w.b, cks(w.b), 0xF7]);
}
function lpProgramOK(lp) {
  const m = lp.mem, size = m[2] | m[3] << 8; if (size < 8 || size > 7200) return false;
  let c = size; for (let i = 2; i < size; i++) c = (c + c * 2 + m[i]) & 0xffff;
  return c === (m[0] | m[1] << 8);
}
function lpGrid(lp, type, r, t) {                     // ROLI's API mode, uploads and program events (S.lightpad({ grid: true }))
  const fc = (v) => String.fromCharCode((v >>> 24) & 255, (v >>> 16) & 255, (v >>> 8) & 255, v & 255).replace(/\0/g, '');
  if (type === 0x01) {
    const c = r.get(9);
    if (c === 0) { lp.api = 1; lp.apiBegun++; } else if (c === 2) { lp.api = 0; lp.ran = false; } else if (c === 5) lp.saved++;
    else if (c === 3) lpSay(lp, t, [[0x02, 7], [lp.lastPk, 10]]);
  } else if (type === 0x02) {
    const pk = r.get(16); let cur = 0;
    for (;;) {
      const op = r.get(3);
      if (op <= 1) break;
      if (op === 2) cur += r.get(4); else if (op === 3) cur += r.get(8);
      else if (op === 4) { for (;;) { if (cur < 7200) lp.mem[cur] = r.get(8); cur++; if (!r.get(1)) break; } }
      else if (op === 5) { let k = r.get(4); const v = r.get(8); while (k--) { if (cur < 7200) lp.mem[cur] = v; cur++; } }
      else if (op === 7) { let k = r.get(8); const v = r.get(8); while (k--) { if (cur < 7200) lp.mem[cur] = v; cur++; } }
      else return;
    }
    lp.lastPk = pk; lp.packets++;
    lpSay(lp, t, [[0x02, 7], [pk, 10]]);
  } else if (type === 0x03) {
    const a = r.get(32), b = r.get(32), c = r.get(32), name = fc(a);
    lp.events.push({ t, name, b, c });
    if (name === 'PING' && lp.api && lpProgramOK(lp)) { lp.ran = true; lpSay(lp, t, [[0x28, 7], [0x504F4E47, 32], [b, 32], [3, 32]]); }
  }
}
function lpReply(id, v, t) {
  const w = bitsOut(); w.put(Math.round(t * 1000) >>> 0, 32); w.put(0x18, 7); w.put(4, 4); w.put(id, 8); w.put(v >>> 0, 32); w.put(0, 32); w.put(127, 32); w.put(0, 7);
  return [0xF0, 0x00, 0x21, 0x10, 0x77, 0x41, ...w.b, cks(w.b), 0xF7];
}
function midiDrain(t) {                               // the firmware's MIDI out queue, as the web player drains it after a block
  if (!e.vibe_wasm_midi_out) return;
  const base = e.vibe_wasm_midi_out(), dv = new DataView(e.memory.buffer), w = dv.getUint32(base, true);
  for (let r = dv.getUint32(base + 4, true); r !== w; r = (r + 1) >>> 0) {
    const q = base + 16 + (r % 256) * 6, st = dv.getUint8(q + 2), len = dv.getUint8(q + 5);
    if (!len && st === 0xF0) { const n = dv.getUint32(base + 12, true); if (n >= 2 && n <= 256) lpHear(Array.from(new Uint8Array(e.memory.buffer, base + 1552, n)), t); dv.setUint32(base + 12, 0, true); }
    else S.midi_out.push({ t: t + dv.getUint16(q, true) / sr, st, d1: dv.getUint8(q + 3), d2: dv.getUint8(q + 4) });
  }
  dv.setUint32(base + 4, w, true);
}
function lpSpeak() {                                  // what the pad said, into the firmware (VIBE_EV_SYSEX)
  const lp = S.lp; if (!lp || !lp.out.length || !e.vibe_wasm_sysex_in) return;
  for (const b of lp.out.splice(0)) { new Uint8Array(e.memory.buffer, e.vibe_wasm_sysex_buf(), b.length).set(b); e.vibe_wasm_sysex_in(b.length); }
}
scen.default(S);
const seconds = scen.seconds || 8;
steps.forEach((s, i) => (s.i = i));
steps.sort((a, b) => a.t - b.t || a.i - b.i);
const total = Math.ceil(seconds * sr / block);
const L = new Float32Array(total * block), R = new Float32Array(total * block);
e.vibe_wasm_event(19, 8, 0, 0, 0);                    // the stage is shown
let aMax = 0, aSum = 0, dMax = 0, sMax = 0, draws = 0;
// FP_VIDEO=<file or fifo> [FP_VIDEO_FPS=30]: the stage as raw 960x540 rgb565le frames on the audio's own clock, for ffmpeg
const vOut = process.env.FP_VIDEO ? fs.openSync(process.env.FP_VIDEO, 'w') : -1, vFps = +(process.env.FP_VIDEO_FPS || 30);
let vNext = 0;
let si = 0;
if (scen.held) for (let k = 0; k < 60; k++) { e.vibe_wasm_draw(); e.vibe_wasm_stage_draw(); scen.held(S, k); }
const marks = [], times = [];
for (let b = 0; b < total; b++) {
  const t = b * block / sr;
  let shots = [], sshots = [];
  { const vt = new Uint32Array(e.memory.buffer, e.vibe_wasm_time(), 8); vt[2] = lat; }
  if (scen.host && e.vibe_wasm_transport) {           // a host that leads (a DAW): scen.host(t) -> { playing, bpm, beat, bar_start } or null
    const h = scen.host(t), dv = new DataView(e.memory.buffer), a = e.vibe_wasm_transport();
    dv.setInt32(a, h ? 1 : 0, true); dv.setInt32(a + 4, h && h.playing ? 1 : 0, true); dv.setFloat32(a + 8, h ? h.bpm : 0, true);
    dv.setInt32(a + 12, 4, true); dv.setInt32(a + 16, 4, true); dv.setFloat64(a + 24, h ? h.beat : 0, true); dv.setFloat64(a + 32, h ? h.bar_start : 0, true);
  }
  while (si < steps.length && steps[si].t <= t) {
    const s = steps[si++];
    if (s.ev) e.vibe_wasm_event(s.ev[0], s.ev[1], s.ev[2], s.ev[0] === 3 ? 0 : s.ev[3], s.ev[4]);
    if (s.shot) shots.push(s.shot);
    if (s.sshot) sshots.push(s.sshot);
    if (s.mark) marks.push({ name: s.mark, frame: b * block });
    if (s.fn) s.fn(S);
    if (s.restart) { boot(); e.vibe_wasm_event(19, 8, 0, 0, 0); }
  }
  lpSpeak();
  for (const m of media.events()) e.vibe_wasm_event(12, m.id, m.down, m.value, 0);   // VIBE_EV_MEDIA
  let hasIn = 0;
  if (scen.input) { const x = scen.input(t, block, sr); if (x) { new Float32Array(e.memory.buffer, e.vibe_wasm_io(), 256).set(x.subarray(0, block)); hasIn = 1; } }
  const t0 = performance.now(); e.vibe_wasm_audio(block, hasIn); const dt = performance.now() - t0; aSum += dt; if (dt > aMax) aMax = dt; times.push([dt, t]);
  midiDrain(t);
  if (e.vibe_wasm_rear) {                              /* the rear's jacks as a host reads them after a block */
    const rv = new Float32Array(e.memory.buffer, e.vibe_wasm_rear(), 2), last = S.rear[S.rear.length - 1];
    if (!last || last.cv !== rv[0] || last.gate !== rv[1]) S.rear.push({ t, cv: rv[0], gate: rv[1] });
  }
  const io = new Float32Array(e.memory.buffer, e.vibe_wasm_io(), 256 * 3);
  L.set(io.subarray(256, 256 + block), b * block); R.set(io.subarray(512, 512 + block), b * block);
  if (vOut >= 0) while (vNext / vFps < t + block / sr) {             /* this block holds the frame's moment */
    const sp = e.vibe_wasm_stage_draw(); fs.writeSync(vOut, new Uint8Array(e.memory.buffer, sp, 960 * 540 * 2)); vNext++;
  }
  if (b % Math.max(1, Math.round(6 * 128 / block)) === 0 || shots.length || sshots.length) {
    let t1 = performance.now(); const fb = e.vibe_wasm_draw(); let d = performance.now() - t1; if (d > dMax) dMax = d; draws++;
    t1 = performance.now(); const sp = e.vibe_wasm_stage_draw(); d = performance.now() - t1; if (d > sMax) sMax = d;
    for (const n of shots) png(new Uint16Array(e.memory.buffer, fb, 480 * 320), 480, 320, `${outDir}/${n}.png`);
    for (const n of sshots) png(new Uint16Array(e.memory.buffer, sp, 960 * 540), 960, 540, `${outDir}/${n}.png`);
  }
}
let peak = 0, nan = 0, clip = 0;
for (let i = 0; i < L.length; i++) { if (!Number.isFinite(L[i]) || !Number.isFinite(R[i])) nan++; const a = Math.max(Math.abs(L[i]), Math.abs(R[i])); if (a > peak) peak = a; if (a >= 0.999) clip++; }
// loudness a second, so a scenario's parts can be told apart
const sec = []; for (let s = 0; s < seconds; s++) { let q = 0, n = 0; for (let i = s * sr; i < Math.min(L.length, (s + 1) * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } sec.push(+Math.sqrt(q / Math.max(1, n)).toFixed(3)); }
wav(`${outDir}/audio.wav`);
if (vOut >= 0) fs.closeSync(vOut);
times.sort((a, b) => b[0] - a[0]);
const slow = times.slice(0, 4).map((x) => `${x[0].toFixed(2)}ms@${x[1].toFixed(2)}s`).join(' '), p999 = times[Math.floor(times.length * 0.001)][0];
const checks = scen.check ? scen.check({ L, R, sr, S, marks }) : null;
console.log(JSON.stringify({ rate: sr, block, latency: lat, peak: +peak.toFixed(3), clipped: clip, nan, block_ms_mean: +(aSum / total).toFixed(3), block_ms_p999: +p999.toFixed(3), slowest: slow,
  block_budget_ms: +(block / sr * 1000).toFixed(2), draw_max_ms: +dMax.toFixed(2), stage_max_ms: +sMax.toFixed(2), rms_per_second: sec.join(' '), ...(checks ? { checks } : {}) }));
if (nan || (checks && Object.values(checks).some((v) => v === false))) process.exitCode = 1;

function png(px, w, h, file) {
  const raw = Buffer.alloc(h * (w * 3 + 1));
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const v = px[y * w + x], o = y * (w * 3 + 1) + 1 + x * 3; raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3; }
  const tab = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; tab[n] = c >>> 0; }
  const crc = (b) => { let r = -1; for (const x of b) r = tab[(r ^ x) & 255] ^ (r >>> 8); return (r ^ -1) >>> 0; };
  const chunk = (ty, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(ty), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
function wav(file) {
  const n = L.length, b = Buffer.alloc(44 + n * 4);
  b.write('RIFF', 0); b.writeUInt32LE(36 + n * 4, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(sr, 24); b.writeUInt32LE(sr * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(n * 4, 40);
  for (let i = 0; i < n; i++) { b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, L[i])) * 32767), 44 + i * 4); b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, R[i])) * 32767), 46 + i * 4); }
  fs.writeFileSync(file, b);
}
