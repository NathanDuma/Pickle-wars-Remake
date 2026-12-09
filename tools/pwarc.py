#!/usr/bin/env python3
"""List / extract Pickle Wars archives (.ARC, .GF, .MIS).

Format (worked out from the files, 2026-12-09):
  repeated entries until EOF:
    0x00  char[13]  name, NUL-terminated (bytes after the NUL are uninitialised junk)
    0x0D  u8[3]     unknown (junk?)
    0x10  u32 LE    size of data in bytes
    0x14  ...       rest of the 128-byte header: unknown, looks like leftover stack memory
    0x80  data[size]

Usage: pwarc.py list FILE...
       pwarc.py extract OUTDIR FILE...
"""
import os
import struct
import sys

HDR = 128


def entries(data):
    pos = 0
    while pos + HDR <= len(data):
        name = data[pos:pos + 13].split(b'\0', 1)[0].decode('ascii', 'replace')
        size = struct.unpack_from('<I', data, pos + 0x10)[0]
        start = pos + HDR
        if start + size > len(data):
            raise ValueError('entry %r at %d overruns file' % (name, pos))
        yield name, pos, size, data[pos:start], data[start:start + size]
        pos = start + size
    if pos != len(data):
        raise ValueError('%d trailing bytes' % (len(data) - pos))


def main():
    mode = sys.argv[1]
    if mode == 'list':
        for f in sys.argv[2:]:
            data = open(f, 'rb').read()
            print('==', os.path.basename(f))
            for name, pos, size, hdr, _ in entries(data):
                print('  %-13s off=%8d size=%8d  hdr[0x0D:0x10]=%s hdr[0x18:0x1C]=%s' % (
                    name, pos, size, hdr[0x0D:0x10].hex(), hdr[0x18:0x1C].hex()))
    elif mode == 'extract':
        out = sys.argv[2]
        for f in sys.argv[3:]:
            data = open(f, 'rb').read()
            sub = os.path.join(out, os.path.basename(f))
            os.makedirs(sub, exist_ok=True)
            for i, (name, pos, size, hdr, body) in enumerate(entries(data)):
                fn = '%03d_%s' % (i, name)
                open(os.path.join(sub, fn), 'wb').write(body)
                open(os.path.join(sub, fn + '.hdr'), 'wb').write(hdr)


if __name__ == '__main__':
    main()
