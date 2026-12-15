/*
 * pak.s - the game data (data/pw.pak, built by tools/build_pak.py) in the
 * ROM, in its own segment "pak" after the code. It is never loaded as a whole:
 * platform_n64.c reads one asset at a time (pak_rom.c).
 */
.section .data
.balign 16
.global pw_pak_start
pw_pak_start:
.incbin "data/pw.pak"
.global pw_pak_end
pw_pak_end:
.balign 16
.space 16
