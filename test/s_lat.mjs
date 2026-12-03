// the looper's timing: a loop of kicks, hats laid over it; later passes have to bring every hit back where it was played
// (and, with a late sound output, where it was heard)
export const seconds = 14;
export default (S) => {
  const { VB } = S;
  S.enc(0.3, 4, 3);                                               // part 4, the kit
  S.button(1.0, VB.REC);
  for (let i = 0; i < 4; i++) S.touch(1.02 + i * 0.5, 1 + i, 36, 0.08, { press: 0.2, vel: 0.9 });
  S.button(3.0, VB.REC);
  S.button(5.0, VB.REC);                                          // a layer
  for (let i = 0; i < 4; i++) S.touch(5.27 + i * 0.5, 5 + i, 42, 0.05, { press: 0.2, vel: 0.9 });
  S.button(7.0, VB.REC);
};
