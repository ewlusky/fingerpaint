#!/usr/bin/env python3
"""A pack of broken and odd files for host_test's "packs" case (under the address sanitizer): the loader must refuse or
survive each one, never read or write outside its buffers. Laid out like a NOISE pack.

  python3 test/make_brokenpack.py <out folder> <a good FLAC to cut up>
SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
"""
import os, struct, sys

out, flac = sys.argv[1], sys.argv[2]
P = os.path.join(out, 'BrokenPack')
good = open(flac, 'rb').read()


def put(rel, data):
    p = os.path.join(P, rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'wb') as f: f.write(data if isinstance(data, bytes) else data.encode())


def wav(ch=1, bits=16, rate=44100, data=b'\0\0' * 400, claim=None, fmt=1, ba=None, extra=b''):
    ba = ch * bits // 8 if ba is None else ba
    d = b'data' + struct.pack('<I', len(data) if claim is None else claim) + data
    f = b'fmt ' + struct.pack('<IHHIIHH', 16, fmt, ch, rate, rate * max(ba, 1), ba, bits)
    body = b'WAVE' + f + extra + d
    return b'RIFF' + struct.pack('<I', len(body)) + body


def smpl(l0, l1):
    s = struct.pack('<9I', 0, 0, 22675, 60, 0, 0, 0, 1, 0) + struct.pack('<6I', 0, 0, l0, l1, 0, 0)
    return b'smpl' + struct.pack('<I', len(s)) + s


def equator(set1, on1=1, set2='', on2=0):
    return ('<?xml version="1.0"?>\n<EQUATOR_PRESET>\n<PARAM id="Sampler 1Enabled" value="%d"/>\n<PARAM id="Sampler 2Enabled" value="%d"/>\n'
            '<SAMPLER>\n<Module_0>\n<Instrument UUID="0" Name="%s"/>\n</Module_0>\n<Module_1>\n<Instrument UUID="0" Name="%s"/>\n</Module_1>\n</SAMPLER>\n</EQUATOR_PRESET>\n'
            % (on1, on2, set1, set2))


S = 'Equator/Samples/'
presets = []
def sound(name, sfz_text, files):
    put(S + name + '/' + name + '.sfz', sfz_text)
    for fn, data in files.items(): put(S + name + '/' + fn, data)
    put('Equator/Presets/%s.equatorpreset' % name, equator(name))
    presets.append(('Equator', name, 'Equator/Presets/%s.equatorpreset' % name))


# samples that lie or end early
sound('Cut Flac', '<region> sample=a.flac\nlokey=0\nhikey=127\npitch_keycenter=60\n<region> sample=b.flac key=61\n<region> sample=c.flac key=62\n',
      {'a.flac': good[:200], 'b.flac': good[:42], 'c.flac': b'fLaC' + b'\xff' * 3000})
sound('Lying Wav', '<region> sample=huge.wav key=60\n<region> sample=nochan.wav key=61\n<region> sample=bits12.wav key=62\n'
      '<region> sample=noalign.wav key=63\n<region> sample=loop.wav key=64 loop_mode=loop_continuous\n<region> sample=float.wav key=65\n'
      '<region> sample=empty.wav key=66\n<region> sample=riffonly.wav key=67\n<region> sample=oddchunk.wav key=68\n',
      {'huge.wav': wav(claim=0x7ffffff0), 'nochan.wav': wav(ch=0), 'bits12.wav': wav(bits=12), 'noalign.wav': wav(ba=0),
       'loop.wav': wav(extra=smpl(0xfffffff0, 5)), 'float.wav': wav(fmt=3, bits=32, data=struct.pack('<4f', float('nan'), float('inf'), -1e30, 0.5) * 50),
       'empty.wav': b'', 'riffonly.wav': b'RIFF\x04\0\0\0WAVE', 'oddchunk.wav': b'RIFF\xff\xff\xff\x7fWAVEfmt \xff\xff\xff\x7f'})
long_name = 'x' * 300 + '.wav'
sound('Odd Sfz', '/* a comment that never ends\n<region> sample=never.wav\n', {})
sound('Odd Sfz 2', '<control> default_path=../../../../../\n<region> sample=etc/passwd key=60\n<region> sample=%s key=61\n'
      '<region> sample=ok.wav lokey=zz hikey=c#-1 pitch_keycenter=h9 lovel=-50 hivel=900 volume=-1000 tune=99999 transpose=-500\n'
      '<region> sample=ok.wav key=70 loop_start=900 loop_end=10 offset=99999999 end=0 loop_mode=loop_sustain\n'
      '<region> sample=ok.wav key=71 offset=-5 end=-9 loop_start=-3 loop_end=-1\n<group> lokey=200 hikey=-3\n<region> sample=ok.wav\n<region>\n<region> sample=\n'
      % long_name, {'ok.wav': wav(data=struct.pack('<200h', *([3000, -3000] * 100)))})
sound('Many Regions', ''.join('<region> sample=r%d.wav key=%d lovel=%d hivel=%d\n' % (i % 9, i % 128, (i * 7) % 127, 127) for i in range(400)),
      {'r%d.wav' % i: wav(data=struct.pack('<64h', *([i * 300] * 64))) for i in range(9)})
put(S + 'Big Text/Big Text.sfz', '// ' + 'x' * (300 * 1024) + '\n<region> sample=a.wav\n')
put('Equator/Presets/Big Text.equatorpreset', equator('Big Text')); presets.append(('Equator', 'Big Text', 'Equator/Presets/Big Text.equatorpreset'))
put(S + 'Empty/Empty.sfz', '')
put('Equator/Presets/Empty.equatorpreset', equator('Empty')); presets.append(('Equator', 'Empty', 'Equator/Presets/Empty.equatorpreset'))
put('Equator/Presets/No Name.equatorpreset', equator('', 1)); presets.append(('Equator', 'No Name', 'Equator/Presets/No Name.equatorpreset'))
put('Equator/Presets/Climbs.equatorpreset', equator('../../../Cut Flac', 1)); presets.append(('Equator', 'Climbs', 'Equator/Presets/Climbs.equatorpreset'))
put('Equator/Presets/Garbage.equatorpreset', b'\x00\xff<SAMPLER><Module_0><Instrument Name="' + b'q' * 5000); presets.append(('Equator', 'Garbage', 'Equator/Presets/Garbage.equatorpreset'))
# kits: odd patch lists and file names
K = 'Multisynth/Presets/'
st = lambda ctx, idx: '<SynthStringState name="s"><SynthParamTuple name="SampContext" val="%s" /><SynthParamTuple name="SampIndex" val="%s" /></SynthStringState>\n' % (ctx, idx)
put(K + 'Odd Kit 4x4.Multisynth', '<root>\n' + ''.join(st('KitFolder', v) for v in ('-5', '99999', '1e9', 'abc', '2', '2', '3')) + st('KitFolder', '1') * 33 + '</root>\n')
for fn, data in {'abc.wav': wav(), '999999999999 x-200-100.wav': wav(), '002 Snare-5-1.wav': wav(), '003 Zero.wav': b'',
                 '001 Kick--3-9999.flac': good[:300], '004 ' + 'n' * 200 + '.wav': wav()}.items():
    put(K + 'Odd Kit 4x4.Multisynth.resources/' + fn, data)
presets.append(('Multisynth', 'Odd Kit 4x4', K + 'Odd Kit 4x4.Multisynth'))
put(K + 'Many Files 2x2.Multisynth', '<root>' + st('KitFolder', 0) * 4 + '</root>')
for i in range(120): put(K + 'Many Files 2x2.Multisynth.resources/%03d Hit-%d-%d.wav' % (i, i % 128, 127), wav(data=b'\x10\x20' * 50))
presets.append(('Multisynth', 'Many Files 2x2', K + 'Many Files 2x2.Multisynth'))
put(K + 'No Xml 4x4.Multisynth.resources/001 A.wav', wav(data=b'\x10\x20' * 500)); presets.append(('Multisynth', 'No Xml 4x4', K + 'No Xml 4x4.Multisynth'))
# colours that lie
put('Equator/Colours/Lying.colours', '<COLOURS count="16">' + '<COLOUR argb="ffzz"/>' * 40 + '<COLOUR argb="' + 'f' * 400)
# the manifest: odd attributes, a SWAM sound, more sounds than the list holds
lines = ['<Preset engine="%s" name="%s" path="%s" colours="Equator/Colours/Lying.colours"/>' % p for p in presets]
lines += ['<Preset engine="SWAM" name="Swam" path="SWAM/Presets/x.swam"/>', '<Preset name="Unterminated path="abc', '<Preset engine="Equator" path="Equator\\Presets\\Cut Flac.equatorpreset" name="Backslashes"/>']
lines += ['<Preset engine="Equator" name="Filler %d" path="Equator/Presets/Empty.equatorpreset"/>' % i for i in range(120)]
put('BrokenPack.manifest', '<?xml version="1.0"?>\n<SoundPack name="Broken">\n' + '\n'.join(lines) + '\n</SoundPack>\n')
print('made', P)
