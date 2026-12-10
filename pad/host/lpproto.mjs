// lpproto.mjs - ROLI BLOCKS host protocol for one Lightpad: the bits FINGERPAINT needs to put its own pad program
// into the pad's memory (RAM only: never saveProgramAsDefault, never firmware), talk to it and read what it sends.
// Follows roli_blocks_basics (ISC, (c) 2020 ROLI Ltd): HostPacketBuilder, HostPacketDecoder, LittleFootRemoteHeap.
// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).

export const CMD = { beginAPI: 0, topology: 1, endAPI: 2, ping: 3 };   // (5 = saveProgramAsDefault: never sent here)

class W {
  constructor() { this.b = []; this.bits = 0; }
  put(v, n) {
    v = v >>> 0;
    while (n > 0) {
      if (this.bits === 0) this.b.push(0);
      let take = 7 - this.bits; if (take > n) take = n;
      this.b[this.b.length - 1] |= (v & ((1 << take) - 1)) << this.bits;
      v = v >>> take; n -= take; this.bits = (this.bits + take) % 7;
    }
    return this;
  }
}
export function checksum(p) { let c = p.length & 0xff; for (const x of p) c = (c + c * 2 + x) & 0xff; return c & 0x7f; }
function finish(w, index) { return [0xF0, 0x00, 0x21, 0x10, 0x77, index & 0x3f, ...w.b, checksum(w.b), 0xF7]; }

export function command(index, cmd) {
  if (cmd === 5) throw new Error('saveProgramAsDefault is never sent');
  return finish(new W().put(0x01, 7).put(cmd, 9), index);
}
export function configSet(index, item, value) { return finish(new W().put(0x10, 7).put(0, 4).put(item, 8).put(value | 0, 32), index); }
export function configAsk(index, item) { return finish(new W().put(0x10, 7).put(1, 4).put(0, 32).put(item, 8), index); }
export function programEvent(index, a, b, c) { return finish(new W().put(0x03, 7).put(a, 32).put(b, 32).put(c, 32), index); }

function skip(w, n) {
  while (n > 255) { w.put(3, 3).put(255, 8); n -= 255; }
  if (n > 15) w.put(3, 3).put(n, 8); else if (n > 0) w.put(2, 3).put(n, 4);
}
// sharedDataChange: every packet's cursor starts at byte 0. last: endOfChanges, else endOfPacket.
export function sharedWrite(index, packetIndex, offset, data, last) {
  const w = new W().put(0x02, 7).put(packetIndex & 1023, 16);
  skip(w, offset);
  if (data.length) { w.put(4, 3); data.forEach((x, i) => w.put(x, 8).put(i < data.length - 1 ? 1 : 0, 1)); }
  w.put(last ? 1 : 0, 3);
  return finish(w, index);
}
export function sharedFill(index, packetIndex, offset, value, count) {
  const w = new W().put(0x02, 7).put(packetIndex & 1023, 16);
  skip(w, offset);
  while (count > 255) { w.put(7, 3).put(255, 8).put(value, 8); count -= 255; }
  if (count > 15) w.put(7, 3).put(count, 8).put(value, 8); else if (count > 0) w.put(5, 3).put(count, 4).put(value, 8);
  w.put(1, 3);
  return finish(w, index);
}
// the whole upload: one clear of the program+heap area, then the program 120 bytes a packet (ROLI's 200-byte packets)
export function uploadPackets(index, firstPacket, prog, area = 7200, chunk = 120) {
  const out = [{ packet: firstPacket & 1023, bytes: sharedFill(index, firstPacket, 0, 0, area), what: 'clear' }];
  let pk = firstPacket;
  for (let off = 0; off < prog.length; off += chunk) {
    pk = (pk + 1) & 1023;
    const part = Array.from(prog.subarray(off, Math.min(prog.length, off + chunk)));
    out.push({ packet: pk, bytes: sharedWrite(index, pk, off, part, off + chunk >= prog.length), what: `program ${off}` });
  }
  return out;
}

// a whole screen into FINGERPAINT GRID's heap in one packet (heap 124: 25 x 0xTTRRGGBB, heap 224: redraw count)
export const HEAP_PAD = 124, HEAP_GEN = 224;
export function screenPacket(index, packetIndex, progSize, words, gen) {
  const d = [];
  for (let i = 0; i < 25; i++) { const w = (words[i] ?? 0) >>> 0; d.push(w & 255, (w >>> 8) & 255, (w >>> 16) & 255, w >>> 24); }
  d.push(gen & 255);
  return sharedWrite(index, packetIndex, progSize + HEAP_PAD, d, true);
}
export const padWord = (rgb, look = 0, own = true) => ((own ? 0x80000000 : 0) | ((look & 7) << 24) | (rgb & 0xffffff)) >>> 0;

// ---- device -> host -------------------------------------------------------------------------------------------
class R {
  constructor(d) { this.d = d; this.i = 0; this.b = 0; }
  left() { return (this.d.length - this.i) * 7 - this.b; }
  get(n) {
    let v = 0, s = 0;
    while (n > 0 && this.i < this.d.length) {
      const avail = 7 - this.b, take = avail < n ? avail : n;
      v += ((this.d[this.i] >> this.b) & ((1 << take) - 1)) * 2 ** s;
      s += take; n -= take; this.b += take;
      if (this.b === 7) { this.b = 0; this.i++; }
    }
    return v >>> 0;
  }
}
export function fourcc(v) { return String.fromCharCode((v >>> 24) & 255, (v >>> 16) & 255, (v >>> 8) & 255, v & 255).replace(/\0/g, ''); }
export function cc4(s) { return ((s.charCodeAt(0) << 24) | (s.charCodeAt(1) << 16) | (s.charCodeAt(2) << 8) | (s.charCodeAt(3) || 0)) >>> 0; }

// returns null if not a BLOCKS device packet, else { index, time, msgs: [...] }
export function parse(m) {
  const n = m.length;
  if (n < 13 || m[0] !== 0xF0 || m[1] !== 0 || m[2] !== 0x21 || m[3] !== 0x10 || m[4] !== 0x77 || m[n - 1] !== 0xF7 || !(m[5] & 0x40)) return null;
  const body = Array.from(m.slice(6, n - 2));
  if (checksum(body) !== m[n - 2]) return { index: m[5] & 0x3f, bad: true, msgs: [] };
  const r = new R(body), out = { index: m[5] & 0x3f, time: r.get(32), msgs: [] };
  while (r.left() >= 7) {
    const t = r.get(7);
    if (t === 0) break;
    if (t === 0x02) out.msgs.push({ t: 'ack', counter: r.get(10) });
    else if (t === 0x20 || t === 0x21) { r.get(5); out.msgs.push({ t: 'button', id: r.get(12), down: t === 0x20 }); }
    else if (t === 0x18) {
      const cmd = r.get(4);
      if (cmd === 4) { const item = r.get(8), v = r.get(32) | 0, mn = r.get(32) | 0, mx = r.get(32) | 0; out.msgs.push({ t: 'config', item, value: v, min: mn, max: mx }); }
      else if (cmd === 0) { const item = r.get(8); out.msgs.push({ t: 'config', item, value: r.get(32) | 0 }); }
      else { out.msgs.push({ t: 'configcmd', cmd }); if (cmd !== 7 && cmd !== 9) break; }
    } else if (t === 0x28) { const a = r.get(32), b = r.get(32), c = r.get(32); out.msgs.push({ t: 'event', a, b, c, name: fourcc(a) }); }
    else if (t >= 0x10 && t <= 0x15) {
      r.get(5); const finger = r.get(5), x = r.get(12), y = r.get(12), z = r.get(8);
      let v = null; if (t >= 0x13) v = [r.get(8), r.get(8), r.get(8)];
      out.msgs.push({ t: 'touch', kind: ['start', 'move', 'end'][(t - 0x10) % 3], finger, x, y, z, v });
    } else { out.msgs.push({ t: 'other', type: t }); break; }
  }
  return out;
}

// ---- a pretend Lightpad, for tests: applies sharedDataChange to its memory, ACKs, runs nothing ---------------------
export class FakePad {
  constructor(index = 0) { this.index = index; this.mem = new Uint8Array(7200); this.api = false; this.last = 0; this.dropEvery = 0; this.n = 0; this.sent = []; this.cfg = {}; }
  reply(msgs) {   // msgs: [[value, bits], ...]
    const w = new W().put(0, 32); for (const [v, n] of msgs) w.put(v, n); w.put(0, 7);
    return [0xF0, 0, 0x21, 0x10, 0x77, 0x40 | this.index, ...w.b, checksum(w.b), 0xF7];
  }
  hear(m) {
    const body = m.slice(6, m.length - 2);
    if (checksum(body) !== m[m.length - 2]) return [];
    const r = new R(body), t = r.get(7);
    if (t === 0x01) { const c = r.get(9); if (c === 0) this.api = true; if (c === 2) this.api = false; if (c === 5) throw new Error('save sent!'); return c === 3 ? [this.reply([[0x02, 7], [this.last, 10]])] : []; }
    if (t === 0x10) { const c = r.get(4); if (c === 0) { const it = r.get(8); this.cfg[it] = r.get(32) | 0; return []; } if (c === 1) { r.get(32); const it = r.get(8); return [this.reply([[0x18, 7], [4, 4], [it, 8], [this.cfg[it] ?? 0, 32], [0, 32], [127, 32]])]; } return []; }
    if (t === 0x03) { const a = r.get(32), b = r.get(32); return a === cc4('PING') && this.programOK() ? [this.reply([[0x28, 7], [cc4('PONG'), 32], [b, 32], [2, 32]])] : []; }
    if (t !== 0x02) return [];
    if (this.dropEvery && ++this.n % this.dropEvery === 0) return [];   // a lost packet
    const pk = r.get(16); let cur = 0;
    for (;;) {
      const op = r.get(3);
      if (op === 0 || op === 1) break;
      if (op === 2) cur += r.get(4); else if (op === 3) cur += r.get(8);
      else if (op === 4) { for (;;) { this.mem[cur++] = r.get(8); if (!r.get(1)) break; } }
      else if (op === 5) { const c = r.get(4), v = r.get(8); for (let i = 0; i < c; i++) this.mem[cur++] = v; }
      else if (op === 7) { const c = r.get(8), v = r.get(8); for (let i = 0; i < c; i++) this.mem[cur++] = v; }
      else throw new Error('op ' + op);
    }
    this.last = pk;
    return [this.reply([[0x02, 7], [pk, 10]])];
  }
  programOK() {   // littlefoot::Program::checksumMatches: header = checksum(16) + size(16); checksum over bytes 2..size
    const size = this.mem[2] | (this.mem[3] << 8); if (size < 4 || size > 7200) return false;
    let c = size; for (let i = 2; i < size; i++) c = (c + c * 2 + this.mem[i]) & 0xffff;
    return c === (this.mem[0] | (this.mem[1] << 8));
  }
}
