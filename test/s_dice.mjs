// DICE on a loop: eight drum hits in a 2 s loop (KIT TIGHT), then DENSITY 40 %: fewer hits, the same ones every round;
// DICE 2: another way through; DICE 1 again: the first way back; DENSITY 100 %: all eight again.
import { onsets } from './an.mjs';
export const seconds = 22;
const LOOP0 = 3.0, LEN = 2.0;
export default (S) => {
  const { VB } = S;
  S.param(0.05, 'p1_sound', 28);                                  // KIT TIGHT
  S.param(0.05, 'p1_space', 0); S.param(0.05, 'reverb', 0); S.param(0.05, 'echo', 0);
  S.button(1.0, VB.REC);
  for (let i = 0; i < 8; i++) S.key(1.1 + i * 0.25, i % 2 ? 2 : 0, 0.08, i % 4 ? 0.6 : 0.95);   // kick, snare, ...
  S.button(LOOP0, VB.REC);
  S.param(7.0, 'p1_density', 0.4);
  S.param(11.0, 'p1_dice', 2);
  S.param(15.0, 'p1_dice', 1);
  S.param(17.0, 'p1_density', 1);
  S.shot(8.0, 'dice'); S.stageShot(8.0, 'dice_stage');
};
export function check({ L, R, sr }) {
  const round = (k) => onsets(L, R, sr, LOOP0 + k * LEN + 0.02, LOOP0 + (k + 1) * LEN - 0.02).map((t) => Math.round(((t - LOOP0) % LEN) * 20) / 20);
  const r = Array.from({ length: 9 }, (_, k) => round(k)), same = (a, b) => a.join() === b.join();
  return {
    all_eight: r[0].length === 8 && r[1].length === 8, density_fewer: r[2].length > 0 && r[2].length < 8,
    same_every_round: same(r[2], r[3]), dice_1_comes_back: same(r[6], r[2]), all_eight_again: r[7].length === 8,
    hits: r.map((x) => x.length).join(' '), dice_2_other_way: !same(r[4], r[2]),
  };
}
