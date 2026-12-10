/*
 * pw_music.h - XMIDI music player.
 *
 * The music files (M1, M30..M37 in PW1.MIS / PW.MIS) are Miles XMIDI
 * (FORM XDIR / CAT XMID / EVNT) played by MIDPAK. f_028BD picks
 * M(30 + level % 4) at level start and starts sequence 0 when the sound
 * option is "sound + music" (DS:009E = 2). M1 holds the title tunes.
 *
 * XMIDI timing is fixed at 120 ticks per second, which is also the game's
 * timer rate, so pw_music_tick() is called once per game timer tick.
 * Notes carry their duration; the player schedules the note-offs.
 * Loops: controller 116 (FOR, count 0 = forever) / 117 (NEXT).
 * At the end of the track the sequence starts again, like MIDPAK does
 * for level music.
 *
 * Output is plain MIDI short messages through Platform_MidiOut().
 */
#ifndef PW_MUSIC_H
#define PW_MUSIC_H

#include "pw_types.h"

/* Load file "M<num>" from the archive `mis` ("PW1.MIS" / "PW.MIS") and play
 * sequence `seq`. Returns PW_FALSE if the file or sequence is missing. */
pw_bool pw_music_play(const char *mis, int num, int seq);
void    pw_music_stop(void);
void    pw_music_tick(void);
pw_bool pw_music_playing(void);

/* Turn music on/off (stopping silences all notes). */
void    pw_music_enable(pw_bool on);

#endif /* PW_MUSIC_H */
