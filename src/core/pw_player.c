// pw_player.c - the player (see pw_player.h).
#include <string.h>
#include "pw_player.h"

// The walking cycle: frames 2..7, the same both ways.
static const int k_walk[6] = { 2, 3, 4, 5, 6, 7 };

enum {
    JUMP_RISE_FRAMES = 10,
    JUMP_CTR_MAX     = 16,
    IDLE_TURN_FRAMES = 26,         // standing still this long turns the player round
    LOOK_STEP = 8,
    LOOK_MAX  = 0x20,
    BODY_ROWS = 5,
};

// The collision grid at (col, row). The original reads outside the map
// without checking; this treats left and right of the map as wall and above
// and below it as empty.
static int grid(const pw_level *lv, int col, int row)
{
    int w = 2 * lv->width;
    int h = 2 * lv->height;
    if (col < 0 || col >= w) {
        return GRID_WALL;
    }
    if (row < 0 || row >= h) {
        return GRID_EMPTY;
    }
    return lv->grid[col * h + row];
}

static bool standable(int v)
{
    return v != GRID_EMPTY && v < GRID_FIRST_AIR;
}

static void play(pw_player_events *ev, int sfx)
{
    if (ev->num_sfx < 4) {
        ev->sfx[ev->num_sfx++] = sfx;
    }
}

static void move(pw_player *p, int dx, int dy)
{
    p->cell_x += dx;
    p->cell_y += dy;
    p->scr_x += 8 * dx;
    p->scr_y += 8 * dy;
}

void pw_player_spawn(pw_player *p, const pw_level *lv)
{
    memset(p, 0, sizeof(*p));
    // The camera: the start minus (18, 10), kept inside the map.
    int max = 2 * lv->width - 38;
    p->cam_x = lv->start_x - 18;
    if (p->cam_x > max) p->cam_x = max;
    if (p->cam_x < 0) p->cam_x = 0;
    max = 2 * lv->height - 18;
    p->cam_y = lv->start_y - 10;
    if (p->cam_y > max) p->cam_y = max;
    if (p->cam_y < 0) p->cam_y = 0;

    // The original places the player on the screen, then works the cell out from
    // that, which ends one column left of the start.
    p->scr_x = (lv->start_x - p->cam_x) * 8 + 12;
    p->scr_y = (lv->start_y - p->cam_y) * 8 + 20 + 8;
    p->cell_x = (p->scr_x - 12) / 8 + p->cam_x - 1;
    p->cell_y = (p->scr_y - 19) / 8 + p->cam_y;

    p->prev_scr_x = p->scr_x;
    p->prev_scr_y = p->scr_y;
    p->frame = FRAME_STAND;
    p->jump_ctr = JUMP_RISE_FRAMES;
    p->right_step = -1;
    p->left_step = -1;
    p->idle_ctr = 3;
    p->climb_phase = 0;
    p->facing_left = true;
}

void pw_player_place(pw_player *p, const pw_level *lv, int cell_x, int cell_y)
{
    p->cell_x = cell_x;
    p->cell_y = cell_y;
    // Centre the view on the player, inside the level (38 x 18 cells are visible).
    // The upper limit is applied last, as in the original.
    int cam_x = p->cell_x - 18;
    cam_x = cam_x < 0 ? 0 : cam_x;
    cam_x = cam_x > 2 * lv->width - 38 ? 2 * lv->width - 38 : cam_x;
    int cam_y = p->cell_y - 10;
    cam_y = cam_y < 0 ? 0 : cam_y;
    cam_y = cam_y > 2 * lv->height - 18 ? 2 * lv->height - 18 : cam_y;
    p->cam_x = cam_x;
    p->cam_y = cam_y;
    p->scr_x = (p->cell_x - p->cam_x + 1) * 8 + 12;
    p->scr_y = (p->cell_y - p->cam_y) * 8 + 19;
}

static void climb_step(pw_player *p)
{
    if (++p->climb_phase >= 2) {
        p->facing_left = !p->facing_left;
        p->climb_phase = 0;
    }
    p->frame = FRAME_CLIMB;
}

// Jump key held (or a jump still going): climb up, start a jump, or carry on.
// col is the column the player stands on.
static void jump_or_climb(pw_player *p, const pw_level *lv, int ground, int col, pw_player_events *ev)
{
    p->look = 0;
    if (p->jump_buf) {
        p->jump_buf--;
    }
    p->idle_ctr = 0;
    bool on_ladder = (ground == GRID_LADDER && grid(lv, col, p->cell_y - 2) == GRID_LADDER) ||
                     (grid(lv, col, p->cell_y - 1) == GRID_LADDER && grid(lv, col, p->cell_y - 3) == GRID_LADDER);
    if (on_ladder) {
        climb_step(p);
        p->jump_ctr = 0;
    } else if (ground != 0) {
        if (!p->busy_anim) p->frame = FRAME_LAND;
        p->jump_ctr = 0;
    } else {
        if (!p->busy_anim) p->frame = p->jump_ctr < JUMP_RISE_FRAMES ? FRAME_JUMP_UP : FRAME_FALL;
    }

    if (p->jump_ctr >= JUMP_RISE_FRAMES) {
        // the jump is used up: fall
        p->idle_ctr = 0;
        move(p, 0, 1);
        p->look = -0x10;
        if (!p->busy_anim) p->frame = FRAME_FALL;
        return;
    }
    if (p->jump_ctr == 0) {
        if (p->frame == FRAME_CLIMB) {
            if (p->climb_phase) {
                move(p, 0, 1);           // climbing goes up only every other frame
            }
        } else {
            play(ev, PW_SFX_JUMP);
        }
    }
    move(p, 0, -1);
    for (int x = p->cell_x; x < p->cell_x + 3; x++) {
        if (grid(lv, x, p->cell_y - BODY_ROWS) == GRID_WALL) {
            move(p, 0, 1);               // the head hit a wall
            if (p->jump_ctr < JUMP_RISE_FRAMES) p->jump_ctr = JUMP_CTR_MAX;
            play(ev, PW_SFX_BUMP_HEAD);
            break;
        }
    }
}

// No jump key: fall if there is nothing underfoot, or climb down a ladder.
static void fall_or_climb_down(pw_player *p, const pw_level *lv, int ground, int col, bool down)
{
    p->jump_ctr = JUMP_RISE_FRAMES;
    if (!(ground == 0 || (down && ground == GRID_LADDER))) {
        return;
    }
    p->look = 0x10;
    if ((ground == GRID_LADDER || grid(lv, col, p->cell_y + 1) == GRID_LADDER) &&
        (grid(lv, col, p->cell_y - 1) == GRID_LADDER || grid(lv, col, p->cell_y - 2) == GRID_LADDER)) {
        climb_step(p);
    } else if (!p->busy_anim) {
        p->frame = FRAME_FALL;
    }
    // don't fall into a wall
    if (grid(lv, p->cell_x, p->cell_y - 1) == GRID_WALL) {
        move(p, 1, 0);
    }
    if (grid(lv, p->cell_x + 3, p->cell_y - 1) == GRID_WALL) {
        move(p, -1, 0);
    }
    if (!(p->frame == FRAME_LAND && p->climb_phase != 0)) {
        move(p, 0, 1);
    }
}

static void idle(pw_player *p)
{
    p->idle_ctr++;
    if (p->idle_ctr > IDLE_TURN_FRAMES && p->frame != FRAME_THROW) {
        p->idle_face = !p->idle_face;
        p->idle_ctr = 0;
        if (p->frame != FRAME_CLIMB) {
            p->frame = FRAME_STAND;
        }
    } else if (p->frame > 1 && p->frame < FRAME_THROW) {
        p->frame = FRAME_STAND;
    } else if (p->frame == FRAME_FALL) {
        p->frame = FRAME_LAND;
    } else if (p->frame == FRAME_LAND && p->idle_ctr >= 4) {
        p->frame = FRAME_STAND;
    }
}

// Is there a wall in column col, anywhere the body is?
static bool wall_beside(const pw_player *p, const pw_level *lv, int col)
{
    for (int r = p->cell_y - BODY_ROWS; r < p->cell_y; r++) {
        if (grid(lv, col, r) == GRID_WALL) {
            return true;
        }
    }
    return false;
}

static void walk_left(pw_player *p, const pw_level *lv)
{
    p->idle_ctr = 0;
    move(p, -1, 0);
    p->facing_left = true;
    p->right_step = -1;
    if (++p->left_step > 5) p->left_step = 0;
    if (grid(lv, p->cell_x + 3, p->cell_y + 1) == GRID_RAMP_RIGHT) {     // down a slope
        move(p, 0, 1);
        p->frame = k_walk[p->left_step];
    }
    if (wall_beside(p, lv, p->cell_x)) {
        move(p, 1, 0);                                                 // step back
    } else if (grid(lv, p->cell_x + 1, p->cell_y - 1) == GRID_RAMP_LEFT) { // up a slope
        move(p, 0, -1);
        p->frame = k_walk[p->left_step];
    }
    if (p->prev_scr_y == p->scr_y) {
        p->frame = k_walk[p->left_step];
    }
}

static void walk_right(pw_player *p, const pw_level *lv)
{
    move(p, 1, 0);
    p->idle_ctr = 0;
    p->facing_left = false;
    p->left_step = -1;
    if (++p->right_step > 5) p->right_step = 0;
    if (grid(lv, p->cell_x + 2, p->cell_y - 1) == GRID_RAMP_RIGHT) {     // up a slope
        move(p, 0, -1);
        p->frame = k_walk[p->right_step];
    } else if (grid(lv, p->cell_x, p->cell_y + 1) == GRID_RAMP_LEFT) {   // down a slope
        move(p, 0, 1);
        p->frame = k_walk[p->right_step];
    }
    if (wall_beside(p, lv, p->cell_x + 3)) {
        move(p, -1, 0);                                                // step back
    }
    if (p->prev_scr_y == p->scr_y) {
        p->frame = k_walk[p->right_step];
    }
}

// On a horizontal platform: get pushed out of walls on either side.
static void squeeze_out(pw_player *p, const pw_level *lv)
{
    int right = p->cell_x + 3;           // worked out once, as in the original
    for (int r = p->cell_y - BODY_ROWS; r < p->cell_y; r++) {
        if (grid(lv, p->cell_x, r) == GRID_WALL) {
            move(p, 1, 0);
        }
        if (grid(lv, right, r) == GRID_WALL) {
            move(p, -1, 0);
        }
    }
}

void pw_player_update(pw_player *p, const pw_level *lv, const pw_player_input *in,
                      pw_player_events *ev)
{
    memset(ev, 0, sizeof(*ev));
    p->prev_scr_x = p->scr_x;
    p->prev_scr_y = p->scr_y;

    // What is underfoot: column x+1, or else x+2.
    int col = p->cell_x + 1;
    int ground = 0;
    if (standable(grid(lv, col, p->cell_y))) {
        ground = grid(lv, col, p->cell_y);
    } else {
        col++;
        if (standable(grid(lv, col, p->cell_y))) {
            ground = grid(lv, col, p->cell_y);
        }
    }

    if (in->look_up) {
        p->look = p->look + LOOK_STEP > LOOK_MAX ? LOOK_MAX : p->look + LOOK_STEP;
    }
    if (in->look_down) {
        p->look = p->look - LOOK_STEP < -LOOK_MAX ? -LOOK_MAX : p->look - LOOK_STEP;
    }

    if (in->jump || p->jump_buf) {
        jump_or_climb(p, lv, ground, col, ev);
    } else {
        fall_or_climb_down(p, lv, ground, col, in->down);
    }
    if (++p->jump_ctr > JUMP_CTR_MAX) {
        p->jump_ctr = JUMP_CTR_MAX;
    }

    if (!in->left && !in->right && !in->jump && !in->down && ground != 0) {
        idle(p);
    }
    if (in->left) {
        walk_left(p, lv);
    }
    if (in->right) {
        walk_right(p, lv);
    }
    if (p->squeeze) {
        squeeze_out(p, lv);
    }
    if (p->frame == 2 || p->frame == 5) {    // a foot comes down
        play(ev, PW_SFX_FOOTSTEP);
    }
    if (in->enter && p->cell_x >= lv->exit_x - 2 && p->cell_x <= lv->exit_x + 2 &&
        p->cell_y >= lv->exit_y + 5 && p->cell_y <= lv->exit_y + 7) {
        ev->at_exit = true;
    }
    if (p->cell_y > 2 * lv->height - 1) {     // below the bottom of the map
        ev->fell_off = true;
        play(ev, PW_SFX_FALL_DEAD);
    }
}

void pw_player_camera(pw_player *p, const pw_level *lv)
{
    // Keep the player between x 140..148 and y 88..112 on the screen (y moved by look).
    if (p->cam_x > 0 && p->scr_x < 140) {
        p->cam_x--;
        p->scr_x += 8;
    } else if (p->cam_x < 2 * lv->width - 37 && p->scr_x > 148) {
        p->cam_x++;
        p->scr_x -= 8;
    }
    if (p->cam_y > 0 && p->scr_y < p->look + 88) {
        p->cam_y--;
        p->scr_y += 8;
    } else if (p->cam_y < 2 * lv->height - 17 && p->scr_y > p->look + 112) {
        p->cam_y++;
        p->scr_y -= 8;
    }
}

int pw_player_sprite(const pw_player *p)
{
    // The idle frame (1) faces its own way; the others face the way of walking.
    bool left = p->frame == 1 ? p->idle_face : p->facing_left;
    return p->frame + (left ? FRAMES_PER_SIDE : 0);
}
