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

Usage: build_pak.py GAME_DIR [OUT_FILE]      (default OUT_FILE: data/pw.pak)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pwarc import entries  # noqa: E402

ARCHIVES = ['PW1.ARC', 'PW1.GF', 'PW1.MIS', 'PW.ARC', 'PW.GF', 'PW.MIS']
NAME_LEN = 32


def find_file(game_dir, name):
    for f in os.listdir(game_dir):
        if f.upper() == name:
            return os.path.join(game_dir, f)
    return None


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
