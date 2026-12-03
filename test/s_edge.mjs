// the looper's edges: AFTER REC = DUB, a part filled to the last move (no note may hang), everything cleared
export const seconds = 38;
export default (S) => {
  const { VB } = S;
  // AFTER REC = DUB (FX page, SHIFT + encoder 3)
  S.button(0.3, VB.K5); S.ev(0.5, S.EV.BUTTON, VB.SHIFT, 1); S.enc(0.6, 2, 1); S.ev(0.7, S.EV.BUTTON, VB.SHIFT, 0); S.button(0.9, VB.K1);
  S.enc(1.0, 4, 2);                                               // part 3, SAW HERO: a sound that holds
  S.button(2.0, VB.REC);
  [60, 64, 67, 72].forEach((n, i) => S.touch(2.02 + i * 0.5, 1 + i, n, 0.3, { press: 0.6 }));
  S.button(4.0, VB.REC);                                          // closes the loop and stays in DUB
  S.shot(4.5, 'e1_d_dub'); S.stageShot(4.5, 'e1_s_dub');
  [76, 79].forEach((n, i) => S.touch(4.27 + i * 1.0, 6 + i, n, 0.2, { press: 0.8 }));
  S.button(6.0, VB.REC);                                          // ends the layer
  S.shot(6.5, 'e2_d_play');
  // part 1: a flood of pressure from fifteen fingers until the part is full; the fingers leave after that
  S.enc(8.9, 4, -2);
  S.button(9.0, VB.REC);
  for (let c = 1; c <= 15; c++) S.midi(9.05, 0x90 | c, 48 + c, 100);
  for (let t = 9.06; t < 12.2; t += 0.0005) for (let c = 1; c <= 15; c++) S.midi(t, 0xD0 | c, 40 + Math.floor(40 * (1 + Math.sin(t * 9 + c))));
  for (let c = 1; c <= 15; c++) S.midi(12.3, 0x80 | c, 48 + c, 64);
  S.button(13.0, VB.REC);
  S.button(13.3, VB.K6); S.shot(13.6, 'e3_d_setup_full'); S.button(13.8, VB.K1);
  S.shot(14.2, 'e3_d_full'); S.stageShot(14.2, 'e3_s_full');
  // mute part 3 so that only the full part is heard: its notes have to end with the fingers, every pass
  S.enc(18.0, 4, 2); S.button(18.1, VB.F4); S.enc(18.2, 4, -2);
  // STOP: silence. PLAY again. Then SHIFT + STOP twice: everything cleared.
  S.button(24.0, VB.STOP); S.button(26.0, VB.PLAY);
  S.ev(32.0, S.EV.BUTTON, VB.SHIFT, 1); S.button(32.1, VB.STOP); S.shot(32.3, 'e4_d_ask'); S.button(32.5, VB.STOP); S.ev(32.8, S.EV.BUTTON, VB.SHIFT, 0);
  S.shot(33.2, 'e5_d_cleared'); S.stageShot(33.2, 'e5_s_cleared');
  S.touch(35.0, 1, 60, 0.5, { press: 0.6 });                      // and it still plays
};
