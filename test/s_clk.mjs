// 1.7: CLK IN leads. Sixteenths at 120 BPM from T0 (its first pulse: bar 1); REC in the middle of bar 1 starts the
// loop on that bar, REC a little before bar 3 makes it two bars; it plays on its pulses. From 14 s the clock runs
// 0.4 % faster (a modular's clock that wanders, or is turned a little): the loop follows it, each hit on its pulse,
// where a loop that kept its own tempo would be 100 ms early by the end. The pulses stop at 38 s: it plays on.
export const seconds = 50;
const T0 = 1.0, P0 = 0.125, P1 = 0.1245, TC = 14.0, TEND = 38.0;
const pulses = [];                                   // the pulse times: P0 apart until TC, then P1
{ let t = T0; while (t < TEND) { pulses.push(t); t += t < TC ? P0 : P1; } }
const at = (beat) => pulses[Math.round(beat * 4)];   // the clock's beat (four pulses a beat)
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'p1_sound', 27);                                   // part 1 a kit: hits with sharp starts
  pulses.forEach((t, i) => S.ev(t - 1e-6, 7, 0, 1, i ? t - pulses[i - 1] : 0));   // (a hair early: in the block that starts on it)
  S.button(at(1.3), VB.REC);                                      // in the middle of bar 1
  for (const b of [2, 3, 5, 6]) S.key(at(b), 0, 0.08, 0.9);       // hits on beats 2, 3, 5, 6
  S.button(at(7.6), VB.REC);                                      // a little before bar 3: two bars, closed on the bar
  S.shot(6.0, 'clk_loop'); S.stageShot(6.0, 'clk_stage');
};
const onset = (L, R, sr, a, b) => { for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) if (Math.abs(L[i]) + Math.abs(R[i]) > 0.4) return i / sr; return null; };
export function check({ L, R, sr }) {
  const ms = (x) => x === null ? null : +(x * 1000).toFixed(1);
  const first = {}; for (const b of [2, 3, 5, 6]) first[b] = onset(L, R, sr, at(b) - 0.05, at(b) + 0.2);
  const err = (b, k) => { const o = onset(L, R, sr, at(b + 8 * k) - 0.06, at(b + 8 * k) + 0.2); return o === null || first[b] === null ? 9 : (o - first[b]) - (at(b + 8 * k) - at(b)); };
  const pass = (k) => [2, 3, 5, 6].map((b) => err(b, k));
  const before = [1, 2].flatMap(pass), after = [5, 6, 7, 8].flatMap(pass);   // passes before the clock's step, and well after
  const late = [], gap = [];                         // after the pulses stop (38 s): the loop plays on, two bars of 120 (4 s)
  for (const b of [2, 3, 5, 6]) {
    const o8 = onset(L, R, sr, at(b + 64) - 0.06, at(b + 64) + 0.2), nx = (o, d) => o === null ? null : onset(L, R, sr, o + d - 0.06, o + d + 0.2);
    const o9 = nx(o8, 32 * P1), o10 = nx(o9, 4.0), o11 = nx(o10, 4.0);
    late.push(o10 === null || o11 === null ? 9 : (o11 - o10) - 4.0);
    gap.push(o9 === null || o10 === null ? 9 : (o10 - o9) - 4.0);    // (the pass the pulses stopped in: no jump)
  }
  const mx = (a) => Math.max(...a.map(Math.abs));
  return { loop_on_the_pulses: mx(before) < 0.0025, follows_the_faster_clock: mx(after) < 0.004, plays_on_when_it_stops: mx(late) < 0.0015 && mx(gap) < 0.02,
    before_ms: before.map(ms).join(' '), after_ms: after.map(ms).join(' '), late_ms: late.map(ms).join(' '), stop_pass_ms: gap.map(ms).join(' ') };
}
