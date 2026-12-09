#!/usr/bin/env python3
"""Unpack a DOS EXE compressed with LZEXE 0.91 (also variants with renamed signatures,
e.g. PW1.EXE where 'LZ91' -> 'CEBE' and '*FAB*' -> '*CEP*').

Usage: unlzexe91.py packed.exe unpacked.exe
"""
import struct
import sys


def unpack(data):
    hdr = struct.unpack_from('<14H', data, 0)
    (sig, cblp, cp, crlc, cparhdr, minalloc, maxalloc, ss, sp, csum, ip, cs, lfarlc, ovno) = hdr
    assert sig == 0x5A4D, 'not an MZ file'
    load = cparhdr * 16
    stub = load + cs * 16
    # LZEXE 0.91 stub header (at CS:0)
    o_ip, o_cs, o_sp, o_ss, cmp_paras, inc_paras, stub_len, _chk = struct.unpack_from('<8H', data, stub)

    # ---- decompress the image (starts at load module offset 0)
    src = load
    out = bytearray()

    bits = [0, 0]  # [bitbuffer, count]

    def getbit():
        # matches the stub: take a bit, and reload the 16-bit buffer immediately
        # when it runs dry (before any literal/offset bytes are read)
        nonlocal src
        b = bits[0] & 1
        bits[0] >>= 1
        bits[1] -= 1
        if bits[1] == 0:
            bits[0] = data[src] | (data[src + 1] << 8)
            src += 2
            bits[1] = 16
        return b

    # LZEXE primes the bit buffer with one word before the first test
    bits[0] = data[src] | (data[src + 1] << 8)
    src += 2
    bits[1] = 16

    while True:
        if getbit():
            out.append(data[src]); src += 1
            continue
        if not getbit():
            length = (getbit() << 1) | getbit()
            length += 2
            span = data[src] | 0xFF00; src += 1
            span -= 0x10000
        else:
            lo = data[src]; hi = data[src + 1]; src += 2
            span = lo | (((hi & 0xF8) << 5) | 0xE000)
            span -= 0x10000
            length = hi & 0x07
            if length:
                length += 2
            else:
                length = data[src]; src += 1
                if length == 0:
                    break           # end of data
                if length == 1:
                    continue        # segment change, no-op for us
                length += 1
        for _ in range(length):
            out.append(out[len(out) + span])

    # ---- relocation table (0.91: at stub + 0x158)
    relocs = []
    p = stub + 0x158
    seg = 0
    off = 0
    while True:
        span = data[p]; p += 1
        if span == 0:
            span = data[p] | (data[p + 1] << 8); p += 2
            if span == 0:
                seg += 0x0FFF
                continue
            if span == 1:
                break
        off += span
        seg += (off & ~0x0F) >> 4
        off &= 0x0F
        relocs.append((off, seg))

    # ---- build a fresh MZ header
    nrel = len(relocs)
    hdr_bytes = 0x1C + nrel * 4
    hdr_paras = (hdr_bytes + 0x1FF) // 0x200 * 0x20  # pad header to 512 bytes
    hdr_size = hdr_paras * 16
    total = hdr_size + len(out)
    new_cp = (total + 511) // 512
    new_cblp = total % 512
    # extra memory: original image size in paras incl. inc_paras minus decompressed
    img_paras = (len(out) + 15) // 16
    orig_paras_needed = cp * 32 - cparhdr + minalloc  # rough; keep min alloc generous
    new_min = max(0, orig_paras_needed - img_paras)
    header = bytearray(hdr_size)
    struct.pack_into('<14H', header, 0, 0x5A4D, new_cblp, new_cp, nrel, hdr_paras,
                     new_min, 0xFFFF, o_ss, o_sp, 0, o_ip, o_cs, 0x1C, 0)
    for i, (o, s) in enumerate(relocs):
        struct.pack_into('<2H', header, 0x1C + i * 4, o, s)
    return bytes(header) + bytes(out), dict(ip=o_ip, cs=o_cs, sp=o_sp, ss=o_ss,
                                             image=len(out), relocs=nrel)


if __name__ == '__main__':
    raw = open(sys.argv[1], 'rb').read()
    exe, info = unpack(raw)
    open(sys.argv[2], 'wb').write(exe)
    print(info)
