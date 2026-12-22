// 1.9: one touch is as loud on every sound, and what dies away (a pluck, a kit) sits 1.5 LU over what is held. The touch: one note in each of three octaves
// (C3, C4, C5), struck at 100 of 127, pressed to 0.72, held a second and let go; a kit: its first eight drums, one after
// another. The measure: the loudest 400 ms, K-weighted (ITU-R BS.1770-4), the three notes' mean. The FM-1 edition's bench
// measures its own table the same way (fm1/test/levels.py).
import fs from 'fs';
const src = fs.readFileSync(new URL('../fm1/app/fpm_engine.c', import.meta.url), 'utf8');
const NAMES = [...src.slice(src.indexOf('SOUNDS[FP_SOUNDS] = {'), src.indexOf('#ifndef FP_HOST', src.indexOf('SOUNDS[FP_SOUNDS] = {'))).matchAll(/^ {2}\{ "([^"]+)", +K_(\w+)/gm)].map((m) => ({ name: m[1], kit: m[2] === 'DRUM', over: m[2] === 'DRUM' || ['GLASS KEYS', 'NYLON', 'MALLETS', 'RUBBER BASS'].includes(m[1]) ? 1.5 : 0 }));
export const TARGET = -16.8, WITHIN = 0.35;                         // LUFS, LU
const plan = [];
{ let t = 0.5;
  NAMES.forEach((s, i) => { const w = [], t0 = t;
    if (s.kit) { w.push([t, t + 4.0]); t += 4.2; } else for (let k = 0; k < 3; k++) { w.push([t, t + 2.2]); t += 2.3; }
    plan.push({ ...s, i, t0, w }); t += 0.8; }); }
export const seconds = Math.ceil(plan[plan.length - 1].w.at(-1)[1] + 0.5);
export default (S) => {
  for (const p of plan) {
    S.param(p.t0 - 0.3, 'p1_sound', p.i);
    if (p.kit) for (let d = 0; d < 8; d++) S.touch(p.t0 + 0.05 + d * 0.4, 1 + d, 36 + d, 0.25, { vel: 100 / 127, press: 0 });
    else p.w.forEach(([a], k) => S.touch(a + 0.05, 1 + k, 48 + 12 * k, 1.0, { vel: 100 / 127, press: 0.72 }));
  }
};
// BS.1770-4's two filters, from their analogue prototypes (so that any rate will do)
const biquad = (x, sr, f0, q, gain, shelf) => {
  const K = Math.tan(Math.PI * f0 / sr), V = 10 ** (gain / 20), Vb = V ** 0.4996667741545416, a0 = 1 + K / q + K * K;
  const b = shelf ? [(V + Vb * K / q + K * K) / a0, 2 * (K * K - V) / a0, (V - Vb * K / q + K * K) / a0] : [1 / a0, -2 / a0, 1 / a0], a = [2 * (K * K - 1) / a0, (1 - K / q + K * K) / a0];
  const y = new Float64Array(x.length); let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let i = 0; i < x.length; i++) { const v = b[0] * x[i] + b[1] * x1 + b[2] * x2 - a[0] * y1 - a[1] * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; }
  return y;
};
const kw = (x, sr) => biquad(biquad(x, sr, 1681.974450955533, 0.7071752369554196, 3.999843853973347, true), sr, 38.13547087602444, 0.5003270373238773, 0, false);
export const measure = ({ L, R, sr }) => plan.map((p) => {
  let sum = 0;
  for (const [a, b] of p.w) {
    const c = [L, R].map((x) => kw(x.subarray(Math.floor(a * sr), Math.floor(b * sr)), sr)), n = Math.floor(0.4 * sr), h = Math.floor(0.1 * sr);
    let best = 0;
    for (let i = 0; i + n <= c[0].length; i += h) { let q = 0; for (const y of c) for (let j = i; j < i + n; j++) q += y[j] * y[j]; best = Math.max(best, q / n); }
    sum += -0.691 + 10 * Math.log10(best + 1e-12);
  }
  return { name: p.name, kit: p.kit, lufs: sum / p.w.length, off: sum / p.w.length - TARGET - p.over };
});
export function check(o) {
  const m = measure(o), worst = [...m].sort((a, b) => Math.abs(b.off) - Math.abs(a.off));
  return { thirty_sounds: m.length === 30, every_sound_as_loud: Math.abs(worst[0].off) <= WITHIN,
    off: (process.env.LEVELS ? m : worst.slice(0, 3)).map((x) => `${x.name} ${x.off >= 0 ? '+' : ''}${x.off.toFixed(2)}`).join(', ') };
}
