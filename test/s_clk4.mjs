// 1.7: CLK IN from a clock of 24 a quarter (a MIDI clock's rate, as some modulars send it) at 128 BPM. Before there is a
// loop, a FIELD of a kick and a hat painted into part 1 plays on its own, in eighths: each of its notes on an eighth of
// the clock (TEMPO says 120: the clock's 128 is what counts). REC at 12 s writes the field down as the first loop
// (whole bars of 128), which then plays on the clock's eighths too. MIDI OUT (all parts) says when each note begins.
export const seconds = 30;
const T0 = 1.0, P = 60 / 128 / 24, E = 12 * P;      // a pulse; an eighth
const pulses = []; { for (let t = T0; t < 29.5; t += P) pulses.push(t); }
export default (S) => {
  const { VB } = S;
  for (let i = 0; i < 4; i++) S.button(0.1 + i * 0.15, VB.F1);   // DUO > PAINT > SHAPE > SHAPE FX > FIELD
  S.param(0.05, 'p1_sound', 27); S.param(0.05, 'p1_stay', 5); S.param(0.05, 'midi_out', 1);
  pulses.forEach((t, i) => S.ev(t, 7, 0, 1, i ? t - pulses[i - 1] : 0));
  S.touch(2.0, 1, 36, 0.5, { press: 0.8 }); S.touch(2.7, 2, 42, 0.4, { press: 0.6 });
  S.button(T0 + 47 * E, VB.REC); S.button(T0 + 62 * E, VB.REC);   // (on an eighth: the field's note that rings as REC comes is
                                                                  // written down where REC came)
  S.shot(6.0, 'c24_field'); S.stageShot(6.0, 'c24_field_stage');
};
export function check({ S }) {
  const ons = S.midi_out.filter((m) => (m.st & 0xF0) === 0x90 && m.d2 > 0).map((m) => m.t);
  const off = (t) => { const k = Math.round((t - T0) / E); return t - (T0 + k * E); };   // to the nearest eighth of the clock
  const field = ons.filter((t) => t > 4.0 && t < 11.5).map(off), loop = ons.filter((t) => t > 18.0 && t < 29.0).map(off);
  const mx = (a) => a.length ? Math.max(...a.map(Math.abs)) : 9, ms = (x) => +(x * 1000).toFixed(1);
  return { field_on_the_eighths: field.length >= 8 && mx(field) < 0.0035, loop_on_the_eighths: loop.length >= 8 && mx(loop) < 0.0035,
    field_n: field.length, loop_n: loop.length, field_ms: field.slice(0, 12).map(ms).join(' '), loop_ms: loop.slice(0, 12).map(ms).join(' ') };
}
