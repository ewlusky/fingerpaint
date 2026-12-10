#!/usr/bin/env node
// iPhone Pad bridge: serves the pad page to an iPhone on the home Wi-Fi and plays what it sends into MIDI ports
// (an FM-1 on USB, and a virtual port "iPhone Pad" that the VIBE Playground, a DAW or anything else can open).
// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
//
//   node bridge.mjs            start (status page: http://localhost:8080/)
//   node bridge.mjs --list     list the MIDI ports and stop
//   node bridge.mjs --help     every option
//
// The page does the MPE itself (channels 2 to 16, pitch bend, CC74, channel pressure) and sends raw MIDI bytes over a
// WebSocket. The bridge splits them into messages, sends each to every chosen port, and lets go of any note that is
// still held when the phone goes away. Safari only gives a page the motion sensors over HTTPS, so the bridge makes a
// small local certificate authority once (state/, never commit it) and offers it to the iPhone as a profile.
import http from 'node:http';
import https from 'node:https';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import crypto from 'node:crypto';
import { spawn, spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { WebSocketServer } from 'ws';
import QRCode from 'qrcode';
import forge from 'node-forge';

const VERSION = '0.1.0';
const HERE = path.dirname(fileURLToPath(import.meta.url));
const T0 = performance.now();

// ------------------------------------------------------------------------------------------------ options ---
const HELP = `iPhone Pad bridge ${VERSION}
  --http-port N      plain page, setup and status page (default 8080)
  --https-port N     secure page with the motion sensors (default 8443)
  --bind ADDR        listen on this address only (default all; 127.0.0.1 = this PC only)
  --host NAME|IP     the address put in the QR codes (default: the first home-network address)
  --out TEXT         also send to every port whose name contains TEXT (repeat it; "all" = every port)
  --no-fm1           do not send to ports named like an FM-1
  --virtual NAME     name of the virtual port (default "iPhone Pad")
  --no-virtual       make no virtual port
  --dry              no MIDI at all: print what would be sent (for tests)
  --dump FILE        also write every MIDI message, with its time, to FILE (one JSON line each)
  --open             open the status page in the browser
  --list             list the MIDI ports and stop
  --quiet            print less`;

function parseArgs(argv) {
  const o = { httpPort: 8080, httpsPort: 8443, bind: '0.0.0.0', host: '', outs: [], fm1: true, virtualName: 'iPhone Pad',
              virtual: true, dry: false, dump: '', open: false, list: false, quiet: false };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i], next = () => { if (i + 1 >= argv.length) die(`${a} needs a value`); return argv[++i]; };
    if (a === '--http-port') o.httpPort = +next();
    else if (a === '--https-port') o.httpsPort = +next();
    else if (a === '--bind') o.bind = next();
    else if (a === '--host') o.host = next();
    else if (a === '--out') o.outs.push(next());
    else if (a === '--no-fm1') o.fm1 = false;
    else if (a === '--virtual') o.virtualName = next();
    else if (a === '--no-virtual') o.virtual = false;
    else if (a === '--dry') o.dry = true;
    else if (a === '--dump') o.dump = next();
    else if (a === '--open') o.open = true;
    else if (a === '--list') o.list = true;
    else if (a === '--quiet') o.quiet = true;
    else if (a === '--help' || a === '-h') { console.log(HELP); process.exit(0); }
    else die(`unknown option ${a} (try --help)`);
  }
  return o;
}
function die(msg) { console.error(`iPhone Pad: ${msg}`); process.exit(1); }
const opts = parseArgs(process.argv.slice(2));

const logLines = [];
function log(msg) {
  const line = `${new Date().toLocaleTimeString()}  ${msg}`;
  logLines.push(line);
  if (logLines.length > 80) logLines.shift();
  console.log(line);
}

// ------------------------------------------------------------------------------------- state: token, certs ---
const STATE = path.join(HERE, 'state');
const LOGS = path.join(HERE, 'logs');
fs.mkdirSync(STATE, { recursive: true });

function loadConfig() {
  const f = path.join(STATE, 'config.json');
  let c = {};
  try { c = JSON.parse(fs.readFileSync(f, 'utf8')); } catch { /* first start */ }
  let changed = false;
  if (!/^[0-9a-f]{24}$/.test(c.token || '')) { c.token = crypto.randomBytes(12).toString('hex'); changed = true; }
  if (!c.profileUuid) { c.profileUuid = crypto.randomUUID().toUpperCase(); changed = true; }
  if (!c.payloadUuid) { c.payloadUuid = crypto.randomUUID().toUpperCase(); changed = true; }
  if (changed) fs.writeFileSync(f, JSON.stringify(c, null, 2));
  return c;
}
const config = loadConfig();

// The home-network addresses this PC has (no Hyper-V/WSL switches, no link-local).
function lanAddresses() {
  const list = [];
  for (const [name, addrs] of Object.entries(os.networkInterfaces())) {
    for (const a of addrs || []) {
      if (a.family !== 'IPv4' && a.family !== 4) continue;
      if (a.internal || a.address.startsWith('169.254.')) continue;
      const virt = /vEthernet|WSL|Hyper-V|VirtualBox|VMware|docker|br-|veth|Loopback/i.test(name);
      const vpn = /Tailscale|ZeroTier|WireGuard|tun|utun/i.test(name) || a.address.startsWith('100.');
      const rank = virt ? 3 : vpn ? 2 : /Wi-?Fi|WLAN|wlan|Wireless/i.test(name) ? 1 : 0;
      list.push({ name, address: a.address, rank });
    }
  }
  list.sort((x, y) => x.rank - y.rank);
  return list;
}
const LAN = lanAddresses();
const HOST = opts.host || (LAN.find(a => a.rank < 2) || LAN[0] || { address: '127.0.0.1' }).address;

const PRIVATE_V4 = [['10.0.0.0', 8], ['172.16.0.0', 12], ['192.168.0.0', 16], ['169.254.0.0', 16], ['100.64.0.0', 10],
                    ['127.0.0.0', 8]];
function ipBytes(ip) { return ip.split('.').map(Number); }
function isIPv4(s) { return /^\d{1,3}(\.\d{1,3}){3}$/.test(s); }

// A local CA (kept for years, so the iPhone trusts it once) and a server certificate for this PC's names and
// addresses (made again whenever they change). The CA may only vouch for private addresses and local names: even if
// its key ever leaked, it could not be used for any site on the internet.
function newKey() {
  const { privateKey } = crypto.generateKeyPairSync('rsa', { modulusLength: 2048 });
  const pem = privateKey.export({ type: 'pkcs1', format: 'pem' });
  return { pem, key: forge.pki.privateKeyFromPem(pem) };
}
function serial() { return '01' + crypto.randomBytes(15).toString('hex'); }
function nameConstraints(names) {
  const A = forge.asn1, U = A.Class.UNIVERSAL, C = A.Class.CONTEXT_SPECIFIC;
  const subtree = gn => A.create(U, A.Type.SEQUENCE, true, [gn]);
  const trees = [];
  for (const [ip, bits] of PRIVATE_V4) {
    const mask = [0, 0, 0, 0].map((_, i) => { const b = Math.max(0, Math.min(8, bits - 8 * i)); return (0xFF << (8 - b)) & 0xFF; });
    trees.push(subtree(A.create(C, 7, false, String.fromCharCode(...ipBytes(ip), ...mask))));
  }
  for (const n of names) trees.push(subtree(A.create(C, 2, false, n)));
  return A.create(U, A.Type.SEQUENCE, true, [A.create(C, 0, true, trees)]);
}
function makeCA() {
  const k = newKey();
  const cert = forge.pki.createCertificate();
  cert.publicKey = forge.pki.setRsaPublicKey(k.key.n, k.key.e);
  cert.serialNumber = serial();
  cert.validity.notBefore = new Date(Date.now() - 86400e3);
  cert.validity.notAfter = new Date(Date.now() + 10 * 365 * 86400e3);
  const subject = [{ name: 'commonName', value: `iPhone Pad local CA (${os.hostname()})` },
                   { name: 'organizationName', value: 'iPhone Pad bridge' }];
  cert.setSubject(subject);
  cert.setIssuer(subject);
  cert.setExtensions([
    { name: 'basicConstraints', cA: true, pathLenConstraint: 0, critical: true },
    { name: 'keyUsage', keyCertSign: true, cRLSign: true, digitalSignature: true, critical: true },
    { name: 'subjectKeyIdentifier' },
    { id: '2.5.29.30', critical: false, value: nameConstraints(['local', 'localhost', os.hostname().toLowerCase()]) },
  ]);
  cert.sign(k.key, forge.md.sha256.create());
  fs.writeFileSync(path.join(STATE, 'ca.key.pem'), k.pem, { mode: 0o600 });
  fs.writeFileSync(path.join(STATE, 'ca.crt.pem'), forge.pki.certificateToPem(cert));
  log('made a new local certificate authority (state/ca.crt.pem): the iPhone needs its profile once');
}
function serverNames() {
  const host = os.hostname().toLowerCase();
  const dns = [...new Set(['localhost', host, `${host}.local`, ...(opts.host && !isIPv4(opts.host) ? [opts.host] : [])])];
  const ips = [...new Set(['127.0.0.1', ...LAN.map(a => a.address), ...(isIPv4(opts.host) ? [opts.host] : [])])]
    .filter(ip => PRIVATE_V4.some(([net, bits]) => inNet(ip, net, bits)));
  return { dns, ips };
}
function inNet(ip, net, bits) {
  const a = ipBytes(ip), b = ipBytes(net);
  const x = ((a[0] << 24) | (a[1] << 16) | (a[2] << 8) | a[3]) >>> 0, y = ((b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3]) >>> 0;
  const m = bits === 0 ? 0 : (0xFFFFFFFF << (32 - bits)) >>> 0;
  return (x & m) === (y & m);
}
function makeServerCert(ca, caKey, names) {
  const k = newKey();
  const cert = forge.pki.createCertificate();
  cert.publicKey = forge.pki.setRsaPublicKey(k.key.n, k.key.e);
  cert.serialNumber = serial();
  cert.validity.notBefore = new Date(Date.now() - 86400e3);
  cert.validity.notAfter = new Date(Date.now() + 800 * 86400e3);       // Apple: at most 825 days
  cert.setSubject([{ name: 'commonName', value: 'iPhone Pad' }]);
  cert.setIssuer(ca.subject.attributes);
  cert.setExtensions([
    { name: 'basicConstraints', cA: false, critical: true },
    { name: 'keyUsage', digitalSignature: true, keyEncipherment: true, critical: true },
    { name: 'extKeyUsage', serverAuth: true },
    { name: 'subjectAltName', altNames: [...names.dns.map(value => ({ type: 2, value })), ...names.ips.map(ip => ({ type: 7, ip }))] },
    { name: 'subjectKeyIdentifier' },
    { name: 'authorityKeyIdentifier', keyIdentifier: ca.generateSubjectKeyIdentifier().getBytes() },
  ]);
  cert.sign(caKey, forge.md.sha256.create());
  fs.writeFileSync(path.join(STATE, 'server.key.pem'), k.pem, { mode: 0o600 });
  fs.writeFileSync(path.join(STATE, 'server.crt.pem'), forge.pki.certificateToPem(cert));
  log(`made a server certificate for ${[...names.dns, ...names.ips].join(', ')}`);
}
function ensureCerts() {
  const f = n => path.join(STATE, n);
  if (!fs.existsSync(f('ca.key.pem')) || !fs.existsSync(f('ca.crt.pem'))) makeCA();
  const ca = forge.pki.certificateFromPem(fs.readFileSync(f('ca.crt.pem'), 'utf8'));
  const caKey = forge.pki.privateKeyFromPem(fs.readFileSync(f('ca.key.pem'), 'utf8'));
  const names = serverNames();
  let ok = false;
  try {
    const leaf = forge.pki.certificateFromPem(fs.readFileSync(f('server.crt.pem'), 'utf8'));
    const san = leaf.getExtension('subjectAltName');
    const have = new Set((san ? san.altNames : []).map(n => n.ip || n.value));
    ok = ca.verify(leaf) && names.ips.every(ip => have.has(ip)) && names.dns.every(d => have.has(d))
      && leaf.validity.notAfter.getTime() - Date.now() > 30 * 86400e3 && fs.existsSync(f('server.key.pem'));
  } catch { ok = false; }
  if (!ok) makeServerCert(ca, caKey, names);
  const caDer = Buffer.from(forge.asn1.toDer(forge.pki.certificateToAsn1(ca)).getBytes(), 'binary');
  return {
    key: fs.readFileSync(f('server.key.pem')), cert: fs.readFileSync(f('server.crt.pem')), caDer,
    caSha256: crypto.createHash('sha256').update(caDer).digest('hex').toUpperCase().match(/../g).join(':'),
  };
}
const TLS = ensureCerts();

function mobileconfig() {
  const b64 = TLS.caDer.toString('base64').match(/.{1,64}/g).join('\n');
  return `<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>PayloadContent</key>
  <array>
    <dict>
      <key>PayloadCertificateFileName</key>
      <string>iphone-pad-ca.cer</string>
      <key>PayloadContent</key>
      <data>
${b64}
      </data>
      <key>PayloadDescription</key>
      <string>Lets Safari open the iPhone Pad page that your own PC serves on your home network. It can only vouch for private network addresses and local names.</string>
      <key>PayloadDisplayName</key>
      <string>iPhone Pad local CA</string>
      <key>PayloadIdentifier</key>
      <string>pad.iphone.bridge.ca.${config.payloadUuid}</string>
      <key>PayloadType</key>
      <string>com.apple.security.root</string>
      <key>PayloadUUID</key>
      <string>${config.payloadUuid}</string>
      <key>PayloadVersion</key>
      <integer>1</integer>
    </dict>
  </array>
  <key>PayloadDescription</key>
  <string>Trust for the iPhone Pad page on your PC (${os.hostname()}). Remove it any time under Settings, General, VPN and Device Management.</string>
  <key>PayloadDisplayName</key>
  <string>iPhone Pad (${os.hostname()})</string>
  <key>PayloadIdentifier</key>
  <string>pad.iphone.bridge.${config.profileUuid}</string>
  <key>PayloadRemovalDisallowed</key>
  <false/>
  <key>PayloadType</key>
  <string>Configuration</string>
  <key>PayloadUUID</key>
  <string>${config.profileUuid}</string>
  <key>PayloadVersion</key>
  <integer>1</integer>
</dict>
</plist>
`;
}

// ------------------------------------------------------------------------------------------------- MIDI out ---
let midi = null;
if (!opts.dry) {
  try { midi = (await import('@julusian/midi')).default; }
  catch (e) { log(`MIDI is off: the midi module did not load (${e.message.split('\n')[0]}). Run npm install.`); }
}
if (opts.list) {
  if (!midi) die('no MIDI module');
  const o = new midi.Output(), i = new midi.Input();
  console.log('MIDI outputs:'); for (let n = 0; n < o.getPortCount(); n++) console.log(`  ${o.getPortName(n)}`);
  console.log('MIDI inputs:'); for (let n = 0; n < i.getPortCount(); n++) console.log(`  ${i.getPortName(n)}`);
  process.exit(0);
}

const outs = new Map();          // port name -> { o, sent, opened }
const busy = new Map();          // port name -> last error (so it is logged once)
let portNames = [];
function wanted(name) {
  const n = name.toLowerCase();
  if (n.includes(opts.virtualName.toLowerCase())) return false;           // never our own port: that would loop
  if (/gs wavetable/.test(n)) return opts.outs.some(o => /wavetable|gs/i.test(o));
  if (opts.outs.includes('all')) return true;
  if (opts.fm1 && /fm-1|fingerpaint|pikovibe|fmloop/.test(n)) return true;
  return opts.outs.some(t => n.includes(t.toLowerCase()));
}
function scanPorts() {
  if (!midi) return;
  let probe;
  try {
    probe = new midi.Output();
    portNames = [];
    for (let i = 0; i < probe.getPortCount(); i++) portNames.push(probe.getPortName(i));
  } catch (e) { log(`could not list MIDI ports: ${e.message}`); return; }
  for (const [name, rec] of outs) {
    if (!portNames.includes(name)) {
      try { rec.o.closePort(); } catch { /* gone already */ }
      outs.delete(name);
      log(`MIDI out gone: ${name}`);
      broadcastOuts();
    }
  }
  portNames.forEach((name, i) => {
    if (!wanted(name) || outs.has(name)) return;
    const o = new midi.Output();
    try {
      o.openPort(i);
      outs.set(name, { o, sent: 0, opened: Date.now() });
      busy.delete(name);
      log(`MIDI out: ${name}`);
      broadcastOuts();
    } catch (e) {
      if (busy.get(name) !== e.message) log(`MIDI out ${name} is busy (${e.message}); is another app holding it? Trying again.`);
      busy.set(name, e.message);
    }
  });
}

// The virtual port: a small helper (vport.exe, C#) makes it with teVirtualMIDI, the driver loopMIDI installs.
const vport = { proc: null, state: opts.virtual ? 'starting' : 'off', err: '', sent: 0, retry: null };
function cscPath() {
  const root = process.env.WINDIR || 'C:\\Windows';
  for (const fw of ['Framework64', 'Framework']) {
    const dir = path.join(root, 'Microsoft.NET', fw);
    try {
      const vers = fs.readdirSync(dir).filter(d => /^v4\./.test(d)).sort().reverse();
      for (const v of vers) { const p = path.join(dir, v, 'csc.exe'); if (fs.existsSync(p)) return p; }
    } catch { /* not there */ }
  }
  return '';
}
function startVport() {
  if (!opts.virtual || opts.dry || process.platform !== 'win32') {
    vport.state = opts.virtual && !opts.dry ? 'only on Windows' : 'off';
    return;
  }
  const dir = path.join(HERE, 'vport'), exe = path.join(dir, 'vport.exe'), src = path.join(dir, 'vport.cs');
  const stale = !fs.existsSync(exe) || (fs.existsSync(src) && fs.statSync(src).mtimeMs > fs.statSync(exe).mtimeMs);
  if (stale) {
    const csc = cscPath();
    if (!csc) { vport.state = 'failed'; vport.err = 'no C# compiler (.NET Framework 4) found'; log(`virtual port: ${vport.err}`); return; }
    const r = spawnSync(csc, ['/nologo', '/optimize+', '/platform:x64', '/target:exe', `/out:${exe}`, src], { encoding: 'utf8' });
    if (r.status !== 0) { vport.state = 'failed'; vport.err = `vport.cs did not compile: ${(r.stdout || '') + (r.stderr || '')}`.trim(); log(vport.err); return; }
    log('virtual port helper compiled (vport/vport.exe)');
  }
  const p = spawn(exe, [opts.virtualName], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });
  vport.proc = p;
  vport.state = 'starting';
  let buf = '';
  p.stdout.setEncoding('utf8');
  p.stdout.on('data', d => {
    buf += d;
    let nl;
    while ((nl = buf.indexOf('\n')) >= 0) {
      const line = buf.slice(0, nl).trim(); buf = buf.slice(nl + 1);
      if (line.startsWith('OK')) { vport.state = 'on'; vport.err = ''; log(`virtual port "${opts.virtualName}" is open (${line.slice(3)})`); broadcastOuts(); }
      else if (line.startsWith('ERR')) { vport.state = 'failed'; vport.err = line.slice(4); log(`virtual port: ${vport.err}`); }
    }
  });
  p.stderr.on('data', d => log(`virtual port: ${String(d).trim()}`));
  p.stdin.on('error', () => { /* helper gone: handled on exit */ });
  p.on('exit', code => {
    vport.proc = null;
    if (shuttingDown) return;
    if (vport.state !== 'failed') { vport.state = 'failed'; vport.err = vport.err || `helper stopped (${code})`; }
    broadcastOuts();
    vport.retry = setTimeout(startVport, 10000);
  });
}

// Every message to every chosen port. A message is a Uint8Array/Buffer slice of one whole MIDI message.
let dumpFd = null;
if (opts.dump) dumpFd = fs.openSync(opts.dump, 'a');
let midiCount = 0;
function sendMidi(msg, from) {
  midiCount++;
  const arr = Array.from(msg);
  if (dumpFd !== null) fs.writeSync(dumpFd, JSON.stringify({ t: +(performance.now() - T0).toFixed(2), c: from, m: arr }) + '\n');
  if (opts.dry && !opts.quiet) console.log(`[midi] ${arr.map(b => b.toString(16).padStart(2, '0')).join(' ')}`);
  for (const [name, rec] of outs) {
    try { rec.o.sendMessage(arr); rec.sent++; }
    catch (e) { log(`MIDI out ${name} failed (${e.message}): closing it`); try { rec.o.closePort(); } catch { /* */ } outs.delete(name); broadcastOuts(); }
  }
  if (vport.proc && vport.state === 'on') {
    vport.proc.stdin.write(arr.map(b => b.toString(16).padStart(2, '0')).join('') + '\n');
    vport.sent++;
  }
}

// Split a frame from the page into whole MIDI messages (no running status; stray bytes are dropped).
function* splitMidi(buf) {
  let i = 0;
  while (i < buf.length) {
    const s = buf[i];
    if (s < 0x80) { i++; continue; }
    if (s === 0xF0) {
      let j = i + 1;
      while (j < buf.length && buf[j] !== 0xF7) { if (buf[j] >= 0x80) break; j++; }
      if (j < buf.length && buf[j] === 0xF7) { yield buf.subarray(i, j + 1); i = j + 1; } else i = j;
      continue;
    }
    const hi = s & 0xF0;
    const len = s >= 0xF8 ? 1 : s === 0xF1 || s === 0xF3 ? 2 : s === 0xF2 ? 3 : s >= 0xF4 ? 1 : hi === 0xC0 || hi === 0xD0 ? 2 : 3;
    if (i + len > buf.length) break;
    let ok = true;
    for (let k = 1; k < len; k++) if (buf[i + k] >= 0x80) ok = false;
    if (ok) yield buf.subarray(i, i + len);
    i += ok ? len : 1;
  }
}

// --------------------------------------------------------------------------------------------- the clients ---
const clients = new Map();       // id -> client
let clientSeq = 0;
class Client {
  constructor(ws, req, secure) {
    this.id = ++clientSeq;
    this.ws = ws;
    this.ip = (req.socket.remoteAddress || '').replace(/^::ffff:/, '');
    this.ua = String(req.headers['user-agent'] || '').slice(0, 200);
    this.secure = secure;
    this.since = Date.now();
    this.last = Date.now();
    this.msgs = 0;
    this.rtt = null;
    this.held = new Set();       // (ch << 7) | note of the notes still on
    this.touched = new Set();    // channels that got bend, pressure or slide
    this.log = null;
  }
  feed(m) {
    const st = m[0] & 0xF0, ch = m[0] & 15;
    if (st === 0x90 && m[2] > 0) this.held.add((ch << 7) | m[1]);
    else if (st === 0x80 || st === 0x90) this.held.delete((ch << 7) | m[1]);
    else if (st === 0xE0 || st === 0xD0 || (st === 0xB0 && m[1] === 74)) this.touched.add(ch);
    else if (st === 0xB0 && (m[1] === 123 || m[1] === 120)) for (const k of [...this.held]) if ((k >> 7) === ch) this.held.delete(k);
  }
  releaseAll(why) {
    if (this.held.size) log(`client ${this.id}: let go of ${this.held.size} held note(s) (${why})`);
    for (const k of this.held) sendMidi(Uint8Array.of(0x80 | (k >> 7), k & 127, 64), this.id);
    for (const ch of this.touched) {
      sendMidi(Uint8Array.of(0xD0 | ch, 0), this.id);
      sendMidi(Uint8Array.of(0xE0 | ch, 0, 64), this.id);
    }
    this.held.clear();
    this.touched.clear();
  }
}
function outsInfo() {
  return { outs: [...outs.keys()], virtual: vport.state === 'on' ? opts.virtualName : null, dry: opts.dry };
}
function broadcastOuts() {
  const msg = JSON.stringify({ t: 'outs', ...outsInfo() });
  for (const c of clients.values()) if (c.ws.readyState === 1) c.ws.send(msg);
}
function tokenOk(url) {
  const k = new URL(url, 'http://x').searchParams.get('k') || '';
  const a = Buffer.from(k), b = Buffer.from(config.token);
  return a.length === b.length && crypto.timingSafeEqual(a, b);
}
function onConnection(ws, req, secure) {
  const c = new Client(ws, req, secure);
  clients.set(c.id, c);
  log(`client ${c.id} connected from ${c.ip}${secure ? ' (secure)' : ''}: ${c.ua.replace(/^Mozilla\/5\.0 /, '').slice(0, 90)}`);
  if (clients.size > 1) log('more than one pad page is connected: they share channels 2 to 16 and can clash');
  ws.send(JSON.stringify({ t: 'hello', v: VERSION, id: c.id, ...outsInfo() }));
  ws.on('message', (data, isBinary) => {
    c.last = Date.now();
    if (isBinary) {
      const buf = Buffer.isBuffer(data) ? data : Buffer.concat(data);
      for (const m of splitMidi(buf)) { c.msgs++; c.feed(m); sendMidi(m, c.id); }
      return;
    }
    let j;
    try { j = JSON.parse(String(data)); } catch { return; }
    if (j.t === 'ping') { ws.send(JSON.stringify({ t: 'pong', id: j.id, ts: j.ts })); if (typeof j.rtt === 'number') c.rtt = j.rtt; }
    else if (j.t === 'panic') {
      c.releaseAll('panic');
      for (let ch = 0; ch < 16; ch++) { sendMidi(Uint8Array.of(0xB0 | ch, 123, 0), c.id); sendMidi(Uint8Array.of(0xB0 | ch, 120, 0), c.id); }
    } else if (j.t === 'log' && Array.isArray(j.rows)) writeLog(c, j);
  });
  ws.on('close', () => { c.releaseAll('page closed'); if (c.log) fs.closeSync(c.log.fd); clients.delete(c.id); log(`client ${c.id} left`); });
  ws.on('error', e => log(`client ${c.id}: ${e.message}`));
}
function writeLog(c, j) {
  if (!c.log) {
    fs.mkdirSync(LOGS, { recursive: true });
    const stamp = new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19);
    const file = path.join(LOGS, `pad-${stamp}-c${c.id}.jsonl`);
    c.log = { fd: fs.openSync(file, 'a'), file, rows: 0 };
    log(`client ${c.id}: recording to ${path.relative(HERE, file)}`);
  }
  for (const r of j.rows.slice(0, 5000)) { fs.writeSync(c.log.fd, JSON.stringify({ k: j.kind || 'row', ...r }) + '\n'); c.log.rows++; }
}
// The phone went quiet (locked, Safari in the background, Wi-Fi gone): let go of its notes after 2.5 s.
setInterval(() => {
  const now = Date.now();
  for (const c of clients.values()) {
    if (now - c.last > 2500 && c.held.size) c.releaseAll('no word from the phone for 2.5 s');
    if (now - c.last > 20000) { log(`client ${c.id}: silent for 20 s, closing`); c.ws.terminate(); }
  }
}, 500);

// --------------------------------------------------------------------------------------------- web servers ---
const PAD_HTML = path.join(HERE, 'pad', 'index.html');
const STATIC = { '/icon.png': ['pad/icon.png', 'image/png'], '/manifest.webmanifest': ['pad/manifest.webmanifest', 'application/manifest+json'] };
const isLocal = req => ['127.0.0.1', '::1', '::ffff:127.0.0.1'].includes(req.socket.remoteAddress);
const urls = () => ({
  setup: `http://${HOST}:${opts.httpPort}/setup#k=${config.token}`,
  pad: `https://${HOST}:${opts.httpsPort}/#k=${config.token}`,
  padPlain: `http://${HOST}:${opts.httpPort}/pad#k=${config.token}`,
});
function send(res, code, type, body, extra = {}) {
  res.writeHead(code, { 'Content-Type': type, 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff', ...extra });
  res.end(body);
}
function servePad(res) {
  fs.readFile(PAD_HTML, (err, data) => err ? send(res, 500, 'text/plain', 'pad/index.html is missing') : send(res, 200, 'text/html; charset=utf-8', data));
}
function serveStatic(req, res) {
  const s = STATIC[req.url.split('?')[0]];
  if (!s) return false;
  fs.readFile(path.join(HERE, s[0]), (err, data) => err ? send(res, 404, 'text/plain', 'not found') : send(res, 200, s[1], data));
  return true;
}
function status(local) {
  return {
    v: VERSION, host: HOST, lan: LAN.map(a => `${a.address} (${a.name})`), caSha256: TLS.caSha256,
    ports: portNames, outs: [...outs].map(([name, r]) => ({ name, sent: r.sent })), busy: [...busy.keys()],
    virtual: { name: opts.virtualName, state: vport.state, err: vport.err, sent: vport.sent }, dry: opts.dry,
    midiCount, clients: [...clients.values()].map(c => ({ id: c.id, ip: c.ip, ua: c.ua, rtt: c.rtt, secure: c.secure,
      msgs: c.msgs, held: c.held.size, since: c.since, log: c.log ? path.relative(HERE, c.log.file) : null })),
    log: logLines.slice(-30), ...(local ? { urls: urls() } : {}),
  };
}

const httpServer = http.createServer(async (req, res) => {
  const p = req.url.split('?')[0];
  if (serveStatic(req, res)) return;
  if (p === '/' && isLocal(req)) return send(res, 200, 'text/html; charset=utf-8', await statusPage());
  if (p === '/' || p === '/setup') return send(res, 200, 'text/html; charset=utf-8', setupPage());
  if (p === '/pad') return servePad(res);
  if (p === '/ca.mobileconfig') return send(res, 200, 'application/x-apple-aspen-config', mobileconfig(),
    { 'Content-Disposition': 'attachment; filename="iPhone-Pad.mobileconfig"' });
  if (p === '/ca.cer') return send(res, 200, 'application/x-x509-ca-cert', TLS.caDer, { 'Content-Disposition': 'attachment; filename="iPhone-Pad-CA.cer"' });
  if (p === '/api/status' && isLocal(req)) return send(res, 200, 'application/json', JSON.stringify(status(true)));
  send(res, 404, 'text/plain', 'not found');
});
const httpsServer = https.createServer({ key: TLS.key, cert: TLS.cert }, (req, res) => {
  const p = req.url.split('?')[0];
  if (serveStatic(req, res)) return;
  if (p === '/' || p === '/pad' || p === '/index.html') return servePad(res);
  if (p === '/ca.mobileconfig') return send(res, 200, 'application/x-apple-aspen-config', mobileconfig(),
    { 'Content-Disposition': 'attachment; filename="iPhone-Pad.mobileconfig"' });
  send(res, 404, 'text/plain', 'not found');
});
for (const [server, secure] of [[httpServer, false], [httpsServer, true]]) {
  const wss = new WebSocketServer({ noServer: true, maxPayload: 1 << 20 });
  server.on('upgrade', (req, socket, head) => {
    if (req.url.split('?')[0] !== '/ws' || !tokenOk(req.url)) {
      socket.write('HTTP/1.1 401 Unauthorized\r\nConnection: close\r\n\r\n');
      socket.destroy();
      return;
    }
    wss.handleUpgrade(req, socket, head, ws => onConnection(ws, req, secure));
  });
  server.on('error', e => die(e.code === 'EADDRINUSE'
    ? `port ${secure ? opts.httpsPort : opts.httpPort} is taken by another program: start with --${secure ? 'https' : 'http'}-port and another number`
    : e.message));
}

// ------------------------------------------------------------------------------------------------- pages ---
const esc = s => String(s).replace(/[&<>"]/g, ch => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[ch]));
const CSS = `body{font:16px/1.45 -apple-system,system-ui,Segoe UI,sans-serif;background:#0b0b10;color:#e8e8ef;margin:0;padding:18px;max-width:880px}
h1{font-size:22px;margin:0 0 4px}h2{font-size:17px;margin:22px 0 6px}a{color:#7fb2ff}.dim{color:#9a9aab}
.box{background:#16161f;border-radius:12px;padding:12px 14px;margin:10px 0}.row{display:flex;gap:18px;flex-wrap:wrap}
.qr{background:#fff;border-radius:10px;padding:8px;width:210px;height:210px}.qr svg{width:100%;height:100%}
.btn{display:inline-block;background:#2b5cff;color:#fff;text-decoration:none;padding:12px 16px;border-radius:10px;margin:6px 6px 6px 0;font-weight:600}
.btn.alt{background:#2a2a38}code{background:#22222e;padding:1px 5px;border-radius:5px}ol li{margin:4px 0}
.ok{color:#5be08a}.bad{color:#ff7b7b}pre{white-space:pre-wrap;font-size:12px;color:#b9b9c8;margin:0}`;

async function statusPage() {
  const u = urls();
  const qr = async text => QRCode.toString(text, { type: 'svg', margin: 1, errorCorrectionLevel: 'M' });
  return `<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>iPhone Pad bridge</title><style>${CSS}</style></head><body>
<h1>iPhone Pad bridge <span class="dim">${VERSION}</span></h1>
<div class="dim">Keep this window open while you play. The iPhone and this PC must be on the same home network.</div>
<div class="row">
 <div class="box"><b>1. First time on this iPhone</b><div class="dim">Point the Camera at it: sets up the secure page</div>
  <div class="qr">${await qr(u.setup)}</div><div class="dim" style="font-size:12px">${esc(u.setup.replace(/#.*/, ''))}</div></div>
 <div class="box"><b>2. Play</b><div class="dim">After that, this opens the pad straight away</div>
  <div class="qr">${await qr(u.pad)}</div><div class="dim" style="font-size:12px">${esc(u.pad.replace(/#.*/, ''))}</div></div>
</div>
<h2>MIDI</h2><div class="box" id="midi">…</div>
<h2>Phones</h2><div class="box" id="clients">…</div>
<h2>Log</h2><div class="box"><pre id="log"></pre></div>
<div class="dim" style="font-size:13px">Certificate authority SHA-256: <code>${esc(TLS.caSha256)}</code></div>
<script>
const $ = id => document.getElementById(id), e = s => String(s).replace(/[&<>"]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function tick() {
  try {
    const s = await (await fetch('/api/status')).json();
    const outs = s.outs.map(o => '<div class="ok">&#9679; ' + e(o.name) + ' <span class="dim">(' + o.sent + ' sent)</span></div>').join('');
    const v = s.virtual.state === 'on' ? '<div class="ok">&#9679; virtual port "' + e(s.virtual.name) + '" <span class="dim">(' + s.virtual.sent + ' sent): open it as a MIDI input in the VIBE Playground or a DAW</span></div>'
      : '<div class="' + (s.virtual.state === 'off' ? 'dim' : 'bad') + '">&#9675; virtual port: ' + e(s.virtual.state) + ' ' + e(s.virtual.err || '') + '</div>';
    const busy = s.busy.map(n => '<div class="bad">&#9675; ' + e(n) + ' is busy (another app has it open)</div>').join('');
    $('midi').innerHTML = (s.dry ? '<div class="bad">dry run: no MIDI</div>' : '') + outs + busy + v +
      (s.outs.length ? '' : '<div class="dim">No FM-1 on USB right now. Plug it in and it is picked up within 3 seconds.</div>') +
      '<div class="dim" style="margin-top:6px;font-size:13px">All ports: ' + e(s.ports.join(', ') || 'none') + '</div>';
    $('clients').innerHTML = s.clients.length ? s.clients.map(c => '<div>&#9679; ' + e(c.ip) + (c.secure ? ' (secure, motion on)' : ' (plain page: touch only)') +
      ' · ' + (c.rtt == null ? '…' : c.rtt.toFixed(0) + ' ms round trip') + ' · ' + c.msgs + ' MIDI messages · ' + c.held + ' held' +
      (c.log ? ' · recording to ' + e(c.log) : '') + '</div>').join('') : '<div class="dim">No phone connected yet.</div>';
    $('log').textContent = s.log.join('\\n');
  } catch (err) { $('midi').textContent = 'The bridge stopped. Start it again with "Start iPhone Pad".'; }
}
tick(); setInterval(tick, 1500);
</script></body></html>`;
}

function setupPage() {
  return `<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>iPhone Pad setup</title><style>${CSS}</style></head><body>
<h1>iPhone Pad</h1>
<div class="dim">Two ways in. The plain page works right now, with touch only. The secure page adds the motion sensors
(tilt pressure on the stand, strike from the bump) and keeps the screen awake; it needs this PC's certificate once.</div>
<div class="box"><b>Play now (touch only)</b><br><a class="btn alt" id="plain" href="/pad">Open the plain pad</a></div>
<div class="box"><b>Secure page, one-time setup</b>
<ol>
<li><a class="btn" href="/ca.mobileconfig">Download the certificate profile</a><br><span class="dim">Safari asks to allow the download: tap Allow, then Close.</span></li>
<li>Open <b>Settings</b>: tap <b>Profile Downloaded</b> near the top, then <b>Install</b> (your passcode), <b>Install</b>, <b>Done</b>.</li>
<li>Settings, <b>General</b>, <b>About</b>, <b>Certificate Trust Settings</b> (at the very bottom): turn on <b>iPhone Pad local CA</b>.</li>
<li><a class="btn" id="secure" href="#">Open the secure pad</a><br><span class="dim">Then Share, <b>Add to Home Screen</b> for a full-screen pad with no address bar.</span></li>
</ol>
<div class="dim">The profile only vouches for this PC on your home network. Remove it any time: Settings, General, VPN and Device Management.</div></div>
<script>
const k = (location.hash.match(/k=([0-9a-f]+)/) || [])[1] || '';
if (k) localStorage.setItem('iphonepad.token', k);
const tok = k || localStorage.getItem('iphonepad.token') || '';
document.getElementById('plain').href = '/pad#k=' + tok;
document.getElementById('secure').href = 'https://' + location.hostname + ':${opts.httpsPort}/#k=' + tok;
if (!tok) document.body.insertAdjacentHTML('afterbegin', '<div class="box bad">Scan the QR code on the PC screen to get here: this page needs the key it carries.</div>');
</script></body></html>`;
}

// --------------------------------------------------------------------------------------------- start, stop ---
let shuttingDown = false;
function shutdown() {
  if (shuttingDown) return;
  shuttingDown = true;
  for (const c of clients.values()) { c.releaseAll('bridge stopping'); try { c.ws.close(); } catch { /* */ } }
  for (const [, r] of outs) { try { r.o.closePort(); } catch { /* */ } }
  if (vport.retry) clearTimeout(vport.retry);
  if (vport.proc) { try { vport.proc.stdin.end(); } catch { /* */ } setTimeout(() => { try { vport.proc && vport.proc.kill(); } catch { /* */ } }, 300); }
  if (dumpFd !== null) fs.closeSync(dumpFd);
  setTimeout(() => process.exit(0), 400);
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
process.on('SIGBREAK', shutdown);

startVport();
scanPorts();
setInterval(scanPorts, 3000);
httpServer.listen(opts.httpPort, opts.bind, () => {
  httpsServer.listen(opts.httpsPort, opts.bind, () => {
    log(`iPhone Pad bridge ${VERSION}${opts.dry ? ' (dry run, no MIDI)' : ''}`);
    log(`status page: http://localhost:${opts.httpPort}/   phone: http://${HOST}:${opts.httpPort}/setup (scan the QR code on the status page)`);
    if (LAN.length > 1) log(`this PC's addresses: ${LAN.map(a => `${a.address} (${a.name})`).join(', ')}`);
    if (opts.open && process.platform === 'win32') spawn('cmd', ['/c', 'start', '', `http://localhost:${opts.httpPort}/`], { detached: true, stdio: 'ignore' }).unref();
  });
});
