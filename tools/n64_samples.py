#!/usr/bin/env python3
"""n64_samples.py - the game's digitized sound effects for the N64.

The DOS game plays sound n as the file X<n> (8-bit unsigned mono, 8000 Hz) when
there is a sound card. The N64's sound player wants 16-bit big-endian samples
in the ROM, so this writes:

  OUT_DIR/samples.raw   every X1..X18 of PW1.MIS and PW.MIS, as signed 16-bit
                        big-endian, each padded to 16 bytes, a recording found
                        in both only once (n64/asm/music.s puts it in the ROM)
  OUT_DIR/samples.h     where each one is (for platform_n64.c)

Which sample plays, and whether one is too big to play, is still decided by the
core (pw_audio.c), exactly as on the PC; this only makes the data available.

Usage: n64_samples.py PAK OUT_DIR
"""
import os
import struct
import sys

BANKS = ('PW1.MIS/PW1.', 'PW.MIS/PW.')   # bank 0: episode 1; bank 1: episodes 2 and 3
FIRST_SPEAKER = 19                        # sounds 1..18 can be samples (pw_audio.c)
NAME_LEN = 32
JUMP_SOUND, JUMP_GAIN = 3, 2              # half as loud as the others: as in pw_audio.c


def read_pak(path):
    with open(path, 'rb') as f:
        data = f.read()
    if data[:4] != b'PWPK':
        sys.exit('%s: not a pw.pak' % path)
    count = struct.unpack_from('<I', data, 8)[0]
    assets = {}
    for i in range(count):
        pos = 12 + i * (NAME_LEN + 8)
        name = data[pos:pos + NAME_LEN].split(b'\0')[0].decode('ascii')
        offset, size = struct.unpack_from('<II', data, pos + NAME_LEN)
        assets[name] = data[offset:offset + size]
    return assets


def to_16bit(sample, gain):
    """8-bit unsigned to 16-bit signed big-endian, an even number of bytes."""
    return b''.join(struct.pack('>h', max(-32768, min(32767, (b - 128) * 256 * gain))) for b in sample)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    assets = read_pak(sys.argv[1])
    out_dir = sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)

    raw = bytearray()
    offsets = [[0] * FIRST_SPEAKER for _ in BANKS]
    sizes = [[0] * FIRST_SPEAKER for _ in BANKS]
    stored = {}                              # data -> offset in samples.raw
    count = 0                                # different recordings
    for bank, prefix in enumerate(BANKS):
        for n in range(1, FIRST_SPEAKER):
            sample = assets.get('%sX%d' % (prefix, n))
            if not sample:
                continue
            data = to_16bit(sample, JUMP_GAIN if n == JUMP_SOUND else 1)
            sizes[bank][n] = len(data)
            if data in stored:       # the same recording in both banks: store it once
                offsets[bank][n] = stored[data]
                continue
            offsets[bank][n] = stored[data] = len(raw)
            raw += data
            raw += bytes(-len(raw) % 16)
            count += 1

    with open(os.path.join(out_dir, 'samples.raw'), 'wb') as f:
        f.write(raw)

    def table(rows):
        return ',\n'.join('    { ' + ', '.join(str(v) for v in row) + ' }' for row in rows)

    with open(os.path.join(out_dir, 'samples.h'), 'w') as f:
        f.write('// samples.h - made by tools/n64_samples.py from data/pw.pak. Do not edit.\n')
        f.write('// Sample X<n> of bank b (0: episode 1, 1: episodes 2 and 3) is\n')
        f.write('// pw_sample_size[b][n] bytes at pw_samples_start + pw_sample_offset[b][n],\n')
        f.write('// 16-bit big-endian mono at PW_SAMPLE_RATE; size 0: the bank has no X<n>.\n')
        f.write('#define PW_SAMPLE_RATE  8000\n')
        f.write('#define PW_SAMPLE_BANKS %d\n' % len(BANKS))
        f.write('#define PW_SAMPLE_IDS   %d\n' % FIRST_SPEAKER)
        f.write('#define PW_SAMPLE_COUNT %d   // sounds with a sample, both banks\n' % sum(1 for row in sizes for v in row if v))
        f.write('static const int pw_sample_offset[PW_SAMPLE_BANKS][PW_SAMPLE_IDS] = {\n%s\n};\n'
                % table(offsets))
        f.write('static const int pw_sample_size[PW_SAMPLE_BANKS][PW_SAMPLE_IDS] = {\n%s\n};\n'
                % table(sizes))
    print('samples: %d recordings, %d bytes' % (count, len(raw)))


if __name__ == '__main__':
    main()
