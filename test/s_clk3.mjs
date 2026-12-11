// 1.7: CLK IN from a clock that jitters: sixteenths at 112 BPM, each pulse up to 4 ms early or late (as a pulse may come
// through a USB MIDI clock or a slow audio interface), and at 20 s one pulse lost. The tempo is the straight line
// through the last pulses and the loop is held on them over half a second, so the jitter is smoothed away: its hits
// stay within 2 ms (RMS) of where they were played, none more than 4 ms off, less than the pulses jitter. The lost
// pulse moves nothing (the loop is held again on the pulse nearest where it plays).
export const seconds = 40;
const T0 = 1.0, P = 60 / 112 / 4, J = 0.004, TLOST = 20.0;
let seed = 12345; const rnd = () => { seed = (seed * 1103515245 + 12345) >>> 0; return seed / 4294967296; };
const grid = [], pulses = [];
{ let t = T0; while (t < 39) { grid.push(t); t += P; } }
for (const t of grid) if (!(t > TLOST && t < TLOST + P)) pulses.push(t + (rnd() * 2 - 1) * J);
const at = (beat) => T0 + beat * 4 * P;              // the clock's own beats (no jitter)
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'p1_sound', 27);
  pulses.forEach((t, i) => S.ev(t, 7, 0, 1, i ? t - pulses[i - 1] : 0));
  S.button(at(1.3), VB.REC);
  for (const b of [2, 3, 5, 6]) S.key(at(b), 0, 0.08, 0.9);
  S.button(at(7.6), VB.REC);
};
const onset = (L, R, sr, a, b) => { for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) if (Math.abs(L[i]) + Math.abs(R[i]) > 0.4) return i / sr; return null; };
export function check({ L, R, sr }) {
  const ms = (x) => +(x * 1000).toFixed(1);
  const first = {}; for (const b of [2, 3, 5, 6]) first[b] = onset(L, R, sr, at(b) - 0.05, at(b) + 0.2);   // as played (the keys land on a block)
  const errs = [];
  for (let k = 1; at(8 * k + 6) < 38; k++) for (const b of [2, 3, 5, 6]) { const c = 8 * k + b, o = onset(L, R, sr, at(c) - 0.03, at(c) + 0.2); errs.push(o === null || first[b] === null ? 9 : (o - first[b]) - (at(c) - at(b))); }
  const rms = Math.sqrt(errs.reduce((a, x) => a + x * x, 0) / errs.length), mx = Math.max(...errs.map(Math.abs));
  return { held_through_the_jitter: rms < 0.002 && mx < 0.004, passes: errs.length, rms_ms: ms(rms), max_ms: ms(mx), errs_ms: errs.map(ms).join(' ') };
}
