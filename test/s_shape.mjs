// SHAPE: the keys play, the surface shapes them (EXPRESS) or holds effects (FX); the display's own touch; a part cleared
export const seconds = 22;
export default (S) => {
  const { VB } = S;
  // DUO -> PAINT -> SHAPE (F1 twice)
  S.button(0.3, VB.F1); S.button(0.5, VB.F1);
  S.enc(0.6, 4, 2);                                              // part 3: SAW HERO, a sound that holds
  // a note on the keys, then one finger on the surface: press swells it, a glide bends it up two semitones, slide opens it
  S.key(1.0, 12, 3.4);
  S.mark(1.0, 'chord');
  S.touch(2.0, 1, 60, 2.0, { press: (x) => 0.2 + 0.8 * x, bend: (x) => (x > 0.5 ? 2 : 0), slide: (x) => x * 2 - 1 });
  S.shot(3.5, 'd_shape'); S.stageShot(3.5, 's_shape');
  // record that as a loop: the shaping is kept with the notes
  S.button(5.0, VB.REC);
  S.key(5.02, 0, 0.9); S.key(6.0, 7, 0.9);
  S.touch(5.3, 1, 62, 0.6, { press: 1.0, bend: (x) => x * 3 });
  S.button(7.0, VB.REC);
  S.stageShot(7.6, 's_shape_loop');
  // SHAPE FX (F1 again): the surface's pads are the sixteen effects, pressure = how deep
  S.button(9.0, VB.F1);
  S.touch(9.5, 2, 48 + 10, 1.2, { press: (x) => x });           // LOWPASS, deeper and deeper
  S.shot(10.0, 'd_shapefx'); S.stageShot(10.0, 's_shapefx');
  S.touch(11.0, 3, 48 + 4, 0.8, { press: 0.9 });                // REVERSE
  // back to DUO (F1), the display is touched: the LOOP tab, then PLAY, a note on the grid, a part's tile
  S.button(12.5, VB.F1);
  S.touchscreen(13.0, 0, 280, 54); S.touchscreen(13.05, 2, 280, 54); S.shot(13.3, 'd_tab_loop');
  S.touchscreen(13.5, 0, 40, 54); S.touchscreen(13.55, 2, 40, 54);
  S.touchscreen(14.0, 0, 12 + 64, 70 + 64); for (let i = 1; i < 30; i++) S.touchscreen(14.0 + i * 0.016, 1, 12 + 64 + i, 70 + 64 - i); S.touchscreen(14.5, 2, 106, 104);
  S.shot(14.3, 'd_grid_touch');
  // part 2's tile: a tap selects it, another records (1 s), a third closes
  S.touchscreen(15.0, 0, 300, 120); S.touchscreen(15.05, 2, 300, 120);
  S.shot(15.3, 'd_tile_sel');
  // CLEAR (F6 twice) takes part 1's loop away; SHIFT + STOP twice clears everything
  S.button(16.5, VB.F6); S.shot(16.8, 'd_clear_ask'); S.button(17.0, VB.F6); S.shot(17.4, 'd_cleared');
  // the surface on channel 10 (a controller that sends its tenth finger there): the host hands its notes over as pads
  S.midi(18.0, 0xE9, 0, 64); S.midi(18.0, 0xB9, 74, 64); S.midi(18.0, 0xD9, 80);
  S.pad(18.001, 12, 0.5, 0.8);                                   // note 48 on channel 10, as the emulator delivers it
  for (let i = 1; i < 40; i++) S.midi(18.0 + i * 0.01, 0xD9, 80 + i);
  S.shot(18.3, 'd_ch10'); S.stageShot(18.3, 's_ch10');
  // and a real pad press: an effect, as always
  S.pad(19.5, 0, 0.5); S.shot(19.8, 'd_pad_fx');
};
