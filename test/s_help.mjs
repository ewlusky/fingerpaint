// 1.8.2: every page of the controls (HOME) can be reached, and nothing under them is touched. DATA steps through them and
// stops at the ends; a tap, ▶ and DATA's push go on, round; ◀ goes back. Up to 1.8.1 they changed between the first two
// only (the FX PAD's row, the first of a third page, could not be read), and a tap pressed the button, the tab or the
// tile the page below has in that place, CLEAR and MUTE too, instead of turning the page.
import fs from 'fs';
export const seconds = 11;
const shots = {}, seen = {}, dir = process.argv[4] || '.';
export default (S) => {
  const { VB } = S;
  let t = 4.5;
  const shot = (k) => { S.shot(t + 0.1, 'help_' + k); shots[k] = `${dir}/help_${k}.png`; t += 0.25; };
  const tap = (x, y) => { S.touchscreen(t, 0, x, y); S.touchscreen(t + 0.05, 2, x, y); };
  S.key(0.1, 12, 0.1, 0.5);                                 // (it has sounded: 1.8.3's first screen has a button that breathes)
  S.shot(4.3, 'help_none'); shots.none = `${dir}/help_none.png`;
  S.button(t, VB.HOME); shot('first');
  S.enc(t, 6, 1); shot('data_1');
  S.enc(t, 6, 1); shot('data_2');
  S.enc(t, 6, 1); shot('data_3');                          // (the last page: it stays)
  tap(200, 240); shot('tap');                              // round to the first
  S.button(t, VB.LEFT); shot('left');                      // back round to the last
  S.button(t, VB.RIGHT); shot('right');
  S.enc(t, 6, 1); S.enc(t + 0.05, 6, -1); shot('data_back');
  tap(268, 120); shot('tap_tile');                         // where the second part's tile is below
  tap(122, 66); shot('tap_tab');                           // SOUND's tab
  tap(280, 312); shot('tap_key');                          // F4, MUTE
  tap(440, 312); shot('tap_clear_1'); tap(440, 312); shot('tap_clear_2');   // F6, CLEAR, twice
  S.at(t, () => { seen.part = S.value('mix_select'); });
  t += 0.05; S.button(t, VB.HOME); shot('closed');         // the page below: as it was
  S.button(t, VB.HOME); shot('again');
};
export function check() {
  const p = Object.fromEntries(Object.entries(shots).map(([k, f]) => [k, fs.readFileSync(f).toString('base64')]));
  const pages = [p.first, p.data_1, p.data_2];
  return {
    three_pages: new Set(pages).size === 3, data_stops_at_the_last: p.data_3 === pages[2],
    a_tap_goes_round: p.tap === pages[0], left_goes_back: p.left === pages[2], right_goes_on: p.right === pages[0],
    data_goes_back: p.data_back === pages[0],
    a_tap_anywhere_turns: p.tap_tile === pages[1] && p.tap_tab === pages[2] && p.tap_key === pages[0] && p.tap_clear_1 === pages[1] && p.tap_clear_2 === pages[2],
    nothing_below_is_pressed: seen.part === 1 && p.closed === p.none,
    home_opens_the_first: p.again === pages[0],
  };
}
