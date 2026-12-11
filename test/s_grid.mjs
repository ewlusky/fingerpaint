// 1.4: FINGERPAINT GRID, our own program, loaded into the Lightpad's memory when it links (fm1/app/fpm_grid.c), the way
// NOISE drove the pad: never saved as its default; the pad runs it (PING -> PONG); the side button is FINGERPAINT's and
// light touches count (BTNM, SENS); every part its own screen (a kit: a colour a pad in the pad's memory; a melodic
// part: NOISE's gradient by pitch class, the root white) with a sweep when the part changes; a quick press of the side button is the next part; held, the
// pad is the sixteen effects (its own screen, 4 x 4) while a note rings on; a SCALE change recolours it; unplugged
// and back, it is loaded again.
export const seconds = 20;
export default (S) => {
  const lp = S.lightpad({ grid: true });
  const at = {};
  const snap = (t, name, more) => S.at(t, () => { at[name] = { cfg: { ...lp.cfg }, ran: lp.ran, events: lp.events.length, packets: lp.packets, ...(more ? more() : {}) }; });
  S.param(0.2, 'p1_sound', 27);                       // part 1: a kit
  S.note(0.3, 0, 60, 0.2);
  snap(4.0, 'loaded', () => ({ w12: S.lpHeapWord(12), w3: S.lpHeapWord(3), w20: S.lpHeapWord(20), sel: S.value('mix_select') }));
  S.lpButton(5.0, true); S.lpButton(5.1, false);      // a quick press: part 2 (SUB PRESS, 5 x 5)
  snap(5.8, 'quick', () => ({ sel: S.value('mix_select'), w12: S.lpHeapWord(12), w20: S.lpHeapWord(20) }));
  S.touch(6.5, 1, 60, 3.6, { press: 0.6 });           // a note rings on through what follows
  S.lpButton(7.0, true);                              // held: the effects
  snap(7.25, 'held', () => ({ w6: S.lpHeapWord(6), w12: S.lpHeapWord(12) }));
  S.touch(7.3, 2, 36 + 10, 1.0, { press: 0.95 });     // the square of LOWPASS (from the bottom left), pressed hard
  S.lpButton(8.6, false);
  snap(9.2, 'after', () => ({ sel: S.value('mix_select') }));
  const words = () => ({ words: Array.from({ length: 25 }, (_, i) => S.lpHeapWord(i)) });
  snap(9.6, 'pre_scale', words);
  S.param(9.7, 'scale', 0);                           // SCALE: the pads' notes change, and their colours where they are
  snap(10.6, 'scale', words);
  S.at(11.0, () => { lp.mute = true; });              // unplugged
  snap(15.4, 'gone');
  S.at(15.5, () => { lp.mute = false; lp.cfg[2] = 1; lp.cfg[0] = 1; lp.cfg[1] = 1; lp.mem.fill(0); lp.ran = false; lp.api = 0; });
  snap(19.5, 'back', () => ({ begun: lp.apiBegun }));
  S.check = at;
  S.shot(7.6, 'grid_fx_layer');
};
export function check({ S, L, R, sr }) {
  const a = S.check, lp = S.lp, ev = lp.events;
  const evs = (name, t0, t1) => ev.filter((e) => e.name === name && e.t >= t0 && e.t < t1);
  const own = (w) => (w >>> 31) === 1, rgb = (w) => w & 0xffffff;
  // the held note's brightness: high-passed energy over all energy, while LOWPASS is held and after
  const bright = (t0, t1) => { let hp = 0, all = 0, p = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { const x = L[i] + R[i]; hp += (x - p) * (x - p); all += x * x; p = x; } return hp / Math.max(1e-12, all); };
  const bLow = bright(7.7, 8.2), bOpen = bright(8.9, 9.4);
  const l = a.loaded || {}, q = a.quick || {}, h = a.held || {}, af = a.after || {}, b = a.back || {};
  return {
    loaded_and_runs: l.ran === true && lp.saved === 0,
    never_saved_as_default: lp.saved === 0,
    button_is_ours_light_touch: evs('BTNM', 0, 5).some((e) => e.b === 0) && evs('SENS', 0, 5).some((e) => e.b === 3),
    kit_screen_own_colours: own(l.w12 >>> 0) && own(l.w3 >>> 0) && rgb(l.w12) !== rgb(l.w3) && (l.w20 >>> 0) === 0,
    quick_press_next_part: q.sel === 2 && evs('SCRN', 5.0, 5.8).some((e) => e.b === 3),
    // melodic, as NOISE: the root (the bottom left pad, C) white, the others the part's gradient by pitch class
    melodic_colours: evs('COLR', 5.0, 5.8).length >= 3 && own(q.w20 >>> 0) && rgb(q.w20) === 0xffffff && own(q.w12 >>> 0) && rgb(q.w12) !== 0xffffff && rgb(q.w12) !== 0x373744,
    held_fx_grid_4x4: (h.cfg || {})[20] === 4,
    held_fx_screen: own(h.w6 >>> 0) && ((h.w6 >>> 24) & 7) === 1 && evs('SCRN', 7.0, 7.3).some((e) => e.b === 0),
    lowpass_while_held: +(bLow / bOpen).toFixed(3), lowpass_heard: bLow < bOpen * 0.7,
    let_go_back_same_part: af.sel === 2 && (af.cfg || {})[20] === 5 && evs('SCRN', 8.6, 9.2).some((e) => e.b === 1),
    back_loaded_again: b.ran === true && b.begun >= 2,
    // a SCALE (or KEY) change recolours the pads where they are: no sweep (it used to stay on the old scale)
    scale_recolours: (a.pre_scale || {}).words && a.scale.words.some((w, i) => w !== a.pre_scale.words[i]) && evs('SCRN', 9.7, 10.6).length === 0,
  };
}
