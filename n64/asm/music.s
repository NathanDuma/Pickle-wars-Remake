/*
 * music.s - the music in the ROM: the game's songs as one N64 sequence bank
 * (build/n64/music/songs.sbk, made by tools/n64_music.sh) and the SDK's
 * General MIDI instruments (GenMidiBank.ctl and .tbl, from
 * /usr/lib/n64/soundbanks); and the digitized sound effects
 * (build/n64/music/samples.raw, made by tools/n64_samples.py). ROM only; the
 * labels are ROM addresses.
 */
.include "macros.inc"

.section .data

glabel pw_midi_bank_start
.incbin "/usr/lib/n64/soundbanks/GenMidiBank.ctl"
.balign 16
glabel pw_midi_bank_end

glabel pw_midi_table_start
.incbin "/usr/lib/n64/soundbanks/GenMidiBank.tbl"
.balign 16
glabel pw_midi_table_end

glabel pw_songs_start
.incbin "build/n64/music/songs.sbk"
.balign 16
glabel pw_songs_end

glabel pw_samples_start
.incbin "build/n64/music/samples.raw"
.balign 16
glabel pw_samples_end
