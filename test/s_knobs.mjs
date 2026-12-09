// 1.3.3: the knobs a knob audit found doing next to nothing have a job (in the middle each is as it was):
// ATTACK on a kit (left: a harder hit, right: it fades in), SPACE on a dry bass (past the middle: a room of its own),
// DEPTH past the middle in REPEAT and REVERSE (an octave lower at the right). 1.3.3 also: PUMP's DEPTH (left: a light
// dip, right: the full pump) and the master REVERB as the room's size (right: a bigger room with a longer tail).
// And a finger's pressure on a pitch effect: a press as one plays leaves REPEAT in tune, a firm one drops an octave.
export const seconds = 38;
export default (S) => {
  const { VB } = S;
  // a kit's hit at ATTACK 0, 0.5 and 1
  S.param(0.2, 'mix_select', 4);
  [[0.3, 0], [1.2, 0.5], [2.2, 1]].forEach(([t, a]) => { S.param(t, 'p4_attack', a); S.touch(t + 0.3, 1, 36, 0.15, { vel: 0.9, press: 0.1 }); S.mark(t + 0.3, 'hit' + a); });
  // SUB PRESS (no echo, almost no room of its own) at SPACE 0.5 and 1: what rings after the note
  S.param(3.2, 'mix_select', 2);
  S.param(3.2, 'p2_space', 0.5); S.touch(3.5, 1, 48, 0.5, { press: 0.5 });
  S.param(5.6, 'p2_space', 1.0); S.touch(6.0, 1, 48, 0.5, { press: 0.5 });
  // SAW HERO held; REPEAT 1/4 (FX page, F2) and REVERSE (F3) at DEPTH 0.5, then 1
  S.param(8.2, 'mix_select', 3); S.button(8.3, VB.K5);
  S.touch(8.5, 1, 60, 6.0, { press: 0.5 });
  S.param(8.6, 'fx_depth', 0.5); S.down(9.0, VB.F2); S.up(10.0, VB.F2);
  S.param(10.5, 'fx_depth', 1.0); S.down(11.0, VB.F2); S.up(12.0, VB.F2);
  S.param(12.2, 'fx_depth', 0.5); S.down(12.5, VB.F3); S.up(13.2, VB.F3);
  S.param(13.3, 'fx_depth', 1.0); S.down(13.5, VB.F3); S.up(14.2, VB.F3);
  // SAW HERO held again; PUMP (F6 = the picked effect) at DEPTH 0, then 1
  S.param(14.8, 'fx_pick', 13); S.param(14.8, 'fx_depth', 0.0);
  S.touch(15.0, 1, 60, 4.2, { press: 0.5 });
  S.down(15.4, VB.F6); S.up(16.9, VB.F6);
  S.param(17.1, 'fx_depth', 1.0); S.down(17.4, VB.F6); S.up(18.9, VB.F6);
  S.param(19.0, 'fx_depth', 0.5);
  // GLASS KEYS, a short note at REVERB 0.5 and at 1: the room after it
  S.param(20.0, 'mix_select', 1);
  S.param(20.0, 'reverb', 0.5); S.touch(20.5, 1, 72, 0.2, { vel: 0.9, press: 0.3 });
  S.param(23.0, 'reverb', 1.0); S.touch(23.5, 1, 72, 0.2, { vel: 0.9, press: 0.3 });
  S.param(26.5, 'reverb', 0.5);
  // SHAPE FX: SAW HERO held on the keys, a finger on REPEAT 1/4 (the surface's third pad) at a playing press, then firm
  S.param(27.0, 'mode', 3); S.param(27.0, 'keys_part', 3); S.param(27.0, 'fx_depth', 0.5);
  S.key(27.3, 12, 10.0);
  S.touch(28.6, 2, 48 + 2, 1.5, { press: 0.05 });
  S.touch(30.6, 3, 48 + 2, 1.5, { press: 0.45 });
  S.touch(32.6, 4, 48 + 2, 1.5, { press: 0.95 });
  // a hard strike: the pressure starts at 0.95 for 30 ms and settles at a playing press (not a firm press)
  S.touch(34.6, 5, 48 + 2, 1.5, { press: (x) => (x * 1.5 < 0.03 ? 0.95 : 0.45) });
};
export function check({ L, R, sr }) {
  const at = (t) => Math.floor(t * sr);
  const peak = (a, b) => { let p = 0; for (let i = a; i < b; i++) p = Math.max(p, Math.abs(L[i]), Math.abs(R[i])); return p; };
  const rms = (t0, t1) => { let q = 0, n = 0; for (let i = at(t0); i < at(t1); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
  const zcr = (t0, t1) => { let z = 0; for (let i = at(t0) + 1; i < at(t1); i++) if ((L[i - 1] < 0) !== (L[i] < 0)) z++; return z / (t1 - t0); };
  const db = (a, b) => +(20 * Math.log10(Math.max(a, 1e-9) / Math.max(b, 1e-9))).toFixed(1);
  // a hit: its first 4 ms against the next 25 ms, from where it starts
  const hit = (t) => { let o = at(t); while (o < at(t + 0.1) && Math.abs(L[o]) < 1e-3) o++; return db(peak(o, o + at(0.004)), peak(o + at(0.01), o + at(0.035))); };
  const hard = hit(0.6), mid = hit(1.5), soft = hit(2.5);
  const tailLo = rms(4.4, 5.4), tailHi = rms(6.9, 7.9);
  // PUMP: how far the level swings within a beat (10 ms windows), and the room late after a note
  const swing = (t0, t1) => { let lo = 1e9, hi = 0; for (let t = t0; t < t1 - 0.01; t += 0.01) { const v = rms(t, t + 0.01); lo = Math.min(lo, v); hi = Math.max(hi, v); } return db(hi, lo); };
  const pumpLight = swing(15.6, 16.8), pumpFull = swing(17.6, 18.8);
  const roomMid = rms(21.7, 22.7), roomBig = rms(24.7, 25.7);
  // the pitch (autocorrelation, 80 ms windows, the median of ten): a repeat's zero crossings follow its slice's tone
  const f0 = (t0) => { const fs = [], lo = Math.floor(sr / 1000), hi = Math.floor(sr / 50), w = at(0.08);
    for (let t = t0; t < t0 + 0.95; t += 0.1) { const o = at(t); let best = -1e9, bk = lo;
      for (let k = lo; k < hi; k++) { let c = 0; for (let i = 0; i < w - k; i++) c += (L[o + i] + R[o + i]) * (L[o + i + k] + R[o + i + k]); if (c > best) { best = c; bk = k; } }
      fs.push(sr / bk); }
    fs.sort((a, b) => a - b); return fs[5]; };
  const f0w = (t0, t1) => { const fs = [], lo = Math.floor(sr / 1000), hi = Math.floor(sr / 50), w = at(0.03);   // short windows, the lowest
    for (let t = t0; t < t1; t += 0.01) { const o = at(t); let best = -1e9, bk = lo;
      for (let k = lo; k < hi; k++) { let c = 0; for (let i = 0; i < w - k; i++) c += (L[o + i] + R[o + i]) * (L[o + i + k] + R[o + i + k]); if (c > best) { best = c; bk = k; } }
      fs.push(sr / bk); }
    return Math.min(...fs); };
  const st = (a, b) => +(12 * Math.log2(a / b)).toFixed(1);
  const held = f0(27.4), plain = f0(28.9), pressed = f0(30.9), firm = f0(32.9), struck = f0(34.9);
  const blip = f0w(34.6, 34.75);
  const rptMid = zcr(9.3, 9.9), rptPush = zcr(11.3, 11.9), revMid = zcr(12.75, 13.15), revPush = zcr(13.75, 14.15);
  return {
    kit_onset_db_hard_mid_soft: [hard, mid, soft].join(' / '),
    kit_attack_left_harder: hard > mid + 1.5,
    kit_attack_right_softer: soft < mid - 3,
    bass_room_db_space_1_vs_half: db(tailHi, tailLo),
    bass_space_gives_room: db(tailHi, tailLo) > 6,
    repeat_zcr_mid_push: `${rptMid.toFixed(0)} / ${rptPush.toFixed(0)}`,
    repeat_push_goes_lower: rptPush < 0.8 * rptMid,
    reverse_zcr_mid_push: `${revMid.toFixed(0)} / ${revPush.toFixed(0)}`,
    reverse_push_goes_lower: revPush < 0.8 * revMid,
    pump_swing_db_depth_0_1: `${pumpLight} / ${pumpFull}`,
    pump_level_db_depth_0_vs_1: db(rms(15.6, 16.8), rms(17.6, 18.8)),
    pump_depth_heard: pumpFull > pumpLight + 6 && db(rms(15.6, 16.8), rms(17.6, 18.8)) > 4,
    room_late_db_reverb_1_vs_half: db(roomBig, roomMid),
    reverb_right_bigger_room: db(roomBig, roomMid) > 9,
    press_semitones_light_pressed_firm: `${st(plain, held)} / ${st(pressed, held)} / ${st(firm, held)}`,
    press_leaves_repeat_in_tune: Math.abs(st(pressed, held)) < 1 && Math.abs(st(plain, held)) < 1,
    firm_press_drops_octave: st(firm, held) < -10.5 && st(firm, held) > -13.5,
    struck_semitones_after_lowest: `${st(struck, held)} / ${st(blip, held)}`,
    hard_strike_no_octave: Math.abs(st(struck, held)) < 1 && st(blip, held) > -6,
  };
}
