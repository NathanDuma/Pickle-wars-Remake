// pw_platforms.h - moving platforms and the red buttons that start and stop them.
//
// A platform is not a separate object: it lives in the map. Each time it
// moves, its old cells are cleared, it steps one 8x8 cell, and its floor (in
// the collision grid) and its picture (in the map layers) are written again.
// Platforms move every second frame, before the player.
//
// Horizontal platforms go back and forth between their start and end x,
// carrying a player who stands on them; vertical ones go up and down, lifting
// the player on the way up. Both pause for a moment at each end.
#ifndef PW_PLATFORMS_H
#define PW_PLATFORMS_H

#include <stdbool.h>
#include "pw_level.h"
#include "pw_player.h"

typedef struct {
    int x, y;                      // position now, in 8x8 cells
    int travel_min, travel_max;    // x range (horizontal) or y range (vertical)
    int button_x, button_y;        // its red button
    bool active;                   // moving
    int state;                     // moving one way or the other, or pausing (see pw_platforms.c)
    int button_anim;               // the button's entry in lv->switches while moving
    int row_cell;                  // horizontal only: map cell where its row starts, / 2
} pw_platform;

typedef struct {
    pw_platform h[PW_MAX_SMALL];
    pw_platform v[PW_MAX_SMALL];
    int num_h;
    int num_v;
    int frame;                     // they move every second frame
    int sfx;                       // sound started this frame (0 = none)
    // Episode 3, level 13: the red buttons of vertical platforms 0 and 1
    // choose the ending instead of moving anything.
    bool final_buttons;
    int ending;                    // 0, or 1 + the platform whose button was pressed
} pw_platforms;

void pw_platforms_start_level(pw_platforms *pf, const pw_level *lv);

// Every frame, before the player moves. Also tells the player whether they
// ride a platform: p->squeeze (horizontal) and p->busy_anim (vertical).
void pw_platforms_move(pw_platforms *pf, pw_level *lv, pw_player *p);

// The red button at grid cell (col, row) was used (grid value 9 and Enter).
// anim_counter is the animation frame for the button's picture. Returns
// true if the press did something.
bool pw_platforms_button(pw_platforms *pf, pw_level *lv, int col, int row, int anim_counter);

// Test hook (headless 'p'): starts every platform that is still, as if its
// button had been pressed. Not reachable in normal play.
void pw_platforms_start_all(pw_platforms *pf, pw_level *lv);

#endif // PW_PLATFORMS_H
