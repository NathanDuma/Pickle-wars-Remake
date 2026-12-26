#!/usr/bin/env python3
"""Check the Cutting Room Floor findings (re/TCRF.md) against a copy of the game.

    python tools/tcrf_scan.py GAME_DIR [OUT_DIR]

GAME_DIR holds the original files (PW1.EXE, PW2.EXE, PW3.EXE and the six
archives PW1.ARC/GF/MIS, PW.ARC/GF/MIS). Nothing from the game is stored in the
repository; this script reads your copy and prints what it finds. With Pillow
installed and OUT_DIR given, it also saves the pictures used on the wiki page.
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cinematic   # noqa: E402
import level       # noqa: E402
import pwarc       # noqa: E402
import spr2png     # noqa: E402
import unlzexe91   # noqa: E402

ARCHIVES = ['PW1.ARC', 'PW1.GF', 'PW1.MIS', 'PW.ARC', 'PW.GF', 'PW.MIS']
DS = {'PW1': 0x22390}                 # data segment of PW1.EXE in its load image
CINE_TABLE = 0x8C10 + 0x1F8           # PW1.EXE: f_08C10's 56-entry opcode jump table


def load(game):
    files = {}
    headers = {}
    for a in ARCHIVES:
        data = open(os.path.join(game, a), 'rb').read()
        files[a] = {}
        headers[a] = []
        for name, _pos, _size, hdr, body in pwarc.entries(data):
            files[a][name] = body
            headers[a].append((name, hdr))
    images = {}
    for e in ('PW1', 'PW2', 'PW3'):
        exe, _info = unlzexe91.unpack(open(os.path.join(game, e + '.EXE'), 'rb').read())
        images[e] = exe[struct.unpack_from('<H', exe, 8)[0] * 16:]
    return files, headers, images


def rle_pairs(d):
    out = bytearray()
    for i in range(0, len(d) - 1, 2):
        out += bytes([d[i]]) * d[i + 1]
    return bytes(out)


def scripts(files):
    out = {}
    for a in ('PW1.MIS', 'PW.MIS'):
        for name, body in files[a].items():
            if re.match(r'PW\d\.C\d+$', name):
                lines = []
                cinematic.dis(body, out=lambda s: lines.append(str(s)))
                out[name] = '\n'.join(lines)
    return out


def section(title):
    print('\n== ' + title)


def main(argv):
    if not argv:
        print(__doc__)
        return 1
    game = argv[0]
    out_dir = argv[1] if len(argv) > 1 else None
    files, headers, images = load(game)
    cine = scripts(files)

    section('PW.D3 (PW.ARC): a second copy of DROP3.SPR')
    d3 = rle_pairs(files['PW.ARC']['PW.D3'])
    drop3, _ = spr2png.decode_spr(files['PW.ARC']['DROP3.SPR'])
    same = sum(1 for a, b in zip(d3, drop3) if a == b)
    print('PW.D3: %d bytes of (colour, count) pairs -> %d pixels; %d of 64000 match DROP3.SPR'
          % (len(files['PW.ARC']['PW.D3']), len(d3), same))
    used = sorted({level.parse(b)['backdrop'] for a in ('PW1.ARC', 'PW.ARC')
                   for n, b in files[a].items() if re.match(r'PW\d\.S\d+$', n)})
    print('backdrops the 42 levels use (DROP<n>.SPR):', used)

    section('FT0.SPR (PW.GF)')
    print('identical to PW.FT0 (the game font in PW.MIS):',
          files['PW.GF']['FT0.SPR'] == files['PW.MIS']['PW.FT0'])

    section('Songs')
    for e in ('PW1', 'PW2', 'PW3'):
        const = sorted(m.group(1)[0] for m in re.finditer(rb'\x6a(.)\x68\x04\x07\x9a', images[e]))
        var = len(re.findall(rb'\x56\x68\x04\x07\x9a', images[e]))
        by_cine = sorted({int(x) for n, t in cine.items() if n.startswith(e)
                          for x in re.findall(r'music cmd=0x704 (\d+)', t)})
        print('%s.EXE loads M%s (+%d by level number); its cinematics load M%s'
              % (e, const, var, by_cine))
    for a in ('PW1.MIS', 'PW.MIS'):
        print(a, 'holds', sorted(int(n[1:]) for n in files[a] if re.match(r'M\d+$', n)))

    section('Cinematic pictures (F<n>.SPR)')
    for a, prefix in (('PW1.GF', 'PW1'), ('PW.GF', 'PW')):
        have = {int(n[1:-4]) for n in files[a] if re.match(r'F\d+\.SPR$', n)}
        want = {int(x) for n, t in cine.items() if n.startswith(prefix) and (prefix != 'PW' or not n.startswith('PW1'))
                for x in re.findall(r'load_spr F(-?\d+)', t)}
        print(a, 'unused:', sorted(have - want), 'other files:', [n for n in files[a] if not re.match(r'F\d+\.SPR$', n)])

    section('Cinematic opcodes (PW1.EXE f_08C10)')
    table = struct.unpack_from('<56H', images['PW1'], CINE_TABLE)
    default = max(set(table), key=table.count)
    have = [i + 1 for i, v in enumerate(table) if v != default]
    names = {'load_spr': 1, 'visual_page': 2, 'active_page+clear': 3, 'wait_key': 4, 'wait': 5, 'caption': 6,
             'anim': 7, 'music': 11, 'end': 13, 'wipe': 16, 'op17': 17, 'getimage': 18, 'op19': 19, 'move': 20,
             'op21': 21, 'pal': 22, 'pal_cycle_on': 22, 'music_flag': 25, 'putimage': 30, 'frames': 31,
             'sound': 33, 'text': 43, 'op56': 56}
    seen = {names[w] for t in cine.values() for w in re.findall(r'^\S+\s+(\S+)', t, re.M) if w in names}
    print('implemented (own code):', have)
    print('used by the 27 scripts:', sorted(seen))
    print('implemented, never used:', sorted(set(have) - seen))
    print('unknown opcodes go to', hex(0x8C10 + default), '("mistake in action")')
    reps = sorted({int(x) for t in cine.values() for x in re.findall(r'repeat=(-?\d+)', t)})
    print('animation repeat counts used:', reps, '(0x9B = 155 would mean "until Esc")')

    section('Levels: drips and bytes after the end')
    total_drips = 0
    tails = []
    for a in ('PW1.ARC', 'PW.ARC'):
        for n, b in files[a].items():
            if re.match(r'PW\d\.S\d+$', n):
                lv = level.parse(b)
                total_drips += len(lv['drips'])
                if lv['rest_bytes']:
                    tails.append((n, lv['rest_bytes']))
    print('drips placed in all 42 levels:', total_drips)
    print('%d levels have bytes after the data the loader reads:' % len(tails),
          ', '.join('%s %d' % t for t in sorted(tails, key=lambda t: -t[1])))

    section('Archive headers: leftovers in the 128-byte entry headers')
    for a in ARCHIVES:
        names = {}
        for _n, hdr in headers[a]:
            for m in re.finditer(rb'[\x20-\x7e]+\.BAK', hdr):
                names[m.group().decode()] = names.get(m.group().decode(), 0) + 1
        if names:
            print(a, names)

    section('Score popups (PW1.EXE)')
    pts = struct.unpack_from('<4H', images['PW1'], DS['PW1'] + 0x03F0)
    tiles = struct.unpack_from('<4H', images['PW1'], DS['PW1'] + 0x03C4)
    print('points table DS:03F0', pts, 'popup tiles DS:03C4', tiles)

    section('Order / copyright text that differs between the episodes')
    for e in ('PW1', 'PW2', 'PW3'):
        s = [m.group().decode() for m in re.finditer(rb'[\x20-\x7e]{6,}', images[e])]
        print(e, [x.strip() for x in s if re.search(r'Copyright|order the|NOT shareware|latest MVP', x)])

    if out_dir:
        try:
            from PIL import Image, ImageOps
        except ImportError:
            print('\n(Pillow not installed: no pictures written)')
            return 0
        os.makedirs(out_dir, exist_ok=True)

        def pal(a, n):
            return bytes(min(255, v * 4) for v in files[a][n])

        def save(px, p, name):
            im = Image.frombytes('P', (320, 200), bytes(px))
            im.putpalette(p)
            ImageOps.flip(im.convert('RGB')).save(os.path.join(out_dir, name))   # .SPR rows are bottom-up

        save(d3, pal('PW.MIS', 'PW.P5'), 'PickleWars-PW-D3.png')
        save(spr2png.decode_spr(files['PW1.GF']['F0.SPR'])[0], pal('PW1.MIS', 'PW1.P0'), 'PickleWars-F0-Episode1.png')
        save(spr2png.decode_spr(files['PW.GF']['F0.SPR'])[0], pal('PW.MIS', 'PW.P0'), 'PickleWars-F0-Episode2-3.png')
        print('\npictures written to', out_dir)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
