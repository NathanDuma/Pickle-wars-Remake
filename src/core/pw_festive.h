// pw_festive.h - the Christmas version (not in the original).
//
// From 1 December to 31 January, on platforms with a clock, the game gets:
//   - a Santa hat on the player (the full Santa suit is in the code but
//     turned off);
//   - Fruit Shooters instead of SaladShooters, clementines instead of thrown
//     vegetables;
//   - Romanian food: sarmale (hamburgers), cornulete (pickles), mici (ice
//     cream), cozonac (carrots, the health pickup), seminte (purple gems), and
//     a holiday soda can;
//   - the matching words in all text.
// The new pictures are PNG files in assets/festive (build_pak.py packs them as
// ART/FESTIVE/<NAME>); their colours are matched to each level's palette.
#ifndef PW_FESTIVE_H
#define PW_FESTIVE_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_gfx.h"
#include "pw_world.h"

enum {
    PW_FESTIVE_OFF   = 0,
    PW_FESTIVE_HAT   = 1,
    PW_FESTIVE_SANTA = 2,          // the suit; never chosen at the moment
};

// The player's choice (stored in CONFIG.PW1); takes effect at pw_festive_init.
enum { PW_FESTIVE_BY_DATE, PW_FESTIVE_ALWAYS, PW_FESTIVE_NEVER };
void pw_festive_set_mode(int mode);
int  pw_festive_mode(void);

// Turns the festive version on or off for the next level loaded: by the
// player's choice, or else by the platform's month (December and January).
void pw_festive_init(void);
bool pw_festive_active(void);

// Chooses the look for a new game (random: any random number).
void pw_festive_new_game(uint32_t random);

// Changes the loaded level's pictures and status bar (call after pw_world_load).
void pw_festive_apply(pw_world *w);

// Santa-suit frames are wider: draw player frame `frame` this many pixels to
// the side (0 otherwise). The hat keeps the unshifted position.
int pw_festive_frame_dx(int frame);

// How many pixels an object tile's festive picture reaches above its 16x16
// cell (a picture up to 24 tall stands on the cell's bottom); 0 normally.
int pw_festive_rise(int tile);

// Draws the Santa hat on player frame `frame` drawn at (x, y).
void pw_festive_draw_hat(uint8_t *fb, const pw_rect *clip, int frame, int x, int y);

// s with SaladShooter, vegetables, salad and the foods replaced. Returns s
// itself when not festive or nothing matches; otherwise a buffer that stays
// valid for the next three calls.
const char *pw_festive_text(const char *s);

#endif // PW_FESTIVE_H
