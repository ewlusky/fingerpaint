// a part filled to its last move: fifteen fingers that never keep still. The loop has to close itself, no note may hang.
export const seconds = 60;
export default (S) => {
  const { VB } = S;
  S.enc(0.5, 4, 2);                                               // part 3, SAW HERO: a sound that holds
  S.button(1.0, VB.REC);
  for (let c = 1; c <= 15; c++) S.midi(1.05, 0x90 | c, 48 + c, 60);
  for (let t = 1.06; t < 30; t += 0.004) for (let c = 1; c <= 15; c++) {
    const w = Math.sin(t * 9 + c);
    S.midi(t, 0xD0 | c, 30 + Math.floor(30 * (1 + w)));
    S.midi(t, 0xE0 | c, 0, 64 + Math.floor(2 * w));
    S.midi(t, 0xB0 | c, 74, 64 + Math.floor(40 * w));
  }
  for (let c = 1; c <= 15; c++) S.midi(30.0, 0x80 | c, 48 + c, 64);
  for (let k = 0; k < 40; k++) S.shot(18 + k * 0.1, 'f_' + String(k).padStart(2, '0'));
  S.button(40.0, VB.REC); S.shot(40.3, 'f_rec_again');
  S.shot(33, 'f_after'); S.stageShot(33, 'fs_after');
  S.button(50.0, VB.STOP); S.shot(51, 'f_stopped');
  S.button(53.0, VB.PLAY);
};
