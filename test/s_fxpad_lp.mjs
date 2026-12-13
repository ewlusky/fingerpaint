// 1.8: the FX PAD on a ROLI Lightpad that FINGERPAINT set up: the pad is one pad (1 x 1) with a glide of 48 and its
// slide from the bottom, so a finger's glide is where it is across and its slide where it is up; FINGERPAINT GRID (5)
// shows the four zones in their effects' colours ('XYZ' 1 in word 24), a latched zone pulsing with its place lit.
// A finger in the top left (FILTER, at its left) darkens the chord; a double tap in the bottom right latches SPACE;
// SHIFT + F5 lets it go.
export const seconds = 10;
export default (S) => {
  const { VB } = S;
  const lp = S.lightpad({ grid: true });
  const at = {};
  const words = () => Array.from({ length: 25 }, (_, i) => S.lpHeapWord(i));
  const snap = (t, name) => S.at(t, () => { at[name] = { cfg: { ...lp.cfg }, ran: lp.ran, w: words() }; });
  // a finger on the 1 x 1 pad as the pad sends it: u, v 0..1 across and up (glide (2u - 1) x 12 of 48, slide 127 v)
  let ch = 1;
  const finger = (t, u, v, len, z = 0.5) => {
    const c = ch++, pb = Math.round(8192 + (2 * u - 1) * 12 / 48 * 8192), cc = Math.round(127 * v);
    S.midi(t - 0.0003, 0xE0 | c, pb & 127, pb >> 7); S.midi(t - 0.0002, 0xB0 | c, 74, cc); S.midi(t - 0.0001, 0xD0 | c, Math.round(127 * z * 0.4));
    S.midi(t, 0x90 | c, 36, 100);
    for (let tt = t + 0.01; tt < t + len; tt += 0.01) S.midi(tt, 0xD0 | c, Math.round(127 * z));
    S.midi(t + len, 0x80 | c, 36, 64);
  };
  S.param(0.1, 'p1_sound', 12);                       // SAW HERO
  S.param(0.2, 'mode', 5);                            // FX PAD
  S.note(0.3, 0, 60, 0.2);
  snap(4.0, 'set');
  for (const k of [0, 4, 7]) S.key(4.2, k, 5.6, 0.7);
  finger(5.0, 0.06, 0.75, 1.0);                       // top left: FILTER, at its left
  S.shot(5.5, 'fxpad_lp_display');
  finger(6.6, 0.8, 0.2, 0.05); finger(6.75, 0.8, 0.2, 0.4);   // a double tap in the bottom right: SPACE latched
  snap(7.6, 'latched');
  S.down(8.0, VB.SHIFT); S.button(8.02, VB.F5); S.up(8.15, VB.SHIFT);
  snap(8.8, 'let_go');
  S.check = at;
};
export function check({ S, L, R, sr }) {
  const a = S.check, s = a.set || {}, l = a.latched || {}, g = a.let_go || {};
  const bright = (t0, t1) => { let hp = 0, all = 0, p = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { const x = L[i] + R[i]; hp += (x - p) * (x - p); all += x * x; p = x; } return hp / Math.max(1e-12, all); };
  const open0 = bright(4.4, 4.95), held = bright(5.3, 5.95);
  const own = (w) => (w >>> 31) === 1, look = (w) => (w >>> 24) & 7, rgb = (w) => w & 0xffffff;
  const sw = s.w || [], lw = l.w || [], gw = g.w || [];
  return {
    pad_runs_grid: s.ran === true,
    one_pad_glide_48_slide_from_bottom: (s.cfg || {})[20] === 1 && (s.cfg || {})[3] === 48 && (s.cfg || {})[7] === 0,
    screen_is_zones: (sw[24] >>> 0) === 0x58595A01 && own(sw[0] >>> 0) && rgb(sw[0]) === 0xFFE82C && look(sw[0]) === 1 && rgb(sw[3]) === 0xF461DD,
    open: +open0.toFixed(4), held: +held.toFixed(4),
    finger_top_left_is_filter: held < open0 * 0.5,
    double_tap_latches_space: look(lw[3] >>> 0) === 3 && own(lw[7] >>> 0) && look(lw[0] >>> 0) === 1,
    shift_f5_lets_go: look(gw[3] >>> 0) === 1 && (gw[7] >>> 0) === 0,
  };
}
