// every sound once: a single touch (strike 0.8, pressed to 0.6), then a soft one and a hard pressed one
export const seconds = 92;
export default (S) => {
  const bass = new Set([7, 8, 9, 10, 11]), drums = new Set([27, 28, 29]);   // (README "The sounds": thirty, B steps through them)
  for (let s = 0; s < 30; s++) {
    const t = 0.5 + s * 3.0;
    if (s) S.enc(t - 0.3, 5, 1);
    const n = bass.has(s) ? 40 : 60;
    if (drums.has(s)) { [36, 38, 42, 46, 45, 39].forEach((d, i) => S.touch(t + i * 0.2, 1 + i, d, 0.1, { press: 0.2, vel: 0.85 })); continue; }
    S.touch(t, 1, n, 0.9, { press: 0.6, vel: 0.8 });
    S.touch(t + 1.2, 2, n + 7, 0.5, { press: 0.15, vel: 0.3 });
    S.touch(t + 1.9, 3, n + 12, 0.7, { press: 1.0, vel: 1.0, slide: (x) => x });
  }
};
