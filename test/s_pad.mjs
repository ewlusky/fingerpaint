// the real pad's own note grid, as its program sends it: the 5 x 5 from C3 (every note, the scale lit), then what its
// side button gives: one big pad, 2 x 2, 4 x 4 (all from C2) and the 5 x 5 again. The picture has to follow: the dots
// under the fingers, the kit from the corner, the effects 1 : 1.
export const seconds = 36;
export default (S) => {
  const { VB } = S;
  // 5 x 5: the picture starts IN KEY and changes at the first note that is not in its scale
  S.finger(0.5, 0, 0, 0.5);                                       // C3, bottom left
  S.finger(1.2, 2, 0, 0.5);                                       // D3: third pad of the bottom row
  S.shot(1.4, 'p1_d_all'); S.stageShot(1.4, 'p1_s_all');
  S.finger(1.9, 2, 1, 0.5);                                       // G3: second row
  S.finger(2.6, 4, 2, 1.0, { y0: 0.2, z: (x) => 0.3 + 0.7 * x }); // D4: third row
  S.shot(3.0, 'p2_d_all'); S.stageShot(3.0, 'p2_s_all');
  // a glide two pads to the right and a slide one pad up, pressing harder
  S.finger(4.0, 1, 3, 1.6, { dx: (x) => Math.min(2, x * 3), dy: (x) => Math.max(0, x * 2 - 1), z: (x) => 0.4 + 0.6 * x });
  S.shot(4.3, 'p3_d_glide0'); S.stageShot(4.3, 'p3_s_glide0');
  S.shot(5.4, 'p3_d_glide1'); S.stageShot(5.4, 'p3_s_glide1');
  // a chord of three fingers, let go fast (still pressing) and slowly
  S.finger(6.2, 0, 2, 0.8, { z: 0.9 }); S.finger(6.2, 2, 2, 0.8, { z: 0.9 }); S.finger(6.2, 4, 2, 0.8, { z: (x) => 0.9 * (1 - x) });
  S.shot(6.6, 'p4_d_chord'); S.stageShot(6.6, 'p4_s_chord');
  // the ninth finger lands on MIDI channel 10 (a pad for the host): it has to play as a note all the same
  S.finger(7.6, 1, 0, 0.6, { z: 0.8 });
  S.shot(7.9, 'p5_d_ch10'); S.stageShot(7.9, 'p5_s_ch10');
  // part 4, the kit: the bottom left pad is the kick, on along the rows
  S.enc(8.6, 4, 3);
  [[0, 0], [2, 0], [1, 0], [2, 0], [0, 0], [0, 1], [1, 0], [4, 4]].forEach((p, i) => S.finger(9.0 + i * 0.25, p[0], p[1], 0.1, { z: 0.3, vel: 0.9 }));
  S.shot(10.7, 'p6_d_kit'); S.stageShot(10.7, 'p6_s_kit');
  // the pad's side button: one big pad (note 36), struck high and low
  S.finger(11.5, 0, 0, 0.3, { g: 1, y0: 0.3, z: 0.5, vel: 0.9 }); S.finger(12.0, 0, 0, 0.3, { g: 1, y0: -0.3, x0: 0.2, z: 0.5, vel: 0.9 });
  S.shot(12.1, 'p7_d_1x1'); S.stageShot(12.1, 'p7_s_1x1');
  // again: 2 x 2 (notes 36-39)
  [[1, 1], [0, 0], [1, 0], [0, 1]].forEach((p, i) => S.finger(13.0 + i * 0.3, p[0], p[1], 0.2, { g: 2, z: 0.5, vel: 0.9 }));
  S.shot(13.1, 'p7_d_2x2'); S.stageShot(14.0, 'p7_s_2x2');
  // again: 4 x 4 (notes 36-51). Two touches low in the bottom row say so; a note above 39 would at once.
  [[2, 0], [3, 0], [0, 0], [2, 0], [0, 0], [3, 3], [1, 0], [2, 1]].forEach((p, i) => S.finger(15.0 + i * 0.25, p[0], p[1], 0.1, { g: 4, z: 0.3, vel: 0.9 }));
  S.shot(15.1, 'p7_d_4x4a'); S.shot(15.35, 'p7_d_4x4'); S.stageShot(16.95, 'p7_s_4x4');
  // part 1 on the 4 x 4: sixteen notes from C2, a glide of one pad
  S.enc(17.5, 4, -3);
  S.finger(18.0, 0, 2, 1.2, { g: 4, dx: (x) => x, z: 0.7 });
  S.shot(18.4, 'p8_d_4x4_keys'); S.stageShot(18.4, 'p8_s_4x4_keys');
  // SHAPE FX on the 4 x 4: sixteen pads, sixteen effects
  S.finger(20.0, 0, 3, 3.0, { g: 4, z: 0.6 });                    // a note to hear the effect on (DUO)
  S.button(20.5, VB.F1); S.button(20.7, VB.F1); S.button(20.9, VB.F1);
  S.key(21.2, 12, 3.0);
  S.finger(21.8, 2, 2, 1.2, { g: 4, z: (x) => x });               // pad 11: LOWPASS
  S.shot(22.4, 'p9_d_fx4'); S.stageShot(22.4, 'p9_s_fx4');
  S.button(24.5, VB.F1);                                          // DUO again
  // back to the 5 x 5: its bottom row is the small grid's top row, so where the finger lands has to say it
  S.finger(25.5, 1, 0, 0.4, { z: 0.6 }); S.finger(26.0, 3, 0, 0.4, { z: 0.6 });
  S.shot(26.2, 'pa_d_back'); S.stageShot(26.2, 'pa_s_back');
  S.finger(27.0, 4, 4, 0.8, { z: 0.6 });                          // C5, top right
  // the TOUCH page: a hard, fast lift and a slow one
  S.button(29.0, VB.K3);
  S.finger(29.5, 2, 2, 0.5, { z: 0.9 }); S.shot(30.2, 'pb_d_lift_fast');
  S.finger(31.0, 2, 2, 1.2, { z: (x) => 0.9 * Math.max(0, 1 - x * 1.3) }); S.shot(32.5, 'pb_d_lift_slow');
  S.button(33.5, VB.K1); S.button(34.0, VB.K6); S.button(34.3, VB.SHIFT, 1.0); S.shot(34.8, 'pc_d_setup_shift');
};
