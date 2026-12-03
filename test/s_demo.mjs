// a demo, played the way the pad plays (its 5 x 5, every note): drums, a bass, chords and a lead as four loops of two
// bars, then the effects – from the VIBE's pads and, in SHAPE FX, from the pad's own squares with pressure as depth
export const seconds = 54;
export default (S) => {
  const { VB } = S, B = 0.5, st = B / 4;                           // 120 BPM: a beat, a sixteenth
  const at = (note) => [(note - 48) % 5, Math.floor((note - 48) / 5)];
  const f = (t, note, len, o) => { const [c, r] = at(note); return S.finger(t, c, r, len, o); };
  // SETUP: the grid shows every note, as the pad comes
  S.button(0.1, VB.K6); S.ev(0.15, S.EV.BUTTON, VB.SHIFT, 1); S.enc(0.2, 1, 1); S.ev(0.25, S.EV.BUTTON, VB.SHIFT, 0); S.button(0.3, VB.K1);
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
  S.stageShot(6.4, 'demo_s_drums');
  // part 2, the bass (it sits an octave under the pad): pressure opens it
  S.enc(5.3, 4, -2);
  S.button(9.0, VB.REC);
  const swell = (x) => 0.35 + 0.65 * Math.sin(Math.PI * Math.min(1, x * 1.2));
  f(9.012, 48, 0.8, { z: swell }); f(10.0, 48, 0.3, { z: 0.6 }); f(10.5, 51, 0.4, { z: swell });
  f(11.012, 53, 0.8, { z: swell }); f(12.0, 55, 0.4, { z: 0.7 }); f(12.5, 58, 0.42, { z: swell, dy: (x) => x * 0.8 });
  S.button(13.0, VB.REC);
  S.stageShot(11.4, 'demo_s_bass'); S.shot(11.4, 'demo_d_bass');
  // part 1, glass keys: three chords
  S.enc(13.3, 4, -1);
  S.button(17.0, VB.REC);
  const chord = (t, notes, len, o) => notes.forEach((n, i) => f(t + i * 0.006, n, len, o));
  chord(17.012, [60, 63, 67, 70], 0.9, { z: 0.6, vel: 0.75 }); chord(18.5, [60, 63, 67], 0.25, { z: 0.5, vel: 0.6 });
  chord(19.012, [51, 58, 63, 67], 0.9, { z: 0.6, vel: 0.75 }); chord(20.0, [53, 60, 65], 0.8, { z: (x) => 0.4 + 0.5 * x, vel: 0.7, dy: (x) => x * 0.6 });
  S.button(21.0, VB.REC);
  S.stageShot(19.3, 'demo_s_chords'); S.shot(19.3, 'demo_d_chords');
  // part 3, the lead: glides from pad to pad, pressure for the vibrato, a slide up for the edge
  S.enc(21.3, 4, 2);
  S.button(25.0, VB.REC);
  f(25.012, 70, 0.93, { z: (x) => 0.45 + 0.5 * x, dx: (x) => (x < 0.55 ? 0 : Math.min(2.1, (x - 0.55) * 9)) });
  f(26.0, 67, 0.42, { z: 0.6 }); f(26.5, 65, 0.42, { z: 0.6 });
  f(27.0, 67, 0.93, { z: (x) => 0.5 + 0.5 * Math.sin(Math.PI * x), dy: (x) => Math.min(0.9, x * 1.5) });
  f(28.0, 63, 0.42, { z: 0.6 }); f(28.5, 65, 0.45, { z: (x) => 0.5 + 0.4 * x, dx: (x) => Math.min(2.1, x * 3.2) });
  S.button(29.0, VB.REC);
  S.stageShot(25.75, 'demo_s_lead'); S.shot(25.75, 'demo_d_lead'); S.shot(27.6, 'demo_d_lead2');
  S.button(29.6, VB.K3); S.shot(30.4, 'demo_d_touch'); S.button(30.6, VB.K4); S.shot(31.4, 'demo_d_loop'); S.button(31.6, VB.K1);
  S.stageShot(31.8, 'demo_s_all'); S.shot(32.2, 'demo_d_all');
  // the VIBE's pads punch effects into everything: REPEAT 1/4, then REVERSE
  S.pad(35.0, 2, 0.95); S.pad(36.0, 4, 0.95);
  S.stageShot(35.5, 'demo_s_fx');
  // SHAPE FX: the pad's squares are the effects and pressure is their depth. LOWPASS, pressed deeper and let go
  S.button(36.6, VB.F1, 0.04); S.button(36.72, VB.F1, 0.04); S.button(36.84, VB.F1, 0.04);
  S.finger(37.0, 0, 2, 3.4, { z: (x) => (x < 0.6 ? 0.05 + 0.95 * x / 0.6 : 1 - (x - 0.6) / 0.4 * 0.95) });
  S.stageShot(38.6, 'demo_s_shapefx'); S.shot(38.6, 'demo_d_shapefx');
  S.finger(41.0, 1, 0, 0.95, { z: 0.8 });                        // REPEAT 1/2
  S.finger(42.0, 1, 1, 0.95, { z: 0.9 });                        // HALF
  S.finger(44.0, 0, 1, 0.97, { z: 1.0 });                        // TAPE STOP into the next round
  S.button(44.98, VB.F1, 0.04);                                  // DUO again
  // a last round with a lead played over it, then the tape stops
  f(45.012, 72, 0.9, { z: (x) => 0.5 + 0.5 * x, dy: (x) => x }); f(46.0, 70, 0.45, { z: 0.7 }); f(46.5, 67, 0.45, { z: 0.7 });
  f(47.0, 65, 0.9, { z: (x) => 0.5 + 0.5 * Math.sin(Math.PI * x), dx: (x) => (x < 0.5 ? 0 : Math.min(2.1, (x - 0.5) * 8)) });
  f(48.0, 67, 0.95, { z: (x) => 0.9 - 0.5 * x });
  S.pad(49.0, 5, 1.6);
  S.button(50.5, VB.STOP);
};
