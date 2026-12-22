// 1.8.2: encoders 1-4 are buttons too (a click on a knob of the web player, since its December update; a tap on the iPad
// page; the VIBE's own). A push puts the knob's value back as a new FINGERPAINT has it, another brings yours again; a
// double click is one push, a detent that comes with it moves nothing. Before, the host played pads 1-4 for them: a knob
// clicked punched an effect in, a double click latched it on the whole mix.
export const seconds = 9;
const seen = {}, fx = { most: 0 };
const D = 0.05;                                        // (what a push did, a little later)
export default (S) => {
  const { VB } = S;
  const note = (t, k, id) => S.at(t, () => { seen[k] = +S.value(id).toFixed(3); });
  for (let t = 0.5; t < 8.9; t += 0.1) S.at(t, () => { for (let p = 0; p < 16; p++) fx.most = Math.max(fx.most, S.padLight(p)); });
  // PLAY, knob 1: the selected part's TONE
  S.param(0.2, 'p1_tone', 0.8);
  S.push(0.5, 0); note(0.5 + D, 'reset', 'p1_tone'); S.shot(0.6, 'push_reset');
  S.push(1.1, 0); note(1.1 + D, 'undo', 'p1_tone'); S.shot(1.2, 'push_undo');
  S.push(1.8, 0); S.push(1.92, 0); note(1.92 + D, 'twice', 'p1_tone');       // a double click
  S.push(2.5, 0); note(2.5 + D, 'twice_undo', 'p1_tone');
  S.push(3.1, 0); S.enc(3.14, 0, 2); note(3.14 + D, 'with_turn', 'p1_tone');  // the knob slips a little as it is pushed
  S.enc(3.5, 0, 10); note(3.5 + D, 'turned', 'p1_tone');
  // SHIFT: the second row's, DRIFT
  S.param(3.7, 'p1_drift', 0.6);
  S.down(3.8, VB.SHIFT); S.push(3.9, 1); S.up(4.0, VB.SHIFT); note(4.0, 'shift', 'p1_drift');
  note(4.0, 'shift_not_press', 'p1_press');
  // SETUP, knob 1: the way to play; TOUCH with SHIFT, knob 3: the grid, which follows the part again (a kit: 4 x 4)
  S.param(4.2, 'mode', 3); S.button(4.3, VB.K6); S.push(4.6, 0); note(4.6 + D, 'mode', 'mode');
  S.param(4.9, 'pad_grid', 2); S.ev(4.95, 7, 0, 0, 0); S.param(5.0, 'p1_sound', 27); note(5.2, 'grid_by_hand', 'pad_grid');
  S.button(5.3, VB.K3); S.down(5.5, VB.SHIFT); S.push(5.6, 2); S.up(5.7, VB.SHIFT); note(5.9, 'grid_follows', 'pad_grid');
  // A and B: nothing moves; under the controls' page (HOME): nothing either
  S.push(6.1, 4); S.push(6.2, 5); note(6.3, 'part', 'mix_select'); note(6.3, 'sound', 'p1_sound');
  S.button(6.5, VB.RETURN); S.param(6.6, 'p1_tone', 0.9); S.button(6.7, VB.HOME); S.shot(6.85, 'push_help'); S.push(6.9, 0); note(6.9 + D, 'help', 'p1_tone');
  S.button(7.2, VB.HOME);
  // the knobs of the selected part: part 2's TONE goes back, part 1's stays
  S.param(7.4, 'mix_select', 2); S.param(7.4, 'p2_tone', 0.1); S.push(7.6, 0); note(7.6 + D, 'part2', 'p2_tone'); note(7.6 + D, 'part1', 'p1_tone');
};
export function check() {
  const s = seen;
  return {
    values: JSON.stringify(s),
    push_resets: s.reset === 0.5, push_again_is_yours: s.undo === 0.8,
    double_click_is_one: s.twice === 0.5 && s.twice_undo === 0.8,
    a_slip_with_it_moves_nothing: s.with_turn === 0.5, then_the_knob_turns: s.turned > 0.55,
    second_row: s.shift === 0 && s.shift_not_press === 0.5,
    way_to_play: s.mode === 0,
    grid_follows_the_part_again: s.grid_follows === 1,
    a_and_b_nothing: s.part === 1 && s.sound === 27,
    not_under_the_controls: s.help === 0.9,
    the_selected_part: s.part2 === 0.5 && s.part1 === 0.9,
    no_effect_was_punched: fx.most < 0.5,
  };
}
