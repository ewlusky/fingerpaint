// 1.3: the stage plays like a Lightpad without one. A square struck in its corner is harder than in its middle; let go
// while still, a note rings longer than one flicked off; and with nothing recorded, after six quiet seconds (1.8.3), a big
// DEMO button starts the demo.
export const seconds = 20;
export default (S) => {
  const C = [70, 464], K = [28, 506];                // the bottom left square (C3, GLASS KEYS): its middle and its corner
  const tap = (t, p, len) => { S.stage(t, 0, p[0], p[1]); S.stage(t + len, 2, p[0], p[1]); };
  tap(0.5, C, 0.25); tap(2.0, K, 0.25);              // middle, corner
  // held still 0.5 s and let go; then the same, flicked off sideways in its last 60 ms
  S.stage(3.5, 0, C[0], C[1]); S.stage(4.0, 2, C[0], C[1]);
  S.stage(6.0, 0, C[0], C[1]);
  for (let i = 1; i <= 6; i++) S.stage(6.44 + i * 0.01, 1, C[0] + i * 9, C[1]);
  S.stage(6.51, 2, C[0] + 54, C[1]);
  S.stageShot(9.6, 'stage_pause');
  S.stageShot(15.6, 'stage_demo_button');
  tap(15.8, [270, 252], 0.1);                        // the DEMO button
  S.stageShot(18.0, 'stage_demo_running');
};
export function check({ L, R, sr }) {
  const rms = (t0, t1) => { let q = 0, n = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
  const db = (x) => +(20 * Math.log10(Math.max(1e-9, x))).toFixed(1);
  const mid = rms(0.5, 0.8), corner = rms(2.0, 2.3);
  const still = rms(4.25, 4.75), flick = rms(6.76, 7.26);
  const quiet = rms(15.3, 15.8), demo = rms(16.5, 19.5);
  return { mid_db: db(mid), corner_db: db(corner), corner_harder: corner > mid * 1.25,
    tail_still_db: db(still), tail_flick_db: db(flick), still_rings_longer: still > flick * 1.4,
    quiet_before_db: db(quiet), demo_db: db(demo), demo_button_plays: demo > 0.02 && demo > quiet * 10 };
}
