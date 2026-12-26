#!/usr/bin/env python3
"""The N64 music's instruments, tuned for the rate the game plays at.

    python3 tools/n64_bank.py GenMidiBank.ctl GenMidiBank.tbl MUSIC_DIR

The SDK's General MIDI bank is recorded for a 44100 Hz output, but NuSystem
plays at 32000 Hz and the audio library doesn't correct for it: everything
came out 5.55 semitones too low. This writes MUSIC_DIR/bank.ctl and bank.tbl
with every key map moved up by that much.

The library can't play a recording at more than twice its speed. Where a note
of the songs (MUSIC_DIR/song_*.mid) or a speaker tone would need more, the
instrument gets a second sound for its top keys: the same recording at half
the rate. Stops with an error if a note would still be out of reach.
Run by tools/n64_music.sh. The output holds the SDK's recordings: never commit.
"""
import glob
import math
import os
import struct
import sys

OUTPUT_RATE = 32000             # NU_AU_OUTPUT_RATE
SPEAKER_PROGRAM = 80            # the square wave for speaker tones (platform_n64.c)
LIMIT = 1200                    # cents: twice the speed
ADPCM, RAW16 = 0, 1


class Bank:
    def __init__(self, ctl, tbl):
        self.c, self.t = bytearray(ctl), bytearray(tbl)
        self.bank = self.u32(4)
        count, = struct.unpack_from('>h', self.c, self.bank)
        self.rate = self.u32(self.bank + 4)
        self.slots = [self.bank + 12 + 4 * i for i in range(count)]
        self.drums = self.bank + 8

    def u32(self, at):
        return struct.unpack_from('>I', self.c, at)[0]

    def sounds(self, slot):
        """The offsets of an instrument's sounds."""
        o = self.u32(slot)
        return [self.u32(o + 16 + 4 * i) for i in range(struct.unpack_from('>h', self.c, o + 14)[0])] if o else []

    def keymap(self, sound):
        """[velocity min, max, key min, max, base key, detune in cents]"""
        return list(struct.unpack_from('>5Bb', self.c, self.u32(sound + 4)))

    def set_keymap(self, sound, k):
        struct.pack_into('>5Bb', self.c, self.u32(sound + 4), *k)

    def put(self, data):
        self.c += bytes(-len(self.c) % 8)
        self.c += data
        return len(self.c) - len(data)

    def cents(self, slot, key):
        """How far from its own speed a key's recording plays, None: no sound."""
        for s in self.sounds(slot):
            _, _, low, high, base, detune = self.keymap(s)
            if low <= key <= high:
                return (key - base) * 100 + detune
        return None

    def decode(self, wave):
        """An ADPCM recording's samples."""
        base, size = struct.unpack_from('>II', self.c, wave)
        book = self.u32(wave + 16)
        order, count = struct.unpack_from('>ii', self.c, book)
        books = [struct.unpack_from('>%dh' % (order * 8), self.c, book + 8 + i * order * 16) for i in range(count)]
        out = [0] * 8
        for f in range(base, base + size - 8, 9):
            shift, b = self.t[f] >> 4, books[self.t[f] & 15]
            e = [n for x in self.t[f + 1:f + 9] for n in (x >> 4, x & 15)]
            e = [(n - 16 if n > 7 else n) << shift for n in e]
            for half in (e[:8], e[8:]):
                last = out[-order:]
                for i in range(8):
                    a = half[i] * 2048 + sum(b[j * 8 + i] * last[j] for j in range(order))
                    a += sum(b[(order - 1) * 8 + i - 1 - j] * half[j] for j in range(i))
                    out.append(max(-32768, min(32767, a >> 11)))
        return out[8:]

    def add_top(self, slot):
        """A half-rate copy of the last sound for the keys over the limit."""
        o, last = self.u32(slot), self.sounds(slot)[-1]
        k = self.keymap(last)
        first = k[4] + (LIMIT - k[5]) // 100 + 1
        wave = self.u32(last + 8)
        assert k[2] < first <= k[3] and self.c[wave + 8] == ADPCM and self.u32(wave + 12)
        start, end, _ = struct.unpack_from('>III', self.c, self.u32(wave + 12))
        pcm = self.decode(wave)[:end]
        n = end - start
        pcm += [pcm[start + i % n] for i in range(n + 32)]      # the loop twice: an even length
        taps = [(math.sin(math.pi * i / 2) / (math.pi * i) if i else 0.5)
                * (0.54 + 0.46 * math.cos(math.pi * i / 16)) for i in range(-15, 16)]
        gain = sum(taps)
        low = [round(sum(h * pcm[i + j] for h, j in zip(taps, range(-15, 16)) if i + j >= 0) / gain)
               for i in range(start % 2, end + n + 16, 2)]
        low = [max(-32768, min(32767, v)) for v in low]
        self.t += bytes(-len(self.t) % 16)
        at = len(self.t)
        self.t += struct.pack('>%dh' % len(low), *low)
        loop = self.put(struct.pack('>III', start // 2, start // 2 + n, 0xFFFFFFFF))
        new_wave = self.put(struct.pack('>IIBBHII', at, len(low) * 2, RAW16, 0, 0, loop, 0))
        keys = self.put(struct.pack('>5BbH', k[0], k[1], first, k[3], k[4] + 12, k[5], 0))
        sound = self.put(struct.pack('>III', self.u32(last), keys, new_wave) + self.c[last + 12:last + 16])
        k[3] = first - 1
        self.set_keymap(last, k)
        all_sounds = self.sounds(slot) + [sound]
        head = self.c[o:o + 14] + struct.pack('>h', len(all_sounds))
        struct.pack_into('>I', self.c, slot, self.put(head + struct.pack('>%dI' % len(all_sounds), *all_sounds)))


def song_notes(data):
    """(channel, program, key, highest bend in cents while on that key) of a type-0 MIDI file"""
    def number(i):
        v = 0
        while True:
            v = v << 7 | data[i] & 127
            i += 1
            if data[i - 1] < 128:
                return v, i
    i, status, program, bend, on, top = 22, 0, [0] * 16, [0] * 16, {}, {}
    while i < len(data):
        _, i = number(i)
        if data[i] >= 128:
            status = data[i]
            i += 1
        if status in (0xF0, 0xF7, 0xFF):
            size, i = number(i + (status == 0xFF))
            i += size
            continue
        kind, ch, a = status >> 4, status & 15, data[i]
        b = data[i + 1] if kind not in (12, 13) else 0
        i += 1 if kind in (12, 13) else 2
        if kind == 12:
            program[ch] = a
        elif kind == 14:
            bend[ch] = ((b << 7 | a) - 8192) * 200 // 8192
            for note in on.get(ch, ()):
                top[note] = max(top[note], bend[ch])
        elif kind == 9 and b:
            note = (ch, program[ch], a)
            on.setdefault(ch, set()).add(note)
            top[note] = max(top.get(note, -9999), bend[ch])
        elif kind in (8, 9):
            on[ch] = {n for n in on.get(ch, ()) if n[2] != a}
    return top


def main():
    ctl, tbl, music = sys.argv[1:4]
    b = Bank(open(ctl, 'rb').read(), open(tbl, 'rb').read())
    move = round(1200 * math.log2(b.rate / OUTPUT_RATE))
    done = set()
    for slot in b.slots + [b.drums]:
        for s in b.sounds(slot):
            at = b.u32(s + 4)
            if at in done:
                continue
            done.add(at)
            k = b.keymap(s)
            total = k[5] + move
            whole = (total + 50) // 100
            k[4], k[5] = k[4] - whole, total - whole * 100
            b.set_keymap(s, k)
    wanted = {}                                                 # (slot, key): bend
    for f in glob.glob(os.path.join(music, 'song_*.mid')):
        for (ch, program, key), bend in song_notes(open(f, 'rb').read()).items():
            at = (b.drums if ch == 9 else b.slots[program], key)
            wanted[at] = max(wanted.get(at, -9999), bend)
    for key in range(128):
        wanted[b.slots[SPEAKER_PROGRAM], key] = 0
    over = lambda: sorted({slot for (slot, key), bend in wanted.items()
                           if (b.cents(slot, key) or 0) + bend > LIMIT})
    first = over()
    for slot in first:
        b.add_top(slot)
    if over():
        sys.exit('n64_bank.py: some notes are still too high for the audio library')
    b.c += bytes(-len(b.c) % 16)
    b.t += bytes(-len(b.t) % 16)
    open(os.path.join(music, 'bank.ctl'), 'wb').write(b.c)
    open(os.path.join(music, 'bank.tbl'), 'wb').write(b.t)
    print('instruments: %d key maps up %d cents, half-rate top keys for programs %s'
          % (len(done), move, ', '.join(str(b.slots.index(s)) for s in first)))


if __name__ == '__main__':
    main()
