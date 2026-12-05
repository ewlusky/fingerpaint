// FIELD: four notes painted in (C E G B, the harder the heavier); they play on by themselves, fading as STAY says
// (4 bars) until STAY is ALWAYS; DRIFT lets them wander; REC writes the field down as a loop, which plays on in its
// place; SHIFT + STOP twice clears everything.
import { rms } from './an.mjs';
export const seconds = 26;
export default (S) => {
  const { VB } = S;
  for (let i = 0; i < 4; i++) S.button(0.1 + i * 0.15, VB.F1);   // DUO > PAINT > SHAPE > SHAPE FX > FIELD
  S.param(0.05, 'p1_sound', 2);                                   // MALLETS
  [60, 64, 67, 71].forEach((n, i) => S.touch(1.0 + i * 0.7, 1 + i, n, 0.6, { press: (x) => 0.3 + 0.6 * x * (i === 0 ? 1 : 0.6), vel: 0.8 }));
  S.param(6.0, 'p1_stay', 5);                                    // ALWAYS
  S.param(8.0, 'p1_drift', 0.5);
  S.button(10.0, VB.REC);                                          // REC: the field is written into a layer
  S.button(14.0, VB.REC);
  S.down(20.0, VB.SHIFT); S.button(20.1, VB.STOP); S.button(20.4, VB.STOP); S.up(20.6, VB.SHIFT);
  S.shot(5.0, 'field'); S.stageShot(5.0, 'field_stage'); S.stageShot(16.0, 'field_loop_stage'); S.stageShot(22.0, 'field_cleared_stage');
};
export function check({ L, R, sr }) {
  const a = rms(L, R, sr, 4.5, 6), b = rms(L, R, sr, 8.5, 10), c = rms(L, R, sr, 15, 19.5), d = rms(L, R, sr, 22.5, 25.5);
  const quiet = Array.from({ length: 5 }, (_, k) => rms(L, R, sr, 14.2 + k, 15 + k)).every((x) => x > 0.01);
  return { plays_on_after_the_fingers: a > 0.02, drifts_on: b > 0.015, loop_plays_it: c > 0.015, loop_has_no_gap: quiet, cleared: d < 0.003,
    rms: [a, b, c, d].map((x) => x.toFixed(3)).join(' ') };
}
