// pw_cine.h - the cinematic (cutscene) player.
//
// The cutscenes are scripts (PW1.C0..C8, PW2.C0..C7, PW3.C0..C9) of opcodes
// that load pictures, cut images out of them, move and animate them, write
// captions, cycle the palette and play music and sounds (see pw_cine.c and
// tools/cinematic.py). Like the original, the player works on four 320x200
// pages and keeps up to 31 cut-out images. It is stepped once per 120 Hz
// timer tick, so it fits into the game loop.
#ifndef PW_CINE_H
#define PW_CINE_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_types.h"

enum {
    PW_CINE_RUNNING = 0,
    PW_CINE_DONE    = 1,           // reached the end of the script
    PW_CINE_SKIPPED = 2,           // Esc
    PW_CINE_QUIT    = 3,           // Q: the caller asks whether to quit
};

// Loads script n of an episode (1..3) and starts it. false if it is missing.
bool pw_cine_start(int episode, int n);

// One timer tick. held: buttons down now; pressed: newly pressed; any_key:
// any key went down. Returns PW_CINE_*.
int pw_cine_tick(uint32_t held, uint32_t pressed, bool any_key);

// Gives the player what is on screen now (page 0) and its palette, for
// scripts that draw over the game screen without loading a palette (PW3.C8).
void pw_cine_seed(const uint8_t *screen, const uint8_t *palette);

// The end-of-level "rain" wipe of the screen to black. Call pw_cine_seed
// first, then pw_cine_tick until it no longer returns PW_CINE_RUNNING.
void pw_cine_start_wipe(void);

// What to show: the visible page and the palette.
const uint8_t *pw_cine_frame(void);
const uint8_t *pw_cine_palette(void);

#endif // PW_CINE_H
