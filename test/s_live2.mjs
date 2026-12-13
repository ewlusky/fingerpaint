// LIVE (1.7.2): a singer's take. IN 1 is a made-up singer on C4 whose vibrato blooms after the note starts (from 0.3 s,
// to half a semitone either way at 0.7 s, 5.3 a second), the way a singer holds a note. Checked:
//  - its root is the note it sings round, not where the vibrato happened to be in the middle window (1.7.0's median
//    of 8 windows put this singer 0.39 sharp, so every key played the take flat);
//  - C4 then plays at 261.6 Hz on average;
//  - a held note of the take is about as loud as a built-in lead (SYNC HERO, the same note, the same part): 1.7.0
//    peak-normalised the take, and a sung note played 6 LU over the leads;
//  - after a restart the take comes back from the store at the same level and pitch.
import { rms } from './an.mjs';
export const seconds = 14;
const NOTE = [0.6, 2.05], F0 = 261.63;
let ph = 0, nz = 777;
const noise = () => { nz = (nz * 1103515245 + 12345) >>> 0; return (nz / 4294967296) * 2 - 1; };
function voice(t, sr) {
  const tn = t - NOTE[0], depth = 0.5 * Math.min(1, Math.max(0, (tn - 0.3) / 0.4)) ** 1.5;
  const f = F0 * 2 ** (depth * Math.sin(2 * Math.PI * 5.3 * tn) / 12);
  ph += f / sr; if (ph > 1) ph -= 1;
  let y = 0; for (let k = 1; k <= 10; k++) y += Math.sin(2 * Math.PI * k * ph) * (k === 1 ? 0.8 : k === 2 ? 1 : k === 3 ? 0.7 : 0.3 / k);
  return y;
}
export function input(t, n, sr) {
  const x = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    const tt = t + i / sr, e = tt < NOTE[0] || tt > NOTE[1] ? 0 : Math.min(1, (tt - NOTE[0]) / 0.06, (NOTE[1] - tt) / 0.12);
    x[i] = 0.0003 * noise() + (e > 0 ? 0.2 * e * voice(tt, sr) : 0);
  }
  return x;
}
const at = {};
export default (S) => {
  const VB = S.VB;
  S.button(0.2, VB.K2); S.button(0.3, VB.K2); S.button(0.4, VB.K2);   // SOUND, PACKS, LIVE
  S.button(0.5, VB.ENTER);                               // listen (part 1)
  S.at(4.6, () => { at.p1 = S.value('p1_sound'); at.report = S.packReport(); });
  S.touch(5.0, 1, 60, 1.6, { press: 0.5, vel: 0.85 });  // C4 from the take
  S.param(7.0, 'p1_sound', 16);                          // SYNC HERO, the same part and note
  S.touch(7.5, 1, 60, 1.6, { press: 0.5, vel: 0.85 });
  S.param(9.6, 'p1_sound', 30);                          // the take again
  S.at(9.7, () => { at.p1_back = S.value('p1_sound'); });
  S.ev(9.8, 18, 0, 0);                                   // the host keeps the state (VIBE_EV_SAVE)
  S.restart(9.9);                                        // a power-off: the take comes back from the store
  S.param(10.2, 'mix_select', 1);
  S.at(10.3, () => { at.p1r = S.value('p1_sound'); });
  S.touch(10.6, 1, 60, 1.6, { press: 0.5, vel: 0.85 });
};

// BS.1770's K-weighting at any rate (libebur128's formulas), then the level of [t0, t1) in LUFS
function kLufs(L, R, sr, t0, t1) {
  const biq = (b, a, x) => { const y = new Float64Array(x.length); let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (let i = 0; i < x.length; i++) { const v = b[0] * x[i] + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; } return y; };
  let K = Math.tan(Math.PI * 1681.974450955533 / sr), Q = 0.7071752369554196;
  const Vh = 10 ** (3.999843853973347 / 20), Vb = Vh ** 0.4996667741545416, a0 = 1 + K / Q + K * K;
  const s1 = [[(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0], [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]];
  K = Math.tan(Math.PI * 38.13547087602444 / sr); Q = 0.5003270373238773;
  const s2 = [[1, -2, 1], [1, 2 * (K * K - 1) / (1 + K / Q + K * K), (1 - K / Q + K * K) / (1 + K / Q + K * K)]];
  const a = Math.floor(t0 * sr) - Math.floor(0.5 * sr), b = Math.floor(t1 * sr), skip = Math.floor(0.5 * sr);   // (half a second to settle)
  let q = 0;
  for (const C of [L, R]) { const y = biq(s2[0], s2[1], biq(s1[0], s1[1], C.subarray(a, b))); for (let i = skip; i < y.length; i++) q += y[i] * y[i]; }
  return -0.691 + 10 * Math.log10(q / (b - a - skip) + 1e-12);
}
function meanHz(L, R, sr, t0, t1) {                      // the normalised difference's first clear dip over the whole span
  const a = Math.floor(t0 * sr), n = Math.floor((t1 - t0) * sr), x = new Float32Array(n);
  for (let i = 0; i < n; i++) x[i] = L[a + i] + R[a + i];
  const lo = Math.floor(sr / 1000), hi = Math.ceil(sr / 60), W = n - hi - 1, d = new Float32Array(hi + 2);
  let run = 0;
  for (let tau = 1; tau <= hi + 1; tau++) { let s = 0; for (let i = 0; i < W; i++) { const v = x[i] - x[i + tau]; s += v * v; } run += s; d[tau] = run > 0 ? s * tau / run : 1; }
  let best = -1;
  for (let tau = lo; tau <= hi; tau++) if (d[tau] < 0.3 && d[tau] <= d[tau - 1] && d[tau] <= d[tau + 1]) { best = tau; break; }
  if (best < 0) return 0;
  const y0 = d[best - 1], y1 = d[best], y2 = d[best + 1], den = y0 - 2 * y1 + y2;
  return sr / (best + (den ? 0.5 * (y0 - y2) / den : 0));
}
const semis = (f, want) => 12 * Math.log2(f / want);
export function check({ L, R, sr }) {
  const line = (at.report || '').split('\n').find((l) => l.startsWith('live 0')) || '';
  const root = +(line.match(/root (\d+)/) || [0, 0])[1] / 100;
  const f1 = meanHz(L, R, sr, 5.3, 6.4), fR = meanHz(L, R, sr, 10.9, 12.0);
  const take = kLufs(L, R, sr, 5.3, 6.5), hero = kLufs(L, R, sr, 7.8, 9.0), back = kLufs(L, R, sr, 10.9, 12.1);
  return {
    take_into_part1: at.p1 === 30, live_line: line,
    root: root, root_is_the_note_sung_round: Math.abs(root - 60) <= 0.05,
    c4_hz: +f1.toFixed(2), c4_in_tune: Math.abs(semis(f1, F0)) <= 0.1,
    take_lufs: +take.toFixed(1), sync_hero_lufs: +hero.toFixed(1), take_as_loud_as_a_lead: Math.abs(take - hero) <= 2.0,
    back_to_the_take: at.p1_back === 30, after_restart_the_take: at.p1r === 30,
    after_restart_lufs: +back.toFixed(1), after_restart_same_level: Math.abs(back - take) <= 0.5,
    after_restart_hz: +fR.toFixed(2), after_restart_in_tune: Math.abs(semis(fR, F0)) <= 0.1,
    held_rms: +rms(L, R, sr, 5.3, 6.4).toFixed(4),
  };
}
