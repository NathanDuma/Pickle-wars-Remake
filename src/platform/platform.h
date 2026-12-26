/*
 * platform.h - everything the portable core needs from the machine.
 *
 * Implemented by platform_sdl2.c (Windows/macOS), platform_headless.c (tests)
 * and later platform_n64.c (NuSystem). Core code includes only this header,
 * never <SDL.h> or <ultra64.h> directly.
 */
#ifndef PW_PLATFORM_H
#define PW_PLATFORM_H

#include "../core/pw_types.h"

/* ---- Timing -------------------------------------------------------------
 * The original reprograms the PC timer with divisor 0x26D5 (f_0198D):
 * 1193182 / 9941 = 120.03 Hz. The core gets one pw_game_tick() per timer
 * tick and runs a game frame every <speed> ticks (default 8 = ~15 fps). */
#ifndef PW_TICK_HZ
#define PW_TICK_HZ (1193182.0 / 9941.0)
#endif

/* Number of game ticks that should run now (0 if none are due). */
int Platform_TicksDue(void);

/* ---- Video --------------------------------------------------------------
 * fb: 320x200 colour indices. palette: 768 bytes of 6-bit VGA values. */
void Platform_Present(const uint8_t *fb, const uint8_t *palette);
void Platform_SetCaption(const char *text);   /* may do nothing (N64) */

/* ---- Input -------------------------------------------------------------- */
uint32_t Platform_GetInput(void);   /* PW_BTN_* bitmask of buttons held now */
bool Platform_ShouldQuit(void);

/* ---- Assets -------------------------------------------------------------
 * Assets live in a pack built by tools/build_pak.py. Names look like
 * "PW1.GF/F1.SPR" (source archive / entry name). */
int Platform_AssetCount(void);
const char *Platform_AssetName(int index);
int Platform_AssetFind(const char *name);                 /* -1 if missing */
uint32_t Platform_AssetSize(int index);
/* Copies the asset into dst (up to max_size bytes). Returns bytes copied. */
uint32_t Platform_LoadAsset(int index, void *dst, uint32_t max_size);

/* ---- Audio (stubs for now) ---------------------------------------------- */
/* Audio: the platform pulls samples with pw_audio_render() from its audio
 * thread; the core brackets its calls into pw_audio with this lock. */
void Platform_AudioLock(bool lock);

/* One MIDI short message: status | data1 << 8 | data2 << 16 (General MIDI).
 * Called from the game thread at the 120 Hz tick rate. */
void Platform_MidiOut(uint32_t msg);

/* For a platform that plays whole songs itself instead of following the MIDI
 * messages (the N64): the song to play now, as its asset name ("PW1.MIS/M30")
 * and song number in that file, or NULL for silence. Called when it changes;
 * the song repeats until the next call. Others do nothing here. */
void Platform_MusicSong(const char *name, int seq);

/* How loud the music is, 0..100 percent. */
void Platform_MusicVolume(int percent);

/* For a platform with a taller screen than the game's (the N64): true
 * stretches the picture to fill it, false leaves black bars. Others ignore it. */
void Platform_StretchScreen(bool on);

/* ---- Files the game writes (saves, high scores, config) ------------------ */
/* `name` is the original DOS name, e.g. "SAVE3.PW1", "HIGH.PW1".
 * Read returns bytes read (0 = missing). */
bool Platform_FileWrite(const char *name, const void *buf, uint32_t len);
uint32_t  Platform_FileRead(const char *name, void *buf, uint32_t max_len);

/* ---- Typed characters (name entry) --------------------------------------- */
/* Next typed character: printable ASCII, 8 = backspace, 13 = Enter,
 * 27 = Esc, or 0 when none is waiting. */
int Platform_GetChar(void);

/* ---- Raw keys (cheats, keyboard redefine) -------------------------------- */
/* Keys are named by their PC (set 1) scan codes, as the original's key table
 * DS:92E4 + scancode: 0x1E = A, 0x13 = R, 0x2E = C, 0x12 = E, 0x26 = L,
 * 0x32 = M, 0x48 = Up, 0x39 = Space, ... (pw_keys.h). */
bool Platform_KeyHeld(int scan);

/* Next key pressed as a scan code, or 0 when none is waiting. */
int Platform_GetScan(void);

/* ---- Keyboard -------------------------------------------------------------
 * False on a machine with only a game controller (the N64): the game then
 * hides what needs a keyboard ("Keyboard redefine", "Joystick", the sound
 * card choice, "Quit"). */
bool Platform_HasKeyboard(void);

/* ---- Date ---------------------------------------------------------------- */
/* Month of the local date, 1..12, or 0 when there is no clock. The
 * Christmas version (pw_festive) runs in December and January. The N64 port
 * should read the EverDrive 64's real-time clock when there is one. */
int Platform_GetMonth(void);

/* Any changing number (time based), for choices like Santa or the hat. */
uint32_t Platform_Seed(void);

/* ---- Joystick ------------------------------------------------------------ */
/* The first game controller / joystick as PW_BTN_* bits (stick or d-pad =
 * LEFT/RIGHT/UP/DOWN with a 50 % dead zone like the original, first button =
 * JUMP, second = FIRE, Start = ENTER, Back = ESCAPE), 0 if there is none. */
uint32_t Platform_Joystick(void);

#endif /* PW_PLATFORM_H */
