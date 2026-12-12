// pw_monsters.h - monsters, thrown vegetables, drips and breakable spheres.
//
// Every frame (after the items), pw_monsters_update():
//   - throws a vegetable if fire was pressed;
//   - moves the drips (invisible falling drops; no level uses them);
//   - for each monster: runs its animation, checks whether a vegetable hit it,
//     moves it, removes it if it is gone, and checks whether it touches the
//     player;
//   - moves the vegetables, which also break spheres.
//
// Monsters near the view move every few frames (faster on harder difficulty),
// partly at random, using the original's random number generator so that
// the demos play back the same.
#ifndef PW_MONSTERS_H
#define PW_MONSTERS_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_level.h"
#include "pw_player.h"
#include "pw_items.h"
#include "pw_gfx.h"

#define PW_MAX_MOBS  80
#define PW_MAX_SHOTS 10

// Monster types, as in the level files.
enum {
    MOB_ALIEN          = 0,        // flies at the player
    MOB_MAIL_MACHINE   = 1,        // drifts and now and then drops a letter (type 2)
    MOB_MAIL           = 2,        // a letter: touch it to read the level's mail
    MOB_PICKLE         = 3,        // walks at the player
    MOB_TRUCK          = 4,        // drives back and forth
    MOB_FAINTED_ALIEN  = 5,        // a hit alien, dropping to the ground
    MOB_FAINTED_PICKLE = 6,        // a hit pickle; gets up again after a while
    MOB_WINDOW_ALIEN   = 7,        // pops out of a window (drawn with map tiles)
    MOB_WINDOW_ALIEN_2 = 8,        // the same, from a lower window
    MOB_TYPES          = 9,
};

// A monster's state.
enum {
    MOB_NORMAL = -1,
    MOB_HIT    = -2,               // removed at the end of the frame (unless fainted)
};

typedef struct {
    int type;                      // MOB_*
    int x, y;                      // in 8x8 cells; y is the row under it
    int timer;                     // animation step 0..23 (window aliens: their phase)
    int aux;                       // window alien: its entry in lv->switches;
                                   // fainted pickle: frames until it gets up; truck: its number
    int fall;                      // -1 while falling, 0 once landed
    int state;                     // MOB_NORMAL or MOB_HIT
} pw_mob;

typedef struct {
    pw_mob m[PW_MAX_MOBS];
    int count;
    // Per monster slot. When a monster is removed the others move down a
    // slot but, as in the original, these stay where they are.
    int16_t move_ctr[PW_MAX_MOBS]; // frames since it last moved (16 bits, as in the original)
    int flee[PW_MAX_MOBS];         // frames left running away after touching the player
    int falling[PW_MAX_MOBS];

    int truck_min[PW_MAX_SMALL], truck_max[PW_MAX_SMALL];
    int truck_dir[PW_MAX_SMALL];   // 1 right, 0 left
    int num_trucks;

    int drip_x[PW_MAX_SMALL], drip_top[PW_MAX_SMALL], drip_bottom[PW_MAX_SMALL];
    int drip_y[PW_MAX_SMALL], drip_state[PW_MAX_SMALL];
    int num_drips;

    // Thrown vegetables. Positions are bytes, as in the original: a vegetable
    // flying off the left edge wraps round to 255.
    uint8_t shot_state[PW_MAX_SHOTS];  // 0 none, 1 flying right, 2 flying left
    uint8_t shot_x[PW_MAX_SHOTS], shot_y[PW_MAX_SHOTS];
    int breaks[PW_MAX_BREAKS];     // map cells of breakable spheres; -1 once broken
    int num_breaks;

    int fire_cooldown;             // frames since the last throw (up to 9)
    int spawns;                    // letters dropped in this level (at most 6)
    int spawners_left;             // mail machines not yet hit
    int effect;                    // the burst animation: 0, or step 1..4
    bool broke_sphere;             // a sphere broke this frame (the episode 3 finale)
    int effect_x, effect_y;        // where the burst is, in cells
    int speed_rand;                // pace by difficulty: 24, 16 or 8
    int speed_period;              // ... and 8, 4 or 2
    uint32_t seed;                 // random number state

    // Window alien map tiles for this level's BACK sheet.
    uint8_t win_empty, win_low, win_hit;
    uint8_t win7[27], win8[27];    // 3 frames of 3x3 tiles, for types 7 and 8
} pw_monsters;

void pw_monsters_start_level(pw_monsters *mo, const pw_level *lv, int difficulty, uint32_t seed);

// Once per frame, after pw_items_touch. *fire is the fire key; it is cleared
// when used. anim_counter is the animation frame for map tiles.
void pw_monsters_update(pw_monsters *mo, pw_level *lv, pw_player *p, pw_items *it,
                        bool *fire, int anim_counter);

// Draws the vegetables, the burst and the monsters (before the player).
// page (0 or 1) alternates every frame and picks the vegetable's picture.
void pw_monsters_draw(const pw_monsters *mo, uint8_t *fb, const pw_rect *view,
                      const pw_ctileset *objects, const pw_ctileset *sprites,
                      int cam_x, int cam_y, int page);

// Moves the burst animation on (once per frame, after drawing).
void pw_monsters_end_frame(pw_monsters *mo, int cam_x, int cam_y);

// Test hook: hits every monster once, as if a vegetable had reached it.
void pw_monsters_hit_all(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it);

// Takes entry n out of the list of cells redrawn every frame; window aliens
// whose entry is after `limit` move down one.
void pw_monsters_anim_remove(pw_monsters *mo, pw_level *lv, int n, int limit);

#endif // PW_MONSTERS_H
