// 1.8.1: a ROLI device that is not a Lightpad on the MIDI out and in: a LUMI Keys or a ROLI Piano M (serial LKB). It
// answers ROLI's BLOCKS SysEx as a Lightpad does and keeps what it is sent in its own memory (its transpose, mode,
// octave, scale and sensitivities). FINGERPAINT asks it who it is (ROLI's topology request: a question, nothing on it
// changes), hears LKB, and leaves it exactly as it is: no setting, no API mode, no program; its keys play as a
// keyboard's. (A Lightpad M answers LPM and is set up as before: s_lightpad, s_grid.)
export const seconds = 12;
export default (S) => {
  const lp = S.lightpad({ serial: 'LKB0123456789ABC', grid: true, cfg: { 5: 3, 20: 0 } });   // (its own transpose: 3)
  const at = {};
  S.note(0.3, 0, 60, 0.4);                           // its keys: MIDI comes in, so FINGERPAINT asks who is there
  S.note(4.0, 0, 64, 0.6);
  S.note(8.0, 0, 67, 0.6);
  S.at(11.8, () => { at.topos = lp.topos; at.asks = lp.asks; });
  S.check = at;
};
export function check({ S, L, R, sr }) {
  const a = S.check, lp = S.lp, rms = (t0, t1) => { let q = 0, n = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
  return {
    asked_who_it_is: a.topos >= 3,
    no_setting_sent: lp.sets.length === 0,
    its_transpose_kept: lp.cfg[5] === 3,
    no_api_mode: lp.apiBegun === 0 && lp.api === 0,
    no_program: lp.packets === 0 && lp.events.length === 0,
    never_saved: lp.saved === 0,
    bad_checksums: lp.bad || 0,
    keys_play: rms(4.05, 4.5) > 0.004 && rms(8.05, 8.5) > 0.004,
  };
}
