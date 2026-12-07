// a DAW leads at 97 BPM (the plugin): REC pressed in the middle of bar 1 starts the loop on that bar; REC near the end
// of bar 2 makes it exactly 2 bars of the host's tempo; the DAW stops (the loop stops) and starts again from beat 2.5
// (the loop lands where the song is: its hit on beat 3 sounds half a beat later).
export const seconds = 26;
const BPM = 97, Q = 60 / BPM, T0 = 1.0;             // the host plays from T0 at beat 0; stops at beat 20; again from beat 2.5 at 18.0 s
const T1 = 18.0, B1 = 2.5;
const beatAt = (t) => t < T0 ? null : t < T0 + 20 * Q ? (t - T0) / Q : t < T1 ? 20 : B1 + (t - T1) / Q;
export function host(t) {
  const b = beatAt(t);
  if (b === null) return { playing: 0, bpm: BPM, beat: 0, bar_start: 0 };
  const playing = !(t >= T0 + 20 * Q && t < T1);
  return { playing: playing ? 1 : 0, bpm: BPM, beat: b, bar_start: Math.floor(b / 4) * 4 };
}
const at = (beat) => T0 + beat * Q;
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'p1_sound', 27);                                   // part 1 a kit: hits with sharp starts
  S.button(at(1.3), VB.REC);                                      // in the middle of bar 1
  for (const b of [2, 3, 5, 6]) S.key(at(b), 0, 0.08, 0.9);       // hits on song beats 2, 3, 5, 6
  S.button(at(7.6), VB.REC);                                      // a little before bar 3: two bars, closed on the bar
  S.shot(at(10), 'h_loop');
};
const onset = (L, R, sr, a, b) => { for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) if (Math.abs(L[i]) + Math.abs(R[i]) > 0.4) return i / sr; return null; };
const rms = (L, R, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
export function check({ L, R, sr }) {
  const ms = (x) => x === null ? null : +(x * 1000).toFixed(1);
  // the second pass: each hit 8 beats (2 bars of 97) after the first
  const errs = [2, 3, 5, 6].map((b) => { const o1 = onset(L, R, sr, at(b) - 0.05, at(b) + 0.2), o2 = onset(L, R, sr, at(b + 8) - 0.05, at(b + 8) + 0.2); return o1 === null || o2 === null ? 999 : (o2 - o1) - 8 * Q; });
  const third = [2, 3].map((b) => { const o1 = onset(L, R, sr, at(b) - 0.05, at(b) + 0.2), o3 = onset(L, R, sr, at(b + 16) - 0.05, at(b + 16) + 0.2); return o1 === null || o3 === null ? 999 : (o3 - o1) - 16 * Q; });
  const stopped = rms(L, R, sr, at(20) + 0.6, T1 - 0.05);
  // from beat 2.5 at T1: the beat-3 hit half a beat later, the beat-5 hit 2.5 beats later
  const r3 = onset(L, R, sr, T1, T1 + 0.5 * Q + 0.2), r5 = onset(L, R, sr, T1 + 2.5 * Q - 0.05, T1 + 2.5 * Q + 0.2), h3 = onset(L, R, sr, at(3) - 0.05, at(3) + 0.2), h5 = onset(L, R, sr, at(5) - 0.05, at(5) + 0.2);
  const e3 = r3 === null ? 999 : (r3 - T1) - (h3 - at(2.5)), e5 = r5 === null ? 999 : (r5 - T1) - (h5 - at(2.5));
  return { loop_is_two_bars: errs.every((x) => Math.abs(x) < 0.0015), third_pass_too: third.every((x) => Math.abs(x) < 0.002), host_stop_stops: stopped < 0.003,
    host_start_lands_in_place: Math.abs(e3) < 0.006 && Math.abs(e5) < 0.006,
    err_ms: [...errs, ...third, e3, e5].map(ms).join(' '), stopped: stopped.toFixed(4) };
}
