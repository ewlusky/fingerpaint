// 1.9.1: STOP stops a field that plays with no loop recorded, too. The paint does not fade while it rests; PLAY goes on
// with it, a painted note wakes it, what is played by hand sounds all the same; and a field does not begin by itself
// when the last loop is cleared while everything is stopped.
import { rms } from './an.mjs';
export const seconds = 40;
export default (S) => {
  const { VB } = S, at = {};
  S.param(0.1, 'mode', 4); S.param(0.1, 'p1_sound', 2); S.param(0.1, 'p1_stay', 1);   // FIELD, MALLETS, the paint stays 2 bars (4 s)
  const paint = (t, notes) => notes.forEach((n, i) => S.touch(t + i * 0.4, 1 + i, n, 0.3, { press: 0.8, vel: 0.9 }));
  paint(0.5, [60, 64, 67]);
  S.button(2.5, VB.STOP); S.stageShot(6.0, 'rest_stopped');        // (left to fade, it would be gone at 7)
  S.button(10.5, VB.PLAY);                                         // it goes on; and now it does fade
  paint(18.0, [60, 64]);
  S.button(20.0, VB.STOP);
  S.param(21.9, 'mode', 0); S.key(22.0, 7, 0.4); S.param(23.0, 'mode', 4);   // by hand, not into the field
  paint(24.5, [67]);
  // part 2 a loop, then everything stopped, and the loop cleared (F6 twice)
  S.param(26.0, 'p1_stay', 5); S.param(26.1, 'mix_select', 2);
  S.param(26.2, 'mode', 0); S.button(26.3, VB.REC); S.key(26.5, 0, 0.5); S.button(28.3, VB.REC);
  S.button(30.0, VB.STOP);
  S.button(31.5, VB.F6); S.button(31.8, VB.F6); S.at(32.5, () => { at.len = S.value('mix_select'); });
  S.button(36.0, VB.PLAY);
  S.check = at;
};
export function check({ L, R, sr }) {
  const v = (a, b) => rms(L, R, sr, a, b), r = { painted: v(1.6, 2.5), stopped: v(5, 10.4), plays_on: v(10.6, 12.5), faded: v(16.5, 17.9), again: v(19, 20), stopped_again: v(21.5, 21.95), by_hand: v(22.0, 22.4), woken: v(24.6, 26), with_loop: v(28.5, 30), loop_stopped: v(31.5, 31.8), cleared: v(33, 35.9), play: v(36.3, 39.9) };
  const quiet = (x) => x < 0.0005, sounds = (x) => x > 0.01;
  return {
    a_field_plays: sounds(r.painted), stop_is_silence: quiet(r.stopped), play_goes_on_with_its_paint: r.plays_on > 0.5 * r.painted, then_it_fades: r.faded < 0.1 * r.plays_on,
    stop_again: sounds(r.again) && quiet(r.stopped_again), a_key_by_hand_sounds: sounds(r.by_hand), a_painted_note_wakes_it: sounds(r.woken),
    the_loop_cleared_and_still_silence: sounds(r.with_loop) && quiet(r.loop_stopped) && quiet(r.cleared), play_then_plays_the_field: sounds(r.play),
    rms: Object.entries(r).map(([k, x]) => `${k} ${x.toFixed(4)}`).join(', '),
  };
}
