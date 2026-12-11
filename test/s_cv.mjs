// 1.6: CV OUT and GATE OUT play a modular from the selected part (SETUP, SHIFT: CV out). GATE is high (5 V) while one
// of its notes is held, its loop's too; CV follows the newest of them: PITCH (1 V an octave, 0 V = C2, with the glide
// and bend), PRESS (0-5 V, back to 0 V when let go) or SLIDE (0-5 V, held after). A new note on a high gate drops it for
// one block; a note let go hands the CV back to the newest still held, the gate staying high; another part's notes
// change nothing; OFF: 0 V and no gate. A kit's hit opens the gate too.
export const seconds = 13;
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'mix_select', 1);                      // part 1: GLASS KEYS; CV out starts as PITCH
  // A: C4 held 1 s, gliding up 2 semitones: 2.00 V -> 2.17 V, then the gate falls and the CV stays
  S.touch(0.5, 1, 60, 1.0, { bend: (x) => 2 * x });
  // B: E4 from 2.0 for 1.2 s, G4 over it from 2.4 for 0.4 s: a drop at 2.4, G4, then E4 again without a drop
  S.touch(2.0, 2, 64, 1.2, {}); S.touch(2.4, 3, 67, 0.4, {});
  // C: the device's keys play part 2 (KEYS PLAY: PART 2) while part 1 stays selected: nothing changes
  S.param(3.4, 'keys_part', 2); S.key(3.5, 12, 0.3); S.param(3.95, 'keys_part', 0);
  // D: a loop of C3 and G3 on part 1 (REC 4.0 .. 5.0), played back alone until STOP at 6.9
  S.button(4.0, VB.REC);
  S.touch(4.05, 4, 48, 0.3, {}); S.touch(4.55, 5, 55, 0.3, {});
  S.button(5.0, VB.REC);
  S.button(6.9, VB.STOP);
  // E: PRESS: the press from 0.2 to 0.9 over a second, then 0 V
  S.param(7.3, 'cv_out', 2);
  S.touch(7.5, 6, 62, 1.0, { press: (x) => 0.2 + 0.7 * x });
  // F: SLIDE: the slide up from the middle, held after
  S.param(8.8, 'cv_out', 3);
  S.touch(9.0, 7, 62, 1.0, { slide: (x) => 0.8 * x });
  // G: OFF: a note, and nothing on the rear
  S.param(10.3, 'cv_out', 0);
  S.touch(10.5, 8, 62, 0.5, {});
  // H: PITCH again, part 4 (KIT 808): a hit on D1 (38) opens the gate at 0.17 V
  S.param(11.3, 'cv_out', 1); S.param(11.3, 'mix_select', 4);
  S.touch(11.5, 10, 38, 0.2, {});
  S.button(12.0, VB.K6); S.down(12.2, VB.SHIFT); S.shot(12.5, 'cv_setup'); S.up(12.7, VB.SHIFT);   // SETUP, its SHIFT row
};
export function check({ S }) {
  const R = S.rear, r = {};
  const at = (t) => { let x = { cv: 0, gate: 0 }; for (const e of R) { if (e.t > t) break; x = e; } return x; };
  const within = (t0, t1) => R.filter((e) => e.t >= t0 && e.t < t1);
  const falls = (t0, t1) => { let n = 0, g = at(t0).gate; for (const e of within(t0, t1)) { if (g === 5 && e.gate === 0) n++; g = e.gate; } return n; };
  const rises = (t0, t1) => { let n = 0, g = at(t0).gate; for (const e of within(t0, t1)) { if (g === 0 && e.gate === 5) n++; g = e.gate; } return n; };
  const near = (v, w, tol = 0.03) => Math.abs(v - w) <= tol;
  const V = (note) => (note - 36) / 12;
  r.rear_seen = R.length > 10;
  r.in_range = R.every((e) => e.cv >= 0 && e.cv <= 5 && (e.gate === 0 || e.gate === 5));
  r.A_c4_at_2V = near(at(0.6).cv, V(60)) && at(0.6).gate === 5;
  r.A_glide_follows = at(1.45).cv > V(61.5) && at(1.45).cv < V(62.1);
  r.A_gate_falls_cv_stays = at(1.6).gate === 0 && near(at(1.8).cv, at(1.45).cv, 0.05);
  r.B_e4 = near(at(2.2).cv, V(64)) && at(2.2).gate === 5;
  r.B_g4_one_drop = falls(2.35, 2.5) === 1 && near(at(2.6).cv, V(67)) && at(2.6).gate === 5;
  r.B_back_to_e4_no_drop = near(at(3.0).cv, V(64)) && at(3.0).gate === 5 && falls(2.5, 3.15) === 0;
  r.B_gate_off = at(3.3).gate === 0;
  r.C_other_part_nothing = within(3.4, 3.95).length === 0 && near(at(3.7).cv, V(64));
  const dl = within(5.0, 6.9);
  r.D_loop_c3 = dl.some((e) => near(e.cv, V(48)) && e.gate === 5);
  r.D_loop_g3 = dl.some((e) => near(e.cv, V(55)) && e.gate === 5);
  r.D_loop_gates = rises(5.0, 6.9) >= 3;
  r.D_stop_gate_off = at(7.1).gate === 0;
  r.E_press_rises = at(8.45).cv >= 3.0 && at(8.45).cv > at(7.6).cv + 1.5 && at(7.6).gate === 5;
  r.E_press_0V_after = at(8.7).cv === 0 && at(8.7).gate === 0;
  r.F_slide_rises = at(9.95).cv - at(9.1).cv > 1.2 && at(9.5).gate === 5;
  r.F_slide_held_after = at(10.2).gate === 0 && near(at(10.2).cv, at(9.98).cv, 0.1);
  r.G_off = at(10.4).cv === 0 && at(10.4).gate === 0 && within(10.4, 11.25).length === 0;
  r.H_kit_hit = within(11.45, 11.8).some((e) => e.gate === 5 && near(e.cv, V(38))) && at(11.9).gate === 0;
  r.values = `A ${at(0.6).cv.toFixed(3)}..${at(1.45).cv.toFixed(3)} B ${at(2.2).cv.toFixed(3)}/${at(2.6).cv.toFixed(3)}/${at(3.0).cv.toFixed(3)} E ${at(7.6).cv.toFixed(2)}..${at(8.45).cv.toFixed(2)} F ${at(9.1).cv.toFixed(2)}..${at(9.95).cv.toFixed(2)} changes ${R.length}`;
  return r;
}
