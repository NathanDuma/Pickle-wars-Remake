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

// How loud the effects are, 0..100 percent. pw_audio_render applies it; a
// platform that plays the sounds itself asks for it.
void pw_audio_set_volume(int percent);
int  pw_audio_volume(void);

// For a platform that plays the samples itself instead of mixing them with
// pw_audio_render (the N64, from a copy in its ROM): before pw_audio_load,
// true makes pw_audio_load read only the samples' sizes. The core still decides
// which sound plays (priorities, the size limits); the platform asks once per
// 120 Hz tick with pw_audio_sample_step.
void pw_audio_external_samples(bool on);

// Returns what to do this tick: 1..18 start sample X<n> (stopping the one
// playing), -1 stop the one playing, 0 nothing. *bank (if not NULL) is set to
// the sample set: 0 = episode 1's (PW1.MIS), 1 = episodes 2 and 3's (PW.MIS).
int pw_audio_sample_step(int *bank);

// For a platform that plays the speaker sounds itself instead of mixing them
// with pw_audio_render (the N64, through its synthesizer): call once per
// 120 Hz tick; returns the tone for this tick as a PC timer divisor
// (frequency 1193182 / divisor), 0 for silence.
int pw_audio_speaker_step(void);

// Mixes n mono 16-bit samples at `rate` samples a second into out.
void pw_audio_render(int16_t *out, int n, int rate);

#endif // PW_AUDIO_H
