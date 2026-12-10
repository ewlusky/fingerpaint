// 1.3: a ROLI Lightpad on the MIDI out and in, as Evan's was left (MPE on one channel, 4 x 4, ROLI's sensitivities).
// FINGERPAINT has to find it, set it up (MPE 2-16, bend 48, slide from the touch, PAD FEEL, the part's grid, key and
// scale), follow its side button to the next part, keep it in step with SETUP, notice when it goes and set it up again
// when it is back. Also: CC 64 sustain keeps a finger that let go ringing until it comes up.
export const seconds = 19;
export default (S) => {
  const lp = S.lightpad();
  const at = {};
  const snap = (t, name) => S.at(t, () => { at[name] = { ...lp.cfg, sets: lp.sets.length, asks: lp.asks }; });
  S.note(0.3, 0, 60, 0.3);                           // a finger while the pad is still on one channel
  snap(3.0, 'setup');
  S.param(3.2, 'p1_sound', 27);                      // part 1 becomes a kit: the pad goes 4 x 4
  snap(4.6, 'kit');
  S.side(5.0); snap(5.9, 'side1');                   // the side button: part 2 (SUB PRESS, 5 x 5)
  S.at(5.9, () => { at.sel1 = S.value('mix_select'); });
  S.side(6.2); snap(7.0, 'side2');                   // and again: part 3 (SAW HERO)
  S.at(7.0, () => { at.sel2 = S.value('mix_select'); });
  S.param(7.1, 'pad_feel', 2); snap(7.9, 'firm');
  S.param(8.0, 'key', 2); snap(8.8, 'key');
  S.param(9.0, 'mpe', 2); snap(9.8, 'mpeoff');
  S.param(9.9, 'mpe', 0); snap(10.6, 'mpeon');
  S.at(10.7, () => { lp.mute = true; });             // the pad goes quiet (unplugged)
  // sustain: a short finger under CC 64 rings on until the pedal comes up
  S.midi(11.0, 0xB0, 64, 127);
  S.touch(11.2, 1, 60, 0.3, { press: 0.6 });
  S.midi(13.0, 0xB0, 64, 0);
  S.at(15.4, () => { at.goneSets = lp.sets.length; lp.mute = false; lp.cfg[2] = 1; lp.cfg[0] = 1; lp.cfg[1] = 1; });   // back, as it was left
  snap(18.8, 'back');
  S.check = at;
  S.button(18.6, S.VB.K6); S.shot(18.9, 'lightpad_setup');
};
export function check({ S, L, R, sr }) {
  const a = S.check, rms = (t0, t1) => { let q = 0, n = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
  const s = a.setup || {}, k = a.kit || {};
  const ringing = rms(12.4, 12.9), after = rms(14.2, 14.7);
  const backIds = new Set(S.lp.sets.filter((x) => x.t > 15.4).map((x) => x.id));
  return {
    asked: S.lp.asks > 0, bad_checksums: S.lp.bad || 0,
    set_mpe_2_16: s[2] === 1 && s[0] === 2 && s[1] === 16,
    set_bend_48_slide_rel: s[3] === 48 && s[6] === 74 && s[7] === 2,
    set_feel_soft: s[10] === 127 && s[13] === 40 && s[14] === 127,     // (lower press = more sensitive on the Lightpad)
    set_grid_5_in_key: s[20] === 5 && s[23] === 1 && s[22] === 5 && s[5] === 0 && s[4] === 0,
    kit_4x4: k[20] === 4 && k[23] === 0,
    side_next_part: a.sel1 === 2 && a.sel2 === 3,
    side_grid_back: (a.side1 || {})[20] === 5 && (a.side2 || {})[20] === 5,
    feel_firm: (a.firm || {})[10] === 127 && (a.firm || {})[13] === 100 && (a.firm || {})[14] === 72,
    key_to_pad: (a.key || {})[5] === 2,
    mpe_off_single: (a.mpeoff || {})[2] === 2 && (a.mpeon || {})[2] === 1,
    quiet_while_gone: a.goneSets === S.lp.sets.filter((x) => x.t <= 15.4).length,
    set_again_when_back: backIds.size >= 15 && (a.back || {})[0] === 2 && (a.back || {})[1] === 16,
    sustain_rings: +ringing.toFixed(4), sustain_lets_go: +after.toFixed(4), sustain_ok: ringing > 0.004 && after < ringing / 4,
  };
}
