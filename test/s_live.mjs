// LIVE (1.5): a take from IN 1, played by your fingers. The SOUND page's LIVE tab (K2 three times) is walked with
// ENTER only; IN 1 is a made-up singer. Checked:
//  - ENTER asks the host for IN 1 (vibe_request 2) and listens; the take begins when the voice comes (not on the
//    room's hiss), ends by itself after the voice stops, and goes into the selected part's own slot (part 1: sound 30);
//  - its pitch is found (a 220 Hz voice with vibrato): A3 plays 220 Hz, E4 329.6 Hz;
//  - one held note gets a loop: E4 held 3 s, past the 1.4 s the singer sang, still sounds as loud, with no click;
//  - a short noise hit, taken into part 2, is a one-shot: a 40 ms tap plays all of it;
//  - with no IN 1 (a browser waiting for its permission) it says so; when IN 1 comes late, into a noisy room, it hears
//    the room first and takes nothing; ENTER calls it off, part 3 keeps its sound;
//  - after a restart both takes are back from the store, in their parts, at the same pitch;
//  - the stage's LIVE button takes too (part 4), the same as ENTER.
import { rms } from './an.mjs';
export const seconds = 21;

// the singer: 220 Hz, vibrato 5.5 Hz +-0.25 semitone, eight harmonics with a vowel's tilt, 60 ms in, 120 ms out
const VOICE = [1.5, 2.9], HIT = [10.6, 10.9], NOINPUT = [12.9, 13.9], LOUDROOM = [13.9, 14.6], STAGE_VOICE = [18.0, 19.0];
let ph = 0, nz = 12345;
const noise = () => { nz = (nz * 1103515245 + 12345) >>> 0; return (nz / 4294967296) * 2 - 1; };
function voice(t, f0) {
  const vib = 0.25 * Math.sin(2 * Math.PI * 5.5 * t), f = f0 * 2 ** (vib / 12);
  ph += f / 48000; if (ph > 1) ph -= 1;
  let y = 0; for (let k = 1; k <= 8; k++) y += Math.sin(2 * Math.PI * k * ph) * (k === 1 ? 1 : k === 2 ? 0.7 : k === 3 ? 0.5 : 0.25 / k);
  return y;
}
const env = (t, a, b, att = 0.06, rel = 0.12) => (t < a || t > b ? 0 : Math.min(1, (t - a) / att, (b - t) / rel));
export function input(t, n, sr) {
  if (t >= NOINPUT[0] && t < NOINPUT[1]) return null;  // the host gives no IN 1
  const x = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    const tt = t + i / sr;
    let y = 0.0003 * noise();                           // the room
    if (tt >= LOUDROOM[0] && tt < LOUDROOM[1]) y = 0.02 * noise();   // the microphone let in late: a noisy room
    const e1 = env(tt, VOICE[0], VOICE[1]); if (e1 > 0) y += 0.18 * e1 * voice(tt, 220);
    const e3 = env(tt, STAGE_VOICE[0], STAGE_VOICE[1]); if (e3 > 0) y += 0.18 * e3 * voice(tt, 392);
    if (tt >= HIT[0] && tt < HIT[1]) y += 0.5 * Math.exp(-(tt - HIT[0]) * 3) * noise();
    x[i] = y;
  }
  return x;
}

export default (S) => {
  const VB = S.VB, at = {};
  S.button(0.2, VB.K2); S.button(0.3, VB.K2); S.button(0.4, VB.K2);   // SOUND, PACKS, LIVE
  S.shot(0.6, 'live_empty');
  S.button(0.8, VB.ENTER);                               // listen (part 1)
  S.at(1.2, () => { at.asked = S.requests.includes(2); });
  S.shot(1.3, 'live_listening');
  S.at(1.45, () => { at.p1_before = S.value('p1_sound'); });
  S.shot(2.2, 'live_taking'); S.stageShot(2.2, 'live_stage_taking');
  S.at(4.6, () => { at.p1 = S.value('p1_sound'); });
  S.shot(4.6, 'live_take'); S.stageShot(4.6, 'live_stage_take');
  S.touch(5.0, 1, 57, 1.0, { press: 0.5, vel: 0.8 });   // A3: 220 Hz
  S.touch(6.5, 1, 64, 3.0, { press: 0.5, vel: 0.8 });   // E4 held 3 s: 329.6 Hz, its loop holds it
  S.button(10.0, VB.RIGHT);                              // part 2 (the LIVE tab stays)
  S.button(10.2, VB.ENTER);                              // listen: a hit comes at 10.6
  S.at(12.0, () => { at.p2 = S.value('p2_sound'); });
  S.shot(12.0, 'live_hit');
  S.touch(12.2, 1, 60, 0.04, { press: 0.5, vel: 0.9 });  // a 40 ms tap: the hit plays whole
  S.button(12.7, VB.RIGHT);                              // part 3
  S.at(12.8, () => { at.p3_before = S.value('p3_sound'); });
  S.button(13.0, VB.ENTER);                              // listen: no IN 1 now
  S.shot(13.7, 'live_noinput');
  S.button(14.4, VB.ENTER);                              // call it off
  S.at(14.7, () => { at.p3 = S.value('p3_sound'); at.files = [...S.files.keys()].filter((k) => k.startsWith('fingerpaint.live')).sort(); });
  S.ev(14.9, 18, 0, 0);                                  // the host keeps the state (VIBE_EV_SAVE, as before a power-off)
  S.restart(15.0);                                       // a power-off: the takes come back from the store
  S.at(15.3, () => { at.p1r = S.value('p1_sound'); at.p2r = S.value('p2_sound'); });
  S.param(15.35, 'mix_select', 1);                        // part 1 (the keys and the pad play it)
  S.touch(15.5, 1, 57, 1.0, { press: 0.5, vel: 0.8 });  // A3 again: 220 Hz from the kept take
  S.param(17.0, 'mix_select', 4);                        // part 4
  S.stage(17.3, 0, 540 + 350, 105); S.stage(17.38, 2, 540 + 350, 105);   // the stage's LIVE: listen (a voice at 392 Hz comes at 18)
  S.stageShot(18.5, 'live_stage_taking2');
  S.at(20.3, () => { at.p4 = S.value('p4_sound'); at.report = S.packReport(); });
  S.touch(20.4, 1, 67, 0.5, { press: 0.5, vel: 0.8 });  // G4: 392 Hz
  S.check = at;
};

function pitchHz(L, R, sr, t0, t1) {                     // the normalised difference's first clear dip (60-1000 Hz)
  const a = Math.floor(t0 * sr), n = Math.floor((t1 - t0) * sr), x = new Float32Array(n);
  for (let i = 0; i < n; i++) x[i] = L[a + i] + R[a + i];
  const lo = Math.floor(sr / 1000), hi = Math.ceil(sr / 60), W = n - hi - 1, d = new Float32Array(hi + 2);
  let run = 0;
  for (let tau = 1; tau <= hi + 1; tau++) { let s = 0; for (let i = 0; i < W; i++) { const v = x[i] - x[i + tau]; s += v * v; } run += s; d[tau] = run > 0 ? s * tau / run : 1; }
  let best = -1;
  for (let tau = lo; tau <= hi; tau++) if (d[tau] < 0.2 && d[tau] <= d[tau - 1] && d[tau] <= d[tau + 1]) { best = tau; break; }
  if (best < 0) return 0;
  const y0 = d[best - 1], y1 = d[best], y2 = d[best + 1], den = y0 - 2 * y1 + y2;
  return sr / (best + (den ? 0.5 * (y0 - y2) / den : 0));
}
function jumps(L, R, sr, t0, t1) {                       // the biggest sample-to-sample step against the signal's own
  let mx = 0, q = 0, n = 0;
  for (let i = Math.floor(t0 * sr) + 1; i < Math.floor(t1 * sr); i++) { const a = L[i] + R[i], b = L[i - 1] + R[i - 1], d = Math.abs(a - b); q += d * d; n++; if (d > mx) mx = d; }
  return mx / Math.sqrt(q / Math.max(1, n));
}
const near = (f, want) => Math.abs(f - want) < want * 0.015;
export function check({ S, L, R, sr }) {
  const a = S.check;
  const fA = pitchHz(L, R, sr, 5.3, 5.8), fE = pitchHz(L, R, sr, 6.9, 7.4), fEl = pitchHz(L, R, sr, 9.0, 9.4);
  const early = rms(L, R, sr, 6.8, 7.4), late = rms(L, R, sr, 8.8, 9.4);
  const hitTap = rms(L, R, sr, 12.2, 12.3), hitAfter = rms(L, R, sr, 12.33, 12.45);
  const fR = pitchHz(L, R, sr, 15.8, 16.3), fG = pitchHz(L, R, sr, 20.55, 20.85);
  const seam = jumps(L, R, sr, 8.0, 9.4);
  return {
    asked_the_host_for_in1: a.asked === true,
    no_take_on_the_room_alone: a.p1_before !== 30,
    take_into_part1: a.p1 === 30,
    a3_hz: +fA.toFixed(1), a3_in_tune: near(fA, 220),
    e4_hz: +fE.toFixed(1), e4_in_tune: near(fE, 329.63),
    e4_late_hz: +fEl.toFixed(1), held_note_rms_early_late: [+early.toFixed(4), +late.toFixed(4)],
    loop_holds_the_note: late > early * 0.6 && near(fEl, 329.63),
    loop_seam_step: +seam.toFixed(2), loop_has_no_click: seam < 8,
    hit_into_part2: a.p2 === 31,
    hit_rms_tap_after: [+hitTap.toFixed(4), +hitAfter.toFixed(4)], hit_plays_whole_after_a_short_tap: hitAfter > 0.35 * hitTap,
    no_input_part3_keeps_its_sound: a.p3 === a.p3_before && a.p3 !== 32,
    kept_in_the_store: JSON.stringify(a.files) === JSON.stringify(['fingerpaint.live1', 'fingerpaint.live2']),
    after_restart_parts_keep_their_takes: a.p1r === 30 && a.p2r === 31,
    after_restart_hz: +fR.toFixed(1), after_restart_in_tune: near(fR, 220),
    stage_live_into_part4: a.p4 === 33,
    stage_take_g4_hz: +fG.toFixed(1), stage_take_in_tune: near(fG, 392),
    live_slots: (a.report || '').split('\n').filter((l) => l.startsWith('live')),
  };
}
