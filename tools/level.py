#!/usr/bin/env python3
"""Parse Pickle Wars level files (PW1.S0 ... PW3.S14).

Reverse-engineered from the level loader in PW1.EXE (unpacked image offsets):
  0x28BD  load_level(): builds "pw1." + "S" + number, reads it from the archive, parses it
  0x2668  rle_read():   decodes one RLE block (see below)

Layout (all values u16 little-endian unless noted; "n" = a count read just before):
  header (11 words)
    0  maxx         map width in 16-px tiles  (game keeps 2*maxx; limit 2*maxx <= 222)
    1  maxy         map height in tiles       (limit 2*maxy <= 138)
    2  unknown_2    -> ds:8496
    3  back_set     -> ds:048C  background tile page BACK<n>.SPR (2,3,4,5,7,8,9); also picks HUD tables
    4  tile_set     -> ds:857E  compiled tile set T<n> (PW1.T10 / PW.T3..T10) for layer 1
    5  backdrop     -> ds:8588  parallax backdrop DROP<n>.SPR
    6  palette      -> ds:901C  gameplay palette P<n>; always 5 (confirmed against a DOSBox-X screenshot)
    7  start_x      player start, in 8-px cells
    8  start_y
    9  unknown_9    -> ds:8412
    10 unknown_10   -> ds:8418
  monsters   n<=60, 3 words each   (x, y, type)  type<5 => y+=2; type>8 => type=0
  drips      n<=10, 3 words each
  hplats     n<=10, 6 words each   horizontal moving platforms
  vplats     n<=10, 6 words each   vertical moving platforms
  trucks     n<=10, 3 words each   (also appended to the monster list as type 4)
  warps      n<=10, 4 words each
  switches   n<=160, n words       ("Nswitch")
  bonus      4 groups: count (limits 16,16,16,160), then count bytes (A), count bytes (B)
  breaks     n<=50, n words        breakable spheres
  layers     3 RLE blocks of maxx*maxy bytes, row-major:
               layer 0: background tiles, index into BACK<back_set>.SPR as a 20x12 grid of 16x16 (255 = empty)
               layer 1: objects/pickups, index into compiled set T<tile_set> (255 = empty)
               layer 2: tile attributes (1, 2, 3, 32, 34, 50 seen; meaning TBD: solid/ladder/door?)
  grid       2*maxx RLE blocks of 2*maxy bytes (one per column: 8-px cells, column-major)
  rest       trailing data (messages / extra tables; not parsed yet)

RLE block: u16 byte_length, then (count u8, value u8) pairs; decoding stops at
byte_length or when the output is full.

Usage: level.py LEVELFILE [--json OUT.json]
"""
import json
import struct
import sys


class Reader:
    def __init__(self, data):
        self.d = data
        self.p = 0

    def u16(self):
        v = struct.unpack_from('<H', self.d, self.p)[0]
        self.p += 2
        return v

    def words(self, n):
        v = list(struct.unpack_from('<%dH' % n, self.d, self.p))
        self.p += 2 * n
        return v

    def bytes_(self, n):
        v = self.d[self.p:self.p + n]
        self.p += n
        return v

    def rle(self, out_size):
        length = self.u16()
        out = bytearray()
        used = 0
        while used < length and len(out) < out_size:
            count, value = self.d[self.p], self.d[self.p + 1]
            self.p += 2
            used += 2
            take = min(count, out_size - len(out))
            out += bytes([value]) * take
        # the original stops early if the output fills; skip any unread pairs
        self.p += max(0, length - used)
        if len(out) < out_size:
            out += bytes(out_size - len(out))
        return bytes(out)


def records(r, limit, size, name):
    n = r.u16()
    if n > limit:
        raise ValueError('%s: count %d > %d' % (name, n, limit))
    return [r.words(size) for _ in range(n)]


def parse(data):
    r = Reader(data)
    h = r.words(11)
    lv = {
        'maxx': h[0], 'maxy': h[1], 'unknown_2': h[2], 'back_set': h[3],
        'tile_set': h[4], 'backdrop': h[5], 'palette': h[6],
        'start_x': h[7], 'start_y': h[8], 'unknown_9': h[9], 'unknown_10': h[10],
    }
    if 2 * lv['maxx'] > 222 or 2 * lv['maxy'] > 138:
        raise ValueError('Maxx or Maxy too big')
    lv['monsters'] = records(r, 60, 3, 'monsters')
    lv['drips'] = records(r, 10, 3, 'drips')
    lv['hplats'] = records(r, 10, 6, 'hplats')
    lv['vplats'] = records(r, 10, 6, 'vplats')
    lv['trucks'] = records(r, 10, 3, 'trucks')
    lv['warps'] = records(r, 10, 4, 'warps')
    n = r.u16()
    if n > 160:
        raise ValueError('Nswitch too big')
    lv['switches'] = r.words(n)
    lv['bonus'] = []
    for limit in (16, 16, 16, 160):
        n = r.u16()
        if n > limit:
            raise ValueError('Bonus too big')
        a = list(r.bytes_(n))
        b = list(r.bytes_(n))
        lv['bonus'].append({'a': a, 'b': b})
    n = r.u16()
    if n > 50:
        raise ValueError('Breaks too big')
    lv['breaks'] = r.words(n)
    cells = lv['maxx'] * lv['maxy']
    lv['layers'] = [r.rle(cells) for _ in range(3)]
    cols = []
    for _ in range(2 * lv['maxx']):
        cols.append(r.rle(2 * lv['maxy']))
    lv['grid_columns'] = cols
    lv['rest_offset'] = r.p
    lv['rest_bytes'] = len(data) - r.p
    return lv


def main():
    data = open(sys.argv[1], 'rb').read()
    lv = parse(data)
    summary = {k: v for k, v in lv.items() if k not in ('layers', 'grid_columns')}
    summary['layer_value_ranges'] = [[min(l), max(l)] for l in lv['layers']]
    if '--json' in sys.argv:
        out = dict(summary)
        out['layers'] = [list(l) for l in lv['layers']]
        out['grid_columns'] = [list(c) for c in lv['grid_columns']]
        json.dump(out, open(sys.argv[sys.argv.index('--json') + 1], 'w'))
    for k in ('maxx', 'maxy', 'back_set', 'tile_set', 'backdrop', 'start_x', 'start_y', 'rest_offset', 'rest_bytes', 'layer_value_ranges'):
        print('%-20s %s' % (k, summary[k]))
    for k in ('monsters', 'drips', 'hplats', 'vplats', 'trucks', 'warps', 'switches', 'breaks'):
        print('%-20s %d' % (k, len(lv[k])))


if __name__ == '__main__':
    main()
