/*
 * pw_cine.h - the cinematic (cutscene) player, port of f_08C10.
 *
 * Scripts PW1.C0..C8 / PW2.C0..C7 / PW3.C0..C9 are byte code (see JOURNAL.md
 * and tools/cinematic.py). The player works on four 320x200 pages like the
 * original VGA code, keeps up to 31 captured images ("slots"), and runs as a
 * state machine stepped once per 120 Hz timer tick, so it fits the game loop.
 */
#ifndef PW_CINE_H
#define PW_CINE_H

#include "pw_types.h"

#define PW_CINE_RUNNING 0
#define PW_CINE_DONE    1      /* reached "end"              */
#define PW_CINE_SKIPPED 2      /* Esc                        */
#define PW_CINE_QUIT    3      /* Q (caller asks to quit)    */

/* Load script `n` of `episode` (1..3) and start it. PW_FALSE if missing. */
pw_bool pw_cine_start(int episode, int n);

/* One timer tick. `held` = buttons down now, `pressed` = newly pressed,
 * `any_key` = any key went down (DS:3E5C). Returns PW_CINE_*. */
int pw_cine_tick(pw_u32 held, pw_u32 pressed, pw_bool any_key);

/* What to show: the visual page and the current DAC palette. */
/* what the game left on screen: page 0 and the DAC, for scripts that draw
 * over the game screen without loading a palette (PW3.C8) */
void pw_cine_seed(const pw_u8 *screen, const pw_u8 *palette);

/* f_03640: the level-end "rain" wipe of the screen to a cleared page
 * (f_0A3DC with [0,319,0,199,0,199] from the hidden page to the visible one).
 * Call pw_cine_seed first; then pw_cine_tick until it is not RUNNING. */
void pw_cine_start_wipe(void);

const pw_u8 *pw_cine_frame(void);
const pw_u8 *pw_cine_palette(void);

#endif /* PW_CINE_H */
