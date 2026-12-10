#!/usr/bin/env python3
"""
compare_trace.py - compare two per-frame game traces and report where they part.

    pickle_headless --trace data/pw.pak out "%100......" > ours.txt
    python tools/compare_trace.py ours.txt theirs.txt

Each trace line is "T level demo_frame cell_x cell_y scr_x scr_y cam_x cam_y
frame score carrots ammo shooters monsters" (pw_play_debug_state). Lines are
matched by demo frame. The other trace can come from anywhere that writes the
same columns, e.g. a DOSBox-X debugger memory log of the original reduced to
these PW1 variables:

    demo frame DS:929C   cell_x DS:6DA6  cell_y DS:6DA8   scr_x DS:6B7C
    scr_y DS:6BA6        cam_x / cam_y (see pw_player.h)  frame DS:0432
    score DS:040E (32)   carrots DS:048E ammo DS:0416

(PW2/PW3: the same variables 8 bytes lower, see JOURNAL Phase 8.)
Columns that are '-' in either file are not compared.
"""
import sys

NAMES = ["level", "demo", "cell_x", "cell_y", "scr_x", "scr_y", "cam_x", "cam_y",
         "frame", "score", "carrots", "ammo", "shooters", "monsters"]


def load(path):
    rows = {}
    for line in open(path):
        p = line.split()
        if not p or p[0] != "T" or len(p) < 3:
            continue
        p = p[1:]
        if p[1] in ("-", "-1"):
            continue
        rows.setdefault(int(p[1]), p)      # first line of each demo frame
    return rows


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    a = load(sys.argv[1])
    b = load(sys.argv[2])
    common = sorted(set(a) & set(b))
    if not common:
        print("no common demo frames")
        return 1
    for f in common:
        for i, name in enumerate(NAMES):
            if i >= len(a[f]) or i >= len(b[f]) or "-" in (a[f][i], b[f][i]):
                continue
            if a[f][i] != b[f][i]:
                print("first difference at demo frame %d: %s %s vs %s" % (f, name, a[f][i], b[f][i]))
                print("  A:", " ".join(a[f]))
                print("  B:", " ".join(b[f]))
                return 1
    print("%d frames compared, identical" % len(common))
    return 0


if __name__ == "__main__":
    sys.exit(main())
