#!/usr/bin/env python3
"""Convert the game's XMIDI music to standard MIDI files (for the N64 build).

The N64's sequence player takes ordinary MIDI files (converted again by the
SDK's own tools), not XMIDI. This plays each song exactly the way the game's
player does (src/core/pw_music.c: note lengths, loops, the order of note-offs
in a tick) and writes what comes out as a type-0 MIDI file at 120 ticks a
second (60 ticks per quarter note at 120 beats a minute).

    python tools/xmi2mid.py [PAK] [OUT_DIR]      (default: data/pw.pak, build/music)
    python tools/xmi2mid.py --events NAME SEQ TICKS   print the messages, for tests
    python tools/xmi2mid.py --n64 PAK OUT_DIR         the songs for the N64 build:
        song_NN.mid in play order, list.txt (their order), silence.mid (a quiet
        10-minute song for the sound effects to play over) and songs.h (which
        game song is which number)

Output: one file per song, e.g. PW1_M30_0.mid. A song that ends starts again
in the game, so the file covers one pass. A song with a loop that repeats
forever (controller 116 with count 0) is written up to the end of its first
time round, with the loop's start and end marked by controllers LOOP_START_CC
and LOOP_END_CC (value 127 = forever) for the N64 tools to turn into a loop.
These marker numbers must be checked against the N64 SDK's documentation
when the toolchain is set up.

The files hold the game's music, so they are build output, never committed.
"""
import os
import struct
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

LOOP_START_CC = 102
LOOP_END_CC = 103
MAX_NOTES = 128
MAX_LOOPS = 4
MAX_EVENTS_PER_TICK = 4096
CC_FIRST_XMIDI, CC_LOOP_START, CC_LOOP_END, CC_LAST_XMIDI = 110, 116, 117, 120


# ---- the pak ----------------------------------------------------------------

def read_pak(path):
    data = open(path, 'rb').read()
    if data[:4] != b'PWPK' or struct.unpack_from('<I', data, 4)[0] != 1:
        sys.exit('%s is not a version 1 pw.pak' % path)
    count = struct.unpack_from('<I', data, 8)[0]
    files = {}
    for i in range(count):
        e = 12 + i * 40
        name = data[e:e + 32].split(b'\0')[0].decode('ascii')
        off, size = struct.unpack_from('<II', data, e + 32)
        files[name] = data[off:off + size]
    return files


# ---- finding a song (as find_song / find_events in pw_music.c) --------------

def be32(b, i):
    return struct.unpack_from('>I', b, i)[0]


def find_events(b, form, form_size, room):
    inside = form + 12
    inside_size = form_size - 4
    j = 0
    while j + 8 <= inside_size and 12 + j + 8 <= room:
        size = be32(b, inside + j + 4)
        if b[inside + j:inside + j + 4] == b'EVNT':
            start = inside + j + 8
            length = size
            if 12 + j + 8 + size > room:
                length = room - (12 + j + 8)
            return b[start:start + length]
        j += 8 + size + (size & 1)
    return None


def find_song(b, p, length, seq):
    """Returns (events or None, seq left)."""
    i = 0
    while i + 12 <= length:
        size = be32(b, p + i + 4)
        name = b[p + i:p + i + 4]
        kind = b[p + i + 8:p + i + 12]
        if name == b'FORM' and kind == b'XMID':
            if seq == 0:
                return find_events(b, p + i, size, length - i), 0
            seq -= 1
        elif name in (b'CAT ', b'FORM') and kind != b'XDIR':
            room = length - i - 12
            ev, seq = find_song(b, p + i + 12, size - 4 if size - 4 <= room else room, seq)
            if ev is not None:
                return ev, seq
        i += 8 + size + (size & 1)
    return None, seq


def song_count(b):
    n = 0
    while find_song(b, 0, len(b), n)[0] is not None:
        n += 1
    return n


# ---- playing (as pw_music_tick / run_events) --------------------------------

class Player:
    def __init__(self, events, stop_at_loop=True):
        self.ev = events
        self.stop_at_loop = stop_at_loop
        self.pos = 0
        self.wait = 0
        self.notes = []                  # [channel, note, ticks_left]
        self.loops = []                  # [start, count]
        self.out = []                    # messages of this tick
        self.loop_start = None           # first forever loop: (tick, pos)
        self.loop_done = False
        self.tick = 0

    def byte(self):
        if self.pos < len(self.ev):
            self.pos += 1
            return self.ev[self.pos - 1]
        return 0

    def varlen(self):
        v = 0
        while True:
            if self.pos >= len(self.ev):
                return v
            b = self.ev[self.pos]
            self.pos += 1
            v = (v << 7) | (b & 0x7F)
            if not b & 0x80:
                return v

    def send(self, status, a, b):
        self.out.append(bytes([status & 0xFF, a & 0x7F, b & 0x7F]))

    def run_events(self):
        for _ in range(MAX_EVENTS_PER_TICK):
            if self.pos >= len(self.ev):
                return False
            status = self.ev[self.pos]
            if status < 0x80:
                ticks = 0
                while self.pos < len(self.ev) and self.ev[self.pos] < 0x80:
                    ticks += self.ev[self.pos]
                    self.pos += 1
                if ticks > 0:
                    self.wait = ticks
                    return True
                continue
            self.pos += 1
            hi = status & 0xF0
            if hi == 0x90:
                note, vel, length = self.byte(), self.byte(), self.varlen()
                if vel == 0:
                    continue
                self.send(status, note, vel)
                if len(self.notes) < MAX_NOTES:
                    self.notes.append([status & 0x0F, note, length])
                else:
                    self.send(0x80 | (status & 0x0F), note, 0)
            elif hi in (0x80, 0xA0, 0xE0):
                a, b = self.byte(), self.byte()
                self.send(status, a, b)
            elif hi == 0xB0:
                number, value = self.byte(), self.byte()
                if number == CC_LOOP_START:
                    if len(self.loops) < MAX_LOOPS:
                        self.loops.append([self.pos, value])
                        if value == 0 and self.loop_start is None:
                            self.loop_start = (self.tick, len(self.out))
                elif number == CC_LOOP_END:
                    if self.loops:
                        lp = self.loops[-1]
                        if lp[1] == 0:
                            if self.stop_at_loop and self.loop_start is not None and not self.loop_done:
                                self.loop_done = True     # stop here: one time round
                                return False
                            self.pos = lp[0]
                        else:
                            lp[1] -= 1
                            if lp[1] > 0:
                                self.pos = lp[0]
                            else:
                                self.loops.pop()
                elif number < CC_FIRST_XMIDI or number > CC_LAST_XMIDI:
                    self.send(status, number, value)
            elif hi in (0xC0, 0xD0):
                self.send(status, self.byte(), 0)
            else:
                if status == 0xFF:
                    kind = self.byte()
                    length = self.varlen()
                    if kind == 0x2F:
                        return False
                    self.pos += length
                else:
                    self.pos += self.varlen()
        return True

    def step(self):
        """One 120 Hz tick. Returns False when the pass is over."""
        self.out = []
        i = 0
        while i < len(self.notes):
            if self.notes[i][2] <= 1:
                self.send(0x80 | self.notes[i][0], self.notes[i][1], 0)
                self.notes[i] = self.notes[-1]
                self.notes.pop()
            else:
                self.notes[i][2] -= 1
                i += 1
        if self.wait > 0:
            self.wait -= 1
            if self.wait > 0:
                return True
        return self.run_events()


def play(events, max_ticks=None):
    """[(tick, message)] for one pass, and the forever loop (start, end) ticks or None."""
    p = Player(events)
    timeline = []
    loop = None
    while max_ticks is None or p.tick < max_ticks:
        going = p.step()
        if p.loop_start is not None and p.loop_start[0] == p.tick and loop is None:
            loop = [p.tick, None]
            timeline.append((p.tick, 'LOOP_START', p.loop_start[1]))
        timeline.extend((p.tick, m) for m in p.out)
        if not going:
            if p.loop_done:
                loop[1] = p.tick
            # the notes still sounding stop where the pass ends
            for ch, note, _left in p.notes:
                timeline.append((p.tick, bytes([0x80 | ch, note, 0])))
            break
        p.tick += 1
        if max_ticks is None and p.tick > 120 * 60 * 30:
            sys.exit('a song longer than 30 minutes: is the player stuck?')
    return timeline, loop


# ---- writing a MIDI file ----------------------------------------------------

def varlen(n):
    out = [n & 0x7F]
    n >>= 7
    while n:
        out.append(0x80 | (n & 0x7F))
        n >>= 7
    return bytes(reversed(out))


def midi_file(timeline, loop):
    track = bytearray()
    track += b'\x00\xFF\x51\x03' + (500000).to_bytes(3, 'big')   # 120 beats a minute
    last = 0
    pending_start = None
    for item in timeline:
        if item[1] == 'LOOP_START':
            pending_start = item
            continue
        tick, msg = item
        if pending_start is not None and pending_start[0] <= tick:
            track += varlen(pending_start[0] - last) + bytes([0xB0, LOOP_START_CC, 127])
            last = pending_start[0]
            pending_start = None
        if msg[0] & 0xF0 in (0xC0, 0xD0):
            msg = msg[:2]                  # program change and channel pressure: one data byte
        track += varlen(tick - last) + msg
        last = tick
    if loop is not None and loop[1] is not None:
        track += varlen(loop[1] - last) + bytes([0xB0, LOOP_END_CC, 127])
        last = loop[1]
    track += b'\x00\xFF\x2F\x00'
    head = b'MThd' + struct.pack('>IHHH', 6, 0, 1, 60)
    return head + b'MTrk' + struct.pack('>I', len(track)) + bytes(track)


def music_names(files):
    return sorted(n for n in files if '.MIS/M' in n and n.split('/M')[-1].isdigit())


def events(files, name, seq, ticks):
    """The messages of the first `ticks` ticks of a song, as the game's player
    sends them, as lines "tick hex" (tools/check.py compares these with the
    C player: pickle_headless --music)."""
    b = files[name]
    song, _ = find_song(b, 0, len(b), seq)
    p = Player(song, stop_at_loop=False)
    lines = []
    while p.tick < ticks:
        going = p.step()
        lines.extend('%d %02x%02x%02x' % (p.tick, m[0], m[1], m[2]) for m in p.out)
        if not going:                      # the game starts the song again
            p.pos, p.loops, p.wait = 0, [], 0
        p.tick += 1
    return lines


def silence_midi():
    """A song with no notes that lasts 10 minutes: the N64's sound effect
    player needs a song playing to send notes over."""
    track = bytearray(b'\x00\xFF\x51\x03' + (500000).to_bytes(3, 'big'))
    track += b'\x00\xBF\x07\x00'                       # channel 16 volume 0
    track += varlen(120 * 600) + b'\xBF\x07\x00'
    track += b'\x00\xFF\x2F\x00'
    return b'MThd' + struct.pack('>IHHH', 6, 0, 1, 60) + b'MTrk' + struct.pack('>I', len(track)) + bytes(track)


def write_n64(pak, out_dir):
    files = read_pak(pak)
    os.makedirs(out_dir, exist_ok=True)
    songs = []
    for name in music_names(files):
        b = files[name]
        for seq in range(song_count(b)):
            events, _ = find_song(b, 0, len(b), seq)
            n = len(songs)
            with open(os.path.join(out_dir, 'song_%02d.mid' % n), 'wb') as f:
                f.write(midi_file(*play(events)))
            songs.append((name, seq))
    with open(os.path.join(out_dir, 'silence.mid'), 'wb') as f:
        f.write(silence_midi())
    with open(os.path.join(out_dir, 'list.txt'), 'w') as f:
        for n in range(len(songs)):
            f.write('song_%02d\n' % n)
        f.write('silence\n')
    with open(os.path.join(out_dir, 'songs.h'), 'w') as f:
        f.write('// songs.h - written by tools/xmi2mid.py --n64: the game\'s songs in the\n'
                '// order of songs.sbk (the N64 sequence bank), then the silent song.\n')
        f.write('#define PW_SONG_COUNT %d\n#define PW_SONG_SILENCE %d\n' % (len(songs), len(songs)))
        f.write('static const struct { const char *name; int seq; } k_songs[PW_SONG_COUNT] = {\n')
        for name, seq in songs:
            f.write('    { "%s", %d },\n' % (name, seq))
        f.write('};\n')
    print('%d songs and the silent one written to %s' % (len(songs), out_dir))


def main(argv):
    if argv and argv[0] == '--n64':
        write_n64(argv[1], argv[2])
        return 0
    if argv and argv[0] == '--events':
        files = read_pak(os.path.join(ROOT, 'data', 'pw.pak'))
        print('\n'.join(events(files, argv[1], int(argv[2]), int(argv[3]))))
        return 0
    pak = argv[0] if argv else os.path.join(ROOT, 'data', 'pw.pak')
    out_dir = argv[1] if len(argv) > 1 else os.path.join(ROOT, 'build', 'music')
    files = read_pak(pak)
    os.makedirs(out_dir, exist_ok=True)
    written = 0
    for name in music_names(files):
        b = files[name]
        for seq in range(song_count(b)):
            events, _ = find_song(b, 0, len(b), seq)
            timeline, loop = play(events)
            base = name.replace('.MIS/', '_').replace('PW_M', 'PW_M')
            out = os.path.join(out_dir, '%s_%d.mid' % (base, seq))
            with open(out, 'wb') as f:
                f.write(midi_file(timeline, loop))
            seconds = (timeline[-1][0] if timeline else 0) / 120
            print('%-22s %6.1f s%s' % (os.path.basename(out), seconds,
                                       ', loops forever' if loop else ''))
            written += 1
    print('%d songs written to %s' % (written, out_dir))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
