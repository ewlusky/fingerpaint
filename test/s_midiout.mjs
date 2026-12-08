// 1.3.1: MIDI OUT (SETUP, SHIFT). What sounds goes out as MPE, as a Lightpad would send it: a channel a note (2-16),
// its glide as pitch bend (48 semitones), its slide as CC 74, its press as channel pressure, all three before the
// note-on; the lift as the note-off's velocity. The loops' notes too. NO DRUMS and THIS PART leave out what they say;
// OFF ends what sounds at once; a mono sound's next note goes on the same channel, on before off; more notes than 15
// channels: the oldest gives its channel up; no note is left hanging. A Lightpad on the same port is still set up.
export const seconds = 18;
export default (S) => {
  const { VB } = S;
  const lp = S.lightpad();
  const at = {};
  S.param(0.1, 'midi_out', 1);                       // ALL PARTS
  S.param(0.1, 'mix_select', 1);                     // part 1: GLASS KEYS (the keys play the part selected)
  // A: a finger that glides up 2 semitones, slides up and presses harder
  S.touch(0.6, 1, 60, 1.0, { bend: (x) => 2 * x, slide: (x) => 0.8 * x, press: (x) => 0.2 + 0.7 * x, vel: 0.7, lift: 0.9 });
  S.mark(0.6, 'A');
  // B: two at once
  S.touch(2.0, 2, 64, 0.5, {}); S.touch(2.0, 3, 67, 0.5, {});
  // C: a loop of three notes (REC 3.0 .. 4.5), played back alone until STOP at 7.4
  S.button(3.0, VB.REC);
  [60, 63, 67].forEach((n, i) => S.touch(3.05 + i * 0.5, 1 + i, n, 0.3, { press: 0.6 }));
  S.button(4.5, VB.REC);
  S.button(7.4, VB.STOP);
  // D: part 4 (KIT 808): NO DRUMS sends nothing, ALL PARTS its hit
  S.param(7.6, 'mix_select', 4); S.param(7.6, 'midi_out', 2);
  S.touch(7.8, 1, 38, 0.2, {}); S.mark(7.8, 'D_nodrums');
  S.param(8.2, 'midi_out', 1);
  S.touch(8.4, 1, 38, 0.2, {}); S.mark(8.4, 'D_all');
  // E: THIS PART: part 4 selected and played -> out; the keys sent to part 1 while part 4 stays selected -> not
  S.param(8.8, 'midi_out', 3);
  S.touch(9.0, 1, 38, 0.2, {}); S.mark(9.0, 'E_this');
  S.param(9.4, 'keys_part', 1);
  S.key(9.6, 12, 0.2); S.mark(9.6, 'E_other');           // (the device's keys play the KEYS PLAY part; a surface the one selected)
  S.param(9.9, 'keys_part', 0);
  // F: OFF while a note is held: its note-off goes then, not when the finger comes up
  S.param(10.0, 'midi_out', 1); S.param(10.0, 'mix_select', 1);
  S.touch(10.2, 1, 62, 2.0, {});
  S.param(10.8, 'midi_out', 0); S.mark(10.8, 'F_off');
  // G: part 2 (SUB PRESS, mono): a second finger takes the note over
  S.param(12.4, 'midi_out', 1); S.param(12.4, 'mix_select', 2);
  S.touch(12.6, 1, 48, 0.8, {}); S.touch(12.9, 2, 51, 0.8, {}); S.mark(12.9, 'G_mono');
  // H: 18 notes at once on part 3 (SAW HERO), held without pressure: 15 channels, the oldest give theirs up; each
  // note lasts as long as its finger, also where the sound dies away first
  S.param(14.0, 'mix_select', 3);
  for (let i = 0; i < 18; i++) S.note(14.2 + i * 0.01, 1 + (i % 15), 48 + i, 1.5);
  S.mark(14.2, 'H_many');
  S.button(16.8, VB.K6); S.down(17.0, VB.SHIFT); S.shot(17.4, 'midiout_setup'); S.up(17.6, VB.SHIFT);   // SETUP, its SHIFT row
  S.at(17.9, () => { at.sets = lp.sets.map((x) => x.id); });
  S.check = at;
};
export function check({ S }) {
  const M = S.midi_out, hi = (m) => m.st & 0xF0, ch = (m) => (m.st & 15) + 1;
  const on = (m) => hi(m) === 0x90 && m.d2 > 0, off = (m) => hi(m) === 0x80 || (hi(m) === 0x90 && m.d2 === 0);
  const ons = (t0, t1) => M.filter((m) => on(m) && m.t >= t0 && m.t < t1);
  const r = {};
  // the configuration: the MPE Configuration Message on channel 1, 48 semitones on 2..16
  const cc = (c, n, v) => M.some((m) => m.st === (0xB0 | (c - 1)) && m.d1 === n && m.d2 === v);
  r.mcm_lower_zone_15 = cc(1, 101, 0) && cc(1, 100, 6) && cc(1, 6, 15);
  r.bend_range_48_each = [...Array(15)].every((_, i) => cc(i + 2, 6, 48));
  // every note on a member channel; none left hanging at the end
  r.notes_on_2_16 = M.filter((m) => on(m) || off(m)).every((m) => ch(m) >= 2 && ch(m) <= 16);
  const held = new Map();
  let most = 0, two = 0;
  for (const m of M) {
    const k = ch(m);
    if (on(m)) { held.set(k, (held.get(k) || 0) + 1); }
    else if (off(m)) held.set(k, Math.max(0, (held.get(k) || 0) - 1));
    const busy = [...held.values()].filter((v) => v > 0).length; if (busy > most) most = busy;
    if ([...held.values()].some((v) => v > 1)) two++;
  }
  r.none_hanging = [...held.values()].every((v) => v === 0);
  r.never_over_15 = most <= 15;
  // A: bend, CC 74 and pressure before its note-on, on its channel; the glide reaches +2 semitones; slide and press rise
  const a = ons(0.55, 0.7)[0];
  if (a) {
    const pre = M.filter((m) => ch(m) === ch(a) && m.t <= a.t && M.indexOf(m) < M.indexOf(a) && m.t > a.t - 0.05);
    r.A_expression_first = pre.some((m) => hi(m) === 0xE0) && pre.some((m) => hi(m) === 0xB0 && m.d1 === 74) && pre.some((m) => hi(m) === 0xD0);
    const same = M.filter((m) => ch(m) === ch(a) && m.t > a.t && m.t < 1.6);
    const bends = same.filter((m) => hi(m) === 0xE0).map((m) => (m.d1 | (m.d2 << 7)) - 8192);
    const slides = same.filter((m) => hi(m) === 0xB0 && m.d1 === 74).map((m) => m.d2);
    const press = same.filter((m) => hi(m) === 0xD0).map((m) => m.d1);
    r.A_bend_top_semis = bends.length ? +(Math.max(...bends) / (8192 / 48)).toFixed(2) : 0;
    r.A_glide_reaches_2 = r.A_bend_top_semis > 1.8 && r.A_bend_top_semis < 2.2;
    r.A_slide_rises = slides.length > 3 && Math.max(...slides) > 105;
    r.A_press_rises = press.length > 3 && Math.max(...press) > 100 && Math.min(...press) < 50;
    r.A_vel = a.d2;
    const aoff = M.find((m) => off(m) && ch(m) === ch(a) && m.d1 === a.d1 && m.t > a.t);
    r.A_off_lift = aoff ? aoff.d2 : -1;
    r.A_off_at = aoff ? +aoff.t.toFixed(3) : -1;
    r.A_lift_sent = aoff && aoff.d2 > 100;
    r.A_updates_s = +((bends.length + slides.length + press.length) / 1.0).toFixed(0);
  } else r.A_note_on = false;
  // B: two notes, two channels
  const b = ons(1.95, 2.1);
  r.B_two_channels = b.length === 2 && ch(b[0]) !== ch(b[1]);
  // C: the loop plays its notes while nobody touches
  r.C_loop_notes = ons(4.55, 7.35).length;
  r.C_loop_sent = r.C_loop_notes >= 5;
  // D, E
  r.D_nodrums_silent = ons(7.75, 8.1).length === 0;
  r.D_all_drum_hit = ons(8.35, 8.6).length === 1;
  r.E_this_part_sent = ons(8.95, 9.2).length === 1;
  r.E_other_part_silent = ons(9.55, 9.8).length === 0;
  // F: OFF ends the held note at once
  const f = ons(10.15, 10.3)[0];
  const foff = f && M.find((m) => off(m) && ch(m) === ch(f) && m.d1 === f.d1 && m.t > f.t);
  r.F_off_at = foff ? +foff.t.toFixed(3) : -1;
  r.F_off_at_once = !!foff && foff.t < 10.85;
  r.F_nothing_after = ons(10.85, 12.35).length === 0;
  // G: the mono take-over: the new note on the same channel, on before the old one's off
  const g = ons(12.55, 13.2);
  if (g.length >= 2) {
    const goff = M.find((m) => off(m) && m.d1 === g[0].d1 && m.t > g[0].t);
    r.G_same_channel = ch(g[0]) === ch(g[1]);
    r.G_on_before_off = !!goff && M.indexOf(g[1]) < M.indexOf(goff);
  } else r.G_mono_notes = g.length;
  // H: 18 notes: 18 note-ons, 3 channels given up (note-offs before the fingers lift)
  const h = ons(14.15, 14.6);
  r.H_ons = h.length;
  r.H_steals = M.filter((m) => off(m) && m.t > 14.15 && m.t < 15.5).length;
  r.H_all_started = h.length === 18 && r.H_steals === 3;
  // the Lightpad is still set up beside it (MPE, channels, bend)
  const sets = S.check.sets || [];
  r.pad_still_set_up = [2, 0, 1, 3].every((id) => sets.includes(id));
  r.messages = M.length;
  return r;
}
