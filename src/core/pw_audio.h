// pw_audio.h - sound effects.
//
// The original has two ways to play a sound:
//   - Digitized: with a sound card, sound n plays the file X<n> (8-bit
//     unsigned mono samples at 8000 Hz) if the episode has one. Only one at a
//     time: a new sound is skipped while one with a higher priority plays.
//   - PC speaker: otherwise, entry n-1 of the ".8" sound bank: one tone per
//     120 Hz timer tick, given as a PC timer divisor (frequency =
//     1193182 / divisor; 0 = silence, 0xFFFE = keep the last tone, 0xFFFF = end).
// Priorities come from the bank; sound 1 always has priority 5.
//
// This port mixes both in software. The platform calls pw_audio_render() from
// its audio callback and holds its audio lock around pw_audio_play() and
// pw_audio_load().
#ifndef PW_AUDIO_H
#define PW_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

#define PW_AUDIO_MAX_SFX 32

// Loads the sound bank and samples of an episode (1..3; 2 and 3 share theirs).
void pw_audio_load(int episode);

// Plays sound 1..24; -1 stops the digitized sound.
void pw_audio_play(int id);

// Sound on or off (the S key).
void pw_audio_enable(bool on);
bool pw_audio_enabled(void);

// Mixes n mono 16-bit samples at `rate` samples a second into out.
void pw_audio_render(int16_t *out, int n, int rate);

#endif // PW_AUDIO_H
