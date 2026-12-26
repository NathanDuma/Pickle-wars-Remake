#!/bin/bash
# n64_music.sh - builds the N64 music: the game's XMIDI songs as MIDI
# (tools/xmi2mid.py), compressed for the N64's sequence player (midicomp) and
# packed into one sequence bank, build/n64/music/songs.sbk (sbc), plus
# songs.h; and the digitized sound effects, samples.raw and samples.h
# (tools/n64_samples.py); and the instruments, bank.ctl and bank.tbl
# (tools/n64_bank.py). Run by n64/pickle.mk, from the project folder.
set -e
OUT=build/n64/music
export PATH="$PATH:/opt/crashsdk/bin"
rm -rf "$OUT"
mkdir -p "$OUT"
python3 tools/xmi2mid.py --n64 data/pw.pak "$OUT"
cmfs=""
while read -r n; do
    midicomp "$OUT/$n.mid" "$OUT/$n.cmf" > /dev/null
    size=$(stat -c %s "$OUT/$n.cmf")
    # the player reads a whole song into a 64 KB buffer (platform_n64.c)
    if [ "$size" -gt 65520 ]; then
        echo "$n.cmf is $size bytes: too big for the song buffer" >&2
        exit 1
    fi
    cmfs="$cmfs $OUT/$n.cmf"
done < "$OUT/list.txt"
sbc -o "$OUT/songs.sbk" $cmfs > /dev/null
python3 tools/n64_samples.py data/pw.pak "$OUT"
BANK=/usr/lib/n64/soundbanks/GenMidiBank
python3 tools/n64_bank.py $BANK.ctl $BANK.tbl "$OUT"
echo "music: $(wc -l < "$OUT/list.txt") songs, largest $(ls -S "$OUT"/*.cmf | head -1 | xargs stat -c %s) bytes, bank $(stat -c %s "$OUT/songs.sbk") bytes"
