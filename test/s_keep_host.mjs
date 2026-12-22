// 1.9.1: a project that was made against a DAW's transport. The first loop lies in the song where it was played (its top
// is a bar line of the song, not the project's start); the project is saved, opened by a firmware that starts afresh,
// and the DAW starts from the middle of another bar: every note of the loops still falls on the beat it had.
import { rms } from './an.mjs';
export const seconds = 33;
const BPM = 100, BPS = BPM / 60, A = { t: 1.0, end: 16.5, beat: 3.0 }, B = { t: 22.5, end: 99, beat: 9.5 };
const beatAt = (r, t) => r.beat + (t - r.t) * BPS;
export function host(t) {
  const r = t < 19 ? A : B, on = t >= r.t && t < r.end, beat = beatAt(r, Math.min(Math.max(t, r.t), r.end));
  return { playing: on, bpm: BPM, beat, bar_start: Math.floor(beat / 4) * 4 };
}
export default (S) => {
  const { VB } = S;
  S.param(0.1, 'midi_out', 1); S.param(0.1, 'mix_select', 1);
  // part 1: one bar, REC a little before beat 8 (t = 4.0) and again before beat 12: notes on beats 8, 9 and 10.5
  const play = (list, ch) => list.forEach(([b, n], i) => S.touch(A.t + (b - A.beat) / BPS + 0.004, ch + i, n, 0.25, { press: 0.6 }));
  S.button(3.95, VB.REC); play([[8, 60], [9, 64], [10.5, 67]], 1); S.button(6.3, VB.REC);
  // part 2: two bars, begun in the middle of one (a loop of its own may start anywhere)
  S.param(6.5, 'mix_select', 2);
  S.button(6.6, VB.REC); play([[13, 36], [15, 43], [18.5, 41]], 4); S.button(11.0, VB.REC);
  S.ev(17.5, 18, 0, 0);                                 // the DAW has stopped, and saves
  S.restart(19.0);
  S.stageShot(27, 'keep_host');
};
export function check({ L, R, sr, S }) {
  // note: the places it has in eight beats of the song, from what MIDI OUT sent while the DAW played
  const places = (r, t0, t1) => { const o = {}; S.midi_out.filter((m) => (m.st & 0xF0) === 0x90 && m.d2 > 0 && m.t >= t0 && m.t < t1).forEach((m) => { const b = beatAt(r, m.t) % 8; (o[m.d1] ??= []).push(b); }); return o; };
  const a = places(A, 11.6, 16.4), b = places(B, 22.5, 32.1);   // (one pass of the two bars before, two after)
  const apart = (x, y) => { const d = Math.abs(x - y) % 8; return Math.min(d, 8 - d); }, notes = Object.keys(a);
  const off = Math.max(...notes.flatMap((n) => (b[n] || [99]).map((x) => Math.min(...a[n].map((y) => apart(x, y))))), ...notes.flatMap((n) => a[n].map((x) => Math.min(...(b[n] || [99]).map((y) => apart(x, y))))));
  return { on_the_beat_they_had: off < 0.01, off_ms: +(off / BPS * 1000).toFixed(2), before: JSON.stringify(a), notes: notes.join(' '), all_notes: notes.length === 6 && notes.every((n) => b[n]?.length === 2 * a[n].length),
    silent_until_the_daw_starts: rms(L, R, sr, 19.1, 22.45) === 0 };
}
