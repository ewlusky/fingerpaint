// the basics: keys, MPE touches with glide / press / slide, a mouse stroke on the stage, pages
export const seconds = 14;
export default (S) => {
  const { VB } = S;
  // keys (DUO: they play part 1, GLASS KEYS)
  S.key(0.3, 0, 0.4); S.key(0.8, 4, 0.4); S.key(1.3, 7, 0.6);
  S.shot(1.0, 'd_play_keys'); S.stageShot(1.0, 's_keys');
  // an MPE touch: swell, glide up two semitones, slide up
  S.touch(2.2, 1, 60, 1.6, { press: (x) => Math.min(1, x * 2), bend: (x) => (x > 0.5 ? (x - 0.5) * 4 : 0), slide: (x) => x });
  S.touch(2.6, 2, 67, 1.2, { press: 0.7, bend: (x) => Math.sin(x * 40) * 0.3 });
  S.shot(3.3, 'd_play_mpe'); S.stageShot(3.3, 's_mpe');
  // part 2 (SUB PRESS, mono): A turned one step
  S.enc(4.2, 4, 1);
  S.touch(4.5, 3, 36, 0.5, { press: 0.9 }); S.touch(4.9, 4, 43, 0.5, { press: 0.9, slide: (x) => x }); S.touch(5.4, 5, 41, 0.8, { press: (x) => 1 - x });
  S.stageShot(5.6, 's_bass');
  // part 3: SAW HERO, a mouse stroke on the canvas
  S.enc(6.4, 4, 1);
  S.stroke(6.6, 1.5, 2.5, 3.5, 3.2, 1.2);
  S.stageShot(7.5, 's_stroke'); S.shot(7.5, 'd_play_stroke');
  // part 4: KIT 808, drum hits on MPE + a roll by pressure
  S.enc(8.2, 4, 1);
  for (let i = 0; i < 8; i++) S.touch(8.5 + i * 0.25, 1 + (i % 4), [36, 42, 38, 42, 36, 36, 38, 46][i], 0.1, { press: 0.2, vel: 0.9 });
  S.touch(10.6, 6, 38, 1.0, { press: (x) => 0.3 + x * 0.7, vel: 0.7 });
  S.stageShot(10.8, 's_drums');
  // the pages
  S.button(11.8, VB.K2); S.shot(12.0, 'd_sound');
  S.button(12.2, VB.K3); S.shot(12.4, 'd_touch');
  S.button(12.6, VB.K4); S.shot(12.8, 'd_loop');
  S.button(13.0, VB.K5); S.shot(13.2, 'd_fx');
  S.button(13.4, VB.K6); S.shot(13.6, 'd_setup');
  S.button(13.7, VB.HOME); S.shot(13.9, 'd_help');
};
