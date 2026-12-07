// the demo taken over: PLAY, then a key during the bass. The bass's half-made take goes, the drum loop stays and is
// the player's; STOP stops it, PLAY plays it from the top (no second demo: there is a loop now).
export const seconds = 22;
const rms = (L, R, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
export default (S) => {
  const { VB } = S;
  S.button(0.5, VB.PLAY);
  S.key(6.0, 12, 0.3, 0.8);                                        // a key: the player takes over
  S.shot(6.4, 't_taken'); S.shot(9.0, 't_drums_only'); S.stageShot(9.0, 'ts_drums_only');
  S.button(12.0, VB.STOP);
  S.button(15.0, VB.PLAY);
  S.shot(16.0, 't_again');
};
export function check({ L, R, sr }) {
  const drums1 = rms(L, R, sr, 1, 4.4), drums2 = rms(L, R, sr, 8.6, 11.9), stopped = rms(L, R, sr, 13.5, 14.9), again = rms(L, R, sr, 15.2, 18.5);
  return { drums_stay: drums2 > 0.02, only_the_drums: drums2 < drums1 * 1.6, stop_stops: stopped < 0.003, play_from_the_top: again > 0.02 && again < drums1 * 1.6,
    rms: [drums1, drums2, stopped, again].map((x) => x.toFixed(3)).join(' ') };
}
