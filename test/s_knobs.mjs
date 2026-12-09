// 1.3.3: the knobs a knob audit found doing next to nothing have a job (in the middle each is as it was):
// ATTACK on a kit (left: a harder hit, right: it fades in), SPACE on a dry bass (past the middle: a room of its own),
// DEPTH past the middle in REPEAT and REVERSE (an octave lower at the right).
export const seconds = 15;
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
  };
}
