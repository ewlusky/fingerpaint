// 1.8.3: the first visit. Until FINGERPAINT has made a sound everything that says PLAY plays the demo: PLAY (Space), the
// big button on the display and the one on the stage, the lit PLAY tab, K1. PLAY's light breathes, also before the first
// click, when a browser runs no sound yet. A double click is one press, and a note played before the demo's first loop is
// there (four seconds) goes along with it: both ended the demo at once, and there was silence. STOP always stops. Once it
// has sounded the buttons are out of a player's way.
export const seconds = 52;
const lights = { held: [], run: [] }, seen = {};
const rms = (L, R, sr, a, b) => { let q = 0, n = 0; for (let i = Math.floor(a * sr); i < Math.floor(b * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n += 2; } return Math.sqrt(q / Math.max(1, n)); };
export function held(S, k) { lights.held.push(S.buttonLight(S.VB.PLAY)); }
export default (S) => {
  const { VB } = S, tap = (t, x, y) => { S.touchscreen(t, 0, x, y); S.touchscreen(t + 0.06, 2, x, y); }, click = (t, x, y) => { S.stage(t, 0, x, y); S.stage(t + 0.06, 2, x, y); };
  const twice = (t, f) => { f(t); f(t + 0.18); };
  for (let t = 0.2; t < 2.2; t += 0.05) S.at(t, () => lights.run.push(S.buttonLight(VB.PLAY)));
  S.shot(0.6, 'f_open'); S.stageShot(0.6, 'fs_open');
  // PLAY pressed twice in a hurry; a key in the third second (it goes along); one in the bass (taken over: the drums stay)
  twice(2.5, (t) => S.button(t, VB.PLAY)); S.shot(3.0, 'f_demo');
  S.key(5.0, 12, 0.3, 0.8);
  S.at(7.4, () => { seen.bass = S.value('mix_select'); });
  S.key(8.5, 12, 0.3, 0.8);
  S.at(12, () => { seen.taken = S.value('mix_select'); });
  // each of these on a FINGERPAINT just opened, clicked twice in a hurry
  S.restart(13); twice(13.5, (t) => tap(t, 310, 165));                // the display's button
  S.restart(17); twice(17.5, (t) => click(t, 270, 250));              // the stage's
  S.restart(21); twice(21.5, (t) => S.button(t, VB.K1));              // K1
  S.restart(25); twice(25.5, (t) => tap(t, 45, 54));                  // the PLAY tab
  // a note first: the display's button is gone (the tile under it takes the tap), K1 is a page's key, the stage's button
  // does not come back between two notes (the grid's middle plays); PLAY plays the demo
  S.restart(29); S.key(29.5, 12, 0.2, 0.8); S.shot(30.4, 'f_heard'); S.stageShot(30.4, 'fs_heard');
  tap(30.6, 310, 165); S.at(30.8, () => { seen.tile = S.value('mix_select'); }); S.button(31.0, VB.K1);
  click(32.5, 270, 250); S.at(33.3, () => { seen.middle = S.value('mix_select'); });
  S.button(34.0, VB.PLAY);
  // STOP right after PLAY stops, and PLAY starts it again
  S.restart(37); S.button(37.5, VB.PLAY); S.button(37.8, VB.STOP); S.button(40.0, VB.PLAY);
  // PLAY again later in the demo's first part: it ends, as ever
  S.restart(44); S.button(44.5, VB.PLAY); S.button(45.6, VB.PLAY); S.shot(46.4, 'f_ended');
};
export function check({ L, R, sr }) {
  const at = (a, b) => rms(L, R, sr, a, b), lo = Math.min, hi = Math.max;
  const r = { open: at(0, 2.4), twice: at(3.0, 4.9), along: at(5.5, 6.4), loop: at(7.0, 8.4), stays: at(9.5, 12.5), screen: at(14.2, 16.8), stage: at(18.2, 20.8), k1: at(22.2, 24.8),
    tab: at(26.2, 28.8), heard: at(31.4, 32.4), middle: at(32.5, 32.8), then: at(35.2, 36.8), stopped: at(38.6, 39.9), again: at(40.7, 43.5), ended: at(46.6, 51.5) };
  return { silent_until_play: r.open < 1e-4,
    light_breathes_with_no_sound_yet: lo(...lights.held) < 0.35 && hi(...lights.held) > 0.9,
    light_breathes: lo(...lights.run) < 0.35 && hi(...lights.run) > 0.9,
    play_twice_is_once: r.twice > 0.02, a_key_goes_along: r.along > 0.02 && r.loop > 0.02 && seen.bass === 2,
    then_a_key_takes_over: r.stays > 0.02 && seen.taken === 2,
    the_screens_button: r.screen > 0.02, the_stages: r.stage > 0.02, k1: r.k1 > 0.02, the_play_tab: r.tab > 0.02,
    heard_the_tile_is_back: seen.tile === 3 && r.heard < 0.003, the_grids_middle_plays: seen.middle === 3 && r.middle > 0.005,
    and_play_is_the_demo: r.then > 0.02,
    stop_stops: r.stopped < 0.003, play_starts_it_again: r.again > 0.02, play_later_ends_it: r.ended < 0.003,
    rms: Object.entries(r).map(([k, v]) => k + ' ' + v.toFixed(4)).join(', '), seen: JSON.stringify(seen) };
}
