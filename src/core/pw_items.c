// pw_items.c - what the player touches (see pw_items.h).
#include <string.h>
#include "pw_items.h"
#include "pw_festive.h"
#include "pw_tiles.h"

static const int k_points[4] = { 100, 200, 300, 1000 };
static const int k_points_tile[4] = { 47, 49, 68, 73 };   // object tile showing the points

enum {
    MAX_HEALTH = 999,
    MAX_AMMO = 9999,
    SHOOTER_AMMO = 3,              // vegetables that come with a SaladShooter
    POPUP_FRAMES = 30,
};

// The key icons in the status bar, by tile set.
static const int k_key_tiles_set10[KEY_COLOURS] = { 0x58, 0x60, 0x33, 0x5F };
static const int k_key_tiles_other[KEY_COLOURS] = { 0x3C, 0x3D, 0x3E, 0x3F };

static int grid_h(const pw_level *lv)
{
    return 2 * lv->height;
}

// The grid cell at (col, row); outside the level, a scratch cell holding 0.
static uint8_t *grid_cell(pw_level *lv, int col, int row)
{
    static uint8_t outside;
    if (col < 0 || col >= 2 * lv->width || row < 0 || row >= grid_h(lv)) {
        outside = 0;
        return &outside;
    }
    return &lv->grid[col * grid_h(lv) + row];
}

// The 16x16 map cell holding grid cell (col, row).
static int map_cell(const pw_level *lv, int col, int row)
{
    return (row / 2) * lv->width + col / 2;
}

static void play(pw_items *it, int sfx)
{
    if (it->num_sfx < 4) {
        it->sfx[it->num_sfx++] = sfx;
    }
}

static int clamp_max(int v, int max)
{
    return v > max ? max : v;
}

void pw_items_new_game(pw_items *it)
{
    memset(it, 0, sizeof(*it));
    it->health = 5;
    it->ammo = 5;
}

void pw_items_start_level(pw_items *it, const pw_level *lv)
{
    memset(it->keys, 0, sizeof(it->keys));
    memset(it->key_msg_shown, 0, sizeof(it->key_msg_shown));
    it->key_panel = false;
    it->shooters = 0;
    it->shooters_needed = lv->repl_count[0];
    it->pickups = 0;
    it->invuln = 0;
    it->popup_timer = 0;
    it->dead = false;
    it->num_msgs = 0;
    it->door_step = -1;
    it->warp_pending = -1;
    it->hud_dirty = true;
    memcpy(it->key_tile, lv->tile_set == 10 ? k_key_tiles_set10 : k_key_tiles_other, sizeof(it->key_tile));
}

void pw_items_post(pw_items *it, int msg)
{
    if (it->num_msgs < PW_MAX_MSGS) {
        it->msgs[it->num_msgs++] = msg;
    }
}

void pw_items_score_popup(pw_items *it, int col, int row, int kind)
{
    if (kind >= 0) {
        it->score += k_points[kind];
        it->popup_timer = POPUP_FRAMES;
        it->popup_tile = k_points_tile[kind];
    }
    it->popup_x = col * 8;
    it->popup_y = row * 8;
    it->hud_dirty = true;
}

// Where the floating score starts: above the player's head.
static void popup_over_player(pw_items *it, const pw_player *p, int kind)
{
    pw_items_score_popup(it, p->cell_x + 1, p->cell_y - 7, kind);
}

// Replaces map cell c with entry n of replacement group g, if there is one.
static void replace_cell(pw_level *lv, int c, int g, int n)
{
    if (n >= 0 && n < lv->repl_count[g]) {
        lv->layer[0][c] = lv->repl_tile[g][n];
        lv->layer[2][c] = lv->repl_mode[g][n];
    }
}

static void take_shooter(pw_items *it, pw_level *lv, const pw_player *p, int col, int row)
{
    uint8_t *g = grid_cell(lv, col, row);
    int n = *g - GRID_SHOOTER;
    int c = map_cell(lv, col, row);

    it->shooters++;
    *g = GRID_EMPTY;
    if (lv->layer[0][c] == SHEET_SHOOTER || lv->layer[0][c] == TILE_SHOOTER) {
        it->ammo = clamp_max(it->ammo + SHOOTER_AMMO, MAX_AMMO);
    }
    replace_cell(lv, c, 0, n);
    play(it, PW_SFX_SHOOTER);
    popup_over_player(it, p, 1);
    if (it->shooters >= it->shooters_needed) {
        pw_items_post(it, PW_MSG_ALL_SHOOTERS);
    }
}

static void take_pickup(pw_items *it, pw_level *lv, const pw_player *p, int col, int row)
{
    uint8_t *g = grid_cell(lv, col, row);
    int n = *g - GRID_PICKUP;
    int c = map_cell(lv, col, row);

    *g = GRID_EMPTY;
    // The carrot is recognised by its picture, so set the draw mode first and
    // look at the tile before it is replaced.
    if (n >= 0 && n < lv->repl_count[3]) {
        lv->layer[2][c] = lv->repl_mode[3][n];
    }
    if (lv->layer[0][c] == TILE_CARROT || lv->layer[0][c] == SHEET_CARROT) {
        it->health = clamp_max(it->health + 1, MAX_HEALTH);
    }
    it->pickups++;
    if (n >= 0 && n < lv->repl_count[3]) {
        lv->layer[0][c] = lv->repl_tile[3][n];
    }
    play(it, PW_SFX_PICKUP);
    popup_over_player(it, p, 0);
}

// A key (odd values) or a door (even values) at (col, row).
static void key_or_door(pw_items *it, pw_level *lv, const pw_player *p, int col, int row)
{
    int n = *grid_cell(lv, col, row) - GRID_KEY_DOOR;
    int colour = n / 2;

    if (colour < 0 || colour >= KEY_COLOURS) {
        return;
    }
    if (n % 2 != 0) {
        it->key_panel = true;            // the first key puts the key box on the status bar
        it->keys[colour]++;
        *grid_cell(lv, col, row) = GRID_EMPTY;
        lv->layer[2][map_cell(lv, col, row)] = CELL_BACKDROP;
        play(it, PW_SFX_KEY);
        popup_over_player(it, p, 1);
        return;
    }
    if (it->keys[colour] == 0) {
        if (!it->key_msg_shown[colour]) {
            pw_items_post(it, PW_MSG_NEED_KEY);
            it->key_msg_shown[colour] = true;
        }
        return;
    }
    it->keys[colour]--;
    it->hud_dirty = true;
    for (int r = row - 9; r <= row + 1; r++) {       // the door is two cells wide, 11 tall
        *grid_cell(lv, col, r) = GRID_EMPTY;
        *grid_cell(lv, col + 1, r) = GRID_EMPTY;
    }
    play(it, PW_SFX_DOOR);
    // The door picture is drawn in front (layer 1 with the foreground mode in
    // layer 2's high nibble). It is taken away a row at a time while the
    // sliding piece moves down. The first step happens now; the game loop runs
    // the others.
    it->door_cell = (row / 2 - 5) * lv->width + col / 2;
    it->door_step = 0;
    pw_items_door_step(it, lv);
}

// Removes the foreground from a cell; if that leaves nothing to draw (or a
// sheet cell past the pickups), the backdrop shows through.
static void clear_foreground(pw_level *lv, int c, int last_tile)
{
    uint8_t *mode = &lv->layer[2][c];
    *mode &= 0x0F;
    if (*mode == CELL_EMPTY || lv->layer[0][c] > last_tile) {
        *mode = CELL_BACKDROP;
    }
}

bool pw_items_door_step(pw_items *it, pw_level *lv)
{
    int step = it->door_step;
    if (step < 0) {
        return false;
    }
    int c = it->door_cell;
    if (c < 0 || c + lv->width >= lv->width * lv->height) {
        it->door_step = -1;
        return false;
    }
    clear_foreground(lv, c, 0xEF);
    c += lv->width;
    if (step == 4) {
        clear_foreground(lv, c, 0xEF);
    } else {
        // the sliding piece, in front
        uint8_t *mode = &lv->layer[2][c];
        *mode &= 0x0F;
        if (*mode == CELL_EMPTY || lv->layer[0][c] > 0xEF) {
            *mode = 0x30 | CELL_BACKDROP;
        } else {
            *mode |= 0x30;
        }
        lv->layer[1][c] = TILE_DOOR_SLIDE;
    }
    it->door_cell = c;
    if (step < 4) {
        it->door_step = step + 1;
        return true;
    }
    clear_foreground(lv, c, 0xF0);       // the last cell (the original checks > 0xF0 here)
    it->door_step = -1;
    return false;
}

static void start_warp(pw_items *it, pw_level *lv, int n)
{
    if (n < 0 || n >= lv->num_warps) {
        return;
    }
    const pw_level_warp *w = &lv->warps[n];
    if (w->x1 - 1 == w->x2 && w->y1 == w->y2) {
        return;                          // both ends at the same place
    }
    play(it, PW_SFX_DOOR);               // then the flash, run by the game loop
    it->warp_pending = n;
    it->warp_ticks = 0;
}

void pw_items_finish_warp(pw_items *it, pw_level *lv, pw_player *p)
{
    int n = it->warp_pending;
    it->warp_pending = -1;
    if (n < 0 || n >= lv->num_warps) {
        return;
    }
    const pw_level_warp *w = &lv->warps[n];
    // Out at the other end from the one the player stands at.
    if (w->x1 >= p->cell_x - 2 && w->x1 <= p->cell_x + 2 && w->y1 == p->cell_y - 2) {
        p->cell_x = (int16_t)(w->x2 - 2);
        p->cell_y = (int16_t)w->y2;
    } else {
        p->cell_x = (int16_t)(w->x1 + 2);
        p->cell_y = (int16_t)w->y1;
    }
    // Centre the view on the player, inside the level (38 x 18 cells are visible).
    // The upper limit is applied last, as in the original.
    int cam_x = p->cell_x - 18;
    cam_x = cam_x < 0 ? 0 : cam_x;
    cam_x = cam_x > 2 * lv->width - 38 ? 2 * lv->width - 38 : cam_x;
    int cam_y = p->cell_y - 10;
    cam_y = cam_y < 0 ? 0 : cam_y;
    cam_y = cam_y > 2 * lv->height - 18 ? 2 * lv->height - 18 : cam_y;
    p->cam_x = (int16_t)cam_x;
    p->cam_y = (int16_t)cam_y;
    p->scr_x = (int16_t)((p->cell_x - p->cam_x + 1) * 8 + 12);
    p->scr_y = (int16_t)((p->cell_y - p->cam_y) * 8 + 19);
}

static void hurt(pw_items *it)
{
    play(it, PW_SFX_HURT);
    if (it->difficulty == 2) {
        it->dead = true;
    } else {
        it->health--;
        if (it->health <= 0) {
            it->health = 0;
            it->dead = true;
        }
        it->hud_dirty = true;
    }
    it->invuln = it->difficulty != 0 ? 10 : 20;
}

// A festive picture taller than its cell (pw_festive_rise) also counts where
// it reaches above the cell: a pickup just below the player's feet is taken
// when its picture reaches the player.
static void touch_tall_pickups(pw_items *it, pw_level *lv, pw_player *p)
{
    for (int r = p->cell_y > 0 ? p->cell_y : 0; r < p->cell_y + 4 && r < grid_h(lv) - 1; r++) {
        for (int col = p->cell_x > 0 ? p->cell_x : 0; col <= p->cell_x + 3 && col < 2 * lv->width - 1; col++) {
            if (*grid_cell(lv, col, r) < GRID_PICKUP) {
                continue;
            }
            int c = map_cell(lv, col, r);
            if ((lv->layer[2][c] & 0x0F) != CELL_OBJECT) {
                continue;                // drawn from the sheet: 16 tall
            }
            int rise = pw_festive_rise(lv->layer[0][c]);
            if (rise > 0 && (r & ~1) - (rise + 7) / 8 < p->cell_y) {
                take_pickup(it, lv, p, col, r);
            }
        }
    }
}

void pw_items_touch(pw_items *it, pw_level *lv, pw_player *p, bool *enter,
                    pw_platforms *pf, int anim_counter)
{
    it->num_sfx = 0;

    // A warp: the cell above the head, with Enter.
    int head_row = p->cell_y - 2;
    int v = *grid_cell(lv, p->cell_x, head_row);
    if (v >= GRID_WARP && v < GRID_KEY_DOOR && *enter) {
        start_warp(it, lv, v - GRID_WARP);
        *enter = false;
        return;
    }

    // Keys and doors: columns x-2 .. x+4 of the row above the head.
    for (int col = p->cell_x - 2 > 0 ? p->cell_x - 2 : 0;
         col < p->cell_x + 5 && col < 2 * lv->width - 1; col++) {
        v = *grid_cell(lv, col, head_row);
        if (v >= GRID_KEY_DOOR && v < GRID_KEY_DOOR + 0x0F) {
            key_or_door(it, lv, p, col, head_row);
            return;
        }
    }

    // The body: rows y-6 .. y-1, columns x .. x+3.
    for (int r = p->cell_y - 6 > 0 ? p->cell_y - 6 : 0; r < p->cell_y && r < grid_h(lv) - 1; r++) {
        for (int col = p->cell_x > 0 ? p->cell_x : 0; col <= p->cell_x + 3 && col < 2 * lv->width - 1; col++) {
            v = *grid_cell(lv, col, r);
            if (v <= GRID_LAST_PLAIN) {
                if (v == GRID_HAZARD && it->invuln == 0) {
                    hurt(it);
                }
                if (v == GRID_BUTTON && *enter) {
                    *enter = false;      // used up even if no platform has a button here
                    if (pw_platforms_button(pf, lv, col, r, anim_counter)) {
                        play(it, PW_SFX_SHOOTER);
                    }
                }
                continue;
            }
            if (v >= GRID_KEY_DOOR && v < GRID_SHOOTER) {
                key_or_door(it, lv, p, col, r);
            } else if (v >= GRID_SHOOTER && v < 0x40) {
                take_shooter(it, lv, p, col, r);
            } else if (v >= GRID_PICKUP) {
                take_pickup(it, lv, p, col, r);
            }
            // 0x10..0x1F (warps) and 0x40..0x5F: nothing here
        }
    }
    touch_tall_pickups(it, lv, p);
}
