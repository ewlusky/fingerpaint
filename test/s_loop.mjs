// the looper: a first loop of 2 s, a layer on top, a second part twice as long, undo / redo, effects, stop / play
export const seconds = 30;
export default (S) => {
  const { VB } = S;
  const phrase = (t0, ch0, notes, step, len, o) => notes.forEach((n, i) => S.touch(t0 + i * step, ch0 + (i % 6), n, len, o));
  // part 1: REC at 1.0, four notes, REC at 3.0 -> a loop of 2 s
  S.button(1.0, VB.REC);
  phrase(1.02, 1, [60, 63, 67, 70], 0.5, 0.35, { press: 0.6 });
  S.button(3.0, VB.REC);
  S.mark(3.0, 'loop1'); S.shot(2.5, 'd_rec'); S.stageShot(2.5, 's_rec');
  // a layer on top: REC at 5.0, offbeat notes with a glide, REC at 7.0
  S.button(5.0, VB.REC);
  phrase(5.27, 7, [72, 75, 72, 79], 0.5, 0.2, { press: 0.8, bend: (x) => x * 0.5 });
  S.button(7.0, VB.REC);
  S.stageShot(6.2, 's_dub'); S.shot(8.0, 'd_play2');
  // part 2 (bass), four seconds: REC at 9.0, stopped a little early at 12.9 -> closes itself at 13.0
  S.enc(8.5, 4, 1);
  S.button(9.0, VB.REC);
  phrase(9.02, 1, [36, 36, 39, 41, 43, 43, 41, 39], 0.5, 0.4, { press: (x) => 1 - x * 0.5 });
  S.button(12.9, VB.REC);
  S.shot(12.95, 'd_closing'); S.shot(14.0, 'd_two');
  S.stageShot(15.3, 's_two');
  // undo part 1's layer, bring it back
  S.enc(17.0, 4, -1);
  S.button(17.1, VB.F2); S.shot(17.3, 'd_undo');
  S.button(19.1, VB.F3); S.shot(19.3, 'd_redo');
  // effects: REPEAT 1/2 (pad 2), REVERSE (pad 5), LOWPASS (pad 11) – and mute part 2 a moment
  S.pad(21.0, 1, 0.9); S.pad(22.2, 4, 0.7); S.pad(23.2, 10, 0.7);
  S.stageShot(21.5, 's_fx');
  S.button(24.0, VB.STOP); S.button(25.0, VB.PLAY);
  S.shot(24.5, 'd_stopped');
  // the keys: PAINT mode, C = part 1's loop button held a second = undo; an effect on A
  S.button(27.0, VB.F1); S.stageShot(27.3, 's_paint');
  S.key(27.5, 9, 0.6); S.key(28.3, 0, 1.3);
  S.shot(29.8, 'd_end');
};
