// pw_music.h - the music player (XMIDI).
//
// The songs (M1, M30..M37 in PW1.MIS / PW.MIS) are XMIDI files, a version of
// MIDI from the Miles sound library, which the original plays with MIDPAK.
// Levels play M(30 + level % 4); M1 holds the title tunes; the cinematics pick
// their own. One file can hold several songs ("sequences").
//
// XMIDI times everything in ticks of 1/120 second, which is also the game's
// timer, so pw_music_tick() runs once per game tick. Unlike plain MIDI, a note
// carries its own length, so the player keeps a list of notes to stop.
// Loops use controller 116 (loop start, count 0 = forever) and 117 (loop end).
// At the end of a song it starts again, as MIDPAK does for level music.
//
// The output is ordinary MIDI messages, sent through Platform_MidiOut().
#ifndef PW_MUSIC_H
#define PW_MUSIC_H

#include <stdbool.h>

// Plays song `seq` of file "M<num>" in archive `mis` ("PW1.MIS" or "PW.MIS").
// Returns false if the file or the song is missing.
bool pw_music_play(const char *mis, int num, int seq);
void pw_music_stop(void);
void pw_music_tick(void);
bool pw_music_playing(void);

// Music on or off. Turning it off stops the notes that are sounding.
void pw_music_enable(bool on);

#endif // PW_MUSIC_H
