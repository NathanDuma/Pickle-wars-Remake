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
void Platform_Present(const pw_u8 *fb, const pw_u8 *palette);
void Platform_SetCaption(const char *text);   /* may do nothing (N64) */

/* ---- Input -------------------------------------------------------------- */
pw_u32 Platform_GetInput(void);   /* PW_BTN_* bitmask of buttons held now */
pw_bool Platform_ShouldQuit(void);

/* ---- Assets -------------------------------------------------------------
 * Assets live in a pack built by tools/build_pak.py. Names look like
 * "PW1.GF/F1.SPR" (source archive / entry name). */
int Platform_AssetCount(void);
const char *Platform_AssetName(int index);
int Platform_AssetFind(const char *name);                 /* -1 if missing */
pw_u32 Platform_AssetSize(int index);
/* Copies the asset into dst (up to max_size bytes). Returns bytes copied. */
pw_u32 Platform_LoadAsset(int index, void *dst, pw_u32 max_size);

/* ---- Audio (stubs for now) ---------------------------------------------- */
void Platform_PlaySFX(int id);
void Platform_PlayMusic(int id, pw_bool loop);
void Platform_StopMusic(void);

/* ---- Saves (stubs for now) ---------------------------------------------- */
pw_bool Platform_SaveWrite(int slot, const void *buf, pw_u32 len);
pw_u32  Platform_SaveRead(int slot, void *buf, pw_u32 max_len);

#endif /* PW_PLATFORM_H */
