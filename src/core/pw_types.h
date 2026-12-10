/*
 * pw_types.h - fixed-width types and basic constants for OpenPickleWars.
 *
 * Core code (src/core) is strict ANSI C89: no // comments, declarations at
 * the top of blocks, no VLAs, no designated initialisers.
 */
#ifndef PW_TYPES_H
#define PW_TYPES_H

#if defined(_ULTRA64) || defined(__N64__)
#include <ultra64.h>
typedef u8  pw_u8;
typedef s8  pw_s8;
typedef u16 pw_u16;
typedef s16 pw_s16;
typedef u32 pw_u32;
typedef s32 pw_s32;
#else
#include <stdint.h>
typedef uint8_t  pw_u8;
typedef int8_t   pw_s8;
typedef uint16_t pw_u16;
typedef int16_t  pw_s16;
typedef uint32_t pw_u32;
typedef int32_t  pw_s32;
#endif

typedef int pw_bool;
#define PW_TRUE  1
#define PW_FALSE 0

#ifndef NULL
#define NULL ((void *)0)
#endif

/* The original game's screen: VGA 256 colours, 320x200 */
#define PW_SCREEN_W 320
#define PW_SCREEN_H 200
#define PW_PALETTE_BYTES 768   /* 256 x RGB, 6-bit VGA DAC values (0..63) */

/* Logical input buttons (bitmask returned by Platform_GetInput).
 * Original keyboard (PW1.H0 help text):
 *   Left/Right arrows = move, Ctrl or Up = jump, Alt or Space = SaladShooter,
 *   PgUp/PgDn = look up/down, Enter = door/switch/warp, S = sound, Esc = menu.
 * Joystick: button 1 = jump, button 2 = SaladShooter. */
#define PW_BTN_LEFT      0x0001
#define PW_BTN_RIGHT     0x0002
#define PW_BTN_UP        0x0004   /* Up arrow (the original also treats it as jump) */
#define PW_BTN_DOWN      0x0008
#define PW_BTN_JUMP      0x0010   /* Ctrl */
#define PW_BTN_FIRE      0x0020   /* Alt / Space */
#define PW_BTN_LOOK_UP   0x0040   /* PgUp */
#define PW_BTN_LOOK_DOWN 0x0080   /* PgDn */
#define PW_BTN_ENTER     0x0100
#define PW_BTN_ESCAPE    0x0200
#define PW_BTN_SOUND     0x0400   /* S */
#define PW_BTN_YES       0x0800   /* Y */
#define PW_BTN_NO        0x1000   /* N */
#define PW_BTN_FASTER    0x2000   /* + / = (DS:6E0A - 1) */
#define PW_BTN_SLOWER    0x4000   /* -     (DS:6E0A + 1) */
#define PW_BTN_HELP      0x8000   /* F1..F10 or H */
#define PW_BTN_QUIT      0x10000  /* Q: quit box */

#endif /* PW_TYPES_H */
