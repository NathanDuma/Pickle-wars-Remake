#!/usr/bin/env python3
"""Render a whole Pickle Wars level to one PNG (for checking the level format).

Draws: backdrop DROP<backdrop>.SPR tiled behind everything (the game scrolls it
as parallax; here it's just repeated), layer 0 from BACK<back_set>.SPR, layer 1
from the compiled tile set T<tile_set>. Optionally marks the player start.

Usage:
  render_level.py EXTRACTED_DIR LEVEL_NAME OUT.png [--palette P5]   (P5 = likely gameplay palette, header word 6)
    EXTRACTED_DIR: output of  pwarc.py extract EXTRACTED_DIR <game>/PW1.* <game>/PW.*
    LEVEL_NAME:    e.g. PW1.S0, PW2.S3, PW3.S14
"""
import glob
import os
import struct
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import level        # noqa: E402
import spr2png      # noqa: E402
import tiles2png    # noqa: E402


def find(ext_dir, sets, name):
    """Find an extracted entry by name, searching the given archive folders in order."""
    for s in sets:
        hits = [h for h in glob.glob(os.path.join(ext_dir, s, '*_' + name)) if not h.endswith('.hdr')]
        if hits:
            return hits[0]
    raise FileNotFoundError(name)


def load_compiled(path, pal):
    d = open(path, 'rb').read()
    n = struct.unpack_from('<H', d)[0]
    sizes = struct.unpack_from('<%dH' % n, d, 2)
    pos = 2 + 2 * n
    out = []
    for sz in sizes:
        if sz == 0:
            out.append(None)
            continue
        planes, _ = tiles2png.run_tile(d[pos:pos + sz])
        im = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
        for (x, y), v in tiles2png.planes_to_pixels(planes).items():
            if x < 16 and y < 16:
                im.putpixel((x, y), (pal[v * 3], pal[v * 3 + 1], pal[v * 3 + 2], 255))
        out.append(im)
        pos += sz
    return out


def spr_image(path, pal):
    px, h = spr2png.decode_spr(open(path, 'rb').read())
    return spr2png.to_image(px, h, pal).convert('RGBA')


def render(ext_dir, name, palette='P5'):
    ep1 = name.startswith('PW1.')
    arcs = ['PW1.ARC', 'PW.ARC'] if ep1 else ['PW.ARC', 'PW1.ARC']
    miss = ['PW1.MIS', 'PW.MIS'] if ep1 else ['PW.MIS', 'PW1.MIS']
    prefix = 'PW1' if ep1 else 'PW'

    lv = level.parse(open(find(ext_dir, arcs, name), 'rb').read())
    pal = spr2png.load_palette(find(ext_dir, miss, '%s.%s' % (prefix, palette)))
    back = spr_image(find(ext_dir, arcs, 'BACK%d.SPR' % lv['back_set']), pal)
    drop = spr_image(find(ext_dir, arcs, 'DROP%d.SPR' % lv['backdrop']), pal)
    try:
        ctiles = load_compiled(find(ext_dir, arcs, '%s.T%d' % (prefix, lv['tile_set'])), pal)
    except FileNotFoundError:
        ctiles = load_compiled(find(ext_dir, arcs, 'PW.T%d' % lv['tile_set']), pal)

    w, h = lv['maxx'], lv['maxy']
    out = Image.new('RGBA', (w * 16, h * 16))
    for y in range(0, h * 16, 200):
        for x in range(0, w * 16, 320):
            out.paste(drop, (x, y))
    l0, l1 = lv['layers'][0], lv['layers'][1]
    for ty in range(h):
        for tx in range(w):
            v = l0[ty * w + tx]
            if v != 255:
                out.alpha_composite(back.crop(((v % 20) * 16, (v // 20) * 16,
                                               (v % 20) * 16 + 16, (v // 20) * 16 + 16)), (tx * 16, ty * 16))
            v = l1[ty * w + tx]
            if v != 255 and v < len(ctiles) and ctiles[v] is not None:
                out.alpha_composite(ctiles[v], (tx * 16, ty * 16))
    # player start (8-px cells)
    d = ImageDraw.Draw(out)
    sx, sy = lv['start_x'] * 8, lv['start_y'] * 8
    d.rectangle([sx - 3, sy - 3, sx + 3, sy + 3], outline=(255, 255, 0, 255))
    return out


def main():
    a = sys.argv[1:]
    pal = 'P5'
    if '--palette' in a:
        pal = a[a.index('--palette') + 1]
    render(a[0], a[1], pal).save(a[2])


if __name__ == '__main__':
    main()
