/*
 * pw_items.h - things the player touches: SaladShooters, pickups, keys,
 * doors, hazards, warps. Port of touch_cells() (PW1.EXE image 0xAFBD) and
 * its handlers (0xDB46 score popup, 0xDBD6 SaladShooter, 0xDD2B pickup,
 * 0xDE34 key/door, 0x1E91 warp).
 */
#ifndef PW_ITEMS_H
#define PW_ITEMS_H

#include "pw_types.h"
#include "pw_level.h"
#include "pw_player.h"
#include "pw_platforms.h"

/* Messages the original shows in a box (ids it passes to 0x1B3:0x0F) */
#define PW_MSG_NONE          0
#define PW_MSG_NEED_SHOOTERS (-1)   /* "You must collect all the SaladShooters before you can pass through this" */
#define PW_MSG_NEED_KEY      (-2)   /* "You need a color-coded key to get through this door." */
#define PW_MSG_ALL_SHOOTERS  (-3)   /* "Congratulations! You have found all the Salad-Shooters! ..." */

#define PW_SFX_PICKUP   8
#define PW_SFX_SHOOTER  9
#define PW_SFX_KEY      7
#define PW_SFX_DOOR    13
#define PW_SFX_HURT    18

typedef struct {
    pw_s32 score;              /* DS:040E (32-bit)                         */
    pw_s16 health;             /* DS:048E carrots, max 999                 */
    pw_s16 ammo;               /* DS:0416 vegetables to throw, max 9999    */
    pw_s16 shooters;           /* DS:86DE SaladShooters collected          */
    pw_s16 shooters_needed;    /* DS:84CC = replacement group 0 count      */
    pw_s16 items;              /* DS:86E4 pickups collected                */
    pw_u8  keys[4];            /* DS:3D5C keys held, per colour            */
    pw_u8  key_msg_shown[4];   /* DS:3D62                                  */
    pw_u8  key_tile[4];        /* DS:9298 T-set tile used for the HUD icon */
    pw_s16 invuln;             /* DS:0490 frames of blinking after a hit   */
    pw_s16 difficulty;         /* DS:3288 (2 = hazards kill at once)       */
    /* score popup */
    pw_s16 popup_timer;        /* DS:03EE frames left (starts at 30)       */
    pw_s16 popup_x, popup_y;   /* DS:03EA, 03EC world pixels               */
    pw_s16 popup_tile;         /* DS:6E98                                  */
    /* events for the game loop */
    pw_bool dead;              /* DS:06E0                                  */
    int     message;           /* PW_MSG_*                                 */
    int     sfx[4];
    int     num_sfx;
    pw_bool hud_dirty;
} pw_items;

/* f_0DB46: kind 0..3 adds 100/200/300/1000 points and starts the popup at
 * grid (col,row); kind < 0 only moves the popup position. */
void pw_items_score_popup(pw_items *it, int col, int row, int kind);

/* New game values (f_05B6A: 5 carrots, 5 vegetables) */
void pw_items_new_game(pw_items *it);

/* Per-level reset (keys, counters, popup). tile_set selects the key icons. */
void pw_items_start_level(pw_items *it, const pw_level *lv);

/* touch_cells(): call once per frame after the player update.
 * enter = Enter key flag (consumed when used, like the original's key table).
 * pf/anim_ctr are needed for the red buttons (grid value 9). */
void pw_items_touch(pw_items *it, pw_level *lv, pw_player *p, pw_bool *enter,
                    pw_platforms *pf, int anim_ctr);

#endif /* PW_ITEMS_H */
