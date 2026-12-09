// 1.3.3: an effect stays smooth while its DEPTH moves. A finger's pressure on an effect moves DEPTH all the time
// (it takes the effect from DEPTH upward), and right of the middle DEPTH sets the speed REVERSE and HALF read the past
// at: a DEPTH that moves has to bend that speed, and must never jump the place they read. A jump is a click, and a
// finger that presses harder makes one every block: a crackle. A REPEAT pass that was pushed keeps its seam when DEPTH
// is back in the middle before the pass ends.
// The sound is SUB PRESS, held: next to a sine, so a click stands far out of it. Each effect is held for three seconds
// with DEPTH still, then again with DEPTH moving; the biggest step in the sound (its second difference) is compared.
export const seconds = 26;
export default (S) => {
  const { VB } = S;
  S.param(0.2, 'mix_select', 2);
  S.touch(0.5, 1, 48, 25.0, { press: 0.5 });
  // a slow triangle 0.5 .. 1 .. 0.5 with a new value every 4 ms, as a pressing finger gives
  const tri = (t0, t1) => { for (let t = t0; t < t1; t += 0.004) { const ph = ((t - t0) / 1.5) % 1; S.param(t, 'fx_depth', 0.5 + 0.5 * (ph < 0.5 ? ph * 2 : 2 - ph * 2)); } };
  // pushed for 0.13 s and let go for 0.23 s, again and again: passes that were bent end with DEPTH in the middle
  const pulse = (t0, t1) => { for (let t = t0; t < t1 - 0.2; t += 0.36) { S.param(t, 'fx_depth', 1.0); S.param(t + 0.13, 'fx_depth', 0.5); } };
  const hold = (t0, fx, move) => {                     // F5 punches the effect FX names (README "Effects")
    S.param(t0 - 0.4, 'fx_pick', fx); S.param(t0 - 0.4, 'fx_depth', 0.75);
    S.down(t0, VB.F5); if (move) move(t0, t0 + 3.0); S.up(t0 + 3.0, VB.F5);
  };
  hold(2.0, 4, null); hold(6.0, 4, tri);               // REVERSE
  hold(10.0, 6, null); hold(14.0, 6, tri);             // HALF
  hold(18.0, 1, null); hold(22.0, 1, pulse);           // REPEAT 1/2
};
export function check({ L, R, sr }) {
  const at = (t) => Math.floor(t * sr);
  const step = (t0) => {                               // the biggest step while the effect is held (its ends left out)
    let m = 0;
    for (let i = at(t0 + 0.15) + 2; i < at(t0 + 2.9); i++) {
      const a = 0.5 * (L[i] + R[i]), b = 0.5 * (L[i - 1] + R[i - 1]), c = 0.5 * (L[i - 2] + R[i - 2]);
      m = Math.max(m, Math.abs(a - 2 * b + c));
    }
    return m;
  };
  const rms = (t0) => { let q = 0, n = 0; for (let i = at(t0 + 0.15); i < at(t0 + 2.9); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / n); };
  const revStill = step(2.0), revMove = step(6.0), halfStill = step(10.0), halfMove = step(14.0), rptStill = step(18.0), rptPulse = step(22.0);
  const f = (x) => +x.toFixed(4);
  return {
    sounds_under_each_effect: [2.0, 6.0, 10.0, 14.0, 18.0, 22.0].every((t) => rms(t) > 0.01),
    reverse_step_still_moving: `${f(revStill)} / ${f(revMove)}`,
    reverse_smooth_while_depth_moves: revMove < 4 * revStill,
    half_step_still_moving: `${f(halfStill)} / ${f(halfMove)}`,
    half_smooth_while_depth_moves: halfMove < 4 * halfStill,
    repeat_step_still_pulsed: `${f(rptStill)} / ${f(rptPulse)}`,
    repeat_seam_kept_when_depth_lets_go: rptPulse < 10 * rptStill,   // (DEPTH jumping at once bends the wave where it jumps: a few times the still step; a lost seam is 60 times)
  };
}
