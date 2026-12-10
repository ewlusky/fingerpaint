// Packs after a restart: the store holds what a last run loaded (fingerpaint.packs: part 1 a NOISE pack's melodic
// sound, part 2 a plain .sfz, part 4 a 2 x 2 kit) and a part 3 left on a pack slot nothing will load into. Once the
// card is there, each part's sound loads again by itself (by the pack's folder and the sound's name) and the part
// plays it; part 3 is back on its own sound.
export const seconds = 5;
const fnv = (b) => { let h = 2166136261; for (const x of b) { h ^= x; h = Math.imul(h, 16777619) >>> 0; } return h >>> 0; };
export function store() {
  const PATH = 320, NAME = 40, ent = PATH + NAME + PATH, body = Buffer.alloc(4 * ent);
  const put = (k, dir, name, sfz) => { body.write(dir, k * ent); body.write(name, k * ent + PATH); body.write(sfz, k * ent + PATH + NAME); };
  put(0, 'card/TestPack', 'Test Lead', '');
  put(1, '', '', 'card/TestPack/Equator/Samples/Test Lead Set/Test Lead Set.sfz');
  put(3, 'card/TestPack', 'Test Groove Kit Long Name 2x2', '');   // (24+ characters: found again by its whole name)
  const head = Buffer.alloc(8); head.writeUInt32LE(0x31534B50, 0); head.writeUInt32LE(fnv(body), 4);
  const e = Buffer.alloc(8); e.writeUInt32LE(fnv(Buffer.from('p3_sound')), 0); e.writeFloatLE(32, 4);   // part 3 on slot 3's sound
  const st = Buffer.alloc(12); st.writeUInt32LE(0x33535046, 0); st.writeUInt32LE(1, 4); st.writeUInt32LE((fnv(e) ^ 1) >>> 0, 8);
  return { 'fingerpaint.packs': Buffer.concat([head, body]), 'fingerpaint.state': Buffer.concat([st, e]) };
}
export default (S) => {
  S.lightpad({ grid: true });                           // (the pad's grid: a kit part's squares as notes 36-51)
  const at = {};
  S.media(0.3, 'card', { dir: new URL('./packs/', import.meta.url).pathname, label: 'TEST CARD' });
  S.at(0.2, () => { at.p3 = S.value('p3_sound'); });
  S.at(3.0, () => { at.p1 = S.value('p1_sound'); at.p2 = S.value('p2_sound'); at.p4 = S.value("p4_sound"); });
  S.touch(3.2, 1, 57, 0.6, { press: 0.5, vel: 0.8 });   // part 1: A3 from the FLAC = 220 Hz
  S.param(3.7, 'mix_select', 4);                           // part 4 selected (the pad plays it)
  S.touch(4.0, 9, 51, 0.4, { press: 0.5, vel: 0.9 });   // square 15 = sound D of the 2 x 2 kit, 660 Hz
  S.check = at;
};
function pitch(L, R, sr, t0, t1) {
  const a = Math.floor(t0 * sr), n = Math.floor((t1 - t0) * sr), x = new Float32Array(n);
  for (let i = 0; i < n; i++) x[i] = L[a + i] + R[a + i];
  let best = 0, bl = 0;
  for (let lag = Math.floor(sr / 1000); lag < sr / 60; lag++) { let s = 0; for (let i = 0; i + lag < n; i++) s += x[i] * x[i + lag]; if (s > best) { best = s; bl = lag; } }
  return bl ? sr / bl : 0;
}
export function check({ S, L, R, sr }) {
  const a = S.check, f1 = pitch(L, R, sr, 3.4, 3.7), f4 = pitch(L, R, sr, 4.02, 4.3);
  return {
    part3_back_on_its_own_sound: a.p3 === 12,
    part1_pack_again: a.p1 === 30, part2_sfz_again: a.p2 === 31, part4_kit_again: a.p4 === 33,
    part1_hz: +f1.toFixed(1), part1_plays_it: Math.abs(f1 - 220) < 4.4,
    part4_hz: +f4.toFixed(1), part4_plays_it: Math.abs(f4 - 660) < 13,
  };
}
