// 1.7: CLK IN from a hand's taps (quarter notes) at 100 BPM. REC in the middle of bar 1 and a little before bar 3:
// a loop of two bars of 100, on the taps. STOP while the taps go on, PLAY half a beat after beat 21: the loop lands
// where the clock's bars are (its hit of loop beat 6 on beat 22). From 20 s the taps come at 80 BPM, 20 % slower: too
// far, the loop keeps its own tempo (passes of exactly 4.8 s) and the header says both. From 32 s they are at 100
// again, but 0.2 s off the old beats: the loop is taken where it plays and moved onto the nearest tap, 3 % at most,
// with nothing cut, and plays on the taps from then on.
export const seconds = 54;
const T0 = 1.0, Q = 0.6, Q2 = 0.75, TA = 20.0, TB = 32.0, OFF = 0.2;
const taps = [];
{ let t = T0; while (t < TA) { taps.push(t); t += Q; } t = taps[taps.length - 1] + Q2; while (t < TB) { taps.push(t); t += Q2; }
  t = T0 + Q * Math.ceil((TB - T0) / Q) + OFF; while (t < 52) { taps.push(t); t += Q; } }
const at = (beat) => T0 + beat * Q;                  // the first 100 BPM run's beats
const at3 = (beat) => T0 + beat * Q + OFF;           // the third run's (0.2 s later)
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'p1_sound', 27);
  taps.forEach((t, i) => S.ev(t - 1e-6, 7, 0, 1, i ? t - taps[i - 1] : 0));   // (a hair early: in the block that starts on it)
  S.button(at(1.3), VB.REC);
  for (const b of [2, 3, 5, 6]) S.key(at(b), 0, 0.08, 0.9);
  S.button(at(7.6), VB.REC);
  S.button(at(17.3), VB.STOP);
  S.button(at(21.5), VB.PLAY);
  S.shot(5.0, 'tap_loop'); S.shot(26.0, 'tap_far'); S.stageShot(26.0, 'tap_far_stage'); S.shot(TB + 2.0, 'tap_back');
};
const onset = (L, R, sr, a, b) => { for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) if (Math.abs(L[i]) + Math.abs(R[i]) > 0.4) return i / sr; return null; };
export function check({ L, R, sr }) {
  const ms = (x) => x === null ? null : +(x * 1000).toFixed(1);
  const first = {}; for (const b of [2, 3, 5, 6]) first[b] = onset(L, R, sr, at(b) - 0.05, at(b) + 0.2);
  const near = (t) => onset(L, R, sr, t - 0.06, t + 0.2);
  const e1 = [2, 3, 5, 6].map((b) => { const o = near(at(b + 8)); return o === null ? 9 : (o - first[b]) - 8 * Q; });
  const quiet = (() => { let q = 0; for (let i = Math.floor((at(17.3) + 0.8) * sr); i < Math.floor(at(21.5) * sr); i++) q = Math.max(q, Math.abs(L[i])); return q; })();
  // PLAY at beat 21.5: loop beat 6 on beat 22, then 26 (2), 27 (3), 29 (5)
  const land = [[6, 22], [2, 26], [3, 27], [5, 29]].map(([b, c]) => { const o = near(at(c)); return o === null ? 9 : (o - first[b]) - (at(c) - at(b)); });
  // too far (80 BPM): passes of the loop's own 4.8 s
  const far = []; { let o = near(at(34)); for (let k = 0; k < 2 && o !== null; k++) { const n = onset(L, R, sr, o + 4.8 - 0.06, o + 4.8 + 0.2); far.push(n === null ? 9 : n - o - 4.8); o = n; } }
  // back at 100, 0.2 s later: by 44 s the loop's hits are on the new taps
  const back = []; for (let c = Math.ceil((44 - T0 - OFF) / Q); at3(c) < 50.5; c++) { const o = near(at3(c)); if (o === null) continue; const b = [2, 3, 5, 6].find((x) => Math.abs(o - first[x] - (at3(c) - at(x)) + 0.0) < 0.3 && (c - x) % 8 === 0) ?? null; if (b !== null) back.push((o - first[b]) - (at3(c) - at(b))); }
  const mx = (a) => a.length ? Math.max(...a.map(Math.abs)) : 9;
  return { taps_two_bars_of_100: mx(e1) < 0.0025, stop_stops: quiet < 0.01, play_lands_on_the_clocks_bars: mx(land) < 0.003,
    too_far_keeps_its_tempo: far.length === 2 && mx(far) < 0.0015, back_on_the_new_taps: back.length >= 4 && mx(back) < 0.003,
    e1_ms: e1.map(ms).join(' '), land_ms: land.map(ms).join(' '), far_ms: far.map(ms).join(' '), back_ms: back.map(ms).join(' ') };
}
