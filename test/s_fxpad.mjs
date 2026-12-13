// 1.8: the FX PAD (the sixth way to play): the pad, or the stage's canvas, is four XY effect zones as on ROLI Studio's
// effects screen, while the keys play. Here without a pad: the mouse drags in the FILTER zone (a low-pass at the left),
// a double-click latches it (it stays dark after the mouse lets go) and SHIFT + F5 lets it go; a finger of a plain MPE
// controller picks its zone by its note (C = zone 1) and moves it by its glide; the stage's > steps a zone's effect and
// so does the FX page's FX PAD tab (K5 twice) with an encoder.
export const seconds = 11;
const ZX = (z, a) => Math.round(20 + ((z & 1) ? 500 * 8 / 15 : 0) + a * 500 * 7 / 15);   // a place in zone z on the canvas
const ZY = (z, b) => Math.round(14 + ((z & 2) ? 500 * 8 / 15 : 0) + (1 - b) * 500 * 7 / 15);
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'p1_sound', 12);                       // SAW HERO: a held, bright chord to hear the zones on
  S.param(0.2, 'mode', 5);                            // FX PAD
  for (const k of [0, 4, 7]) S.key(0.4, k, 8.2, 0.7);
  // the FILTER zone (top left), held at its left: a low-pass
  S.stage(1.7, 0, ZX(0, 0.08), ZY(0, 0.5));
  S.stage(2.2, 1, ZX(0, 0.1), ZY(0, 0.55));
  S.stageShot(2.4, 'fxpad_stage_filter'); S.shot(2.4, 'fxpad_display_play');
  S.stage(2.7, 2, ZX(0, 0.1), ZY(0, 0.55));
  // a double-click: latched where it is let go
  S.stage(3.8, 0, ZX(0, 0.08), ZY(0, 0.5)); S.stage(3.85, 2, ZX(0, 0.08), ZY(0, 0.5));
  S.stage(3.95, 0, ZX(0, 0.08), ZY(0, 0.5)); S.stage(4.5, 2, ZX(0, 0.08), ZY(0, 0.5));
  S.stageShot(5.0, 'fxpad_stage_latched');
  S.down(5.6, VB.SHIFT); S.button(5.62, VB.F5); S.up(5.75, VB.SHIFT);   // every latch lets go
  // a plain MPE controller: its C picks zone 1, its glide 10 semitones down is the left of it
  S.touch(6.8, 1, 60, 0.9, { bend: -10, press: 0.5 });
  // the stage's > on zone 2 (REPEAT -> DUB ECHO); the FX page's FX PAD tab, encoder 1: zone 1 FILTER -> REPEAT
  S.stage(8.9, 0, ZX(1, 0.93), ZY(1, 0.95)); S.stage(8.95, 2, ZX(1, 0.93), ZY(1, 0.95));
  S.button(9.2, VB.K5); S.button(9.4, VB.K5);
  S.enc(9.6, 0, 1);
  S.shot(9.9, 'fxpad_display_tab');
  S.stageShot(10.2, 'fxpad_stage_kinds');
};
export function check({ L, R, sr, S }) {
  const bright = (t0, t1) => { let hp = 0, all = 0, p = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { const x = L[i] + R[i]; hp += (x - p) * (x - p); all += x * x; p = x; } return hp / Math.max(1e-12, all); };
  const open0 = bright(1.0, 1.6), held = bright(2.0, 2.6), back = bright(3.1, 3.7), latched = bright(4.8, 5.5), off = bright(6.0, 6.6), mpe = bright(7.1, 7.6);
  return {
    open: +open0.toFixed(4), held: +held.toFixed(4), latched: +latched.toFixed(4), mpe: +mpe.toFixed(4),
    filter_zone_darkens: held < open0 * 0.5,
    lift_opens_again: back > open0 * 0.5,
    double_click_latches: latched < open0 * 0.5,
    shift_f5_lets_go: off > open0 * 0.5,
    mpe_note_picks_zone: mpe < open0 * 0.6,
    stage_arrow_steps_kind: S.value('fxpad_zone2') === 2,
    fx_tab_encoder_steps_kind: S.value('fxpad_zone1') === 1,
    zones_3_4_as_they_were: S.value('fxpad_zone3') === 2 && S.value('fxpad_zone4') === 3,
  };
}
