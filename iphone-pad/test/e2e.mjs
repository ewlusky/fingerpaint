// End-to-end check of the bridge and the pad page in headless Chromium (Playwright). Starts the bridge with --dry
// --dump, plays touches and fake motion into the page, and checks the MIDI that comes out.
//   node test/e2e.mjs            (needs Playwright with Chromium; not needed to play)
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { fileURLToPath } from 'node:url';
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
let chromium;
try { ({ chromium } = require('playwright')); } catch { ({ chromium } = await import('playwright')); }

const HERE = path.dirname(fileURLToPath(import.meta.url)), ROOT = path.join(HERE, '..');
const HTTP = 18080, HTTPS = 18443, DUMP = path.join(os.tmpdir(), `pad-dump-${process.pid}.jsonl`);
let fails = 0, passes = 0;
const ok = (cond, what) => { if (cond) { passes++; console.log(`  ok   ${what}`); } else { fails++; console.log(`  FAIL ${what}`); } };
const sleep = ms => new Promise(r => setTimeout(r, ms));
const hex = m => m.map(b => b.toString(16).padStart(2, '0')).join(' ');

const bridge = spawn(process.execPath, [path.join(ROOT, 'bridge.mjs'), '--dry', '--quiet', '--bind', '127.0.0.1', '--http-port', HTTP, '--https-port', HTTPS, '--dump', DUMP], { stdio: ['ignore', 'pipe', 'pipe'] });
let blog = '';
bridge.stdout.on('data', d => { blog += d; });
bridge.stderr.on('data', d => { blog += d; });
for (let i = 0; i < 100 && !blog.includes('status page'); i++) await sleep(100);
const dump = () => fs.existsSync(DUMP) ? fs.readFileSync(DUMP, 'utf8').trim().split('\n').filter(Boolean).map(l => JSON.parse(l)) : [];
let mark = 0;
const since = () => { const d = dump(); const out = d.slice(mark); mark = d.length; return out.map(x => x.m); };

try {
  console.log('bridge');
  const st = await (await fetch(`http://127.0.0.1:${HTTP}/api/status`)).json();
  const tok = st.urls.pad.match(/k=([0-9a-f]+)/)[1];
  ok(/^[0-9a-f]{24}$/.test(tok), 'status page gives the key to this PC');
  const mc = await (await fetch(`http://127.0.0.1:${HTTP}/ca.mobileconfig`)).text();
  ok(mc.includes('com.apple.security.root') && mc.includes('<data>'), 'certificate profile served');
  const ws401 = await new Promise(res => { import('ws').then(({ WebSocket }) => { const w = new WebSocket(`ws://127.0.0.1:${HTTP}/ws?k=wrong`); w.on('error', () => res(true)); w.on('open', () => { w.close(); res(false); }); }); });
  ok(ws401, 'a wrong key is refused');

  const browser = await chromium.launch();
  const ctx = await browser.newContext({ viewport: { width: 440, height: 860 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true, ignoreHTTPSErrors: true });
  const page = await ctx.newPage();
  const errors = [];
  page.on('pageerror', e => errors.push(String(e)));
  page.on('console', m => { if (m.type() === 'error') errors.push(m.text()); });
  await page.goto(`https://127.0.0.1:${HTTPS}/#k=${tok}`);
  await page.waitForFunction(() => window.iphonePad && window.iphonePad.net.ok, null, { timeout: 8000 });
  await sleep(300);
  console.log('setup');
  let m = since();
  ok(hex(m[0]) === 'b0 65 00' && hex(m[1]) === 'b0 64 06' && hex(m[2]) === 'b0 06 0f', 'MPE lower zone: RPN 6 = 15 on channel 1');
  ok(m.filter(x => (x[0] & 0xF0) === 0xB0 && x[1] === 6 && x[2] === 48).length === 15, 'bend range 48 on channels 2 to 16');
  const G = await page.evaluate(() => { const g = window.iphonePad.G; return { x: g.x, y: g.y, w: g.w, h: g.h, cell: g.cell }; });
  const cellXY = (c, r) => ({ x: G.x + (c + 0.5) * G.cell, y: G.y + G.h - (r + 0.5) * G.cell });
  const cdp = await ctx.newCDPSession(page);
  const touch = (type, pts) => cdp.send('Input.dispatchTouchEvent', { type, touchPoints: pts.map(p => ({ x: p.x, y: p.y, radiusX: p.r || 10, radiusY: p.r || 10, force: 0, id: p.id })) });

  console.log('one finger, touch size');
  let p = cellXY(2, 0);
  await touch('touchStart', [{ ...p, id: 1, r: 10 }]);
  await sleep(60);
  m = since();
  const on = m.findIndex(x => (x[0] & 0xF0) === 0x90);
  ok(on >= 3 && hex(m[on - 3]) === 'e1 00 40' && m[on - 2][0] === 0xB1 && m[on - 2][1] === 74 && m[on - 1][0] === 0xD1, 'bend, CC74 and pressure come before the note');
  ok(m[on] && m[on][0] === 0x91 && m[on][1] === 50 && m[on][2] > 1, `note on: channel 2, note 50 (C3+2), velocity ${m[on] && m[on][2]}`);
  ok(m[on - 2][2] === 13, `slide on the bottom row: CC74 ${m[on - 2][2]} (whole pad: bottom 0, top 127)`);
  for (let i = 1; i <= 6; i++) { await touch('touchMove', [{ x: p.x + i * G.cell * 0.15, y: p.y - i * G.cell * 0.15, id: 1, r: 10 + i }]); await sleep(25); }
  await sleep(200);
  m = since();
  const bends = m.filter(x => x[0] === 0xE1).map(x => x[1] | (x[2] << 7));
  ok(bends.length > 0 && Math.max(...bends) > 8192 + 120, `glide: bend rises to ${Math.max(...bends)} (0.9 pad right: about +0.89 semitone)`);
  const ccs = m.filter(x => x[0] === 0xB1 && x[1] === 74).map(x => x[2]);
  ok(ccs.length > 0 && Math.max(...ccs) > 20, `slide rises to ${Math.max(...ccs)}`);
  const prs = m.filter(x => x[0] === 0xD1).map(x => x[1]);
  ok(prs.length > 0 && Math.max(...prs) > 100, `pressure from finger size rises to ${Math.max(...prs)}`);
  await touch('touchEnd', []);
  await sleep(60);
  m = since();
  ok(m.length >= 2 && hex(m[m.length - 2]) === 'd1 00' && m[m.length - 1][0] === 0x81 && m[m.length - 1][1] === 50, 'lift: pressure 0, then note off');

  console.log('two fingers');
  const a = cellXY(0, 0), b = cellXY(4, 4);
  await touch('touchStart', [{ ...a, id: 2 }]);
  await sleep(30);
  await touch('touchStart', [{ ...a, id: 2 }, { ...b, id: 3 }]);
  await sleep(60);
  m = since();
  const ons = m.filter(x => (x[0] & 0xF0) === 0x90);
  ok(ons.length === 2 && (ons[0][0] & 15) !== (ons[1][0] & 15), `each finger its own channel (${ons.map(x => (x[0] & 15) + 1).join(' and ')})`);
  ok(ons[1] && ons[1][1] === 48 + 4 + 20, `top right pad is note ${ons[1] && ons[1][1]} (C3 + 4 + 4 rows of 5)`);
  console.log('page goes away with fingers down');
  await page.close();
  await sleep(400);
  m = since();
  ok(m.filter(x => (x[0] & 0xF0) === 0x80).length === 2, 'the bridge lets go of both held notes');

  console.log('motion: strike and tilt');
  await ctx.grantPermissions(['accelerometer', 'gyroscope', 'magnetometer']);
  const page2 = await ctx.newPage();
  page2.on('pageerror', e => errors.push(String(e)));
  await page2.goto(`https://127.0.0.1:${HTTPS}/#k=${tok}`);
  await page2.waitForFunction(() => window.iphonePad && window.iphonePad.net.ok, null, { timeout: 8000 });
  await page2.waitForSelector('#motionBtn:not([hidden])');
  await page2.tap('#motionBtn');           // as on the iPhone: motion is asked for from a tap
  await sleep(300);
  ok(await page2.evaluate(() => DeviceMotionEvent.requestPermission ? DeviceMotionEvent.requestPermission() : 'granted') === 'granted', 'motion permission granted after the tap');
  await page2.evaluate(() => {             // a quiet phone on a foam stand, 60 samples a second, until told otherwise
    window.fake = { beta: 2, rate: 0.2, az: 0.01 };
    setInterval(() => {
      const f = window.fake;
      dispatchEvent(new DeviceOrientationEvent('deviceorientation', { alpha: 0, beta: f.beta, gamma: 0 }));
      dispatchEvent(new DeviceMotionEvent('devicemotion', { acceleration: { x: 0, y: 0, z: f.az }, rotationRate: { alpha: 0, beta: f.rate, gamma: 0 }, interval: 16 }));
    }, 16);
  });
  await sleep(800);
  const cdp2 = await ctx.newCDPSession(page2);
  const touch2 = (type, pts) => cdp2.send('Input.dispatchTouchEvent', { type, touchPoints: pts.map(q => ({ x: q.x, y: q.y, radiusX: 12, radiusY: 12, force: 0, id: q.id })) });
  ok(await page2.evaluate(() => window.iphonePad.M.on && window.iphonePad.M.orient), 'motion events arrive');
  since();
  p = cellXY(2, 0);
  const tap = async (swingDeg, rateDeg) => {
    await page2.evaluate(([s, r]) => {   // the tap kicks the stand: a decaying 11 Hz swing
      const t0 = performance.now();
      const id = setInterval(() => {
        const t = (performance.now() - t0) / 1000, w = 2 * Math.PI * 11, e = Math.exp(-6 * t);
        window.fake.beta = 2 + s * Math.sin(w * t) * e; window.fake.rate = r * Math.cos(w * t) * e;
        if (t > 0.5) { clearInterval(id); window.fake.beta = 2; window.fake.rate = 0.2; }
      }, 4);
    }, [swingDeg, rateDeg]);
    await touch2('touchStart', [{ ...p, id: 9 }]);
    await sleep(120);
    await touch2('touchEnd', []);
    await sleep(700);
    const mm = since();
    const n = mm.find(x => (x[0] & 0xF0) === 0x90);
    return n ? n[2] : -1;
  };
  const vSoft = await tap(0.05, 3), vHard = await tap(1.2, 80);
  ok(vSoft > 0 && vHard > vSoft + 30, `strike from the swing: soft tap velocity ${vSoft}, hard tap ${vHard}`);
  await touch2('touchStart', [{ ...p, id: 10 }]);
  await sleep(100);
  since();
  for (let i = 1; i <= 10; i++) { await page2.evaluate(d => { window.fake.beta = 2 + d; }, i * 0.5); await sleep(40); }
  await sleep(200);
  m = since();
  const tilt = m.filter(x => (x[0] & 0xF0) === 0xD0).map(x => x[1]);
  ok(tilt.length > 3 && Math.max(...tilt) > 90, `pressure from the tilt: rises to ${Math.max(...tilt)} as the phone tips 5° (a full press at the bottom row is about 4.7° by default)`);
  await touch2('touchEnd', []);
  await sleep(100);
  ok(errors.length === 0, `no page errors${errors.length ? ': ' + errors.join(' | ') : ''}`);
  await page2.screenshot({ path: path.join(os.tmpdir(), 'pad-e2e.png') });

  console.log('plain page (no certificate)');
  const page3 = await ctx.newPage();
  await page3.goto(`http://127.0.0.1:${HTTP}/pad#k=${tok}`);
  await page3.waitForFunction(() => window.iphonePad && window.iphonePad.net.ok, null, { timeout: 8000 });
  ok(true, 'plain page connects over ws://');
  await browser.close();
} catch (e) {
  fails++; console.log('  FAIL', e.stack || e);
} finally {
  bridge.kill('SIGTERM');
  await sleep(500);
  try { fs.unlinkSync(DUMP); } catch { /* */ }
}
console.log(`\n${passes} passed, ${fails} failed`);
if (fails) { console.log('--- bridge log ---\n' + blog); process.exit(1); }
