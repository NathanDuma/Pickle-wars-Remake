#!/usr/bin/env python3
"""Build data/pw.pak from an original Pickle Wars install.

The pack is the only thing the engine reads, so the original files never need
to be shipped with the code.

Pack format v1 (all little-endian):
  char[4] "PWPK"
  u32     version (1)
  u32     count
  entry[count]:
      char[32] name, NUL-padded   e.g. "PW1.GF/F1.SPR"
      u32      offset from start of file
      u32      size
  data...

Names are "<source archive>/<entry name>", so assets with the same entry
name in PW1.* and PW.* stay separate (they can differ, see JOURNAL).

Converted assets added by this builder (so the engine never runs x86 code):
  "<arc>/<set>.CT" for every compiled tile set (PW1.T10, PW.T3, PW1.10 ...):
      u16 count
      per tile: u16 width, u16 height   (0,0 = empty slot)
                width*height bytes colour index
                width*height bytes mask (1 = drawn, 0 = transparent)
      Pixels are relative to the tile's draw origin (top-left = DI on entry).

Text tables read out of PW1.EXE (unpacked on the fly, never stored as code):
  "EXE/PW1.ABOUT"  the About box (DS:34E8, 18 lines)
  "EXE/PW1.ORDER"  the Ordering text (DS:0E8A, 173 lines)
      lines separated by '\n'

Usage: build_pak.py GAME_DIR [OUT_FILE]      (default OUT_FILE: data/pw.pak)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pwarc import entries  # noqa: E402
import re  # noqa: E402
import tiles2png  # noqa: E402

ARCHIVES = ['PW1.ARC', 'PW1.GF', 'PW1.MIS', 'PW.ARC', 'PW.GF', 'PW.MIS']
NAME_LEN = 32


def find_file(game_dir, name):
    for f in os.listdir(game_dir):
        if f.upper() == name:
            return os.path.join(game_dir, f)
    return None


def convert_compiled(data):
    """Run every compiled tile once and store it as a plain bitmap + mask."""
    n = struct.unpack_from('<H', data, 0)[0]
    sizes = struct.unpack_from('<%dH' % n, data, 2)
    pos = 2 + 2 * n
    out = bytearray(struct.pack('<H', n))
    for sz in sizes:
        if sz == 0:
            out += struct.pack('<HH', 0, 0)
            continue
        planes, _ = tiles2png.run_tile(data[pos:pos + sz])
        pos += sz
        px = tiles2png.planes_to_pixels(planes)
        if not px:                      # code that draws nothing
            out += struct.pack('<HH', 0, 0)
            continue
        w = max(x for x, _ in px) + 1
        h = max(y for _, y in px) + 1
        colour = bytearray(w * h)
        mask = bytearray(w * h)
        for (x, y), v in px.items():
            colour[y * w + x] = v
            mask[y * w + x] = 1
        out += struct.pack('<HH', w, h) + colour + mask
    return bytes(out)


# PW1.EXE data segment (paragraph 0x2239 of the unpacked image) and its far
# pointer tables of text lines
PW1_DS = 0x2239
PW1_TEXTS = [('EXE/PW1.ABOUT', 0x34E8, 18), ('EXE/PW1.ORDER', 0x0E8A, 173)]


def exe_texts(game_dir):
    """Pull the text tables out of PW1.EXE."""
    import unlzexe91
    path = find_file(game_dir, 'PW1.EXE')
    if path is None:
        return []
    exe, _regs = unlzexe91.unpack(open(path, 'rb').read())
    img = exe[struct.unpack_from('<H', exe, 8)[0] * 16:]
    ds = PW1_DS * 16
    out = []
    for name, table, count in PW1_TEXTS:
        lines = []
        for i in range(count):
            off, seg = struct.unpack_from('<HH', img, ds + table + 4 * i)
            a = seg * 16 + off
            lines.append(img[a:img.index(b'\0', a)].decode('latin1'))
        out.append((name, '\n'.join(lines).encode('latin1')))
    return out


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    game_dir = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join('data', 'pw.pak')

    items = []
    for arc in ARCHIVES:
        path = find_file(game_dir, arc)
        if path is None:
            print('warning: %s not found, skipped' % arc)
            continue
        data = open(path, 'rb').read()
        seen = set()
        for name, _pos, _size, _hdr, body in entries(data):
            full = '%s/%s' % (arc, name)
            if full in seen:          # keep the first copy of a duplicate name
                continue
            seen.add(full)
            if len(full) >= NAME_LEN:
                raise ValueError('name too long: ' + full)
            items.append((full, body))
            if arc.endswith('.ARC') and re.search(r'\.(T\d+|1[0-2])$', name):
                items.append((full + '.CT', convert_compiled(body)))

    try:
        items += exe_texts(game_dir)
    except (AssertionError, ValueError, IndexError) as e:
        print('warning: could not read PW1.EXE texts: %s' % e)

    header_size = 12 + len(items) * (NAME_LEN + 8)
    offset = header_size
    toc = bytearray()
    for full, body in items:
        toc += full.encode('ascii').ljust(NAME_LEN, b'\0')
        toc += struct.pack('<II', offset, len(body))
        offset += len(body)

    os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
    with open(out, 'wb') as f:
        f.write(b'PWPK' + struct.pack('<II', 1, len(items)))
        f.write(toc)
        for _full, body in items:
            f.write(body)
    print('wrote %s: %d assets, %d bytes' % (out, len(items), offset))


if __name__ == '__main__':
    main()
