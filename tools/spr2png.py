#!/usr/bin/env python3
"""Convert Pickle Wars .SPR screens to PNG.

Format (worked out 2026-12-09):
  - The whole file is (colour_index, run_length) byte pairs, run_length 1..255.
  - The runs add up to 64,000 pixels = one 320x200 screen (two exceptions: FT0.SPR, F84.SPR are partial).
  - Rows are stored BOTTOM-UP.
  - The file holds no palette; palettes are the separate *.P<n> entries (768 bytes, 6-bit VGA).
    Which palette belongs to which screen is decided by the game code (still to find).
    Example: Episode 1 intro screens F1/F3 use PW1.P1.

Usage:
  spr2png.py SCREEN.SPR PALETTE.P OUT.png
  spr2png.py --all-palettes OUTDIR SCREEN.SPR PALETTE1 [PALETTE2 ...]
"""
import os
import sys

from PIL import Image

W, H = 320, 200


def decode_spr(data):
    out = bytearray()
    for i in range(0, len(data) - 1, 2):
        out += bytes([data[i]]) * data[i + 1]
    h = (len(out) + W - 1) // W
    out += bytes(W * h - len(out))
    return bytes(out), h


def load_palette(path):
    d = open(path, 'rb').read()
    if len(d) != 768:
        raise ValueError('palette must be 768 bytes')
    return [min(255, (v & 63) * 255 // 63) for v in d]


def to_image(pixels, h, pal):
    im = Image.frombytes('P', (W, h), pixels).transpose(Image.FLIP_TOP_BOTTOM)
    im.putpalette(pal)
    return im


def main():
    a = sys.argv[1:]
    if a and a[0] == '--all-palettes':
        outdir, spr, pals = a[1], a[2], a[3:]
        os.makedirs(outdir, exist_ok=True)
        px, h = decode_spr(open(spr, 'rb').read())
        base = os.path.basename(spr)
        for p in pals:
            to_image(px, h, load_palette(p)).save(
                os.path.join(outdir, '%s__%s.png' % (base, os.path.basename(p))))
    elif len(a) == 3:
        px, h = decode_spr(open(a[0], 'rb').read())
        to_image(px, h, load_palette(a[1])).save(a[2])
    else:
        print(__doc__)
        sys.exit(1)


if __name__ == '__main__':
    main()
