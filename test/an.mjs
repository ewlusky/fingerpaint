// Helpers for the scenarios' checks: loudness, onsets, pitch. SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky).
export function rms(L, R, sr, t0, t1) {
  let q = 0, n = 0;
  for (let i = Math.floor(t0 * sr); i < Math.min(L.length, Math.floor(t1 * sr)); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; }
  return Math.sqrt(q / Math.max(1, n));
}
// onsets: where the level (5 ms windows) jumps to well above what it was over the 30 ms before (the window just before
// is left out: a hit that falls across two windows still counts)
export function onsets(L, R, sr, t0, t1, floor = 0.02) {
  const w = Math.round(sr * 0.005), out = [], env = [];
  for (let i = Math.floor(t0 * sr); i + w < Math.min(L.length, t1 * sr); i += w) { let m = 0; for (let k = i; k < i + w; k++) m = Math.max(m, Math.abs(L[k] + R[k])); env.push([i / sr, m]); }
  let last = -1;
  for (let j = 6; j < env.length; j++) {
    let b = 0; for (let k = j - 6; k < j - 1; k++) b = Math.max(b, env[k][1]);
    if (env[j][1] > floor && env[j][1] > 2.0 * b + 0.01 && env[j][0] - last > 0.06) { out.push(env[j][0]); last = env[j][0]; }
  }
  return out;
}
// pitch (as a MIDI note, fractional) around time t: the first clear dip of the normalised difference (YIN)
export function pitch(L, R, sr, t, lo = 80, hi = 1200) {
  const W = Math.round(sr * 0.03), a = Math.floor(t * sr - W / 2), x = new Float32Array(W * 2);
  for (let i = 0; i < W * 2; i++) x[i] = (L[a + i] ?? 0) + (R[a + i] ?? 0);
  const t0 = Math.floor(sr / hi), t1 = Math.ceil(sr / lo), d = new Float32Array(t1 + 2);
  let run = 0;
  for (let tau = 1; tau <= t1 + 1; tau++) {
    let s = 0; for (let i = 0; i < W; i++) { const v = x[i] - x[i + tau]; s += v * v; }
    run += s; d[tau] = run > 0 ? s * tau / run : 1;
  }
  let best = -1;
  for (let tau = t0; tau <= t1; tau++) if (d[tau] < 0.2 && d[tau] <= d[tau - 1] && d[tau] <= d[tau + 1]) { best = tau; break; }
  if (best < 0) { let m = 1e9; for (let tau = t0; tau <= t1; tau++) if (d[tau] < m) { m = d[tau]; best = tau; } }
  const y0 = d[best - 1], y1 = d[best], y2 = d[best + 1], den = y0 - 2 * y1 + y2, f = sr / (best + (den ? 0.5 * (y0 - y2) / den : 0));
  return 69 + 12 * Math.log2(f / 440);
}
export function sd(v) { const m = v.reduce((a, b) => a + b, 0) / v.length; return Math.sqrt(v.reduce((a, b) => a + (b - m) * (b - m), 0) / v.length); }
