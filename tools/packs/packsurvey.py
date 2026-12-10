#!/usr/bin/env python3
"""packsurvey.py - read-only survey of ROLI NOISE pack folders for FINGERPAINT's pack loader.
Usage: python -I packsurvey.py <pack root> <out folder>
Reads only. Writes summary.txt, sfz.csv, opcodes.csv, samples.csv into <out folder>. Standard library only.
Prints no audio data, only names, sizes, formats and SFZ/manifest structure."""
import csv, os, re, struct, sys
from collections import Counter, defaultdict

def flac_info(p):
    with open(p, 'rb') as f:
        if f.read(4) != b'fLaC': return None
        while True:
            h = f.read(4)
            if len(h) < 4: return None
            t, ln = h[0] & 0x7f, int.from_bytes(h[1:4], 'big'); d = f.read(ln)
            if t == 0:
                v = int.from_bytes(d[10:18], 'big')
                rate = v >> 44; ch = ((v >> 41) & 7) + 1; bps = ((v >> 36) & 31) + 1; n = v & ((1 << 36) - 1)
                maxblk = int.from_bytes(d[2:4], 'big')
                return dict(fmt='flac', rate=rate, ch=ch, bits=bps, frames=n, maxblock=maxblk)
            if h[0] & 0x80: return None

def wav_info(p):
    with open(p, 'rb') as f:
        h = f.read(12)
        if h[:4] != b'RIFF' or h[8:12] != b'WAVE': return None
        info = {'fmt': 'wav'}; loops = 0
        while True:
            c = f.read(8)
            if len(c) < 8: break
            cid, ln = c[:4], struct.unpack('<I', c[4:])[0]
            if cid == b'fmt ':
                d = f.read(ln); tag, ch, rate, _, ba, bits = struct.unpack('<HHIIHH', d[:16])
                info.update(tag=tag, ch=ch, rate=rate, bits=bits, ba=ba)
            elif cid == b'data':
                info['frames'] = ln // max(1, info.get('ba', 1)); f.seek(ln + (ln & 1), 1)
            elif cid == b'smpl':
                d = f.read(ln); loops = struct.unpack('<I', d[28:32])[0] if ln >= 36 else 0
                if ln & 1: f.read(1)
            else: f.seek(ln + (ln & 1), 1)
        info['smpl_loops'] = loops
        return info

def audio_info(p):
    e = os.path.splitext(p)[1].lower()
    try:
        return flac_info(p) if e == '.flac' else wav_info(p) if e == '.wav' else None
    except Exception as ex:
        return {'error': str(ex)}

def strip_comments(t):
    return '\n'.join(l.split('//')[0] for l in t.splitlines())

def sfz_parse(txt):
    """returns list of (header, {opcode: value}) in file order; values may contain spaces (sample=)"""
    out = []; txt = strip_comments(txt)
    for m in re.finditer(r'<(\w+)>([^<]*)', txt):
        hdr, body = m.group(1), m.group(2); ops = {}
        for om in re.finditer(r'(\w+)=(.*?)(?=\s+\w+=|$)', body.strip(), re.S):
            ops[om.group(1)] = om.group(2).strip()
        out.append((hdr, ops))
    return out

def main():
    root, outd = sys.argv[1], sys.argv[2]; os.makedirs(outd, exist_ok=True)
    lines = []; P = lines.append
    opcodes = Counter(); headers = Counter(); opvals = defaultdict(Counter)
    sfz_rows = []; sample_rows = []; fmt_count = Counter(); total = Counter()
    packs = sorted(d for d in os.listdir(root) if os.path.isdir(os.path.join(root, d)))
    P('root %s: %d pack folders' % (root, len(packs)))
    for pk in packs:
        base = os.path.join(root, pk); ext = Counter(); size = 0; files = []
        for dp, dn, fn in os.walk(base):
            for n in fn:
                fp = os.path.join(dp, n); s = os.path.getsize(fp); size += s
                ext[os.path.splitext(n)[1].lower()] += 1; files.append((os.path.relpath(fp, base), s))
        mans = [f for f, _ in files if f.lower().endswith('.manifest')]
        P('\n== %s  %.1f MB  %s  manifest=%s' % (pk, size / 1e6, ' '.join('%s:%d' % kv for kv in sorted(ext.items())), mans[:2]))
        dirs = Counter(os.path.dirname(f) for f, _ in files)
        for d, c in sorted(dirs.items())[:40]: P('   dir %-60s %d files' % (d or '.', c))
        # sfz files
        for rel, s in files:
            if not rel.lower().endswith('.sfz'): continue
            fp = os.path.join(base, rel)
            try: txt = open(fp, 'rb').read().decode('utf-8', 'replace')
            except OSError: continue
            secs = sfz_parse(txt); regions = 0; frames = 0; rates = set(); chans = set(); bytes16 = 0; missing = 0
            keys = []; vel_layers = set(); loopm = Counter(); default_path = ''
            ctl = {}; grp = {}
            for hdr, ops in secs:
                headers[hdr] += 1
                for k, v in ops.items():
                    opcodes[k] += 1
                    if len(opvals[k]) < 12 or v in opvals[k]: opvals[k][v[:40]] += 1
                if hdr == 'control': ctl = dict(ops); default_path = ops.get('default_path', '')
                elif hdr in ('group', 'global', 'master'): grp = dict(ops)
                elif hdr == 'region':
                    regions += 1; r = dict(grp); r.update(ops)
                    smp = r.get('sample', '')
                    sp = os.path.join(os.path.dirname(fp), *(default_path + smp).replace('\\', '/').split('/'))
                    inf = audio_info(sp) if os.path.exists(sp) else None
                    if inf is None or 'frames' not in inf: missing += 1
                    else:
                        frames += inf['frames']; rates.add(inf['rate']); chans.add(inf['ch'])
                        bytes16 += inf['frames'] * inf['ch'] * 2
                    keys.append((r.get('lokey', r.get('key', '')), r.get('hikey', r.get('key', '')), r.get('pitch_keycenter', r.get('key', ''))))
                    vel_layers.add((r.get('lovel', '1'), r.get('hivel', '127')))
                    loopm[r.get('loop_mode', '-')] += 1
            sfz_rows.append(dict(pack=pk, sfz=rel, regions=regions, missing=missing, rates=' '.join(map(str, sorted(rates))),
                                 chans=' '.join(map(str, sorted(chans))), pcm16_bytes=bytes16, vel_layers=len(vel_layers),
                                 loop_modes=' '.join('%s:%d' % kv for kv in loopm.items()),
                                 keys=' '.join('%s-%s@%s' % k for k in keys[:24])))
            total['sfz'] += 1; total['regions'] += regions; total['pcm16'] += bytes16
        for rel, s in files:
            e = os.path.splitext(rel)[1].lower()
            if e in ('.flac', '.wav'):
                inf = audio_info(os.path.join(base, rel)) or {}
                fmt_count[(e, inf.get('rate'), inf.get('ch'), inf.get('bits'))] += 1
                if len(sample_rows) < 4000:
                    sample_rows.append(dict(pack=pk, file=rel, bytes=s, **{k: inf.get(k) for k in ('rate', 'ch', 'bits', 'frames', 'smpl_loops')}))
    P('\n== totals: %d sfz, %d regions, %.1f MB as 16-bit PCM' % (total['sfz'], total['regions'], total['pcm16'] / 1e6))
    P('== sample formats (ext, rate, ch, bits): count')
    for k, c in fmt_count.most_common(): P('   %s %d' % (k, c))
    P('== sfz headers: %s' % dict(headers))
    P('== sfz opcodes (count: sample values)')
    for k, c in opcodes.most_common(): P('   %-28s %6d  %s' % (k, c, ' | '.join('%s(%d)' % kv for kv in opvals[k].most_common(8))))
    with open(os.path.join(outd, 'summary.txt'), 'w', encoding='utf-8') as f: f.write('\n'.join(lines) + '\n')
    for name, rows in (('sfz.csv', sfz_rows), ('samples.csv', sample_rows)):
        if rows:
            with open(os.path.join(outd, name), 'w', newline='', encoding='utf-8') as f:
                w = csv.DictWriter(f, fieldnames=list(rows[0].keys())); w.writeheader(); w.writerows(rows)
    print('\n'.join(lines))

if __name__ == '__main__':
    main()
