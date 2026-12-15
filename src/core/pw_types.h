// pw_types.h - constants shared by the whole game: the screen size, the
// palette size and the input buttons.
//
// The core (src/core) is portable C11: no OS calls, no file I/O, and data is
// read byte by byte so it works on little-endian PCs and the big-endian N64.
// Types: plain int and bool for ordinary values; <stdint.h> types where the
// size matters (file data, pixels, values that wrap like the original's).
#ifndef PW_TYPES_H
#define PW_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The original game's screen: VGA, 256 colours, 320x200.
#define PW_SCREEN_W 320
#define PW_SCREEN_H 200
#define PW_PALETTE_BYTES 768   // 256 x RGB, 6-bit VGA values (0..63)

// The input buttons, as a bit mask (Platform_GetInput). The original's keys:
// arrows to move, Ctrl or Up to jump, Alt or Space to throw, PgUp/PgDn to
// look, Enter for doors, switches and warps, S for sound, Esc for the menu.
// Joystick: button 1 jumps, button 2 throws.
enum {
    PW_BTN_LEFT      = 0x0001,
    PW_BTN_RIGHT     = 0x0002,
    PW_BTN_UP        = 0x0004,     // the original also treats Up as jump
    PW_BTN_DOWN      = 0x0008,
    PW_BTN_JUMP      = 0x0010,     // Ctrl
    PW_BTN_FIRE      = 0x0020,     // Alt / Space
    PW_BTN_LOOK_UP   = 0x0040,     // PgUp
    PW_BTN_LOOK_DOWN = 0x0080,     // PgDn
    PW_BTN_ENTER     = 0x0100,
    PW_BTN_ESCAPE    = 0x0200,
    PW_BTN_SOUND     = 0x0400,     // S
    PW_BTN_YES       = 0x0800,     // Y
    PW_BTN_NO        = 0x1000,     // N
    PW_BTN_FASTER    = 0x2000,     // + / =
    PW_BTN_SLOWER    = 0x4000,     // -
    PW_BTN_HELP      = 0x8000,     // F1..F10 or H
    PW_BTN_QUIT      = 0x10000,    // Q: the quit box
    PW_BTN_DEBUG_PREV = 0x20000,   // F9 with --debug: the level before
    PW_BTN_DEBUG_NEXT = 0x40000,   // F10 with --debug: the next level
    // The cheats, for a platform with no keyboard (the N64: button combos)
    PW_BTN_CHEAT_ELM = 0x80000,    // as E + L + M held
    PW_BTN_CHEAT_ARC = 0x100000,   // as A + R + C held: the level chooser
};

#endif // PW_TYPES_H
