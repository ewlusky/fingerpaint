// Packs (VIBE, SDK 13 media): a made-up pack laid out the way NOISE's packs are (test/packs/TestPack, made by
// tools/packs/make_testpack.py) read from a folder at run time, and a big made-up set made here in memory. The SOUND
// page's PACKS tab (K2 twice) is walked with DATA and ENTER only. Checked:
//  - an Equator preset loads the sample set its switched-on sampler names (Equator/Samples/<set>/<set>.sfz): the right
//    sample for each key at the right pitch (a FLAC, a looped 24-bit WAV), into the selected part's own slot;
//  - a synth-only preset and one whose set is not in the pack are listed but refused (the part keeps its sound);
//  - a .Multisynth 4 x 4 kit: each patch's SampIndex finds its file in <kit>.Multisynth.resources, velocity layers
//    from the file names, Factory patches silent, the Lightpad shows the kit's sixteen colours pad for pad;
//  - a 2 x 2 kit: each sound a quarter of the pad, its colours by quarter;
//  - a set bigger than its slot: one velocity layer kept (and played at every velocity), long samples shortened
//    with a fade at the cut, the pitch right.
import { fileURLToPath } from 'url';
export const seconds = 24.2;
const KIT4 = [0x1F77FF, 0x2EE6C8, 0xFF7A1F, 0xFF7A1F, 0x1F77FF, 0x2EE6C8, 0xFF7A1F, 0xFF7A1F, 0xE83FA8, 0xE83FA8, 0x3F8FE8, 0xE83FA8, 0x1F77FF, 0xB847D6, 0xFF7A1F, 0xB847D6];
const KIT2 = [0xF2C12E, 0x2EF27A, 0xF22E6B, 0x8C2EF2];

// the big set: 16 zones a minor third apart, two velocity layers each (1-80 silent, 81-127 a sine at the zone's
// root), 12 s each: 17 M frames, the slot holds 4 M
function wav16(samples, rate = 44100) {
  const n = samples.length, b = Buffer.alloc(44 + n * 2);
  b.write('RIFF', 0); b.writeUInt32LE(36 + n * 2, 4); b.write('WAVE', 8); b.write('fmt ', 12);
  b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * 2, 28);
  b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(n * 2, 40);
  for (let i = 0; i < n; i++) b.writeInt16LE(Math.round(samples[i] * 32767), 44 + i * 2);
  return b;
}
function bigPack() {
  const files = {}, rate = 44100, n = 12 * rate, silent = wav16(new Float32Array(n));
  let sfz = '<group>\nampeg_release=0.3\n';
  for (let z = 0; z < 16; z++) {
    const root = 36 + 3 * z, f = 440 * 2 ** ((root - 69) / 12), x = new Float32Array(n);
    for (let i = 0; i < n; i++) x[i] = 0.5 * Math.min(1, i / 200) * Math.sin(2 * Math.PI * f * i / rate);
    files[`BigPack/Equator/Samples/Big Set/Big Set-${root}-127.wav`] = wav16(x);
    files[`BigPack/Equator/Samples/Big Set/Big Set-${root}-80.wav`] = silent;
    const lo = z ? root - 1 : 0, hi = z < 15 ? root + 1 : 127;
    sfz += `\n<region> sample=Big Set-${root}-80.wav\nlokey=${lo}\nhikey=${hi}\npitch_keycenter=${root}\nlovel=1\nhivel=80\n`;
    sfz += `\n<region> sample=Big Set-${root}-127.wav\nlokey=${lo}\nhikey=${hi}\npitch_keycenter=${root}\nlovel=81\nhivel=127\n`;
  }
  files['BigPack/Equator/Samples/Big Set/Big Set.sfz'] = Buffer.from(sfz);
  files['BigPack/Equator/Presets/Big Keys.equatorpreset'] = Buffer.from('<?xml version="1.0"?>\n<EQUATOR_PRESET>\n  <PARAM id="Sampler 1Enabled" value="0"/>\n  <PARAM id="Sampler 2Enabled" value="1"/>\n'
    + '  <SAMPLER>\n    <Module_1>\n      <Instrument UUID="0" Name="Big Set"/>\n    </Module_1>\n    <Module_0>\n      <Instrument UUID="0" Name="Elsewhere"/>\n    </Module_0>\n  </SAMPLER>\n</EQUATOR_PRESET>\n');
  files['BigPack/BigPack.manifest'] = Buffer.from('<?xml version="1.0"?>\n<SoundPack name="Big Pack">\n<Preset engine="Equator" name="Big Keys" path="Equator/Presets/Big Keys.equatorpreset" colours=""/>\n</SoundPack>\n');
  return files;
}

export default (S) => {
  const lp = S.lightpad({ grid: true });
  const at = {};
  S.media(0.05, 'card', { dir: fileURLToPath(new URL('./packs/', import.meta.url)), label: 'TEST CARD' });
  S.media(0.06, 'big', { files: bigPack(), label: 'BIG' });
  const VB = S.VB, DATA = 6;
  S.button(0.3, VB.K2); S.button(0.45, VB.K2);          // SOUND, then its PACKS tab: the sources
  S.button(0.8, VB.ENTER);                              // "card"
  S.enc(1.1, DATA, 1); S.button(1.2, VB.ENTER);          // ".." -> TestPack, open it (its manifest read, each sound looked at)
  S.enc(1.6, DATA, 1); S.button(1.7, VB.ENTER);          // Test Lead: into part 1's slot
  S.at(2.8, () => { at.p1 = S.value('p1_sound'); });
  S.shot(2.8, 'packs_list');
  S.touch(3.0, 1, 57, 0.8, { press: 0.5, vel: 0.8 });   // A3: the FLAC (C3) 9 semitones up = 220 Hz
  S.touch(4.0, 1, 64, 0.8, { press: 0.5, vel: 0.8 });   // E4: the looped WAV (C5) 8 down = 329.6 Hz
  S.touch(5.0, 1, 84, 1.2, { press: 0.5, vel: 0.8 });   // C6: past the WAV's own 0.5 s: its loop holds the note
  S.enc(6.2, DATA, 1); S.button(6.3, VB.ENTER);          // Test Synth: synth only, refused
  S.at(6.4, () => { at.p1b = S.value('p1_sound'); });
  S.button(6.5, VB.RIGHT); S.button(6.6, VB.RIGHT); S.button(6.7, VB.RIGHT);   // part 4 (the list stays)
  S.enc(6.8, DATA, 2); S.button(6.9, VB.ENTER);          // Test Kit 4x4: into part 4's slot
  S.at(7.8, () => { at.p4 = S.value('p4_sound'); at.words = Array.from({ length: 16 }, (_, p) => S.lpHeapWord(p)); });
  S.touch(8.0, 9, 36, 0.3, { press: 0.5, vel: 0.9 });   // square 0 (bottom left): SampIndex 0 = 001 Test Kick
  S.touch(8.4, 9, 39, 0.3, { press: 0.5, vel: 0.5 });   // square 3: the Tick, soft layer (1-90): 440 Hz
  S.touch(8.8, 9, 39, 0.3, { press: 0.5, vel: 0.95 });  // square 3: the Tick, hard layer (91-127): 880 Hz
  S.touch(9.2, 9, 44, 0.3, { press: 0.5, vel: 0.9 });   // square 8: a Factory patch: silent
  S.shot(9.6, 'packs_kit');
  S.enc(9.8, DATA, 2); S.button(9.9, VB.ENTER);          // Test Groove Kit Long Name 2x2: into part 4's slot
  S.at(10.8, () => { at.p4b = S.value('p4_sound'); at.words2 = Array.from({ length: 16 }, (_, p) => S.lpHeapWord(p)); });
  S.touch(11.0, 9, 36, 0.4, { press: 0.5, vel: 0.9 });  // square 0: sound A (bottom left quarter), 110 Hz
  S.touch(11.5, 9, 41, 0.4, { press: 0.5, vel: 0.9 });  // square 5: the same quarter
  S.touch(12.0, 9, 51, 0.4, { press: 0.5, vel: 0.9 });  // square 15: sound D (top right), 660 Hz
  S.touch(12.5, 9, 44, 0.4, { press: 0.5, vel: 0.9 });  // square 8: sound C (top left), 330 Hz
  S.shot(13.0, 'packs_kit2');
  S.enc(13.2, DATA, -6); S.button(13.3, VB.ENTER);       // ".." out of the pack
  S.button(13.6, VB.ENTER);                             // ".." to the sources
  S.enc(13.8, DATA, 1); S.button(13.9, VB.ENTER);        // "big"
  S.enc(14.1, DATA, 1); S.button(14.2, VB.ENTER);        // BigPack
  S.button(14.3, VB.LEFT); S.button(14.4, VB.LEFT);      // part 2
  S.enc(14.5, DATA, 1); S.button(14.6, VB.ENTER);        // Big Keys (its sampler 2): into part 2's slot
  S.at(17.0, () => { at.p2 = S.value('p2_sound'); });
  S.shot(17.0, 'packs_big');
  S.touch(17.2, 2, 60, 6.6, { press: 0.5, vel: 0.6 });  // C4 at velocity 76: the kept layer (81-127) plays it; cut at ~5.9 s
  S.check = at;
};
function pitch(L, R, sr, t0, t1) {                     // autocorrelation's best lag between 60 and 1000 Hz
  const a = Math.floor(t0 * sr), n = Math.floor((t1 - t0) * sr), x = new Float32Array(n);
  for (let i = 0; i < n; i++) x[i] = L[a + i] + R[a + i];
  let best = 0, bl = 0;
  for (let lag = Math.floor(sr / 1000); lag < sr / 60; lag++) { let s = 0; for (let i = 0; i + lag < n; i++) s += x[i] * x[i + lag]; if (s > best) { best = s; bl = lag; } }
  return bl ? sr / bl : 0;
}
const rms = (L, R, sr, t0, t1) => { let q = 0, n = 0; for (let i = Math.floor(t0 * sr); i < Math.floor(t1 * sr); i++) { q += L[i] * L[i] + R[i] * R[i]; n++; } return Math.sqrt(q / Math.max(1, n)); };
const near = (f, want) => Math.abs(f - want) < want * 0.02;
export function check({ S, L, R, sr }) {
  const a = S.check, f1 = pitch(L, R, sr, 3.3, 3.7), f2 = pitch(L, R, sr, 4.3, 4.7);
  const loopHeld = rms(L, R, sr, 5.9, 6.1), kick = rms(L, R, sr, 8.0, 8.15), none = rms(L, R, sr, 9.22, 9.4);
  const soft = pitch(L, R, sr, 8.42, 8.65), hard = pitch(L, R, sr, 8.82, 9.05);
  const q0 = pitch(L, R, sr, 11.02, 11.35), q0b = pitch(L, R, sr, 11.52, 11.85), q3 = pitch(L, R, sr, 12.02, 12.3), q2 = pitch(L, R, sr, 12.52, 12.8);
  const bigF = pitch(L, R, sr, 17.6, 18.0), bigOn = rms(L, R, sr, 19.0, 19.5), bigCut = rms(L, R, sr, 23.5, 23.8);
  const rgb = (w) => (w >>> 0) & 0xffffff, w4 = a.words || [], w2 = a.words2 || [];
  return {
    lead_loaded_into_part1: a.p1 === 30,
    flac_pitch_hz: +f1.toFixed(1), flac_right_sample_and_pitch: near(f1, 220),
    wav_pitch_hz: +f2.toFixed(1), wav_right_sample_and_pitch: near(f2, 329.63),
    wav_loop_rms: +loopHeld.toFixed(4), wav_loop_holds_the_note: loopHeld > 0.01,
    synth_only_refused_part_keeps_its_sound: a.p1b === 30,
    kit_loaded_into_part4: a.p4 === 33,
    kit_kick_rms: +kick.toFixed(4), kit_kick_sounds: kick > 0.01,
    kit_velocity_layers_hz: [+soft.toFixed(1), +hard.toFixed(1)], kit_velocity_layers: near(soft, 440) && near(hard, 880),
    kit_factory_pad_silent: none < kick * 0.1,
    lightpad_kit_colours: w4.length === 16 && w4.every((w, p) => rgb(w) === KIT4[p]),
    kit2x2_loaded: a.p4b === 33,
    kit2x2_quarters_hz: [q0, q0b, q3, q2].map((f) => +f.toFixed(1)), kit2x2_quarters: near(q0, 110) && near(q0b, 110) && near(q3, 660) && near(q2, 330),
    lightpad_kit2x2_colours: w2.length === 16 && w2.every((w, p) => rgb(w) === KIT2[(p >> 3) * 2 + ((p & 3) >> 1)]),
    big_loaded_into_part2: a.p2 === 31,
    big_pitch_hz: +bigF.toFixed(1), big_pitch: near(bigF, 261.63), big_kept_layer_plays_at_any_velocity: bigOn > 0.02,
    big_rms_on_cut: [+bigOn.toFixed(4), +bigCut.toFixed(4)], big_shortened_with_a_fade: bigCut < bigOn * 0.1,          // (after the cut only the room's tail)
  };
}
