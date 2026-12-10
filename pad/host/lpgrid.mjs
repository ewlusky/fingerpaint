// lpgrid.mjs - put FINGERPAINT GRID (our Lightpad program) into the Lightpad's memory and play with it from a PC.
// RAM only: the pad goes back to its own program when this stops (endAPIMode) or is unplugged. Never saves a
// program as the pad's default, never touches its firmware. Settings it changes are read first and put back.
//
//   node lpgrid.mjs ports
//   node lpgrid.mjs probe                         read-only: topology, API answer, the settings FINGERPAINT uses
//   node lpgrid.mjs run fpg.bin [options]         upload, set up, listen; stops after --seconds or when ./stop exists
//      --seconds N        stop after N seconds (default 120): of playing, when --wait is given
//      --wait N           wait up to N seconds for the first touch before --seconds starts counting (default 0: don't)
//      --index N          the block index to send to (default 0: the block on this cable)
//      --colours FILE     a NOISE .colours file: its colours go on the pads (pad 0 top left)
//      --screens          change screen every 4 s (sweep + a new set of colours), to see the LEDs follow screens
//      --ab V,V,..        instead: the same colours, a config item (--ab-item, default 20 = the grid mode; or 10 =
//                         strike sensitivity) stepping through these values every --ab-secs (default 6); at the end
//                         each value's touch-start vz and strike velocities
//      --soft W,B         the program's soft landing: wait up to W ms (0 = off), strike under B % (program: 0,6 = off)
//      --moves            also log every touch move (pressure over time, to tune the soft landing)
//      --sens max|keep    max (default): press 40, slide 40 (lower = more sensitive), strike 127, glide 127, lift 127,
//                         brightness 100
//      --glow G,F         trail gain 8..96 and floor percent (default 64,40)
//      --curve C,F        touch curve 0..4 and strike floor percent (default 3,25)
//      --forward NAME     also send the pad's notes / MPE to this MIDI output (e.g. the FM-1)
//      --log FILE         JSON lines of everything heard
//   node lpgrid.mjs selftest fpg.bin              against a pretend pad, no MIDI
import fs from 'node:fs';
import { createRequire } from 'node:module';
import * as P from './lpproto.mjs';

const argv = process.argv.slice(2);
const opt = (k, d) => { const i = argv.indexOf('--' + k); return i < 0 ? d : (argv[i + 1] && !argv[i + 1].startsWith('--') ? argv[i + 1] : true); };
const sleep = ms => new Promise(r => setTimeout(r, ms));
const now = () => Date.now();
const hex = a => a.map(x => x.toString(16).padStart(2, '0')).join(' ');
let logFile = null;
const log = (...a) => { const s = `[${new Date().toISOString().slice(11, 23)}] ` + a.join(' '); console.log(s); };
const jl = o => { if (logFile) fs.appendFileSync(logFile, JSON.stringify({ t: now(), ...o }) + '\n'); };

// ---- transport ------------------------------------------------------------------------------------------------
function loadMidi() {
  const req = createRequire(import.meta.url);
  for (const p of ['@julusian/midi', 'C:/Projekts/_claude/fm1install/node_modules/@julusian/midi']) { try { return req(p); } catch (e) { } }
  throw new Error('@julusian/midi not found (npm install @julusian/midi@3.9.0)');
}
function findPort(io, re) { for (let i = 0; i < io.getPortCount(); i++) if (re.test(io.getPortName(i))) return i; return -1; }
function openPad(midi) {
  const inp = new midi.Input(), out = new midi.Output();
  const re = /lightpad/i, ii = findPort(inp, re), oi = findPort(out, re);
  if (ii < 0 || oi < 0) throw new Error('no Lightpad MIDI port (is it on USB?)');
  inp.ignoreTypes(false, true, true);
  inp.openPort(ii); out.openPort(oi);
  log('pad ports:', inp.getPortName(ii), '/', out.getPortName(oi));
  return { send: b => out.sendMessage(b), onMessage: f => inp.on('message', (dt, m) => f(m)), close: () => { try { inp.closePort(); } catch (e) { } try { out.closePort(); } catch (e) { } } };
}
function fakeTransport(pad) {
  let h = () => { };
  return { send: b => { for (const r of pad.hear(b)) setTimeout(() => h(r), 3); }, onMessage: f => { h = f; }, close: () => { } };
}

// ---- the host -------------------------------------------------------------------------------------------------
class Host {
  constructor(tx, index = 0) {
    this.tx = tx; this.index = index; this.lastAck = -1; this.waiters = []; this.cfg = {}; this.apiAcks = 0;
    this.stats = { notes: 0, offs: 0, vel: [], liftVel: [], pressMax: 0, pressN: 0, bendMin: 8192, bendMax: 8192, bendN: 0, slideMin: 127, slideMax: 0, slideN: 0, chans: new Set(), btn: 0, touches: 0, starts: 0, events: 0 };
    this.ab = null; this.abMode = 0;
    tx.onMessage(m => this.hear(Array.from(m)));
  }
  send(b) { this.tx.send(b); }
  cmd(c) { this.send(P.command(this.index, c)); }
  wait(pred, ms) {
    return new Promise(res => { const w = { pred, res }; this.waiters.push(w); setTimeout(() => { const i = this.waiters.indexOf(w); if (i >= 0) { this.waiters.splice(i, 1); res(null); } }, ms); });
  }
  hear(m) {
    if (m[0] === 0xF0) {
      const p = P.parse(m);
      if (!p) { jl({ sysex: hex(m) }); return; }
      for (const x of p.msgs) {
        if (x.t === 'ack') { this.lastAck = x.counter; this.apiAcks++; }
        else if (x.t === 'config') { this.cfg[x.item] = x; jl({ config: x }); }
        else if (x.t === 'button') { this.stats.btn++; log(`side button ${x.down ? 'down' : 'up'} (SysEx)`); jl({ button: x }); }
        else if (x.t === 'event') { this.stats.events++; jl({ event: x }); if (x.name !== 'PONG') log(`program says ${x.name} ${x.b} ${x.c}`); }
        else if (x.t === 'touch') {
          this.stats.touches++; if (x.kind !== 'move' || this.moves) jl({ touch: x });
          if (x.kind === 'start') { this.stats.starts++; if (this.ab) this.abGet().vz.push(Array.isArray(x.v) ? x.v[2] : x.v); }
        }
        else if (x.t === 'other' && x.type === 1) jl({ topology: true });   // (the pad tells its topology every 30 s)
        else jl({ msg: x });
        for (const w of [...this.waiters]) if (w.pred(x)) { this.waiters.splice(this.waiters.indexOf(w), 1); w.res(x); }
      }
      return;
    }
    this.midi(m);
  }
  midi(m) {
    const s = this.stats, st = m[0] & 0xf0, ch = (m[0] & 15) + 1;
    if (this.forward) try { this.forward(m); } catch (e) { }
    if (st === 0x90 && m[2] > 0) { s.notes++; s.vel.push(m[2]); s.chans.add(ch); jl({ on: [ch, m[1], m[2]] }); if (this.ab) this.abGet().vel.push(m[2]); }
    else if (st === 0x80 || (st === 0x90 && m[2] === 0)) { s.offs++; s.liftVel.push(st === 0x80 ? m[2] : 0); jl({ off: [ch, m[1], m[2]] }); }
    else if (st === 0xD0) { s.pressN++; s.pressMax = Math.max(s.pressMax, m[1]); }
    else if (st === 0xE0) { const v = m[1] | (m[2] << 7); s.bendN++; s.bendMin = Math.min(s.bendMin, v); s.bendMax = Math.max(s.bendMax, v); }
    else if (st === 0xB0 && m[1] === 74) { s.slideN++; s.slideMin = Math.min(s.slideMin, m[2]); s.slideMax = Math.max(s.slideMax, m[2]); }
    else if (st === 0xB0 && m[1] === 102) { log(`side button CC102 = ${m[2]} on ch ${ch}`); jl({ cc102: [ch, m[2]] }); }
    else jl({ midi: m });
  }
  abGet() { const k = this.abMode; return this.ab[k] || (this.ab[k] = { vz: [], vel: [] }); }
  abReport() {                                  // each grid mode: touch starts' vz and the strikes
    const med = a => { const b = [...a].sort((x, y) => x - y); return b.length ? b[b.length >> 1] : '-'; };
    return Object.entries(this.ab || {}).map(([k, a]) => `${this.abName} ${k}: ${a.vz.length} starts, vz median ${med(a.vz)}, vz<8 ${a.vz.filter(v => v < 8).length}; `
      + `${a.vel.length} strikes, velocity median ${med(a.vel)}, at or under 31 ${a.vel.filter(v => v <= 31).length}`);
  }
  summary() {
    const s = this.stats, mm = a => a.length ? `${Math.min(...a)}..${Math.max(...a)}` : '-';
    return `notes ${s.notes} (strike ${mm(s.vel)}), offs ${s.offs} (lift ${mm(s.liftVel)}), pressure ${s.pressN} msgs max ${s.pressMax}, ` +
      `glide ${s.bendN} msgs ${s.bendMin}..${s.bendMax}, slide CC74 ${s.slideN} msgs ${s.slideMax ? s.slideMin + '..' + s.slideMax : '-'}, ` +
      `channels ${[...s.chans].sort((a, b) => a - b).join(',') || '-'}, button ${s.btn}, touch SysEx ${s.touches}`;
  }
  async ask(item) {
    this.send(P.configAsk(this.index, item));
    return this.wait(x => x.t === 'config' && x.item === item, 600);
  }
  async event(name, b = 0, c = 0) { this.send(P.programEvent(this.index, P.cc4(name), b >>> 0, c >>> 0)); }

  async startAPI() {
    this.send(P.command(this.index, P.CMD.topology));
    await sleep(100);
    this.cmd(P.CMD.endAPI); await sleep(50); this.cmd(P.CMD.beginAPI); await sleep(50);
    this.pinger = setInterval(() => this.cmd(P.CMD.ping), 400);
    this.cmd(P.CMD.ping);
    const a = await this.wait(x => x.t === 'ack', 1500);
    log(a ? `API mode: the pad answers pings (last packet ${a.counter})` : 'API mode: no answer to ping yet');
    return a;
  }
  async packet(make, what) {   // one sharedDataChange: the next packet index, resent until the pad ACKs it
    const pk = this.pk = ((this.pk ?? (this.lastAck < 0 ? 0 : this.lastAck)) + 1) & 1023, bytes = make(pk);
    for (let tries = 0; tries < 20; tries++) {
      if (tries) this.resends = (this.resends || 0) + 1;
      this.send(bytes);
      if (await this.wait(x => x.t === 'ack' && x.counter === pk, 250)) return bytes.length;
    }
    throw new Error(`no ACK for packet ${pk} (${what}) after 20 tries`);
  }
  async upload(prog) {
    this.progSize = prog.length;
    const t0 = now(), first = ((this.lastAck < 0 ? 0 : this.lastAck) + 1) & 1023;
    const packets = P.uploadPackets(this.index, first, prog);
    let resends = 0, bytes = 0;
    for (const p of packets) {
      let ok = null;
      for (let tries = 0; tries < 20 && !ok; tries++) {
        if (tries) resends++;
        this.send(p.bytes); bytes += p.bytes.length;
        ok = await this.wait(x => x.t === 'ack' && x.counter === p.packet, 250);
      }
      if (!ok) throw new Error(`no ACK for packet ${p.packet} (${p.what}) after 20 tries`);
    }
    this.pk = packets[packets.length - 1].packet;
    log(`uploaded ${prog.length} bytes in ${packets.length} packets (${bytes} bytes of SysEx, ${resends} resent) in ${now() - t0} ms`);
    for (let i = 0; i < 6; i++) {
      await this.event('PING', 4242 + i);
      const pong = await this.wait(x => x.t === 'event' && x.name === 'PONG', 500);
      if (pong) { log(`FINGERPAINT GRID runs on the pad: PONG ${pong.b}, version ${pong.c}`); return pong; }
    }
    throw new Error('the program does not answer PING');
  }
  async stop() {
    clearInterval(this.pinger);
    this.cmd(P.CMD.endAPI);
    await sleep(150);
  }
}

// ---- looks ----------------------------------------------------------------------------------------------------
function readColours(file) {
  const s = fs.readFileSync(file, 'utf8'), out = [];
  for (const m of s.matchAll(/argb\s*=\s*"([0-9a-fA-F]+)"/g)) out.push(parseInt(m[1], 16) >>> 0);
  return out;
}
const SCREENS = [   // four made-up screens (real ones come from packs): drums, a melodic part, FX, a loop page
  { name: 'drums', grid: 4, cols: [0xF8CA6C, 0x2FF886, 0xE557DA, 0xE557DA, 0xF8CA6C, 0x2FF886, 0xE557DA, 0xE557DA, 0xF8CA6C, 0x9850E6, 0xFB8A4D, 0xFB8A4D, 0x9850E6, 0x9850E6, 0x4EA6F3, 0x4EA6F3], look: 0 },
  { name: 'melodic', grid: 5, cols: null, look: 0 },
  { name: 'fx', grid: 4, cols: Array(16).fill(0).map((_, i) => [0xFF3030, 0xFF9020, 0xFFE040, 0x40FF80][i >> 2]), look: 2 },
  { name: 'loops', grid: 2, cols: [0x40C0FF, 0xFF4090, 0x80FF40, 0xFFC040], look: 3 },
];
async function showScreen(h, sc, dir) {   // NOISE's way: the whole screen in one heap packet, then the sweep
  h.send(P.configSet(h.index, 20, sc.grid));
  h.gen = ((h.gen || 0) + 1) & 255;
  const words = sc.cols ? sc.cols.map(c => P.padWord(c, sc.look)) : [];
  const n = await h.packet(pk => P.screenPacket(h.index, pk, h.progSize, words, h.gen), 'screen ' + sc.name);
  await h.event('SCRN', dir);
  log(`screen: ${sc.name} (${sc.grid}x${sc.grid}, ${n} bytes)`);
}

// ---- commands -------------------------------------------------------------------------------------------------
const SET_ITEMS = [2, 0, 1, 3, 6, 7, 10, 11, 12, 13, 14, 36, 20, 22, 23, 4, 5];
async function run(file, fake) {
  const prog = fs.readFileSync(file);
  logFile = opt('log', null) === true ? null : opt('log', null);
  const pad = fake ? new P.FakePad(0) : null;
  if (pad && fake === 'lossy') pad.dropEvery = 7;
  const tx = fake ? fakeTransport(pad) : openPad(loadMidi());
  const h = new Host(tx, +opt('index', 0));
  let fwdOut = null;
  if (!fake && opt('forward', null)) {
    const midi = loadMidi(); fwdOut = new midi.Output(); const i = findPort(fwdOut, new RegExp(opt('forward'), 'i'));
    if (i < 0) throw new Error('no output like ' + opt('forward')); fwdOut.openPort(i); h.forward = m => fwdOut.sendMessage(m);
    log('forwarding the pad\'s notes to', fwdOut.getPortName(i));
  }
  const orig = {};
  let finished = false;
  const finish = async why => {
    if (finished) return; finished = true;
    log('stopping:', why);
    log('heard:', h.summary());
    if (h.ab) for (const l of h.abReport()) { log('A/B', l); jl({ ab_report: l }); }
    log(`screen packets resent: ${h.resends || 0}`);
    for (const [it, v] of Object.entries(orig)) h.send(P.configSet(h.index, +it, v));
    await sleep(100);
    log(`settings put back: ${Object.entries(orig).map(([k, v]) => k + '=' + v).join(' ')}`);
    await h.stop();
    log('API mode ended: the pad runs its own program again');
    tx.close(); if (fwdOut) fwdOut.closePort();
    jl({ summary: h.summary() });
  };
  process.on('SIGINT', () => finish('Ctrl-C').then(() => process.exit(0)));
  try {
    for (const it of SET_ITEMS) { const r = await h.ask(it); if (r) orig[it] = r.value; }
    log('pad settings before:', Object.entries(orig).map(([k, v]) => k + '=' + v).join(' ') || '(no answers)');
    const unanswered = SET_ITEMS.filter(it => !(it in orig));
    if (unanswered.length) log('these gave no answer, so they are left as they are (they could not be put back):', unanswered.join(' '));
    await h.startAPI();
    await h.upload(prog);
    // MPE as FINGERPAINT wants it (as fpm_pad.c), and the sensitivities
    const want = { 2: 1, 0: 2, 1: 16, 3: 48, 6: 74, 7: 2 };
    // max: lower strike / press / slide = more sensitive on the Lightpad (127 = the most force for full scale); strike stays
    // at 127 (the widest range: normal hits already reach 127 there), press 40, slide 40; glide and lift 127 (those go up)
    if (opt('sens', 'max') === 'max') Object.assign(want, { 10: 127, 11: 127, 12: 40, 13: 40, 14: 127, 36: 100 });
    for (const it of Object.keys(want)) if (!(it in orig)) delete want[it];
    for (const [it, v] of Object.entries(want)) { h.send(P.configSet(h.index, +it, v)); await sleep(15); }
    const [cu, cf] = String(opt('curve', '3,25')).split(',').map(Number), [gg, gf] = String(opt('glow', '64,40')).split(',').map(Number);
    await h.event('BTNM', 0); await h.event('SENS', cu, cf); await h.event('GLOW', gg, gf);
    if (opt('soft', null)) { const [sw, sb] = String(opt('soft')).split(',').map(Number); await h.event('SOFT', sw, sb); log(`soft landing: wait up to ${sw} ms, strike under ${sb} %`); }
    const back = []; for (const it of Object.keys(want)) { const r = await h.ask(+it); back.push(it + '=' + (r ? r.value : '?')); }
    log('pad settings now:', back.join(' '));
    if (opt('colours', null)) {
      const cols = readColours(opt('colours')); const g = cols.length > 4 ? 4 : 2;
      await showScreen(h, { name: 'colours', grid: g, cols: cols.slice(0, 25), look: 0 }, 1);
      log(`pads coloured from ${opt('colours')} (${cols.length} colours, ${g}x${g})`);
    } else await showScreen(h, SCREENS[0], 3);
    // a touch: a note, a touch START or the button since now (not what was still on the way during the upload: run 2 took a
    // stale touch end for the first touch)
    const played = () => h.stats.notes + h.stats.starts + h.stats.btn, base = played();
    const secs = +opt('seconds', 120), waitS = +opt('wait', 0), touched = () => played() > base;
    const abItem = +opt('ab-item', 20), abSecs = +opt('ab-secs', 6);
    const abList = opt('ab', null) ? String(opt('ab')).split(',').map(Number).filter(v => abItem === 20 ? v >= 1 && v <= 5 : v >= 0 && v <= 127) : null;
    if (abList && !SET_ITEMS.includes(abItem)) throw new Error('--ab-item must be one of ' + SET_ITEMS.join(' ') + ' (read first, put back after)');
    h.abName = abItem === 20 ? 'mode' : 'item ' + abItem + ' ='; h.moves = !!opt('moves', false);
    let abI = 0, tAb = now();
    const abStep = async () => {                 // the drums colours, item 20 = the next mode (the grid it draws follows)
      const m = abList[abI++ % abList.length]; h.abMode = m; tAb = now();
      if (abItem !== 20) { h.send(P.configSet(h.index, abItem, m)); await sleep(15); }
      jl({ ab: m, item: abItem });               // (logged where the tally switches, before the screen packet)
      await showScreen(h, { ...SCREENS[0], name: `drums, ${h.abName} ${m}`, grid: abItem === 20 ? m : 4 }, abI % 4);
    };
    if (abList && abList.length) { h.ab = {}; await abStep(); }
    let t0 = now(), lastSum = '', sc = 0, tScreen = now(), tBeat = now(), waiting = waitS > 0 && !fake;
    if (waiting) log(`waiting up to ${waitS} s for the first touch; then ${secs} s of playing`);
    while (waiting ? now() - t0 < waitS * 1000 : now() - t0 < secs * 1000) {
      await sleep(250);
      if (fs.existsSync('stop')) { fs.unlinkSync('stop'); await finish('stop file'); return; }
      if (h.ab && now() - tAb > abSecs * 1000) await abStep();
      else if (!h.ab && opt('screens', false) && now() - tScreen > 4000) { sc = (sc + 1) % SCREENS.length; tScreen = now(); await showScreen(h, SCREENS[sc], sc % 4); }
      if (waiting && touched()) { waiting = false; t0 = now(); log(`first touch: ${secs} s of playing from now`); }
      if (!touched() && now() - tBeat > 30000) { tBeat = now(); log(`no touch yet (${Math.round((now() - t0) / 1000)} s)`); }
      const s = h.summary(); if (s !== lastSum && now() % 2000 < 260) { log(s); lastSum = s; }
      if (fake) break;
    }
    if (waiting) { await finish(`no touch in ${waitS} s`); return; }
    await finish(fake ? 'selftest' : `${secs} s up`);
  } catch (e) { log('ERROR', e.message); await finish('error'); process.exitCode = 1; }
  return pad;
}

async function probe() {
  const tx = openPad(loadMidi()), h = new Host(tx, +opt('index', 0));
  const got = [];
  for (const it of [...SET_ITEMS, 15, 33]) { const r = await h.ask(it); got.push(`${it}=${r ? r.value + (r.min !== undefined ? ` (${r.min}..${r.max})` : '') : '?'}`); }
  log('settings:', got.join('  '));
  h.cmd(P.CMD.ping); const a = await h.wait(x => x.t === 'ack', 800);
  log(a ? `answers a ping outside API mode (counter ${a.counter})` : 'no answer to a ping outside API mode');
  await sleep(1500); log(`ACKs heard in 1.5 s without our pings: ${h.apiAcks - (a ? 1 : 0)} (another app holding API mode?)`);
  tx.close();
}

const c = argv[0];
if (c === 'ports') { const m = loadMidi(), i = new m.Input(), o = new m.Output(); for (let k = 0; k < i.getPortCount(); k++) console.log('in ', k, i.getPortName(k)); for (let k = 0; k < o.getPortCount(); k++) console.log('out', k, o.getPortName(k)); }
else if (c === 'probe') await probe();
else if (c === 'run') await run(argv[1]);
else if (c === 'selftest') {
  for (const mode of ['clean', 'lossy']) {
    const pad = await run(argv[1], mode), prog = fs.readFileSync(argv[1]);
    const want = new Uint8Array(7200); want.set(prog);
    SCREENS[0].cols.forEach((c, i) => { const w = P.padWord(c, SCREENS[0].look); for (let k = 0; k < 4; k++) want[prog.length + P.HEAP_PAD + i * 4 + k] = (w >>> (8 * k)) & 255; });
    want[prog.length + P.HEAP_GEN] = 1;
    const same = want.every((b, i) => pad.mem[i] === b);
    console.log(`selftest ${mode}: memory ${same ? 'matches the program and the drums screen in the heap, the rest zero' : 'WRONG'}; checksum ${pad.programOK()}; api ${pad.api}; cfg`, JSON.stringify(pad.cfg));
    if (!same) process.exitCode = 1;
  }
}
else console.log(fs.readFileSync(new URL(import.meta.url)).toString().split('\n').slice(4, 21).join('\n'));
