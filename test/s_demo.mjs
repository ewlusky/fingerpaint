// the 1.1 demo, about a minute at 120 BPM, played the way the pad plays (its 5 x 5, every note) and on the keys:
// a KIT 808 loop, a GROWL BASS loop, a FIELD of GLASS HARP painted in and left to DRIFT, a SYNC HERO lead with
// MOTION (it glides from note to note, the vibrato comes late), the VIBE's pads punching effects, DICE on the drums.
export const seconds = 60;
export default (S) => {
  const { VB } = S, B = 0.5, st = B / 4;                           // a beat, a sixteenth
  const at = (note) => [(note - 48) % 5, Math.floor((note - 48) / 5)];
  const f = (t, note, len, o) => { const [c, r] = at(note); return S.finger(t, c, r, len, o); };
  S.param(0.05, 'grid_notes', 1);                                  // the grid shows every note, as the pad comes
  S.param(0.05, 'p1_sound', 6); S.param(0.05, 'p2_sound', 11); S.param(0.05, 'p3_sound', 16); S.param(0.05, 'p4_sound', 27);
  S.param(0.05, 'p1_rate', 3); S.param(0.05, 'p1_stay', 5); S.param(0.05, 'p1_density', 0.6); S.param(0.05, 'p1_space', 0.7);
  S.param(0.05, 'p3_octave', 1); S.param(0.05, 'p3_porta', 0.42); S.param(0.05, 'p3_vibrato', 0.7); S.param(0.05, 'p3_vib_delay', 0.3); S.param(0.05, 'p3_tremolo', 0.15);
  // part 4, the kit: kick bottom left (48), snare 50, clap 51, hat 54, open hat 58
  S.enc(0.5, 4, 3);
  S.button(1.0, VB.REC);
  for (let bar = 0; bar < 2; bar++) {
    const t0 = 1.0 + bar * 2;
    for (const s of bar ? [0, 6, 8, 11] : [0, 6, 8]) f(t0 + 0.012 + s * st, 48, 0.07, { z: 0.3, vel: 0.95 });
    for (const s of [4, 12]) f(t0 + 0.012 + s * st, 50, 0.07, { z: 0.3, vel: 0.9 });
    if (bar) f(t0 + 0.012 + 12 * st, 51, 0.07, { z: 0.3, vel: 0.7 });
    for (let s = 0; s < 16; s += 2) { if (bar && s === 14) f(t0 + 0.012 + s * st, 58, 0.1, { z: 0.3, vel: 0.8 }); else f(t0 + 0.012 + s * st, 54, 0.05, { z: 0.2, vel: s % 4 ? 0.45 : 0.75 }); }
  }
  S.button(5.0, VB.REC);
  // part 2, GROWL BASS (an octave under the pad): pressure opens it
  S.enc(5.3, 4, -2);
  S.button(9.0, VB.REC);
  const swell = (x) => 0.35 + 0.65 * Math.sin(Math.PI * Math.min(1, x * 1.2));
  f(9.012, 48, 0.8, { z: swell }); f(10.0, 48, 0.3, { z: 0.6 }); f(10.5, 51, 0.4, { z: swell });
  f(11.012, 53, 0.8, { z: swell }); f(12.0, 55, 0.4, { z: 0.7 }); f(12.5, 58, 0.42, { z: swell, dy: (x) => x * 0.8 });
  S.button(13.0, VB.REC);
  S.shot(11.4, 'd_bass');
  // part 1, FIELD: five notes of GLASS HARP painted in (the longer and harder, the heavier); they play on in sixteenths
  S.enc(13.2, 4, -1);
  for (let i = 0; i < 4; i++) S.button(13.3 + i * 0.12, VB.F1);   // DUO > PAINT > SHAPE > SHAPE FX > FIELD
  [[60, 0.9, 0.9], [63, 0.5, 0.6], [67, 0.7, 0.8], [70, 0.4, 0.5], [74, 0.5, 0.7]].forEach(([n, len, z], i) => f(14.0 + i * 0.5, n, len, { z: (x) => z * (0.4 + 0.6 * x), vel: 0.7 }));
  S.stageShot(17.6, 'stage_field'); S.shot(17.6, 'd_field');
  S.param(19.0, 'p1_drift', 0.4);                                  // DRIFT: it wanders, a change is heard again before the next
  S.button(20.8, VB.F1);                                            // DUO again
  // part 3, the lead: SYNC HERO on the keys, MOTION: each note glides in from the last, a held one gets its vibrato late
  S.enc(21.0, 4, 2);
  S.button(25.0, VB.REC);
  const lead = (t, n, len) => S.key(t, n - 48, len, 0.85);
  lead(25.0, 60, 0.42); lead(25.5, 63, 0.42); lead(26.0, 67, 0.95); lead(27.0, 70, 0.42); lead(27.5, 68, 0.42);
  lead(28.0, 67, 0.7); lead(28.75, 63, 0.22);
  S.button(29.0, VB.REC);
  S.stageShot(27.05, 'stage_glide'); S.shot(26.7, 'd_motion');
  // all four, then the second time round the lead answers itself live
  lead(33.0, 72, 0.42); lead(33.5, 70, 0.42); lead(34.0, 67, 1.4); lead(35.5, 65, 0.42);
  S.stageShot(31.0, 'stage_all'); S.shot(31.0, 'd_all');
  // the VIBE's pads punch effects into everything: REPEAT 1/4, then REVERSE
  S.pad(37.0, 2, 0.95); S.pad(38.0, 4, 0.95);
  S.stageShot(37.5, 'stage_fx');
  // DICE on the drums: DENSITY 55 % (the soft hits go first), then another dice number, then all of it again
  S.param(41.0, 'p4_density', 0.55); S.param(45.0, 'p4_dice', 7); S.param(49.0, 'p4_density', 1);
  S.enc(41.0, 4, 1); S.stageShot(43.0, 'stage_dice'); S.button(43.2, VB.K1); S.ev(43.25, S.EV.BUTTON, VB.SHIFT, 1); S.shot(43.4, 'd_dice'); S.ev(43.6, S.EV.BUTTON, VB.SHIFT, 0);
  S.param(45.0, 'p1_drift', 0.7);
  S.enc(45.9, 4, -1); S.button(46.0, VB.K2); S.ev(46.05, S.EV.BUTTON, VB.SHIFT, 1); S.shot(46.3, 'd_sound_motion'); S.ev(46.5, S.EV.BUTTON, VB.SHIFT, 0); S.button(46.7, VB.K1);   // part 3's MOTION
  // the tape stops, the loops stop, the room rings out
  S.pad(52.5, 5, 1.6);
  S.button(54.2, VB.STOP);
};
