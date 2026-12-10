#!/usr/bin/env python3
"""
lang_ro_build.py - build assets/lang/ro/strings.txt (the Romanian short texts).

    python tools/lang_ro_build.py GAME_DIR_OR_EXTRACTED

The translations are written in extracted/ro_src/*.py (dicts English ->
Romanian; kept out of git because they hold the game's English text). This
tool finds every caption line in the cinematic scripts (with its leading
spaces, which place it on screen), keeps the same indent for the Romanian
line when it fits in 320 pixels (less when it does not), and writes
"hash<TAB>Romanian" lines: the game looks texts up by the FNV-1a hash of the
English (pw_lang.c), so assets/lang/ro holds no English.

    python tools/lang_ro_build.py --dump GAME_DIR   lists hash, English, Romanian
"""
import glob
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import cinematic          # noqa: E402
import build_pak          # noqa: E402

SCREEN_W = 318


def fnv1a(b):
    h = 2166136261
    for c in b:
        h ^= c
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def load_dicts():
    T, B = {}, {}
    for f in sorted(glob.glob(os.path.join(ROOT, 'extracted', 'ro_src', '*.py'))):
        spec = importlib.util.spec_from_file_location(os.path.basename(f)[:-3], f)
        m = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(m)
        for k, v in getattr(m, 'T', {}).items():
            if k in T and T[k] != v:
                print('conflict: %r: %r / %r' % (k, T[k], v))
            T[k] = v
        B.update(getattr(m, 'BUBBLES', {}))
    return T, B


def find(game, pattern):
    for root, _d, files in os.walk(game):
        for fn in files:
            if fn.upper().endswith(pattern.upper()) and not fn.endswith('.hdr'):
                return os.path.join(root, fn)
    return None


def font_widths(game):
    path = find(game, 'PW1.FT0')
    data = open(path, 'rb').read()
    w = {i + 0x20: data[2 + i] for i in range(96)}
    for e, base in enumerate('aaistAAIST'):
        w[0x80 + e] = w[ord(base)]
    return lambda s: sum(w.get(c, 0) for c in build_pak.lang_encode(s))


def caption_lines(game):
    out = []
    for root, _d, files in os.walk(game):
        for fn in sorted(files):
            if fn.endswith('.hdr') or not __import__('re').search(r'PW[123]\.C\d$', fn):
                continue
            got = []
            cinematic.dis(open(os.path.join(root, fn), 'rb').read(), out=lambda *a: got.append(' '.join(str(x) for x in a)))
            for line in got:
                m = __import__('re').search(r' (caption|text) .*?(\[.*\])\s*$', line)
                if m:
                    out += [l for l in __import__('ast').literal_eval(m.group(2)) if l.strip()]
    return out


def load_mail_dicts():
    M = {}
    for f in sorted(glob.glob(os.path.join(ROOT, 'extracted', 'ro_src', 'mail*.py'))):
        spec = importlib.util.spec_from_file_location(os.path.basename(f)[:-3], f)
        m = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(m)
        M[getattr(m, 'FILE', 'PW1.15')] = getattr(m, 'M', {})
    return M


def wrap(text, width, maxw):
    lines, cur = [], ''
    for word in text.split():
        t = (cur + ' ' + word) if cur else word
        if width(t) <= maxw or not cur:
            cur = t
        else:
            lines.append(cur)
            cur = word
    if cur:
        lines.append(cur)
    return lines


def mail_blocks(eng):
    """English blocks -> normalised paragraph text (to reuse a translation)."""
    out = []
    for b in range(len(eng) // 14):
        words = ' '.join(l.strip() for l in eng[b * 14:b * 14 + 14] if l.strip())
        out.append(' '.join(words.replace('- ', '-').split()).lower())
    return out


def build_mail(game, width):
    """assets/lang/ro/PW?.15.txt: the same 14-line blocks as the English file."""
    dicts = load_mail_dicts()
    known = {}                                  # English block text -> Romanian
    for name in ('PW1.15', 'PW2.15', 'PW3.15'):
        path = find(game, name)
        if path is None or name not in dicts:
            continue
        eng = open(path, 'rb').read().decode('latin1').replace('\r', '').split('\n')
        for b, text in enumerate(mail_blocks(eng)):
            if b in dicts[name] and text:
                known.setdefault(text, dicts[name][b])
    for name in ('PW1.15', 'PW2.15', 'PW3.15'):
        path = find(game, name)
        if path is None:
            continue
        eng = open(path, 'rb').read().decode('latin1').replace('\r', '').split('\n')
        M = dict(dicts.get(name, {}))
        for b, text in enumerate(mail_blocks(eng)):
            if b not in M and text in known:
                M[b] = known[text]
        maxw = 126                  # the mail box is 140 px wide, text starts 4 px in (pw_ui_draw_msgbox)
        out = []
        nblocks = len(eng) // 14
        for b in range(nblocks):
            block = eng[b * 14:b * 14 + 14]
            if b not in M:
                out += [l.rstrip() for l in block]
                continue
            lead = 0
            while lead < 14 and not block[lead].strip():
                lead += 1
            paras = [wrap(p.strip(), width, maxw) for p in M[b].split('¶')]
            gaps = 1
            while True:
                lines = []
                for i, p in enumerate(paras):
                    if i:
                        lines += [''] * gaps
                    lines += p
                if len(lines) + lead <= 14 or (lead == 0 and gaps == 0):
                    break
                if lead > 0:
                    lead -= 1
                else:
                    gaps = 0
            lines = [''] * lead + lines
            if len(lines) > 14:
                print('%s block %d: %d lines (max 14): %s' % (name, b, len(lines), M[b][:40]))
                lines = lines[:14]
            out += lines + [''] * (14 - len(lines))
        out += [l.rstrip() for l in eng[nblocks * 14:]]
        dst = os.path.join(ROOT, 'assets', 'lang', 'ro', name + '.txt')
        with open(dst, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(out))
        empty = sum(1 for t in mail_blocks(eng) if not t)
        print('wrote %s: %d blocks translated of %d (%d empty)' % (dst, len(M), nblocks, empty))
        for b, t in enumerate(mail_blocks(eng)):
            if t and b not in M:
                print('  untranslated %s block %d: %s' % (name, b, t[:60]))


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    dump = sys.argv[1] == '--dump'
    game = sys.argv[-1]
    T, B = load_dicts()
    width = font_widths(game)
    entries = {}
    missing = set()

    def add(en, ro):
        h = fnv1a(en.encode('latin1'))
        if h in entries and entries[h][1] != ro:
            print('hash clash/conflict: %r' % en)
        entries[h] = (en, ro)

    for en in caption_lines(game):
        s = en.strip()
        if s not in T:
            missing.add(s)
            continue
        ro = T[s]
        lead = len(en) - len(en.lstrip())
        while lead > 0 and width(' ' * lead + ro) > SCREEN_W:
            lead -= 1
        if width(ro) > SCREEN_W:
            print('too wide (%d px): %s' % (width(ro), ro))
        add(en, ' ' * lead + ro)
    for en, ro in T.items():                 # UI texts: exact keys
        if en == en.strip() or en.endswith(' ') or en.startswith(' '):
            add(en, ro)
    for en, ro in B.items():                 # bubbles: keep the centre
        lead = len(en) - len(en.lstrip())
        centre = lead * 4 + len(en.strip()) * 3
        add(en, ' ' * max(0, round((centre - len(ro) * 3) / 4)) + ro)

    names = {'Karen Crowther', 'Ellen Guon', 'Robert Prince', 'William Penn', 'Cygnus Multimedia',
             'Les Pardew', 'Randy Wakefield', 'Mike Tidwell', 'Electric Paintbrush', 'Jimmie Homburg',
             'Dale Homburg', 'Sage Statham', 'Ron Taylor', 'Robbie Sholars', 'WRITE 1 255'}
    for m in sorted(missing - names):
        print('no translation: %r' % m)

    if dump:
        for h, (en, ro) in sorted(entries.items()):
            print('%08X\t%s\t%s' % (h, en, ro))
        return
    build_mail(game, width)
    out = os.path.join(ROOT, 'assets', 'lang', 'ro', 'strings.txt')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Pickle Wars - Romanian short texts. Generated by tools/lang_ro_build.py:\n')
        f.write('# FNV-1a hash of the English text <TAB> Romanian text.\n')
        for h, (_en, ro) in sorted(entries.items()):
            f.write('%08X\t%s\n' % (h, ro))
    print('wrote %s: %d texts' % (out, len(entries)))


if __name__ == '__main__':
    main()
