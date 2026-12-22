// 1.9.1: what was played stays with a DAW's project. The host says that it saves (VIBE_EV_SAVE, here while everything
// plays), the firmware starts afresh with the store as it was then: two parts' loops (one with a layer on top, one twice
// as long), a painted field, a latched effect and a latched zone of the FX PAD are back, stopped. Nothing sounds before
// PLAY; then every note comes where it came before (MIDI OUT has them all) and as loud; the layer is there to be undone.
// A demo that plays is not kept, and once everything is cleared the file is gone.
import { rms } from './an.mjs';
export const seconds = 56;
const ZX = (a) => Math.round(20 + a * 500 * 7 / 15), ZY = (b) => Math.round(14 + (1 - b) * 500 * 7 / 15);   // zone 1 on the canvas
const FILE = 'fingerpaint.loops';
export default (S) => {
  const { VB } = S, at = {};
  const SAVE = (t) => S.ev(t, 18, 0, 0);
  const phrase = (t0, ch0, notes, step, len, o) => notes.forEach((n, i) => S.touch(t0 + i * step, ch0 + (i % 6), n, len, o));
  S.param(0.1, 'midi_out', 1);                         // ALL PARTS: what the loops and the field play goes out too
  S.param(0.1, 'mix_select', 1); S.param(0.1, 'p3_sound', 2); S.param(0.1, 'p3_stay', 5);   // part 3: MALLETS, ALWAYS
  // part 1: a loop of 2 s and a layer on top of it; part 2: four seconds
  S.button(1.0, VB.REC); phrase(1.02, 1, [60, 63, 67, 70], 0.5, 0.35, { press: 0.6 }); S.button(3.0, VB.REC);
  S.button(5.0, VB.REC); phrase(5.27, 7, [72, 75, 72, 79], 0.5, 0.2, { press: 0.8, bend: (x) => x * 0.5 }); S.button(7.0, VB.REC);
  S.param(8.5, 'mix_select', 2);
  S.button(9.0, VB.REC); phrase(9.02, 1, [36, 36, 39, 41, 43, 43, 41, 39], 0.5, 0.4, { press: (x) => 1 - x * 0.5 }); S.button(12.9, VB.REC);
  // part 3: a field of three notes
  S.param(13.5, 'mix_select', 3); S.param(13.5, 'mode', 4);
  [84, 87, 91].forEach((n, i) => S.touch(13.6 + i * 0.5, 1 + i, n, 0.4, { press: 0.7 }));
  // the FX PAD's first zone latched (a double-click), and HIPASS (a double tap on pad 12)
  S.pad(15.0, 11, 0.05); S.pad(15.15, 11, 0.05);
  S.param(15.4, 'mode', 5);
  S.stage(15.5, 0, ZX(0.6), ZY(0.5)); S.stage(15.55, 2, ZX(0.6), ZY(0.5));
  S.stage(15.65, 0, ZX(0.6), ZY(0.5)); S.stage(15.8, 2, ZX(0.6), ZY(0.5));
  S.param(16.0, 'mode', 0);
  SAVE(17.0); S.at(17.1, () => { at.size = S.files.get(FILE)?.length ?? 0; });
  // the first player's: from the top once more
  S.button(17.5, VB.STOP); S.button(19.5, VB.PLAY); S.mark(19.5, 'before');
  S.stageShot(24.4, 'keep_before');
  // the project is opened: the same from its top
  S.restart(28.0);
  S.shot(28.5, 'keep_opened'); S.stageShot(28.5, 'keep_opened_stage');
  S.button(30.0, VB.PLAY); S.mark(30.0, 'after'); S.at(34.8, () => { at.hipass = S.padLight(11); });
  S.stageShot(34.9, 'keep_after');
  // part 1's layer is there to be taken away (F2) and brought back (F3)
  S.param(38.4, 'mix_select', 1); S.button(38.5, VB.F2);
  S.button(42.4, VB.F3);
  // saved again as it stands, stopped: the same file but for its clock
  S.button(46.5, VB.STOP); SAVE(47.0); S.at(47.1, () => { at.again = S.files.get(FILE)?.length ?? 0; });
  // cleared: nothing is kept, and the next start offers the demo, which is not kept either
  S.down(47.5, VB.SHIFT); S.button(47.6, VB.STOP); S.button(47.9, VB.STOP); S.up(48.1, VB.SHIFT);
  S.down(48.2, VB.SHIFT); S.button(48.22, VB.F5); S.up(48.4, VB.SHIFT);
  SAVE(48.6); S.at(48.7, () => { at.cleared = !S.files.has(FILE); });
  S.restart(49.0); S.button(50.0, VB.PLAY); S.stageShot(51.4, 'keep_demo');
  SAVE(54.0); S.at(54.1, () => { at.demo = !S.files.has(FILE); });
  S.check = at;
};
export function check({ L, R, sr, S }) {
  const a = S.check;
  const ons = (t0, t1) => S.midi_out.filter((m) => (m.st & 0xF0) === 0x90 && m.d2 > 0 && m.t >= t0 && m.t < t1).map((m) => ({ t: m.t - t0, n: m.d1, v: m.d2 })).sort((x, y) => x.n - y.n || x.t - y.t);
  const A = ons(19.5, 27.4), B = ons(30.0, 37.9), U = ons(39.0, 42.3), Z = ons(43.0, 46.4), LAYER = [72, 75, 79], has = (M) => M.some((m) => LAYER.includes(m.n));
  const off = Math.max(...A.map((x, i) => Math.abs(x.t - (B[i]?.t ?? 9))));
  const db = (t) => 20 * Math.log10(rms(L, R, sr, t, t + 0.25) + 1e-4), far = Math.max(...[...Array(28)].map((_, k) => Math.abs(db(19.5 + k * 0.25) - db(30.0 + k * 0.25))));
  return {
    saved: a.size > 1000, silent_until_play: rms(L, R, sr, 28.05, 29.95) === 0,
    every_note_again: A.length > 60 && A.length === B.length && A.every((x, i) => x.n === B[i].n && x.v === B[i].v) && off < 0.004, notes: A.length, off_ms: +(off * 1000).toFixed(2),
    as_loud_each_quarter_second: far < 1.5, far_db: +far.toFixed(2), hipass_latched_again: a.hipass === 1,
    the_layer_undone: has(B) && !has(U), and_back: has(Z), saved_again_the_same_size: a.again === a.size, bytes: a.size,
    cleared_nothing_is_kept: a.cleared, a_demo_is_not_kept: a.demo && rms(L, R, sr, 51, 54) > 0.02,
  };
}
