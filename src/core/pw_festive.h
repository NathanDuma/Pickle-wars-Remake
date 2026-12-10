/*
 * pw_festive.h - the Christmas version (not in the original).
 *
 * From 1 December to 31 January (on platforms with a clock) the game gets:
 *   - Santa (Dave) / Mrs. Claus (Linda): red suit, white hair, a Santa hat,
 *     or just a Santa hat; chosen at random for each new game;
 *   - Fruit Shooters instead of SaladShooters, clementines instead of
 *     thrown vegetables;
 *   - Romanian food: sarmale (burgers), cornulete (pickles), mici (ice cream),
 *     cozonac (carrots, the health pickup), seminte (purple gems) and a
 *     holiday soda can.
 * The sprites are PNG files in assets/festive (build_pak.py packs them as
 * ART/FESTIVE/<NAME>); their colours are matched to each level's palette.
 */
#ifndef PW_FESTIVE_H
#define PW_FESTIVE_H

#include "pw_types.h"
#include "pw_gfx.h"
#include "pw_world.h"

#define PW_FESTIVE_OFF    0
#define PW_FESTIVE_HAT    1
#define PW_FESTIVE_SANTA  2

/* Reads the month from the platform; festive in December and January. */
void    pw_festive_init(void);
pw_bool pw_festive_active(void);

/* Pick Santa or the hat for a new game (any random number). */
void    pw_festive_new_game(pw_u32 random);
int     pw_festive_style(void);

/* Change the loaded level's sprites and HUD (call after pw_world_load). */
void    pw_festive_apply(pw_world *w);

/* Fat Santa frames are wider: draw player frame `frame` this many pixels
 * to the side (0 normally). The hat keeps the unshifted position. */
int     pw_festive_frame_dx(int frame);

/* Pixels an object tile's festive art reaches above its 16x16 cell (art
 * up to 24 tall stands on the cell's bottom), 0 for normal tiles. */
int     pw_festive_rise(int tile);

/* Draw the Santa hat on player frame `frame` drawn at (x, y). */
void    pw_festive_draw_hat(pw_u8 *fb, const pw_rect *clip, int frame, int x, int y);

/* Text with SaladShooter / vegetables / salad replaced (returns s itself when
 * not festive or nothing matches; otherwise a buffer valid until the next
 * few calls). */
const char *pw_festive_text(const char *s);

#endif /* PW_FESTIVE_H */
