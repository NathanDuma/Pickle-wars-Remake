#!/usr/bin/env python3
"""Extract Pickle Wars compiled-sprite tile sets (e.g. PW1.10, PW1.T10, PW.T3) to images.

Format (worked out 2026-12-09):
  u16 count
  u16 size[count]           byte length of each tile's code block
  code blocks, back to back

Each block is a far procedure that draws one tile directly into Mode X VGA memory:
  in:  DI = x + y*320 (linear pixel address), BX = screen width in pixels (320)
  prologue computes plane mask 0x11 rol (x&3), DI = DI/4, BX = BX/4 (bytes per row in a plane)
  then for each of the 4 planes: a run of
      mov byte/word [di+disp], imm     ; write 1 or 2 pixels of this plane
      add di,bx                        ; next row
  separated by "next plane" code (rol ch,1 / out / cmp ch,11h / jnz / inc si / mov di,si),
  ending in retf. A few bytes of trailing data follow the retf (meaning unknown, kept in the JSON).

This tool runs that code with a tiny interpreter for exactly the instructions used, into a
Mode X model (4 planes x 80 bytes x 200 rows), then converts to a linear bitmap.
Pixels never written are transparent (shown as index 0 / alpha 0).

Usage:
  tiles2png.py TILESET PALETTE.P OUTDIR      -> OUTDIR/<name>_NNN.png, OUTDIR/<name>_sheet.png, OUTDIR/<name>.json
"""
import json
import os
import struct
import sys

STRIDE = 80          # bytes per row per plane (320/4)
ROWS = 400           # generous canvas so tall tiles fit


class Unsupported(Exception):
    pass


def run_tile(code, x0=0, y0=0):
    """Interpret one tile's code. Returns dict {(x,y): colour}."""
    planes = [dict() for _ in range(4)]
    r = {'ax': 0, 'bx': 320, 'cx': 0, 'dx': 0, 'si': 0, 'di': x0 + y0 * 320}
    zf = False
    mask = 0
    ip = 0

    def lo(n): return r[n] & 0xFF
    def hi(n): return (r[n] >> 8) & 0xFF
    def set_lo(n, v): r[n] = (r[n] & 0xFF00) | (v & 0xFF)
    def set_hi(n, v): r[n] = (r[n] & 0x00FF) | ((v & 0xFF) << 8)
    def rol8(v, c):
        c &= 7
        return ((v << c) | (v >> (8 - c))) & 0xFF

    def write(addr, val):
        for p in range(4):
            if mask & (1 << p):
                planes[p][addr & 0xFFFF] = val

    def s8(b): return b - 256 if b > 127 else b
    def s16(w): return w - 65536 if w > 32767 else w

    steps = 0
    while True:
        steps += 1
        if steps > 100000:
            raise Unsupported('runaway')
        op = code[ip]
        b = code[ip:ip + 8]
        if op == 0xCB:                                  # retf
            return planes, ip + 1
        if op == 0x90:                                  # nop
            ip += 1
        elif b[:2] == b'\x8b\xcf':                      # mov cx,di
            r['cx'] = r['di']; ip += 2
        elif b[:3] == b'\xc1\xef\x02':                  # shr di,2
            r['di'] >>= 2; ip += 3
        elif b[:3] == b'\xc1\xeb\x02':                  # shr bx,2
            r['bx'] >>= 2; ip += 3
        elif b[:2] == b'\x80\xe1':                      # and cl,imm
            set_lo('cx', lo('cx') & b[2]); ip += 3
        elif b[:2] == b'\x80\xe4':                      # and ah,imm
            set_hi('ax', hi('ax') & b[2]); ip += 3
        elif op == 0xB4:                                # mov ah,imm
            set_hi('ax', b[1]); ip += 2
        elif op == 0xB0:                                # mov al,imm
            set_lo('ax', b[1]); ip += 2
        elif op == 0xBA:                                # mov dx,imm16
            r['dx'] = b[1] | (b[2] << 8); ip += 3
        elif b[:2] == b'\xd2\xc4':                      # rol ah,cl
            set_hi('ax', rol8(hi('ax'), lo('cx'))); ip += 2
        elif b[:2] == b'\xd0\xc5':                      # rol ch,1
            set_hi('cx', rol8(hi('cx'), 1)); ip += 2
        elif b[:2] == b'\x88\xe5':                      # mov ch,ah
            set_hi('cx', hi('ax')); ip += 2
        elif b[:2] == b'\x88\xec':                      # mov ah,ch
            set_hi('ax', hi('cx')); ip += 2
        elif b[:2] == b'\x8b\xf7':                      # mov si,di
            r['si'] = r['di']; ip += 2
        elif b[:2] == b'\x8b\xfe':                      # mov di,si
            r['di'] = r['si']; ip += 2
        elif op == 0xEF:                                # out dx,ax
            if r['dx'] == 0x3C4 and lo('ax') == 2:
                mask = hi('ax') & 0x0F
            ip += 1
        elif b[:2] == b'\x80\xfd':                      # cmp ch,imm
            zf = hi('cx') == b[2]; ip += 3
        elif op == 0x75:                                # jnz rel8
            ip += 2
            if not zf:
                ip += s8(b[1])
        elif op == 0x46:                                # inc si
            r['si'] = (r['si'] + 1) & 0xFFFF; ip += 1
        elif op == 0x47:                                # inc di
            r['di'] = (r['di'] + 1) & 0xFFFF; ip += 1
        elif b[:2] == b'\x03\xfb':                      # add di,bx
            r['di'] = (r['di'] + r['bx']) & 0xFFFF; ip += 2
        elif op in (0xC6, 0xC7):                        # mov byte/word [di+disp],imm
            modrm = b[1]
            if modrm & 0x07 != 0x05:
                raise Unsupported('modrm %02x at %x' % (modrm, ip))
            mod = modrm >> 6
            if mod == 0:
                disp, n = 0, 2
            elif mod == 1:
                disp, n = s8(b[2]), 3
            elif mod == 2:
                disp, n = s16(b[2] | (b[3] << 8)), 4
            else:
                raise Unsupported('mod 3')
            addr = (r['di'] + disp) & 0xFFFF
            if op == 0xC6:
                write(addr, b[n]); ip += n + 1
            else:
                write(addr, b[n]); write(addr + 1, b[n + 1]); ip += n + 2
        else:
            raise Unsupported('opcode %s at 0x%x' % (b[:4].hex(), ip))


def planes_to_pixels(planes):
    px = {}
    for p in range(4):
        for addr, v in planes[p].items():
            y, xb = divmod(addr, STRIDE)
            px[(xb * 4 + p, y)] = v
    return px


def load_palette(path):
    d = open(path, 'rb').read()
    return [min(255, (v & 63) * 255 // 63) for v in d]


def main():
    from PIL import Image   # only needed for writing PNGs (pip install pillow)
    tileset, palpath, outdir = sys.argv[1:4]
    data = open(tileset, 'rb').read()
    name = os.path.basename(tileset).split('_', 1)[-1]
    n = struct.unpack_from('<H', data, 0)[0]
    sizes = struct.unpack_from('<%dH' % n, data, 2)
    pal = load_palette(palpath)
    os.makedirs(outdir, exist_ok=True)

    pos = 2 + 2 * n
    tiles = []
    meta = []
    for i, sz in enumerate(sizes):
        code = data[pos:pos + sz]
        if sz == 0:                      # empty slot (tile sets have gaps)
            tiles.append(Image.new('RGBA', (1, 1), (0, 0, 0, 0)))
            meta.append({'index': i, 'empty': True})
            continue
        planes, end = run_tile(code)
        px = planes_to_pixels(planes)
        xs = [p[0] for p in px] or [0]
        ys = [p[1] for p in px] or [0]
        w, h = max(xs) + 1, max(ys) + 1
        im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        for (x, y), v in px.items():
            im.putpixel((x, y), (pal[v * 3], pal[v * 3 + 1], pal[v * 3 + 2], 255))
        im.save(os.path.join(outdir, '%s_%03d.png' % (name, i)))
        tiles.append(im)
        meta.append({'index': i, 'width': w, 'height': h, 'min_x': min(xs), 'min_y': min(ys),
                     'pixels': len(px), 'code_bytes': sz, 'trailer_hex': code[end:].hex()})
        pos += sz

    # contact sheet
    cols = 8
    cw = max(t.width for t in tiles) + 2
    ch = max(t.height for t in tiles) + 2
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new('RGBA', (cols * cw, rows * ch), (40, 40, 40, 255))
    for i, t in enumerate(tiles):
        sheet.alpha_composite(t, ((i % cols) * cw + 1, (i // cols) * ch + 1))
    sheet.save(os.path.join(outdir, '%s_sheet.png' % name))
    json.dump(meta, open(os.path.join(outdir, '%s.json' % name), 'w'), indent=1)
    print('%s: %d tiles, max %dx%d' % (name, n, cw - 2, ch - 2))


if __name__ == '__main__':
    main()
