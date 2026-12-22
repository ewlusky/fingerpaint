// the demo: PLAY with nothing recorded. FINGERPAINT plays itself in (drums, bass, a field, a lead with MOTION) and
// keeps it as loops; when it is done the loops play on, the field drifts, and they are the player's.
export const seconds = 34;
const rms = (L, R, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
export default (S) => {
  const { VB } = S;
  S.button(0.5, VB.PLAY);
  S.shot(0.8, 'a_start'); S.shot(2.5, 'a_drums'); S.shot(6.5, 'a_bass'); S.shot(10.5, 'a_field'); S.shot(14.5, 'a_lead'); S.shot(24.8, 'a_done');
  S.stageShot(2.5, 'as_drums'); S.stageShot(10.5, 'as_field'); S.stageShot(14.5, 'as_lead'); S.stageShot(26.0, 'as_done');
  S.pad(28.0, 2, 1.0);                                             // the player punches REPEAT 1/4 into the demo's loops
};
// 1.8.4: every drum at its own time. The highs (the difference from sample to sample) jump at each of the first loop's
// sixteen hats, and jump more where a snare falls with it; until 1.8.4 the kick was alone, and the rest came at once at the end
const highs = (L, R, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { const l = L[i] - L[i - 1], r = R[i] - R[i - 1]; q += l * l + r * r; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
export function check({ L, R, sr }) {
  const at = (k) => 0.506 + 0.25 * k, hit = Array.from({ length: 16 }, (_, k) => highs(L, R, sr, at(k), at(k) + 0.03)), gap = Array.from({ length: 16 }, (_, k) => highs(L, R, sr, at(k) - 0.04, at(k) - 0.01));
  const after = (k) => highs(L, R, sr, at(k) + 0.06, at(k) + 0.12), snare = [2, 6, 10, 14], alone = [1, 5, 9, 13];   // (the hat is over by then, the snare is not)
  const most = Math.max(...hit), least = Math.min(...hit);
  const before = rms(L, R, sr, 0, 0.45), drums = rms(L, R, sr, 1, 4.4), on = Array.from({ length: 6 }, (_, k) => rms(L, R, sr, 25 + k, 26 + k));
  return { every_hat_in_time: hit.every((h, k) => h > 4 * gap[k]), no_drums_piled_up: most < 3 * least, snares_on_two_and_four: snare.every((k, i) => after(k) > 3 * after(alone[i])),
    silent_before_play: before < 1e-4, drums_from_the_start: drums > 0.02, loops_play_on_after_it: on.every((x) => x > 0.02),
    rms: [before, drums, ...on].map((x) => x.toFixed(3)).join(' ') };
}
