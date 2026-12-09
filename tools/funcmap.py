#!/usr/bin/env python3
"""Build a function map of an unpacked Pickle Wars EXE image (static analysis helper).

Splits the code into functions at Turbo C prologues (push bp; mov bp,sp / enter),
disassembles each with ndisasm, and records which DS globals each function reads/writes
and which functions it calls (near calls only, far calls are listed raw).

Usage: funcmap.py IMAGE.bin DGROUP_PARA OUT.txt [--asm DIR]
  IMAGE.bin   load module (EXE without its MZ header)
  DGROUP_PARA data segment paragraph relative to the image (0x2239 for PW1)
Requires ndisasm (nasm package).
"""
import os
import re
import subprocess
import sys


def find_funcs(code):
    starts = []
    for a in range(len(code) - 3):
        if code[a:a + 3] == b'\x55\x8b\xec':
            starts.append(a)
    return starts


def disasm(code, start, end):
    p = subprocess.run(['ndisasm', '-b16', '-o%d' % start, '-'], input=code[start:end],
                       capture_output=True, check=True)
    return p.stdout.decode('ascii', 'replace').splitlines()


MEM = re.compile(r'\[(?:[a-z]{2}:)?0x([0-9a-f]+)\]')


def main():
    img, dgp, out = sys.argv[1], int(sys.argv[2], 0), sys.argv[3]
    asm_dir = sys.argv[sys.argv.index('--asm') + 1] if '--asm' in sys.argv else None
    data = open(img, 'rb').read()
    code = data[:dgp * 16]
    starts = find_funcs(code)
    lines_out = []
    for i, s in enumerate(starts):
        e = starts[i + 1] if i + 1 < len(starts) else len(code)
        lines = disasm(code, s, e)
        reads, writes, calls = set(), set(), set()
        for ln in lines:
            parts = ln.split(None, 2)
            if len(parts) < 3:
                continue
            ins = parts[2]
            for m in MEM.finditer(ins):
                addr = int(m.group(1), 16)
                op = ins.split()[0]
                dst = ins.split(None, 1)[1].split(',')[0] if ' ' in ins else ''
                if op in ('mov', 'add', 'sub', 'inc', 'dec', 'and', 'or', 'xor', 'shl', 'shr', 'neg', 'not') and m.group(0) in dst:
                    writes.add(addr)
                else:
                    reads.add(addr)
            m = re.match(r'call (0x[0-9a-f]+)$', ins)
            if m:
                calls.add(int(m.group(1), 16))
            m = re.match(r'call (0x[0-9a-f]+:0x[0-9a-f]+)$', ins)
            if m:
                calls.add(m.group(1))
        if asm_dir:
            os.makedirs(asm_dir, exist_ok=True)
            open(os.path.join(asm_dir, 'f_%05x.asm' % s), 'w').write('\n'.join(lines) + '\n')
        fmt = lambda xs: ' '.join('%04x' % x for x in sorted(xs))
        lines_out.append('f_%05x size=%-5d W[%s] R[%s] C[%s]' % (
            s, e - s, fmt(writes), fmt(reads),
            ' '.join(('f_%05x' % c) if isinstance(c, int) else c for c in sorted(calls, key=str))))
    open(out, 'w').write('\n'.join(lines_out) + '\n')
    print('%d functions -> %s' % (len(starts), out))


if __name__ == '__main__':
    main()
