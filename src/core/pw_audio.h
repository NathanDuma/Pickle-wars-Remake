/*
 * pw_audio.h - sound effects, mixed in software.
 *
 * The original (sound routine f_0E0F3, timer ISR 0x1A39, loaders f_04623 and
 * f_06100) has two outputs:
 *   - digitized: with a DIGPAK driver, sound id n plays PW1.Xn (raw unsigned
 *     8-bit mono PCM at 8000 Hz) if that file exists. One voice; a new sound
 *     is skipped while one of higher priority still plays.
 *   - PC speaker: otherwise, entry n-1 of the PW1.8 "SND" bank: one u16 PIT
 *     divisor per 120 Hz timer tick (0 = silent, 0xFFFE = hold, 0xFFFF = end).
 * Priorities come from the bank (entry byte 2); sound 1 is forced to 5.
 *
 * The platform calls pw_audio_render() from its audio callback and wraps
 * pw_audio_play() / pw_audio_load() in its own lock.
 */
#ifndef PW_AUDIO_H
#define PW_AUDIO_H

#include "pw_types.h"

#define PW_AUDIO_MAX_SFX 32

/* Loads the bank and the samples of an episode (1..3; 2 and 3 share PW.*). */
void pw_audio_load(int episode);

/* Sound id 1..24 as passed to f_0E0F3; -1 stops. */
void pw_audio_play(int id);

/* Sound on/off (the S key, DS:009E). */
void pw_audio_enable(pw_bool on);
pw_bool pw_audio_enabled(void);

/* Mix n mono signed 16-bit samples at `rate` Hz. */
void pw_audio_render(pw_s16 *out, int n, int rate);

#endif /* PW_AUDIO_H */
