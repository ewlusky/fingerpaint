// 1.9: the second and the third demo. SHIFT + PLAY (or the button beside the tempo, on the display in the mode's place)
// while the loops are still a demo's own plays the next one: its sounds, its knobs, its mix, its loops in the place of
// the ones before; when all three have been heard the first comes round again.
export const seconds = 64;
const T2 = 2.056, T3 = 36.056;                                     // where they begin
const seen = {};
export default (S) => {
  const { VB } = S;
  S.button(0.5, VB.PLAY);                                          // the first
  S.at(1.9, () => { seen.one = ['p1_sound', 'p3_octave', 'mix_1_level'].map(S.value); });
  S.down(2.0, VB.SHIFT); S.button(2.05, VB.PLAY, 0.05); S.up(2.15, VB.SHIFT);
  S.at(2.4, () => { seen.two = ['p1_sound', 'p2_sound', 'p3_sound', 'p4_sound', 'p3_octave', 'mix_1_level'].map(S.value); });
  S.shot(3.0, 'b_chords'); S.stageShot(6.0, 'bs_chords'); S.shot(9.0, 'b_drums'); S.shot(15.0, 'b_bass'); S.stageShot(22.5, 'bs_lead'); S.shot(22.5, 'b_lead');
  S.shot(32.3, 'b_turn'); S.shot(35.5, 'b_done'); S.stageShot(35.5, 'bs_done');
  S.stage(36.05, 0, 840, 28); S.stage(36.1, 2, 840, 28);           // the third by the stage's button
  S.at(36.4, () => { seen.three = ['p1_sound', 'p2_sound', 'p3_sound', 'p4_sound', 'mix_1_level'].map(S.value); });
  S.shot(37.5, 'c_drums'); S.stageShot(41.0, 'cs_bass'); S.stageShot(44.5, 'cs_chords'); S.stageShot(49.0, 'cs_voice'); S.shot(49.0, 'c_voice');
  S.stageShot(57.0, 'cs_fx'); S.shot(61.5, 'c_done'); S.stageShot(61.5, 'cs_done');
  S.at(60.0, () => { seen.at60 = S.padLight(5); });
  S.touchscreen(62.5, 0, 425, 20); S.touchscreen(62.55, 2, 425, 20);   // the display's button: the first again
  S.at(63.0, () => { seen.again = ['p1_sound', 'p4_sound', 'p3_octave'].map(S.value); });
};
// how much of a window is one note: its fundamental against the ones a semitone off
const tone = (x, sr, a, n, f) => { let c = 0, s = 0; const i0 = Math.floor(a * sr), N = Math.floor(n * sr); for (let i = 0; i < N; i++) { const w = 0.5 - 0.5 * Math.cos(2 * Math.PI * i / N), p = 2 * Math.PI * f * i / sr; c += w * x[i0 + i] * Math.cos(p); s += w * x[i0 + i] * Math.sin(p); } return Math.hypot(c, s) / N; };
const hz = (m) => 440 * 2 ** ((m - 69) / 12);
const highs = (x, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { const d = x[i] - x[i - 1]; q += d * d; n++; } return Math.sqrt(q / Math.max(1, n)); };
export function check({ L, R, sr }) {
  const M = Float32Array.from(L, (v, i) => 0.5 * (v + R[i]));
  const there = (at, notes) => notes.every((n) => { const f = tone(M, sr, at, 0.5, hz(n)); return f > 2 * tone(M, sr, at, 0.5, hz(n - 1)) && f > 2 * tone(M, sr, at, 0.5, hz(n + 1)); });
  const chords = [[0.7, [56, 63, 67, 72]], [2.1, [55, 63, 67, 70]], [3.6, [53, 63, 68, 72]], [5.2, [58, 62, 65, 70]]].map(([t, n]) => there(T2 + t, n));
  const q = 60 / 132 / 4, swing = (s) => 0.006 + q * s + (s & 1 ? 0.019 : 0), hit = [0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 14, 15].map((s) => highs(M, sr, T3 + swing(s) - 0.003, T3 + swing(s) + 0.02) / highs(M, sr, T3 + swing(s) - 0.03, T3 + swing(s) - 0.008));
  const eq = (a, b) => a.length === b.length && a.every((v, i) => Math.abs(v - b[i]) < 1e-3);
  return { four_chords_by_gliding: chords.every(Boolean), the_kit_in_time: hit.slice(1).every((h) => h > 2),
    its_sounds_and_mix: eq(seen.one, [6, 1, 0.8]) && eq(seen.two, [19, 7, 14, 29, 0, 0.52]) && eq(seen.three, [4, 9, 24, 28, 0.85]), the_first_again: eq(seen.again, [6, 27, 1]),
    detail: `${chords} | ${hit.map((h) => h.toFixed(1)).join(' ')} | ${JSON.stringify(seen)}` };
}
