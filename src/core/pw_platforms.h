/*
 * pw_platforms.h - moving platforms and their red buttons.
 *
 * Port of PW1.EXE (unpacked image offsets):
 *   0x2062  move_platforms(), every frame before the player update; does work every 2nd frame
 *   0xB14E  red button handler inside touch_cells (grid value 9 + Enter)
 *   0xE1B8  remove an entry from the animated-cell list
 *
 * Level records (6 words each), as the loader stores them:
 *   hplat: min_x(=x) y max_x button_x button_y active
 *   vplat: x min_y(=y) max_y button_x button_y active
 */
#ifndef PW_PLATFORMS_H
#define PW_PLATFORMS_H

#include "pw_types.h"
#include "pw_level.h"
#include "pw_player.h"

typedef struct {
    pw_s16 x, y;          /* current cell position (hplat: DS:84DA/84F2, vplat: 86CA/86FC) */
    pw_s16 lo, hi;        /* travel range (hplat min/max x 6BD0/6BE4, vplat min/max y 6C0E/6CB0) */
    pw_s16 btn_x, btn_y;  /* red button cell (8E5A/8E70, 8E88/8F28) */
    pw_s16 active;        /* 8E9C / 8F3E */
    pw_s16 dir;           /* 8B1A / 8DB8: state machine incl. pauses */
    pw_s16 anim_idx;      /* 8C38 / 8E46: button's entry in the animated-cell list */
    pw_s16 rowbase;       /* hplat only: DS:6DB4 = y*2*maxx/4 */
} pw_platform;

typedef struct {
    pw_platform h[PW_MAX_SMALL];
    pw_platform v[PW_MAX_SMALL];
    int num_h;
    int num_v;
    int tick;             /* DS:6B6C: platforms move every 2nd frame */
    int sfx;              /* sound started this frame (0 = none) */
    /* PW3 level 13 (number 12): the two red buttons of vertical platforms 0
     * and 1 pick the ending instead (0xB2B9): ending = 1 + platform */
    pw_bool final_buttons;
    int     ending;
} pw_platforms;

void pw_platforms_start_level(pw_platforms *pf, const pw_level *lv);

/* Every frame, before the player update. Clears p->squeeze each frame and
 * p->busy_anim on move frames, then sets them while the player rides a platform. */
void pw_platforms_move(pw_platforms *pf, pw_level *lv, pw_player *p);

/* Red button at grid (col,row) pressed (grid value 9 + Enter).
 * anim_ctr = DS:3D46, the animated-cell counter. Returns PW_TRUE if a platform toggled. */
pw_bool pw_platforms_button(pw_platforms *pf, pw_level *lv, int col, int row, int anim_ctr);

#endif /* PW_PLATFORMS_H */
