// MOTION: the same two notes twice on SAW HERO, first as they are, then with GLIDE (150 ms), VIBRATO and its DELAY
// (360 ms). The second note has to slide in from the first, and wobble more only after the delay (SAW HERO has a
// slight vibrato of its own: the check is against the same notes without MOTION).
import { pitch, sd } from './an.mjs';
export const seconds = 10;
export default (S) => {
  S.param(0.05, 'p1_sound', 12);                                  // SAW HERO
  S.param(0.05, 'p1_space', 0); S.param(0.05, 'reverb', 0); S.param(0.05, 'echo', 0);
  const two = (t) => { S.key(t, 12, 0.5, 0.8); S.key(t + 1.0, 24, 1.6, 0.8); };   // C4, then C5: it glides from the part's last note
  two(1.0);
  S.param(4.5, 'p1_porta', 0.5); S.param(4.5, 'p1_vibrato', 0.8); S.param(4.5, 'p1_vib_delay', 0.3);
  two(5.0);
  S.shot(6.3, 'motion'); S.stageShot(6.04, 'motion_stage');
};
export function check({ L, R, sr }) {
  const P = (t) => pitch(L, R, sr, t);
  const plain = P(2.04), glid = P(6.04), plainEnd = P(2.3), glidEnd = P(6.3);
  const wob = (t0, n) => sd(Array.from({ length: n }, (_, i) => P(t0 + i * 0.02)));
  const vibBefore = wob(6.18, 8), plainBefore = wob(2.18, 8), vibAfter = wob(6.9, 24), plainAfter = wob(2.9, 24);
  return {
    plain_jumps_at_once: Math.abs(plain - 72) < 1.5,                 // (the strike's own pitch flick, not a glide)
    glide_is_on_its_way: glid > 61 && glid < 70.5, glide_pitch_40ms: +glid.toFixed(2),
    glide_arrives: Math.abs(glidEnd - 72) < 0.7 && Math.abs(plainEnd - 72) < 0.7,
    no_vibrato_before_delay: vibBefore < plainBefore + 0.08, vibrato_after_delay: vibAfter > 1.6 * plainAfter,
    wobble_sd_st: `before the delay ${vibBefore.toFixed(2)} (without MOTION ${plainBefore.toFixed(2)}), after ${vibAfter.toFixed(2)} (${plainAfter.toFixed(2)})`,
  };
}
