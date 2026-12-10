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

/* messages that are not message-box texts (shown by pw_play.c / pw_ui.c) */
#define PW_MSG_TALK          (-10)  /* mail machine: 14 lines of the level's mail (0x1B3F)   */
#define PW_MSG_ALL_SPAWNERS  (-11)  /* text window "Aha! That was the last..." (0x3D4A)    */
#define PW_MSG_NO_AMMO       (-12)  /* bubble "RATS / NO SALAD" (0x3DDA), once             */
#define PW_MSG_OOPS_MACHINE  (-13)  /* bubble "OOPS / I HIT A MAIL / MACHINE" (0x3DF2)     */
#define PW_MSG_OOPS_MAIL     (-14)  /* bubble "OOPS / I DESTROYED MY / MAIL" (0x3E14)      */
#define PW_MSG_OUCH          (-15)  /* bubble "OUCH" (0x3E36), once                        */
#define PW_MSG_YIKES         (-16)  /* bubble "YIKES" when falling off the map (0x3D70)    */
#define PW_MAX_MSGS 4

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
    pw_bool key_panel;         /* the key box covers the HUD title (0xDE95) */
    pw_s16 invuln;             /* DS:0490 frames of blinking after a hit   */
    pw_s16 difficulty;         /* DS:3288 (2 = hazards kill at once)       */
    /* score popup */
    pw_s16 popup_timer;        /* DS:03EE frames left (starts at 30)       */
    pw_s16 popup_x, popup_y;   /* DS:03EA, 03EC world pixels               */
    pw_s16 popup_tile;         /* DS:6E98                                  */
    /* events for the game loop */
    pw_bool dead;              /* DS:06E0                                  */
    int     msgq[PW_MAX_MSGS];  /* PW_MSG_* boxes/bubbles to show, in order  */
    int     num_msgs;
    pw_s16  talk_x, talk_y;    /* mail machine position for PW_MSG_TALK    */
    int     door_step;         /* door opening animation: next step 0..4, -1 none */
    int     door_si;           /* map cell of that step                    */
    int     warp_pending;      /* warp being flashed (-1 none)             */
    int     warp_ticks;        /* ticks into the flash                     */
    pw_bool ouch_shown;        /* DS:03D6  "OUCH" bubble only once         */
    pw_bool rats_shown;        /* DS:03D8  "RATS NO SALAD" only once       */
    int     sfx[4];
    int     num_sfx;
    pw_bool hud_dirty;
} pw_items;

/* f_0DB46: kind 0..3 adds 100/200/300/1000 points and starts the popup at
 * grid (col,row); kind < 0 only moves the popup position. */
void pw_items_score_popup(pw_items *it, int col, int row, int kind);

/* Door opening animation (0xDFEF): runs the next step; PW_TRUE while more
 * steps follow (the original waits 20 timer ticks and redraws between steps). */
pw_bool pw_items_door_step(pw_items *it, pw_level *lv);
#define PW_DOOR_STEP_TICKS 20

/* Warps (0x1E91): the flash is 10 steps of 8 timer ticks; colours 1..39 go
 * white on even steps and, through an off-by-one in the original, take the
 * colour of the index below on odd steps. Then the player moves. */
#define PW_WARP_FLASH_STEPS 10
#define PW_WARP_FLASH_TICKS 8
void pw_items_finish_warp(pw_items *it, pw_level *lv, pw_player *p);

/* Queue a message box / bubble for the game loop. */
void pw_items_post(pw_items *it, int msg);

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
