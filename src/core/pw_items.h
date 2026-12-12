// pw_items.h - what the player touches: SaladShooters, pickups, keys, doors,
// hazards, warps and the red buttons of moving platforms.
//
// Each frame, after the player moves, pw_items_touch() looks at the collision
// grid around the player (see the GRID_ values in pw_level.h):
//   - warps, in the cell above the player's head, with Enter;
//   - keys and doors, anywhere in a row above the head;
//   - everything else (hazards, buttons, SaladShooters, pickups) in the
//     cells the player's body covers.
// What happens is reported back in the pw_items struct (sounds, messages,
// death) for the game loop to act on.
#ifndef PW_ITEMS_H
#define PW_ITEMS_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_level.h"
#include "pw_player.h"
#include "pw_platforms.h"

// Messages to show. The negative numbers are the original's own.
enum {
    PW_MSG_NONE          = 0,
    // message boxes
    PW_MSG_NEED_SHOOTERS = -1,     // a barrier needs all the SaladShooters
    PW_MSG_NEED_KEY      = -2,     // a door needs a key of its colour
    PW_MSG_ALL_SHOOTERS  = -3,     // all SaladShooters found
    // shown by the game loop in other ways
    PW_MSG_TALK          = -10,    // a mail machine: 14 lines of the level's mail
    PW_MSG_ALL_SPAWNERS  = -11,    // text window: the last alien spawner is gone
    PW_MSG_NO_AMMO       = -12,    // speech bubble "RATS / NO SALAD", once
    PW_MSG_OOPS_MACHINE  = -13,    // bubble: hit a mail machine
    PW_MSG_OOPS_MAIL     = -14,    // bubble: destroyed the mail
    PW_MSG_OUCH          = -15,    // bubble "OUCH", once
    PW_MSG_YIKES         = -16,    // bubble "YIKES": fell off the map
};
#define PW_MAX_MSGS 4

// Sound effect numbers.
enum {
    PW_SFX_KEY     = 7,
    PW_SFX_PICKUP  = 8,
    PW_SFX_SHOOTER = 9,
    PW_SFX_DOOR    = 13,
    PW_SFX_HURT    = 18,
};

enum { KEY_COLOURS = 4 };

typedef struct {
    int32_t score;
    int health;                    // carrots, at most 999
    int ammo;                      // vegetables to throw, at most 9999
    int shooters;                  // SaladShooters collected in this level
    int shooters_needed;
    int pickups;                   // pickups collected in this level
    int keys[KEY_COLOURS];         // keys held, per colour
    bool key_msg_shown[KEY_COLOURS];
    int key_tile[KEY_COLOURS];     // object tile shown for each key in the status bar
    bool key_panel;                // the key box covers the status bar title
    int invuln;                    // frames of blinking after being hurt
    int difficulty;                // 2: hazards kill at once
    // the score that floats up where something was taken
    int popup_timer;               // frames left (starts at 30)
    int popup_x, popup_y;          // in level pixels
    int popup_tile;
    // for the game loop
    bool dead;
    int msgs[PW_MAX_MSGS];         // PW_MSG_* to show, in order
    int num_msgs;
    int talk_x, talk_y;            // where the mail machine is, for PW_MSG_TALK
    int door_step;                 // door opening: next step 0..4, or -1
    int door_cell;                 // map cell of that step
    int warp_pending;              // warp whose flash is showing, or -1
    int warp_ticks;                // timer ticks into the flash
    bool ouch_shown;
    bool rats_shown;
    int sfx[4];                    // sounds started this frame
    int num_sfx;
    bool hud_dirty;                // the status bar needs redrawing
} pw_items;

// Adds 100, 200, 300 or 1000 points (kind 0..3) and starts the floating score
// at grid cell (col, row). With kind < 0 it only moves the floating score.
void pw_items_score_popup(pw_items *it, int col, int row, int kind);

// A door opens in 5 steps, PW_DOOR_STEP_TICKS timer ticks apart, with a redraw
// between them. Runs the next step; returns true while more follow.
bool pw_items_door_step(pw_items *it, pw_level *lv);
#define PW_DOOR_STEP_TICKS 20

// Before a warp moves the player, the screen flashes for 10 steps of 8 timer
// ticks: colours 1..39 turn white on even steps and, through an off-by-one in
// the original, take the colour of the entry below on odd steps.
#define PW_WARP_FLASH_STEPS 10
#define PW_WARP_FLASH_TICKS 8
void pw_items_finish_warp(pw_items *it, pw_level *lv, pw_player *p);

// Test hook: takes every pickup of the level, as if the player had touched it.
void pw_items_take_all_pickups(pw_items *it, pw_level *lv, const pw_player *p);

// Queues a message for the game loop.
void pw_items_post(pw_items *it, int msg);

// A new game: 5 carrots, 5 vegetables.
void pw_items_new_game(pw_items *it);

// A new level: clears keys and counters; the key icons depend on the tile set.
void pw_items_start_level(pw_items *it, const pw_level *lv);

// Once per frame, after the player moves. *enter is the Enter key; it is
// cleared when something uses it. pf and anim_counter are for red buttons.
void pw_items_touch(pw_items *it, pw_level *lv, pw_player *p, bool *enter,
                    pw_platforms *pf, int anim_counter);

#endif // PW_ITEMS_H
