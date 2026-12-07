// the loop memory filled to its last move (204,800 for the four parts): fifteen fingers that never keep still. The take
// has to close itself and play on, no note may hang.
import { rms } from './an.mjs';
export const seconds = 135;
export default (S) => {
  const { VB } = S;
  S.enc(0.5, 4, 2);                                               // part 3, SAW HERO: a sound that holds
  S.button(1.0, VB.REC);
  for (let c = 1; c <= 15; c++) S.midi(1.05, 0x90 | c, 48 + c, 60);
  for (let t = 1.06; t < 115; t += 0.002) for (let c = 1; c <= 15; c++) {
    const w = Math.sin(t * 9 + c);
    S.midi(t, 0xD0 | c, 30 + Math.floor(30 * (1 + w)));
    S.midi(t, 0xE0 | c, 0, 64 + Math.floor(2 * w));
    S.midi(t, 0xB0 | c, 74, 64 + Math.floor(40 * w));
  }
  for (let c = 1; c <= 15; c++) S.midi(115.0, 0x80 | c, 48 + c, 64);
  S.shot(116, 'f_full'); S.stageShot(116, 'fs_full');
  S.button(118.0, VB.REC); S.shot(118.3, 'f_rec_again');            // no room for a layer: it says so
  S.button(126.0, VB.STOP); S.shot(127, 'f_stopped');
};
export function check({ L, R, sr }) {
  const a = rms(L, R, sr, 117, 125.5), b = rms(L, R, sr, 130, 134.5);
  return { the_loop_plays_on: a > 0.02, nothing_hangs_after_stop: b < 0.003, rms: `${a.toFixed(3)} ${b.toFixed(4)}` };
}
