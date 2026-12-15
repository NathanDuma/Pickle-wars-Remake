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
  "LANG/RO/..."    the Romanian translation from assets/lang/ro (ours, in the repo)
  "N64/..."        texts for a platform with no keyboard (the N64's help page),
                   from assets/n64/*.txt (ours); their Romanian versions are in
                   assets/lang/ro under the same names
  "ART/FESTIVE/.." the Christmas sprites from assets/festive/*.png (ours)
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


# --------------------------------------------------------------- languages
# assets/lang/<code>/*.txt (UTF-8) -> "LANG/<CODE>/<name>". The game's fonts
# get the Romanian letters as bytes 0x80..0x89 (pw_font.h).
RO_BYTES = {'ă': 0x80, 'â': 0x81, 'î': 0x82, 'ș': 0x83, 'ş': 0x83, 'ț': 0x84, 'ţ': 0x84,
            'Ă': 0x85, 'Â': 0x86, 'Î': 0x87, 'Ș': 0x88, 'Ş': 0x88, 'Ț': 0x89, 'Ţ': 0x89,
            '„': 0x22, '”': 0x22, '“': 0x22, '’': 0x27, '‘': 0x27, '–': 0x2D, '—': 0x2D, '…': 0x2E}


def lang_encode(text):
    import unicodedata
    out = bytearray()
    for ch in text.replace('\r', ''):
        if ch in RO_BYTES:
            out.append(RO_BYTES[ch])
        elif ord(ch) < 0x80:
            out.append(ord(ch))
        else:
            base = unicodedata.normalize('NFKD', ch).encode('ascii', 'ignore')
            out += base if base else b'?'
    return bytes(out)


ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'assets')


ART_MAX_W = 16    # one map cell wide
ART_MAX_H = 24    # may rise half a cell above its cell (pw_festive_rise)


def fit(w, h, px, mw, mh):
    """Shrink an image that is bigger than mw x mh, keeping its shape: each
    new pixel is the average of the pixels it covers (colours weighted by
    their alpha), so a detailed picture still reads at this size."""
    if w <= mw and h <= mh:
        return w, h, px
    s = max(w / mw, h / mh)
    nw, nh = max(1, round(w / s)), max(1, round(h / s))
    out = []
    for y in range(nh):
        y0, y1 = int(y * h / nh), max(int(y * h / nh) + 1, int((y + 1) * h / nh))
        for x in range(nw):
            x0, x1 = int(x * w / nw), max(int(x * w / nw) + 1, int((x + 1) * w / nw))
            r = g = b = a = n = 0
            for yy in range(y0, y1):
                for xx in range(x0, x1):
                    pr, pg, pb, pa = px[yy * w + xx]
                    r += pr * pa
                    g += pg * pa
                    b += pb * pa
                    a += pa
                    n += 1
            if a == 0:
                out.append((0, 0, 0, 0))
            else:
                out.append((r // a, g // a, b // a, a // n))
    print('  %dx%d sprite shrunk to %dx%d' % (w, h, nw, nh))
    return nw, nh, out


def art_items():
    """assets/<set>/*.png -> "ART/<SET>/<NAME>": u16 width, u16 height, then
    RGBA bytes row by row. Images bigger than 16 wide or 24 tall are shrunk to fit. The game matches the colours to each level's
    palette when it uses them (pw_festive.c)."""
    import png
    items = []
    for sub in sorted(os.listdir(ASSETS)) if os.path.isdir(ASSETS) else []:
        d = os.path.join(ASSETS, sub)
        if sub == 'lang' or not os.path.isdir(d):
            continue
        for fn in sorted(os.listdir(d)):
            if not fn.lower().endswith('.png'):
                continue
            w, h, px = png.read(os.path.join(d, fn))
            w, h, px = fit(w, h, px, ART_MAX_W, ART_MAX_H)
            body = struct.pack('<HH', w, h) + bytes(c for p in px for c in p)
            items.append(('ART/%s/%s' % (sub.upper(), fn[:-4].upper()), body))
    return items


def lang_items():
    root = os.path.join(ASSETS, 'lang')
    items = []
    if not os.path.isdir(root):
        return items
    for code in sorted(os.listdir(root)):
        d = os.path.join(root, code)
        if not os.path.isdir(d):
            continue
        for fn in sorted(os.listdir(d)):
            if not fn.endswith('.txt'):
                continue
            name = 'LANG/%s/%s' % (code.upper(), fn[:-4].upper())
            items.append((name, lang_encode(open(os.path.join(d, fn), encoding='utf-8').read())))
    return items


def n64_items():
    """assets/n64/*.txt (UTF-8) -> "N64/<name>"."""
    d = os.path.join(ASSETS, 'n64')
    if not os.path.isdir(d):
        return []
    return [('N64/%s' % fn[:-4].upper(), lang_encode(open(os.path.join(d, fn), encoding='utf-8').read()))
            for fn in sorted(os.listdir(d)) if fn.endswith('.txt')]


ICON_TILES = (8, 9, 10, 11)    # PW1.12 sprites: the walking pickle, first frame (2x2 of 16x16)


def make_icon(items, out_dir):
    """The app icon, made from the game's own pickle (so no game art is in
    the repo): "ICON" in the pak (u16 w, u16 h, RGBA; the window icon) and
    <out_dir>/pickle.ico (the .exe icon, see CMakeLists.txt)."""
    import tempfile
    import png
    found = dict(items)
    ct = found.get('PW1.ARC/PW1.12.CT')
    pal = found.get('PW1.MIS/PW1.P0')
    if ct is None or pal is None:
        print('warning: no pickle sprite or palette, no icon')
        return []
    tiles, pos = [], 2
    for _ in range(struct.unpack_from('<H', ct, 0)[0]):
        w, h = struct.unpack_from('<HH', ct, pos)
        pos += 4
        tiles.append((w, h, ct[pos:pos + w * h], ct[pos + w * h:pos + 2 * w * h]))
        pos += 2 * w * h
    px = [(0, 0, 0, 0)] * (32 * 32)
    for k, t in enumerate(ICON_TILES):
        w, h, pix, mask = tiles[t]
        for y in range(min(h, 16)):
            for x in range(min(w, 16)):
                if mask[y * w + x]:
                    c = pix[y * w + x]
                    px[(16 * (k // 2) + y) * 32 + 16 * (k % 2) + x] = tuple(
                        min(255, pal[c * 3 + i] * 4) for i in range(3)) + (255,)
    # .ico: PNG images (Windows Vista and later), scaled up by whole pixels
    pngs = []
    for size in (16, 32, 48, 64, 128, 256):
        f = size / 32.0
        big = [px[int(y / f) * 32 + int(x / f)] for y in range(size) for x in range(size)]
        fd, tmp = tempfile.mkstemp(suffix='.png')
        os.close(fd)
        png.write(tmp, size, size, big)
        pngs.append((size, open(tmp, 'rb').read()))
        os.remove(tmp)
    ico = struct.pack('<HHH', 0, 1, len(pngs))
    offset = 6 + 16 * len(pngs)
    for size, data in pngs:
        ico += struct.pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    ico += b''.join(d for _s, d in pngs)
    os.makedirs(out_dir or '.', exist_ok=True)
    with open(os.path.join(out_dir, 'pickle.ico'), 'wb') as f:
        f.write(ico)
    print('wrote %s' % os.path.join(out_dir, 'pickle.ico'))
    return [('ICON', struct.pack('<HH', 32, 32) + bytes(c for p in px for c in p))]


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

    items += lang_items()
    items += n64_items()
    items += art_items()
    items += make_icon(items, os.path.dirname(out))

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
