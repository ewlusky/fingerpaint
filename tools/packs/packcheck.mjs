// packcheck.mjs – every pack in a folder through FINGERPAINT's own pack loader (the VIBE .wasm, its fp_pack.c), on a
// computer, with the VIBE FM SDK's media host emulator serving the folder (reads in 64 KB pieces, "not yet" first, as a
// real host). Each pack opened, each sound looked at and loaded into part 1's slot while the audio runs, a few notes
// played; what happened written down. Read only: it never writes into the folder, and it sends nothing anywhere.
//
//   node tools/packs/packcheck.mjs <fingerpaint.wasm> <folder of packs> [out.json] [--only "Pack name"] [--max N]
//
// Needs test/media-host.mjs beside it in the repository (../../test/). Node 18 or later.
// SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
import fs from 'fs';
import path from 'path';
import { fileURLToPath, pathToFileURL } from 'url';

const here = path.dirname(fileURLToPath(import.meta.url));
const { MediaHost } = await import(pathToFileURL(path.join(here, '..', '..', 'test', 'media-host.mjs')).href);
const args = process.argv.slice(2), opt = (k) => { const i = args.indexOf(k); return i >= 0 ? args.splice(i, 2)[1] : undefined; };
const only = opt('--only'), maxSounds = +(opt('--max') || 1e9);
const [wasmFile, dir, outFile = 'packcheck.json'] = args;
if (!wasmFile || !dir) { console.log('usage: node packcheck.mjs <fingerpaint.wasm> <folder of packs> [out.json] [--only "Pack"] [--max N]'); process.exit(2); }

const SR = 48000, BLOCK = 128;
const media = new MediaHost({ fw: 'fingerpaint', sources: {}, pending: 1 });
const store = new Map();
let inst;
inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: {
  vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => {
    if (op >= 6 && op <= 12) { const t = performance.now(), r = media.store(op, inst.exports.memory.buffer, np, nl, dp, len); hostMs += performance.now() - t; return r; }
    const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = store.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { store.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1;
    return -1;
  } } });
const e = inst.exports;
if (!e.fp_pack_report) { console.log('this fingerpaint.wasm has no fp_pack_report: build it from the packs branch'); process.exit(2); }
e.vibe_wasm_init(SR);
media.add('card', { dir: path.resolve(dir), label: 'PACKS' });

// draw time: all of vibe_wasm_draw, and without the time this emulator spends in the file system (its reads are synchronous
// file opens here, on Windows each one can take milliseconds; a real host hands over bytes it has already fetched)
let blocks = 0, drawMax = 0, wasmMax = 0, over4 = 0, draws = 0, peak = 0, nan = 0, hostMs = 0;
function run(n) {
  for (let i = 0; i < n; i++) {
    for (const m of media.events()) e.vibe_wasm_event(12, m.id, m.down, m.value, 0);
    e.vibe_wasm_audio(BLOCK, 0);
    const io = new Float32Array(e.memory.buffer, e.vibe_wasm_io(), 256 * 3);
    for (let k = 0; k < BLOCK; k++) { const v = io[256 + k], w = io[512 + k]; if (!Number.isFinite(v) || !Number.isFinite(w)) nan++; else peak = Math.max(peak, Math.abs(v), Math.abs(w)); }
    if (++blocks % 6 === 0) {
      hostMs = 0; const t = performance.now(); e.vibe_wasm_draw(); const d = performance.now() - t, w = d - hostMs;
      drawMax = Math.max(drawMax, d); wasmMax = Math.max(wasmMax, w); draws++; if (w > 4) over4++;
    }
  }
}
function report() {
  const p = e.fp_pack_report(), u8 = new Uint8Array(e.memory.buffer); let q = p; while (u8[q]) q++;
  const txt = Buffer.from(u8.subarray(p, q)).toString('utf8'), r = { rows: [], sounds: [], slots: [], pads: [], regs: [] };
  for (const l of txt.split('\n')) {
    const w = l.split(' ');
    if (w[0] === 'ready') { r.ready = +w[1]; r.busy = +w[3]; r.step = +w[5]; r.scan = +w[7]; }
    else if (w[0] === 'msg') r.msg = l.slice(4);
    else if (w[0] === 'pack') r.pack = l.slice(5);
    else if (w[0] === 'row') r.rows.push({ i: +w[1], kind: +w[2], name: w.slice(3).join(' ') });
    else if (w[0] === 'sound') r.sounds.push({ i: +w[1], ok: +w[2], drums: +w[3], ncol: +w[4], name: w.slice(5).join(' ') });
    else if (w[0] === 'slot') { const [a, b] = l.split(' | '); const x = a.split(' '); r.slots.push({ k: +x[1], loaded: +x[2], regions: +x[3], ksize: +x[4], shift: +x[5], fit: x.slice(6).join(' '), name: b }); }
    else if (w[0] === 'pad') r.pads.push(w.slice(2).join(' '));
    else if (w[0] === 'reg') r.regs.push(l.slice(4));
  }
  return r;
}
const until = (f, maxBlocks) => { for (let i = 0; i < maxBlocks; i++) { run(1); if (f(report())) return true; } return false; };
const secs = (b) => +(b * BLOCK / SR).toFixed(2);
const midi = (st, d1, d2) => e.vibe_wasm_event(5, 0, 0, 0, st | (d1 << 8) | (d2 << 16));

if (!until((r) => r.ready && r.rows.length, 2000)) { console.log('no media source came up'); process.exit(1); }
e.fp_pack_cmd(1, 0, 0);                                  // "card"
until((r) => r.rows.some((x) => x.kind === 3), 4000);    // (its ".." row: the folder is listed)
const packs = report().rows.filter((x) => x.kind === 0).map((x) => ({ row: x.i, name: x.name }));
const out = { wasm: path.basename(wasmFile), folder: path.resolve(dir), when: new Date().toISOString(), packs: [] };
let n = 0;
for (const pk of packs) {
  if (only && pk.name !== only) continue;
  const rows = report().rows, row = rows.find((x) => x.kind === 0 && x.name === pk.name);
  if (!row) { console.log(`== ${pk.name}: NOT FOUND in the folder list (skipped)`); out.packs.push({ name: pk.name, missing: true, sounds: [] }); continue; }
  e.fp_pack_cmd(1, row.i, 0);
  const t0 = blocks;
  until((r) => r.sounds.length && r.sounds.every((s) => s.ok !== -1) && !r.scan, 60 * SR / BLOCK);
  const r0 = report(), P = { name: pk.name, manifest: r0.pack || null, scan_s: secs(blocks - t0), sounds: [] };
  console.log(`== ${pk.name}: ${r0.sounds.length} sounds (looked at in ${P.scan_s} s)`);
  for (const s of r0.sounds) {
    if (n++ >= maxSounds) break;
    const S = { name: s.name, kind: s.drums ? 'kit' : 'melodic', status: s.ok === 1 ? 'loadable' : s.ok === 0 ? 'synth' : 'not in pack', colours: s.ncol };
    if (s.ok === 1) {
      const b0 = blocks, w0 = performance.now(), d0 = drawMax, m0 = wasmMax; drawMax = 0; wasmMax = 0;
      e.fp_pack_cmd(3, s.i, 0);
      until((r) => !r.busy, 120 * SR / BLOCK);
      const r = report(), sl = r.slots[0];
      S.load_s = secs(blocks - b0); S.wall_ms = Math.round(performance.now() - w0); S.draw_max_ms = +drawMax.toFixed(2); S.draw_wasm_max_ms = +wasmMax.toFixed(2); drawMax = Math.max(d0, drawMax); wasmMax = Math.max(m0, wasmMax);
      S.msg = r.msg; S.loaded = !!sl.loaded && sl.name === s.name; S.regions = sl.regions; S.fit = sl.fit; S.ksize = sl.ksize; S.shift = sl.shift;
      if (S.loaded && s.drums) S.pads = r.pads;
      if (S.loaded) S.regs = r.regs.slice(0, 12);
      if (S.loaded) {                                    // a few notes: part 1 (MIDI channel 2), a kit's notes on its squares
        peak = 0; const nan0 = nan;
        const notes = s.drums ? [36, 37, 38, 39, 40, 44, 48, 51] : [36, 48, 55, 60, 67, 72, 84];
        for (const nt of notes) { midi(0x91, nt, 100); run(Math.round(0.25 * SR / BLOCK)); midi(0x81, nt, 64); run(Math.round(0.05 * SR / BLOCK)); }
        run(Math.round(0.3 * SR / BLOCK));
        S.peak = +peak.toFixed(3); S.broken_numbers = nan - nan0; S.silent = peak < 0.002;
      }
    }
    P.sounds.push(S);
    console.log(`  ${S.name.padEnd(30)} ${S.kind.padEnd(7)} ${S.status === 'loadable' ? (S.loaded ? `LOADED ${S.load_s}s ${S.regions} regions${S.fit !== '-' ? ' (' + S.fit + ')' : ''} peak ${S.peak}${S.silent ? ' SILENT' : ''}${S.broken_numbers ? ' NaN!' : ''}` : 'FAILED: ' + S.msg) : S.status}`);
  }
  out.packs.push(P);
  e.fp_pack_cmd(2, 0, 0);                               // back up: wait for the folder's own list (the pack's rows linger a few blocks)
  until((r) => !r.pack && packs.every((q) => r.rows.some((x) => x.kind === 0 && x.name === q.name)), 4000);
  if (n >= maxSounds) break;
}
const all = out.packs.flatMap((p) => p.sounds), cnt = (f) => all.filter(f).length;
out.summary = {
  packs: out.packs.filter((p) => !p.missing).length, packs_missing: out.packs.filter((p) => p.missing).length, sounds: all.length, loadable: cnt((s) => s.status === 'loadable'), loaded: cnt((s) => s.loaded),
  failed: cnt((s) => s.status === 'loadable' && !s.loaded), silent: cnt((s) => s.silent), broken_numbers: cnt((s) => s.broken_numbers),
  synth_only: cnt((s) => s.status === 'synth'), not_in_pack: cnt((s) => s.status === 'not in pack'),
  fitted: cnt((s) => s.fit && s.fit !== '-'), slowest_load_s: Math.max(0, ...all.map((s) => s.load_s || 0)),
  draw_max_ms: +drawMax.toFixed(2), draw_wasm_max_ms: +wasmMax.toFixed(2), draws_over_4ms: over4, draws, media: media.count && { list: media.count.list, stat: media.count.stat, read: media.count.read, mb: +(media.count.bytesRead / 1e6).toFixed(1) },
};
fs.writeFileSync(outFile, JSON.stringify(out, null, 1));
console.log('\n' + JSON.stringify(out.summary));
