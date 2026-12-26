#!/usr/bin/env python3
"""
check.py - the safety net for cleaning up the code (MODERNIZATION.md, phase 0).

Plays the game headless through a fixed set of tests (every demo, every level,
every cinematic, the menus, the cheats, the Romanian and Christmas versions)
and records, for every frame, a checksum of the screen and the game state.

    python tools/check.py record     record the baseline (do this BEFORE changing code)
    python tools/check.py            compare with the baseline: PASS, or the first
                                     frame that differs in each failing test
                                     (records the baseline if there is none yet)
    python tools/check.py list       list the tests
    python tools/check.py -k demo    only tests whose name contains "demo"

The baseline lives in tests/baseline/ (gitignored). It holds only checksums and
numbers, but it depends on your data/pw.pak (your assets), so each computer
records its own.
"""
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAK = os.path.join(ROOT, 'data', 'pw.pak')
BASELINE = os.path.join(ROOT, 'tests', 'baseline')
# Version of what a recording holds. 1: screen (H), game state (T), captions (C).
# 2: also the sound and music made in each frame (A).
FORMAT = 2


def baseline_format():
    try:
        with open(os.path.join(BASELINE, 'FORMAT')) as f:
            return int(f.read().strip())
    except (OSError, ValueError):
        return 1


def without_sound(out):
    return '\n'.join(l for l in out.split('\n') if not l.startswith('A '))


def runner():
    if os.environ.get('PW_HEADLESS'):          # e.g. a sanitizer build
        return os.environ['PW_HEADLESS']
    for name in ('pickle_headless.exe', 'pickle_headless'):
        p = os.path.join(ROOT, 'build', name)
        if os.path.exists(p):
            return p
    sys.exit('no build/pickle_headless: build the project first')


def dots(n):
    return '.' * n


def tests():
    """name -> (extra options, script). One script character = one game frame."""
    t = {}
    # demos: the game plays itself from a recording
    for ep in (1, 2, 3):
        for d in (0, 10):
            t['demo_%d_%02d' % (ep, d)] = ([], '%%%d%02d' % (ep, d) + dots(3000))
    # every level: stand, walk right, jump, walk left, fire, open the mail
    walk = (dots(20) + ('R' * 12 + 'J' * 3 + 'F') * 10 + dots(10) + ('L' * 12 + 'J' * 3 + 'F') * 14
            + dots(10) + 'U' * 5 + 'E' + dots(20))
    for lv in range(42):
        t['level_%02d' % lv] = ([], '@%02d..E....' % lv + walk + '4' + dots(10) + 'X..X' + dots(10))
    # moving platforms: start them all (test hook 'p'), then stand, walk and jump
    for lv in range(42):
        t['platforms_%02d' % lv] = ([], '@%02d..E....p' % lv + dots(80) + walk)
    # combat: ammo from the E+L+M cheat, rapid fire both ways, a long wait (a
    # fainted pickle gets up after 600 frames), then more fire
    combat = ('{ELM}.' * 5 + 'F.' * 30 + 'L' + 'F' * 30 + 'R' + 'F' * 10
              + ('RF' * 8 + 'LF' * 8) * 3 + dots(650) + 'F' * 20 + 'J' * 3 + dots(20))
    for lv in range(42):
        t['combat_%02d' % lv] = ([], '@%02d..E....' % lv + combat)
    # the level viewer: scroll through every level, then the screens
    t['viewer_levels'] = (['--viewer'], ('RRRRDDDD' + 'N') * 42 + 'P' * 3)
    t['viewer_screens'] = (['--viewer'], 'E' + 'R' * 30 + 'UU' + 'R' * 30 + 'DD' + 'E')
    # every cinematic, pressing Enter now and then to move it along
    for ep, count in ((1, 9), (2, 8), (3, 10)):
        for c in range(count):
            t['cine_%d_%02d' % (ep, c)] = ([], '#%d%02d' % (ep, c) + '..E.' * 150)
    # main menu: open each item, then back out
    for k in range(8):
        t['menu_main_%d' % k] = ([], '@00..E..X..' + 'D.' * k + 'E' + dots(20) + 'D.D.E' + dots(10) + 'X..X..X' + dots(10))
    # Game options: each item
    for k in range(8):
        t['menu_options_%d' % k] = ([], '@00..E..X..D.D.D.E..' + 'D.' * k + 'E' + dots(10) + 'D.E' + dots(10) + 'X..X..X' + dots(10))
    # Romanian: switch the language, then a level and the mail
    t['lang_romanian'] = ([], '@00..E..X..D.D.D.E..D.D.D.D.E..D.E..X..X..X..@05..E....1' + dots(20) + 'E..4' + dots(20))
    # cheats: E+L+M, then A-R-C with L, a level number, and F
    t['cheat_elm'] = ([], '@02..E....' + dots(10) + '{ELM}' + dots(20))
    t['cheat_arc'] = ([], '@02..E....' + dots(10) + '{ARC}..{L}' + dots(5) + '"5"' + dots(20) + '{ARC}..{F}' + dots(40))
    # debug level skip (F9 / F10 with --debug): on, on, back, wrap both ways,
    # and skip while the mail is open
    t['debug_skip'] = ([], '@00..E....]' + dots(10) + '].' + dots(10) + '[' + dots(10) + '@41..E....]' + dots(10)
                       + '[' + dots(10) + '@05..E....4' + dots(5) + ']' + dots(20))
    # saving and high scores, over two runs of the game: walk for 200 points,
    # save in slot 1, walk, restore, quit with a high score; then a new run
    # restores slot 1 and enters a second high score next to the first
    walk10 = ('R' * 12 + 'J' * 3 + 'F') * 10
    t['save_restore'] = ([], [
        '@00..E....' + walk10 + 'E' + dots(10) + 'X..D.D.D.E..D.E..E..' + '"Ana"E' + dots(10) + 'L' * 30
        + 'X..D.D.D.E..D.D.E..E' + dots(20) + 'X..' + 'D.' * 9 + 'E..y' + dots(10) + '"Bo"E' + dots(10),
        '@05..E....X..D.D.D.E..D.D.E..E' + dots(20) + 'X..' + 'D.' * 6 + 'E' + dots(10) + '"Cy"E' + dots(20)
        + 'X' + dots(10)])
    # die, and the game-over path
    t['die'] = ([], '@03..E....k' + dots(60) + 'k' + dots(60) + 'k' + dots(60) + 'kkkk' + dots(100))
    # keys and doors
    t['keys'] = ([], '@04..E....g' + dots(10) + 'R' * 60 + 'E' + dots(20))
    # the Christmas version
    for seed in (0, 1):
        t['festive_%d' % seed] = (['--festive', str(seed)],
                                  '@00..E....' + walk + '@09..E....' + walk + '@20..E....' + walk + '%100' + dots(600))
    # the PW3 finale
    t['finale'] = ([], '@41..E....' + dots(20) + 'a' + dots(200) + 'c' + dots(300))
    # Easy: the longer hurt blink on a hazard level, and pickles that stay
    # fainted for 600 frames
    t['easy'] = ([], '@00..E..X..D.D.D.E..D.D.D.E..U.U.U.E' + dots(10) + 'X..X..X' + dots(5)
                 + '@14..E....' + walk + '@24..E....' + combat + '@24..E....m' + '..E.' * 10 + dots(5700))
    for lv in range(42):
        # riding: start the platforms, stand on the first one, wait, walk off
        t['ride_%02d' % lv] = ([], '@%02d..E....po' % lv + dots(150) + 'R' * 10 + dots(40))
        # every monster hit once (window aliens, mail machines and the bonus
        # for the last one), twice
        t['hit_all_%02d' % lv] = ([], '@%02d..E....m' % lv + dots(40) + 'E' + dots(10) + 'm' + dots(40) + 'E' + dots(10))
        # every pickup taken (all four point values)
        t['pickups_%02d' % lv] = ([], '@%02d..E....t' % lv + dots(30))
        # the exit: its near corner without the SaladShooters, then with them;
        # then its far corner
        t['exit_%02d' % lv] = ([], '@%02d..E....x.E' % lv + dots(20) + 'E' + dots(5) + 'w.E' + dots(80)
                               + '@%02d..E....wv.E' % lv + dots(80))
    # a save's best level and mail count: reach level 6, read a mail on level 1,
    # save; a new run restores it, reads the next mail and opens "Story"
    t['save_restore_2'] = ([], [
        '@05..E....@00..E....4' + '..E.' * 6 + dots(10) + 'X..D.D.D.E..D.E..E..' + '"Ana"E' + dots(10),
        '@09..E....X..D.D.D.E..D.D.E..E' + dots(20) + '4' + '..E.' * 6 + dots(10)
        + 'X..' + 'D.' * 5 + 'E' + '..E.' * 400])
    # settings kept between runs: custom keys and Romanian, then a new run uses them
    t['config_restore'] = ([], [
        '@00..E..X..D.D.D.E..D.D.D.D.E..{K}..{J}..{I}..{M}..{B}..{Y}' + dots(10) + 'X..X..X..'
        + '@00..E..X..D.D.D.E..D.D.D.D.D.D.D.E..D.E..X..X..X..',
        '@00..E....' + '{K}' * 10 + dots(5) + 'X' + dots(5) + 'X' + dots(5)])
    # without a keyboard (the N64): the menus hide "Quit", "Keyboard redefine",
    # "Joystick" and the sound card; every row left must still do its own thing
    t['no_keyboard_menus'] = (['--no-keyboard'], '@00..E..X..' + 'D.' * 9 + dots(5)
                              + 'X..D.D.D.E..' + 'D.' * 6 + dots(5) + 'U.U.E..' + dots(10)
                              + 'X..D.D.D.E..' + 'D.D.D.D.E..' + 'D.D.D.E..' + dots(10)
                              + 'X..D.D.D.E..D.D.D.E..U.U.U.E' + dots(10))
    # the cheats with no keyboard (the N64's button combos): the refill; the
    # level chooser up twice to level 3 and go; opened, down, closed; opened,
    # finish this level
    t['no_keyboard_cheats'] = (['--no-keyboard'], '@00..E....' + dots(20) + 'G' * 6 + dots(5)
                               + 'C' + dots(3) + 'U.U.E' + dots(80)
                               + 'C' + dots(3) + 'D.X' + dots(10)
                               + 'C' + dots(3) + 'y' + dots(200))
    # the N64's autosave, over three power-ons with the same saves: play
    # (Play game, the refill, finish level 1 with the level chooser: level 2's
    # start saves "Last game played"); then Play game offers it: Continue
    # (back on level 2 with the refill's carrots); then New game (level 1)
    start = dots(3) + 'X' + dots(4) + 'X' + dots(8) + 'E' + dots(10)    # skip the intro, Play game
    t['no_keyboard_autosave'] = (['--intro', '--no-keyboard'], [
        start + 'G' * 6 + dots(10) + 'C...y' + dots(30) + 'X..' * 6 + dots(60),
        start + 'E' + dots(40),
        start + 'D.E' + dots(40)])
    # our settings with no keyboard: Christmas mode on (the level behind the menu
    # changes), effects volume 50%, music volume 25%; then a new run, which
    # must start with them; then Christmas mode off while playing (a note, and
    # the change comes with the next level start), in Romanian
    menu = dots(3) + 'X' + dots(4) + 'X' + dots(8)
    t['no_keyboard_settings'] = (['--intro', '--no-keyboard'], [
        menu + 'D.D.D.E..' + 'D.' * 6 + 'E..D.E' + dots(5)
        + 'D.' * 4 + 'E..' + 'D.' * 4 + 'E..D.D.E' + dots(10) + 'D.D.D.E..D.D.D.E' + dots(5) + 'X..' + 'D.' * 7 + 'E..D.E..X..X..X..',
        menu + 'E' + dots(20) + 'y' + dots(30) + 'X..D.D.D.E..' + 'D.' * 5 + 'E..D.E..'
        + 'D.' * 6 + 'E..D.E' + dots(5) + 'X..' + 'D.' * 7 + 'E....X..X..X..X..' + 'C...y' + dots(60)])
    # the controller's A (J) and B (F) in windows: the help page closed with B,
    # the main menu to Game options and back with B twice (closing it), Restore
    # with nothing saved, a menu left with A held (no jump), Try again? with A
    t['no_keyboard_pad'] = (['--no-keyboard'], '@00..E....' + 'h..DD..F' + dots(10)
                            + 'X..D.D.D.J..D.D.D.J..F..F..F' + 'F' * 20 + dots(20)
                            + 'X..D.D.D.J..D.D.J..J..F..X..' + dots(10)
                            + 'X..J' + 'J' * 30 + dots(10) + 'J' * 12 + dots(40))
    # the same tests with the saves in one 2 KB image, as on the N64 (EEPROM):
    # they must give exactly the same results as with files
    for base in ('save_restore', 'save_restore_2', 'config_restore', 'menu_options_6', 'menu_options_7', 'lang_romanian', 'keys',
                 'no_keyboard_autosave', 'no_keyboard_settings'):
        opts, script = t[base]
        t[EEPROM + base] = (opts + ['--eeprom'], script)
    return t


EEPROM = 'eeprom_'


def baseline_name(name):
    """eeprom_X tests are compared with X's baseline: they must match it."""
    return name[len(EEPROM):] if name.startswith(EEPROM) else name


def run(name, opts, script, exe):
    """A list of scripts runs the game once per script in the same folder, so
    files written by one run (saves, high scores) are there for the next."""
    out = ''
    with tempfile.TemporaryDirectory() as tmp:
        for s in (script if isinstance(script, list) else [script]):
            r = subprocess.run([exe, '--hash', '--trace'] + opts + [PAK, tmp, s],
                               capture_output=True, text=True)
            out += r.stdout
            if r.returncode != 0:
                out += '\nEXIT %d\n%s' % (r.returncode, r.stderr)
    return name, out


def first_difference(old, new):
    a = old.splitlines()
    b = new.splitlines()
    frame = 0
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else '(end)'
        y = b[i] if i < len(b) else '(end)'
        if x.startswith('H '):
            frame = int(x.split()[1])
        if x != y:
            kind = {'H': 'screen', 'T': 'game state', 'C': 'window caption',
                    'A': 'sound or music'}.get(x[:1], 'output')
            return 'frame %d: %s differs\n      was: %s\n      now: %s' % (frame, kind, x, y)
    return None


def main():
    args = sys.argv[1:]
    mode = 'check'
    if args and args[0] in ('record', 'check', 'list'):
        mode = args.pop(0)
    only = None
    if len(args) >= 2 and args[0] == '-k':
        only = args[1]
    all_tests = tests()
    names = [n for n in all_tests if only is None or only in n]
    if mode == 'list':
        print('\n'.join(names))
        return 0
    if not os.path.exists(PAK):
        sys.exit('no data/pw.pak: build the project first')
    exe = runner()
    if mode == 'check' and not os.path.isdir(BASELINE):
        print('No baseline yet, so this run records one. Do this before changing any code.')
        mode = 'record'
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        results = list(pool.map(lambda n: run(n, all_tests[n][0], all_tests[n][1], exe), names))
    if mode == 'record':
        if only is not None and baseline_format() < FORMAT:
            sys.exit('record everything first: python tools/check.py record')
        os.makedirs(BASELINE, exist_ok=True)
        for name, out in results:
            if baseline_name(name) != name:
                continue
            with open(os.path.join(BASELINE, name + '.txt'), 'w', newline='\n') as f:
                f.write(out)
        with open(os.path.join(BASELINE, 'FORMAT'), 'w') as f:
            f.write('%d\n' % FORMAT)
        frames = sum(out.count('\nH ') + out.startswith('H ') for _n, out in results)
        print('recorded %d tests, %d frames, in tests/baseline' % (len(results), frames))
        return 0
    old_format = baseline_format() < FORMAT
    failed = 0
    report = []
    # the music converter for the N64 (tools/xmi2mid.py) must send exactly what
    # the game's player sends: a title tune, level music, a long cinematic tune
    if only is None:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import xmi2mid
        for song, seq in (('PW1.MIS/M1', 5), ('PW1.MIS/M30', 0), ('PW.MIS/M34', 0)):
            r = subprocess.run([exe, '--music', PAK, song, str(seq), '30000'], capture_output=True, text=True)
            want = r.stdout.splitlines()
            got = xmi2mid.events(xmi2mid.read_pak(PAK), song, seq, 30000)
            if r.returncode != 0 or got != want:
                n = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
                report.append('FAIL  xmi2mid %s %d: message %d differs from the game\'s player' % (song, seq, n))
                failed += 1
    # small check programs: the save image, and the N64 platform's portable parts
    for prog, args in (('test_save_image', []), ('test_n64_logic', [PAK])):
        for exe_name in (prog + '.exe', prog):
            p = os.path.join(ROOT, 'build', exe_name)
            if os.path.exists(p) and only is None:
                r = subprocess.run([p] + args, capture_output=True, text=True)
                if r.returncode != 0:
                    report.append(r.stdout.strip() or 'FAIL  %s: exit %d' % (prog, r.returncode))
                    failed += 1
                break
    for name, out in results:
        path = os.path.join(BASELINE, baseline_name(name) + '.txt')
        if not os.path.exists(path) and baseline_name(name) != name:
            report.append('FAIL  %s: no baseline for %s yet (run once more)' % (name, baseline_name(name)))
            failed += 1
            continue
        if not os.path.exists(path):
            # A test added since the baseline was made: nothing to compare with,
            # so record it now.
            with open(path, 'w', newline='\n') as f:
                f.write(out)
            report.append('NEW   %s: recorded' % name)
            continue
        with open(path) as f:
            old = f.read()
        diff = first_difference(old, without_sound(out) if old_format else out)
        if diff:
            report.append('FAIL  %s  %s' % (name, diff))
            failed += 1
    if failed:
        report.append('\n%d of %d tests FAILED' % (failed, len(results)))
    elif old_format and only is None:
        # Everything the old baseline holds matches, so record the new things
        # (sound and music) from this same code.
        for name, out in results:
            if baseline_name(name) != name:
                continue
            with open(os.path.join(BASELINE, name + '.txt'), 'w', newline='\n') as f:
                f.write(out)
        with open(os.path.join(BASELINE, 'FORMAT'), 'w') as f:
            f.write('%d\n' % FORMAT)
        report.append('PASS  all %d tests match the baseline; it now also records sound and music' % len(results))
    else:
        report.append('PASS  all %d tests match the baseline' % len(results))
    print('\n'.join(report))
    with open(os.path.join(ROOT, 'tests', 'last_result.txt'), 'w') as f:   # also kept in a file
        f.write('\n'.join(report) + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
