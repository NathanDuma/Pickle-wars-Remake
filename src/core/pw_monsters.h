/*
 * pw_monsters.h - monsters, thrown vegetables, drips and breakable spheres.
 *
 * Port of PW1.EXE (unpacked image offsets):
 *   0xC566  update_objects(): fire, drips, every monster (AI, hits, touching the player)
 *   0xD775  update_shots():   thrown vegetables, breakable spheres
 *   0xDAA7  remove_monster()
 *   0xE1B8  anim_remove()     (shared with the platforms)
 *   0x34D1  level_start part that fills the live monster table
 *   0xB723..0xBA7F  drawing of shots, the burst effect and monsters (in the frame routine)
 *
 * Monster types: 0 flying alien, 1 spawner ("boss", drops type 2), 2 dropped creature
 * (talks when touched), 3 walking pickle, 4 truck, 5 fainted alien, 6 fainted pickle,
 * 7/8 window aliens (drawn with map tiles). Sprites for 0..6 come from PW1.12 / PW.12.
 */
#ifndef PW_MONSTERS_H
#define PW_MONSTERS_H

#include "pw_types.h"
#include "pw_level.h"
#include "pw_player.h"
#include "pw_items.h"
#include "pw_gfx.h"

#define PW_MAX_MOBS  80
#define PW_MAX_SHOTS 10

#define PW_MSG_TALK         (-10)  /* a type-2 creature talks (text not decoded yet) */
#define PW_MSG_ALL_SPAWNERS (-11)  /* all type-1 monsters hit: +5000 (message 0x3D4A) */
#define PW_MSG_NO_AMMO      (-12)  /* out of vegetables (voice 0x3DDA) */

typedef struct {
    pw_s16 type;      /* DS:6C38 */
    pw_s16 x, y;      /* DS:6EA4, 6F20  cells; y = bottom row */
    pw_s16 timer;     /* DS:8394  animation frame 0..23 / window-alien phase */
    pw_s16 aux;       /* DS:841A  anim index (7), recovery time (6), truck index (4) */
    pw_s16 fall;      /* DS:8506 */
    pw_s16 state;     /* DS:8EB0  -1 normal, -2 hit */
} pw_mob;

typedef struct {
    pw_mob  m[PW_MAX_MOBS];
    int     count;                    /* DS:04BC */
    /* parallel arrays the original does NOT shift when a monster is removed */
    pw_s16  move_ctr[PW_MAX_MOBS];    /* DS:9198 */
    pw_s16  flee[PW_MAX_MOBS];        /* DS:9210 */
    pw_s16  falling[PW_MAX_MOBS];     /* DS:9120 */

    /* trucks (DS:6BF8 min x, 6C22 max x, 8DA2 direction) */
    pw_s16  truck_min[PW_MAX_SMALL], truck_max[PW_MAX_SMALL], truck_dir[PW_MAX_SMALL];
    int     num_trucks;

    /* drips (DS:6B70 x, 6B74 top, 6B78 bottom, 8414 y, 84B8 state) */
    pw_s16  drip_x[PW_MAX_SMALL], drip_top[PW_MAX_SMALL], drip_bot[PW_MAX_SMALL];
    pw_s16  drip_y[PW_MAX_SMALL], drip_state[PW_MAX_SMALL];
    int     num_drips;

    /* thrown vegetables (DS:8F54 state 0/1 right/2 left, 8712 x, 8738 y) */
    pw_u8   shot_state[PW_MAX_SHOTS], shot_x[PW_MAX_SHOTS], shot_y[PW_MAX_SHOTS];
    pw_s16  breaks[PW_MAX_BREAKS];    /* DS:849E: map cells, -1 = broken */
    int     num_breaks;

    pw_s16  fire_cooldown;            /* DS:3D5A */
    pw_s16  spawns;                   /* DS:030C */
    pw_s16  spawners_left;            /* DS:030E */
    pw_s16  effect;                   /* DS:0426  burst animation 1..4 */
    pw_s16  effect_x, effect_y;       /* DS:8E44, 8E6E */
    pw_bool no_ammo_shown;            /* DS:03D8 */
    pw_s16  speed_rand;               /* DS:04B8 (24/16/8 by difficulty) */
    pw_s16  speed_period;             /* DS:04BA (8/4/2) */
    pw_u32  seed;                     /* Turbo C rand() state, DS:694C */

    /* window-alien tiles for this level's BACK set (load_level, image 0x2A84) */
    pw_u8   win_empty, win_low, win_hit;    /* DS:9288, 9296, 929E */
    pw_u8   win7[27], win8[27];             /* DS:92A0, 92C0: 3 frames x 3x3 tiles */
} pw_monsters;

void pw_monsters_start_level(pw_monsters *mo, const pw_level *lv, int difficulty, pw_u32 seed);

/* update_objects(): call once per frame after touch_cells.
 * fire = fire key flag (consumed). anim_ctr = DS:3D46. */
void pw_monsters_update(pw_monsters *mo, pw_level *lv, pw_player *p, pw_items *it,
                        pw_bool *fire, int anim_ctr);

/* Draw shots, the burst effect and monsters (before the player). page = DS:911E. */
void pw_monsters_draw(const pw_monsters *mo, pw_u8 *fb, const pw_rect *view,
                      const pw_ctileset *objects, const pw_ctileset *sprites,
                      int cam_x, int cam_y, int page);

/* Advance the burst effect (once per game frame, after drawing). */
void pw_monsters_end_frame(pw_monsters *mo, int cam_x, int cam_y);

/* f_0E1B8: remove an animated-cell entry; type-7 monsters with index > limit are renumbered */
void pw_monsters_anim_remove(pw_monsters *mo, pw_level *lv, int idx, int limit);

#endif /* PW_MONSTERS_H */
