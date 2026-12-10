#!/usr/bin/env python3
"""Makes test/packs/TestPack: a made-up pack laid out the way ROLI NOISE's packs are (as their zips unpack), for
test/s_packs.mjs. Nothing in it comes from a ROLI pack: sine tones, noise bursts, colours and names made up here.

  Equator/Presets/<sound>.equatorpreset   which sampler module is on (<SAMPLER><Module_0|1><Instrument Name=...>)
  Equator/Samples/<set>/<set>.sfz          the set's regions, samples beside it
  Equator/Colours/<sound>.colours          2 colours
  Multisynth/Presets/<kit>.Multisynth      one patch a pad (SynthStringState), SampContext + SampIndex
  Multisynth/Presets/<kit>.Multisynth.resources/NNN name[-lovel-hivel].wav|flac
  Multisynth/Colours/<kit>.colours         16 (4 x 4) or 4 (2 x 2) colours, the list from the top left

  python3 tools/packs/make_testpack.py [out folder]     (default test/packs/TestPack; needs ffmpeg for the FLACs)
SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
"""
import math, os, random, shutil, struct, subprocess, sys, wave

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', 'test', 'packs', 'TestPack')
random.seed(7)


def tone(freq, secs, rate=44100, amp=0.5, decay=0.0, attack=0.005):
    n = int(secs * rate)
    out = []
    for i in range(n):
        t = i / rate
        env = min(1.0, t / attack) if attack > 0 else 1.0
        if decay > 0: env *= math.exp(-t / decay)
        out.append(amp * env * math.sin(2 * math.pi * freq * t))
    return out


def noise(secs, rate=44100, amp=0.5, decay=0.05):
    return [amp * math.exp(-(i / rate) / decay) * (random.random() * 2 - 1) for i in range(int(secs * rate))]


def write_wav(path, frames, rate=44100, ch=1, bits=16, loop=None):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = bytearray()
    for x in frames:
        for _ in range(ch):
            v = max(-1.0, min(1.0, x))
            if bits == 16: data += struct.pack('<h', int(v * 32767))
            else: data += struct.pack('<i', int(v * 8388607))[:3]
    ba = ch * bits // 8
    chunks = b'fmt ' + struct.pack('<IHHIIHH', 16, 1, ch, rate, rate * ba, ba, bits)
    chunks += b'data' + struct.pack('<I', len(data)) + bytes(data) + (b'\0' if len(data) & 1 else b'')
    if loop:
        smpl = struct.pack('<9I', 0, 0, int(1e9 / rate), 60, 0, 0, 0, 1, 0) + struct.pack('<6I', 0, 0, loop[0], loop[1] - 1, 0, 0)
        chunks += b'smpl' + struct.pack('<I', len(smpl)) + smpl
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 4 + len(chunks)) + b'WAVE' + chunks)


def write_flac(path, frames, rate=44100, ch=1):
    tmp = path + '.tmp.wav'
    write_wav(tmp, frames, rate, ch)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', tmp, '-c:a', 'flac', path], check=True)
    os.remove(tmp)


def text(path, s):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', newline='\n') as f: f.write(s)


def colours(path, rgb):
    text(path, '<?xml version="1.0" encoding="UTF-8"?>\n\n<COLOURS appVersion="Noise for Blocks 0.0.1" count="%d">\n%s</COLOURS>\n'
         % (len(rgb), ''.join('  <COLOUR argb="ff%06x"/>\n' % c for c in rgb)))


def equator(path, s1, s2, name1, name2, conns):
    params = ''.join('  <PARAM id="Sampler %dEnabled" value="%d"/>\n  <PARAM id="Sampler %dLevel" value="0.8"/>\n' % (k, on, k) for k, on in ((1, s1), (2, s2)))
    cx = ''.join('    <CONNECTION source="%s" dest="%s" weight="%s" mapping="0"/>\n' % c for c in conns)
    mods = ''.join('    <Module_%d>\n      <Instrument UUID="00000000-0000-4000-8000-00000000000%d" Name="%s"/>\n    </Module_%d>\n' % (m, m, n, m)
                   for m, n in ((1, name2), (0, name1)) if n)
    text(path, '<?xml version="1.0" encoding="UTF-8"?>\n\n<EQUATOR_PRESET version="1.9.4" uuid="0" tags="Test" description="made up">\n'
               '  <MODMATRIX>\n%s  </MODMATRIX>\n%s  <SAMPLER>\n%s  </SAMPLER>\n</EQUATOR_PRESET>\n' % (cx, params, mods))


def multisynth(path, pads):
    """pads: a list of (context, index) per patch, in order (the first = the lowest note)."""
    st = ''
    for i, (ctx, idx) in enumerate(pads):
        st += ('    <SynthStringState name="SynthStates%d">\n      <SynthPreset name="pad %d" version="2.2.0.51">\n'
               '        <VObjectArray name="params" count="4">\n'
               '          <SynthParamTuple name="VoiceCount" val="1" />\n'
               '          <SynthParamTuple name="SampContext" val="%s" />\n'
               '          <SynthParamTuple name="SampIndex" val="%d" />\n'
               '          <SynthParamTuple name="Cutoff" val="100.0 %%" />\n'
               '        </VObjectArray>\n      </SynthPreset>\n    </SynthStringState>\n') % (i, i, ctx, idx)
    text(path, '<?xml version="1.0" encoding="UTF-8"?>\n\n<root version="2.2.0.51" uuid="0">\n%s</root>\n' % st)


def main():
    if os.path.isdir(OUT): shutil.rmtree(OUT)
    E, M = os.path.join(OUT, 'Equator'), os.path.join(OUT, 'Multisynth')
    # a melodic set: a FLAC (C3) and a looped 24-bit stereo WAV at 48 kHz (C5), Equator's way
    sd = os.path.join(E, 'Samples', 'Test Lead Set')
    write_flac(os.path.join(sd, 'Test Lead Set-C3-127.flac'), tone(130.81, 1.2, decay=2.0))
    c5 = 523.25; per = 48000 / c5; L1 = int(round(per * 200))
    write_wav(os.path.join(sd, 'Test Lead Set-C5-127.wav'), tone(c5, 0.5, rate=48000, amp=0.4)[:max(L1 + 10, 24000)], rate=48000, ch=2, bits=24, loop=(L1 - int(round(per * 100)), L1))
    text(os.path.join(sd, 'Test Lead Set.sfz'), '<group>\nampeg_release=0.4\n\n<region> sample=Test Lead Set-C3-127.flac\nlokey=0\nhikey=59\npitch_keycenter=48\n\n'
         '<region> sample=Test Lead Set-C5-127.wav\nlokey=60\nhikey=127\npitch_keycenter=72\nvolume=-6\n')
    text(os.path.join(sd, 'Test Lead Set.uuid'), '00000000000040008000000000000000\n')
    P = os.path.join(E, 'Presets')
    conns = [('Slide 1', 'Filter 1 CutOff', '0.5'), ('Press 1', 'Amp Envelope:4', '0.6'), ('Strike 1:0', 'Filter 1 CutOff', '0.3')]
    equator(os.path.join(P, 'Test Lead.equatorpreset'), 1, 0, 'Test Lead Set', 'Not In This Pack', conns)   # Module_1: a leftover pointer, off
    equator(os.path.join(P, 'Test Synth.equatorpreset'), 0, 0, 'Test Lead Set', '', conns)                   # both samplers off: synth only
    equator(os.path.join(P, 'Test Factory.equatorpreset'), 1, 0, 'Factory Strings', '', conns)              # a set that is not in the pack
    colours(os.path.join(E, 'Colours', 'Test Lead.colours'), [0x3D8BFF, 0xFF8A3D])
    colours(os.path.join(E, 'Colours', 'Test Synth.colours'), [0x9B59FF, 0x59FFC8])
    colours(os.path.join(E, 'Colours', 'Test Factory.colours'), [0xFFD23D, 0xFF3D7A])
    # a 4 x 4 kit: SampIndex = the file's number (from 001, as in NOISE's kits); pad 3 has two velocity layers; pads 4-15
    # Factory (silent)
    K = os.path.join(M, 'Presets')
    r4 = os.path.join(K, 'Test Kit 4x4.Multisynth.resources')
    write_wav(os.path.join(r4, '001 Test Kick.wav'), tone(55, 0.4, amp=0.9, decay=0.12, attack=0.001))
    write_wav(os.path.join(r4, '002 Test Snare.wav'), noise(0.25, amp=0.7, decay=0.06))
    write_wav(os.path.join(r4, '003 Test Hat.wav'), noise(0.05, amp=0.5, decay=0.012))
    write_flac(os.path.join(r4, '004 Test Tick-1-90.flac'), tone(440, 0.3, amp=0.6, decay=0.15), ch=2)
    write_wav(os.path.join(r4, '005 Test Tick-91-127.wav'), tone(880, 0.3, amp=0.6, decay=0.15), ch=2, bits=24)
    multisynth(os.path.join(K, 'Test Kit 4x4.Multisynth'), [('KitFolder', 1), ('KitFolder', 2), ('KitFolder', 3), ('KitFolder', 4)] + [('Factory', 9)] * 12)
    colours(os.path.join(M, 'Colours', 'Test Kit 4x4.colours'),
            [0x1F77FF, 0x2EE6C8, 0xFF7A1F, 0xFF7A1F, 0x1F77FF, 0x2EE6C8, 0xFF7A1F, 0xFF7A1F,
             0xE83FA8, 0xE83FA8, 0x3F8FE8, 0xE83FA8, 0x1F77FF, 0xB847D6, 0xFF7A1F, 0xB847D6])
    # a 2 x 2 kit: four sounds, each a quarter of the pad; files and SampIndex from 000, as NOISE's Groove kits; a name of
    # 24+ characters (the slot shows 23: it must still be found again by its whole name)
    G2 = 'Test Groove Kit Long Name 2x2'
    r2 = os.path.join(K, G2 + '.Multisynth.resources')
    for i, f in enumerate((110, 220, 330, 660)):
        write_wav(os.path.join(r2, '%03d Test Drum %s.wav' % (i, 'ABCD'[i])), tone(f, 0.4, amp=0.7, decay=0.2))
    multisynth(os.path.join(K, G2 + '.Multisynth'), [('KitFolder', i) for i in range(4)])
    colours(os.path.join(M, 'Colours', G2 + '.colours'), [0xF2C12E, 0x2EF27A, 0xF22E6B, 0x8C2EF2])
    # a kit of synth patches only (no .resources folder)
    multisynth(os.path.join(K, 'Test Synth Kit 4x4.Multisynth'), [('Factory', i) for i in range(16)])
    colours(os.path.join(M, 'Colours', 'Test Synth Kit 4x4.colours'), [0x777777] * 16)
    pre = lambda e, n, p, c: '<Preset engine="%s" name="%s" path="%s" uuid="0" learn="" colours="%s"/>\n' % (e, n, p, c)
    text(os.path.join(OUT, 'TestPack.manifest'),
         '<?xml version="1.0" encoding="UTF-8"?>\n\n<SoundPack name="Test Pack" version="1.0.0" id="test.fingerpaint.pack">\n'
         + pre('Equator', 'Test Lead', 'Equator/Presets/Test Lead.equatorpreset', 'Equator/Colours/Test Lead.colours')
         + pre('Equator', 'Test Synth', 'Equator/Presets/Test Synth.equatorpreset', 'Equator/Colours/Test Synth.colours')
         + pre('Equator', 'Test Factory', 'Equator/Presets/Test Factory.equatorpreset', 'Equator/Colours/Test Factory.colours')
         + pre('Multisynth', 'Test Kit 4x4', 'Multisynth/Presets/Test Kit 4x4.Multisynth', 'Multisynth/Colours/Test Kit 4x4.colours')
         + pre('Multisynth', 'Test Synth Kit 4x4', 'Multisynth/Presets/Test Synth Kit 4x4.Multisynth', 'Multisynth/Colours/Test Synth Kit 4x4.colours')
         + pre('Multisynth', G2, 'Multisynth/Presets/%s.Multisynth' % G2, 'Multisynth/Colours/%s.colours' % G2)
         + '<File engine="Equator" path="Equator/Samples/Test Lead Set/Test Lead Set.sfz"/>\n<Author>FINGERPAINT tests</Author>\n</SoundPack>\n')
    print('made', OUT)


if __name__ == '__main__':
    main()
