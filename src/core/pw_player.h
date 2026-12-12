// pw_player.h - the player: walking, jumping, climbing, falling, and the camera.
//
// Positions are in 8x8 cells, like the original. The player is 3 cells wide
// (cell_x .. cell_x + 2) and 5 tall (cell_y - 5 .. cell_y - 1); cell_y is the
// row the feet stand on. The player also has a screen position (scr_x, scr_y),
// moved in step with the cells, and the camera (cam_x, cam_y) is the cell at
// the top left of the view.
//
// A jump rises one cell per frame for 10 frames, then falls one cell per frame.
// Ladders are climbed one cell every second frame; the sprite flips while
// climbing, which is what makes the climbing animation.
#ifndef PW_PLAYER_H
#define PW_PLAYER_H

#include <stdbool.h>
#include "pw_level.h"

typedef struct {
    bool jump;                     // jump / climb (Ctrl, Up or the redefined key)
    bool left;
    bool right;
    bool down;                     // climb down
    bool enter;                    // use (doors, the exit, buttons, mail machines)
    bool look_up;                  // PgUp
    bool look_down;                // PgDn
} pw_player_input;

// Sound effect numbers.
enum {
    PW_SFX_FOOTSTEP  = 2,
    PW_SFX_JUMP      = 3,
    PW_SFX_BUMP_HEAD = 15,
    PW_SFX_FALL_DEAD = 18,
};

// Animation frames, facing right; add 13 for facing left (pw_player_sprite).
enum {
    FRAME_STAND   = 0,             // 1 is standing, facing the other way (idle)
    FRAME_WALK_1  = 2,             // 2..7 walking
    FRAME_THROW   = 8,
    FRAME_CLIMB   = 9,             // from behind
    FRAME_LAND    = 10,            // crouched: about to jump, or just landed
    FRAME_JUMP_UP = 11,
    FRAME_FALL    = 12,
    FRAMES_PER_SIDE = 13,
};

typedef struct {
    int cell_x, cell_y;            // left column, and the row under the feet
    int scr_x, scr_y;              // on the screen
    int prev_scr_x, prev_scr_y;    // last frame's screen position
    int cam_x, cam_y;              // camera, in cells
    int frame;                     // FRAME_*
    bool facing_left;
    bool idle_face;                // which way the idle frame (1) faces
    int jump_ctr;                  // frames into a jump: 0..9 rising, 10 and up falling
    int jump_buf;                  // frames of jump still to come without the key held
    int look;                      // camera shift for looking up and down (PgUp/PgDn)
    bool busy_anim;                // riding a vertical platform: keep the frame
    bool squeeze;                  // riding a horizontal platform: push out of walls
    int climb_phase;               // climbing moves every second frame
    int idle_ctr;                  // frames standing still
    int right_step, left_step;     // place in the walking cycle, each way
} pw_player;

typedef struct {
    int sfx[4];                    // sounds started this frame (0 = none)
    int num_sfx;
    bool at_exit;                  // Enter pressed at the exit
    bool fell_off;                 // fell below the bottom of the map
} pw_player_events;

// Puts the player at the level's start and places the camera.
void pw_player_spawn(pw_player *p, const pw_level *lv);

// Puts the player at grid cell (cell_x, cell_y) with the view centred on it,
// inside the level (a warp, and the test hooks).
void pw_player_place(pw_player *p, const pw_level *lv, int cell_x, int cell_y);

// One frame of movement.
void pw_player_update(pw_player *p, const pw_level *lv, const pw_player_input *in,
                      pw_player_events *ev);

// Moves the camera to follow the player (after the update, before drawing).
void pw_player_camera(pw_player *p, const pw_level *lv);

// The frame of the player sprite set to draw: 0..12 facing right, 13..25 left.
int pw_player_sprite(const pw_player *p);

#endif // PW_PLAYER_H
