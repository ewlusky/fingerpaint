// 1.9: another demo is only a press away while the loops are a demo's own. With something of the player's beside them
// SHIFT + PLAY leaves them alone; after SHIFT + STOP twice PLAY plays the next one. And what to try after a demo goes
// away as it is tried.
export const seconds = 26;
const seen = {};
export default (S) => {
  const { VB } = S, sh = (t, b) => { S.down(t, VB.SHIFT); S.button(t + 0.05, b, 0.05); S.up(t + 0.15, VB.SHIFT); };
  S.button(0.5, VB.PLAY);
  S.key(6.0, 12, 0.3, 0.8);                                        // taken over: the drums stay, the tips come
  S.stageShot(7.4, 'u_tip_effect');
  S.pad(8.0, 9, 0.5);                                              // an effect: tried
  S.stageShot(9.0, 'u_tip_rec');
  S.button(10.5, VB.REC); S.key(10.8, 12, 0.4, 0.8); S.key(11.8, 15, 0.4, 0.8); S.button(12.5, VB.REC);   // a take of theirs
  S.stageShot(13.5, 'u_theirs'); S.shot(13.5, 'u_theirs_d');
  S.at(14.9, () => { seen.before = S.value('p1_sound'); });
  sh(15.0, VB.PLAY);
  S.at(15.6, () => { seen.after = S.value('p1_sound'); });
  S.shot(15.6, 'u_stay');
  sh(19.0, VB.STOP); sh(19.5, VB.STOP);
  S.button(21.5, VB.PLAY);
  S.at(22.0, () => { seen.next = ['p1_sound', 'p4_sound'].map(S.value); });
};
const rms = (L, R, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
export function check({ L, R, sr }) {
  const before = rms(L, R, sr, 13, 15), after = rms(L, R, sr, 16.5, 18.9), cleared = rms(L, R, sr, 20.7, 21.4), next = rms(L, R, sr, 22, 26);
  return { their_loops_stay: seen.before === 6 && seen.after === 6 && after > 0.6 * before && after < 1.6 * before, cleared: cleared < 0.01,
    then_the_next_one: seen.next[0] === 19 && seen.next[1] === 29 && next > 0.02, rms: [before, after, cleared, next].map((x) => x.toFixed(3)).join(' ') };
}
