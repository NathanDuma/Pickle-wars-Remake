#!/usr/bin/env python3
"""Disassemble Pickle Wars cinematic scripts (PW1.C0 .. PW3.C9).

Format (interpreter f_08C10 in PW1.EXE): u16 ?, u16 start offset, u16 size;
then opcodes (1 byte) with operands as listed below. Ends with opcode 13.
"""
import struct, sys

def pstr(d, p):
    n = d[p]
    if n == 0: return '', p + 1
    return d[p+1:p+1+n].decode('latin1'), p+1+n+1   # len, chars, NUL

def dis(d, out=print):
    p = struct.unpack_from('<H', d, 2)[0]
    W = lambda k: list(struct.unpack_from('<%dh' % k, d, p0)) if k else []
    while p < len(d):
        op = d[p]; a = p; p += 1; p0 = p
        def b(): 
            nonlocal p; v = d[p] if d[p] < 128 else d[p]-256; p += 1; return v
        def ub():
            nonlocal p; v = d[p]; p += 1; return v
        def w(k=1):
            nonlocal p; v = list(struct.unpack_from('<%dh' % k, d, p)); p += 2*k; return v
        s = ''
        if op == 1:  s = 'load_spr F%d page=%d at %s' % (b(), b(), w(2))
        elif op == 2: s = 'visual_page %d' % w()[0]
        elif op == 3: s = 'active_page+clear %d' % w()[0]
        elif op == 4: s = 'wait_key'
        elif op == 5: s = 'wait %d' % w()[0]
        elif op == 6:
            pg, col = w(2); L = []
            for i in range(3):
                n = d[p]; p += 1
                if n > 0: L.append(d[p:p+n].decode('latin1')); p += n + 1   # + NUL
                else: L.append('')
            s = 'caption page=%d col=%d %r' % (pg, col, L)
        elif op == 7:
            mode, nfr = b(), b(); delay, rep, nit = w(3)
            bg = w(8) if mode >= 3 else []
            fr = []
            for f in range(nfr):
                fr.append([w(8) for i in range(nit)])
            s = 'anim mode=%d frames=%d delay=%d repeat=%d items=%d bg=%s  (item: x1,x2,y1,y2,dx,dy,srcpage,dstpage; x2=0 -> putimage slot x1 at dx,dy)\n' % (mode, nfr, delay, rep, nit, bg)
            s += '\n'.join('        frame %d: %s' % (i, f) for i, f in enumerate(fr))
        elif op == 11: cmd = w()[0]; s = 'music cmd=%#x %d %d' % (cmd, b(), b())
        elif op == 13: s = 'end'; out('%04x  %s' % (a, s)); break
        elif op == 16: s = 'wipe %s' % w(8)
        elif op == 17: s = 'op17 %d %d' % (b(), b())
        elif op == 18: sl = b(); s = 'getimage slot=%d rect(x1,x2,y1,y2)=%s page=%d' % (sl, w(4), w()[0])
        elif op == 19: s = 'op19 %s' % w(4)
        elif op == 20:
            n, delay, flag = b(), b(), b(); bg = w(7)
            acts = [w(7) for i in range(n)]
            s = 'move n=%d delay=%d once=%d bg=%s actors(slot,x,y,x_end,y_end,dx,dy)=%s' % (n, delay, flag, bg, acts)
        elif op == 21: s = 'op21 %d' % b()
        elif op == 22:
            sub = b()
            if sub == 0x17: s = 'pal_cycle_on %d %d' % (ub(), b())
            elif sub == 0x18: s = 'pal 0x18 %d' % w()[0]
            elif sub == 0x20: s = 'pal 0x20 %d' % w()[0]
            else: s = 'pal sub=%d' % sub
        elif op == 25: s = 'music_flag %d' % b()
        elif op == 26: s = 'music_off'
        elif op == 27: s = 'music_on %d' % b()
        elif op == 28: s = 'op28 load %d' % b()
        elif op == 29: s = 'op29 free %d' % b()
        elif op == 30: sl = b(); s = 'putimage slot=%d x,y,page=%s' % (sl, w(3))
        elif op == 31:
            cnt, delay, flag, n = b(), b(), b(), b(); bg = w(7)
            fr = [[w(3) for i in range(n)] for c in range(cnt)]
            s = 'frames count=%d delay=%d flag=%d n=%d bg=%s\n' % (cnt, delay, flag, n, bg)
            s += '\n'.join('        frame %d (slot,x,y): %s' % (i, f) for i, f in enumerate(fr))
        elif op == 33: s = 'sound %d' % b()
        elif op == 34: s = 'op34 %d %d' % (b(), b())
        elif op == 35: s = 'gfx_mode %d' % b()
        elif op == 36: s = 'load_raw SPR%d slot=%d w=%d h=%d' % tuple(w(4))
        elif op == 37: s = 'draw_raw page=%d x=%d y=%d slot=%d' % tuple(w(4))
        elif op == 38: s = 'palette_reset'
        elif op == 43:
            pg, col, x, y, n = w(5); L = []
            for i in range(n):
                t, p = pstr(d, p); L.append(t)
            s = 'text page=%d col=%d at %d,%d %r' % (pg, col, x, y, L)
        elif op == 44:
            n, x, y = w(3); L = []
            for i in range(n):
                t, p = pstr(d, p); L.append(t)
            s = 'textwin at %d,%d %r' % (x, y, L)
        elif op == 45: s = 'win_colours %s' % w(4)
        elif op == 56: s = 'op56 %d' % w()[0]
        else:
            s = '??? op %d' % op; out('%04x  %s' % (a, s)); break
        out('%04x  %s' % (a, s))

if __name__ == '__main__':
    for f in sys.argv[1:]:
        print('====', f)
        dis(open(f, 'rb').read())
