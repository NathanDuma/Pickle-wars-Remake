/*
 * pw_player.h - the player, ported from the main game loop in PW1.EXE.
 *
 * Original code (unpacked image offsets):
 *   0xBE00..0xC4C3  player update inside main_loop() (f_0AE7C)
 *   0xB584..0xB5FC  camera follow, at the start of the per-frame draw (0xB57E)
 *   0x2B9A / 0x376B spawn position (load_level() and f_03693)
 *   0xBAA3..0xBADA  player sprite selection
 *
 * Positions are in 8-px cells, like the original. Field comments give the
 * original DS variable each one replaces.
 */
#ifndef PW_PLAYER_H
#define PW_PLAYER_H

#include "pw_types.h"
#include "pw_level.h"

typedef struct {
    pw_bool jump;        /* DS:3E46  Ctrl / Up / redefined key       */
    pw_bool left;        /* DS:3E48                                  */
    pw_bool right;       /* DS:3E4A                                  */
    pw_bool down;        /* DS:3E50                                  */
    pw_bool enter;       /* key table DS:92E4+1Ch (Enter)            */
    pw_bool look_up;     /* key table +49h (PgUp)                    */
    pw_bool look_down;   /* key table +51h (PgDn)                    */
} pw_player_input;

/* Sound ids passed to the original's sound routine (f_0E0F3) */
#define PW_SFX_FOOTSTEP  2
#define PW_SFX_JUMP      3
#define PW_SFX_BUMP_HEAD 15
#define PW_SFX_FALL_DEAD 18

typedef struct {
    pw_s16 cell_x, cell_y;          /* DS:6DA6, 6DA8  left column / foot row  */
    pw_s16 scr_x, scr_y;            /* DS:6B7C, 6BA6  screen position          */
    pw_s16 prev_scr_x, prev_scr_y;  /* DS:6F1C, 6F98  last frame's screen pos  */
    pw_s16 cam_x, cam_y;            /* DS:6DB0, 6DB2  camera, in cells         */
    pw_s16 frame;                   /* DS:0432  animation frame 0..12          */
    pw_s16 facing_left;             /* DS:84B2                                 */
    pw_s16 idle_face;               /* DS:0436  facing used by frame 1         */
    pw_s16 jump_ctr;                /* DS:0428  0..9 rising, >=10 falling      */
    pw_s16 jump_buf;                /* DS:6B6E  forced-jump frames             */
    pw_s8  look;                    /* DS:0310  camera look offset (PgUp/PgDn) */
    pw_s16 busy_anim;               /* DS:8E84  frame locked (e.g. throwing)   */
    pw_s16 squeeze;                 /* DS:8F52  push out of walls both sides   */
    /* locals of the main loop that persist across frames */
    pw_s16 climb_phase;             /* [bp-02h] */
    pw_s16 idle_ctr;                /* [bp-06h] */
    pw_s16 right_step;              /* [bp-08h] walk cycle index going right   */
    pw_s16 left_step;               /* [bp-0Ah] walk cycle index going left    */
} pw_player;

typedef struct {
    int     sfx[4];                 /* sounds started this frame (0 = none)    */
    int     num_sfx;
    pw_bool at_exit;                /* Enter pressed at the exit               */
    pw_bool fell_off;               /* fell below the map                      */
} pw_player_events;

/* Spawn at the level start; also places the camera. */
void pw_player_spawn(pw_player *p, const pw_level *lv);

/* One game frame of player logic. */
void pw_player_update(pw_player *p, const pw_level *lv, const pw_player_input *in,
                      pw_player_events *ev);

/* Camera follow (call after the update, before drawing). */
void pw_player_camera(pw_player *p, const pw_level *lv);

/* Index into the player sprite set (PW1.10: 13 frames facing right, then 13 left) */
int pw_player_sprite(const pw_player *p);

#endif /* PW_PLAYER_H */
