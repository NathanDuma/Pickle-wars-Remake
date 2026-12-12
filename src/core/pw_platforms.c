// pw_platforms.c - moving platforms (see pw_platforms.h).
#include <string.h>
#include "pw_platforms.h"

// What a platform is doing. The numbers are the original's; one move step
// runs per state, so a pause lasts one step (two for vertical platforms).
enum {
    // horizontal
    H_PAUSE_RIGHT = -1,            // just reached the right end
    H_LEFT        = 0,
    H_RIGHT       = 1,
    H_PAUSE_LEFT  = 2,             // just reached the left end
    // vertical
    V_PAUSE_BOTTOM_1 = -2,
    V_PAUSE_BOTTOM_2 = -1,
    V_UP             = 0,
    V_DOWN           = 1,
    V_PAUSE_TOP_2    = 2,
    V_PAUSE_TOP_1    = 3,
};

enum {
    PLATFORM_CELLS = 7,            // 8x8 cells of floor
    BUTTON_OFF     = 0x14,         // the button's object tile when the platform is still
};

// A platform's picture, 4 map cells wide: layer 0 tile and draw mode for each.
// Because it moves in 8-pixel steps and map cells are 16 pixels, it has two
// pictures: lined up with the map cells, or half a cell off.
typedef struct {
    int tile, mode;
} cell_look;

static const cell_look k_aligned_h[4]  = { { 0x14, CELL_OBJECT }, { 0x00, CELL_SHEET }, { 0x01, CELL_SHEET }, { 0x15, CELL_OBJECT } };
static const cell_look k_half_off[4]   = { { 0x1B, CELL_OBJECT }, { 0x00, CELL_SHEET }, { 0x00, CELL_SHEET }, { 0x1D, CELL_OBJECT } };
static const cell_look k_aligned_v_top[4]    = { { 0x28, CELL_OBJECT }, { 0x29, CELL_OBJECT }, { 0x29, CELL_OBJECT }, { 0x2A, CELL_OBJECT } };
static const cell_look k_aligned_v_bottom[4] = { { 0x2B, CELL_OBJECT }, { 0x2C, CELL_OBJECT }, { 0x2C, CELL_OBJECT }, { 0x2D, CELL_OBJECT } };

static bool cell_ok(const pw_level *lv, int c)
{
    return c >= 0 && c < lv->width * lv->height;
}

static void set_grid(pw_level *lv, int col, int row, uint8_t v)
{
    int h = 2 * lv->height;
    if (col >= 0 && col < 2 * lv->width && row >= 0 && row < h) {
        lv->grid[col * h + row] = v;
    }
}

// Sets the floor under a platform at (x, y): cells x+first .. x+6 of row y+1.
static void set_floor(pw_level *lv, int x, int y, int first, uint8_t v)
{
    for (int k = first; k < PLATFORM_CELLS; k++) {
        set_grid(lv, x + k, y + 1, v);
    }
}

// Draws 4 map cells from c on: their layer 0 tile and draw mode (the high
// nibble of layer 2, the foreground mode, is kept).
static void draw_cells(pw_level *lv, int c, const cell_look look[4])
{
    for (int k = 0; k < 4; k++) {
        if (cell_ok(lv, c + k)) {
            lv->layer[0][c + k] = (uint8_t)look[k].tile;
            lv->layer[2][c + k] = (uint8_t)((lv->layer[2][c + k] & 0xF0) + look[k].mode);
        }
    }
}

void pw_platforms_start_level(pw_platforms *pf, const pw_level *lv)
{
    memset(pf, 0, sizeof(*pf));
    pf->num_h = lv->num_hplats;
    for (int i = 0; i < pf->num_h; i++) {
        const pw_level_platform *src = &lv->hplats[i];
        pf->h[i] = (pw_platform){
            .x = src->x, .y = src->y,
            .travel_min = src->x, .travel_max = src->end,
            .button_x = src->button_x, .button_y = src->button_y,
            .active = src->active != 0,
            .state = H_LEFT,
            .row_cell = (src->y * 2 * lv->width) / 4,
        };
    }
    pf->num_v = lv->num_vplats;
    for (int i = 0; i < pf->num_v; i++) {
        const pw_level_platform *src = &lv->vplats[i];
        pf->v[i] = (pw_platform){
            .x = src->x, .y = src->y,
            .travel_min = src->y, .travel_max = src->end,
            .button_x = src->button_x, .button_y = src->button_y,
            .active = src->active != 0,
            .state = V_UP,
        };
    }
}

static bool player_on(const pw_platform *q, const pw_player *p)
{
    return q->y + 1 == p->cell_y && q->x - 2 <= p->cell_x && q->x + 7 > p->cell_x;
}

static void move_horizontal(pw_platform *q, pw_level *lv, pw_player *p)
{
    bool riding = player_on(q, p);
    if (riding) {
        p->squeeze = true;
    }
    // The map cell and the picture are chosen from the position before the move.
    int c = q->row_cell + q->x / 2;
    bool half_off = (q->x - q->travel_min) % 2 != 0;

    set_floor(lv, q->x, q->y, 0, GRID_EMPTY);
    for (int k = -1; k < 5; k++) {                  // old picture: backdrop again
        if (cell_ok(lv, c + k)) {
            lv->layer[2][c + k] = (uint8_t)((lv->layer[2][c + k] & 0xF0) | CELL_BACKDROP);
        }
    }
    switch (q->state) {
    case H_PAUSE_RIGHT:
        q->state = H_LEFT;
        q->x--;
        break;
    case H_LEFT:
        q->x--;
        if (q->x < q->travel_min) {
            q->state = H_PAUSE_LEFT;
            q->x++;
        }
        if (riding) {
            p->cell_x--;
            p->scr_x -= 8;
        }
        break;
    case H_RIGHT:
        q->x++;
        if (q->x > q->travel_max) {
            q->state = H_PAUSE_RIGHT;
            q->x--;
        }
        if (riding) {
            p->cell_x++;
            p->scr_x += 8;
        }
        break;
    case H_PAUSE_LEFT:
        q->state = H_RIGHT;
        q->x++;
        break;
    default:
        q->state = H_LEFT;
        break;
    }
    set_floor(lv, q->x, q->y, 1, GRID_LADDER);
    draw_cells(lv, c, half_off ? k_half_off : k_aligned_h);
}

static void move_vertical(pw_platform *q, pw_level *lv, pw_player *p)
{
    int width = lv->width;
    bool riding = player_on(q, p);
    if (riding) {
        p->busy_anim = true;
    }
    int c = (q->y / 2) * width + q->x / 2;

    set_floor(lv, q->x, q->y, 0, GRID_EMPTY);
    for (int k = 0; k < 4; k++) {                   // old picture (two rows): backdrop again
        if (cell_ok(lv, c + k)) lv->layer[2][c + k] = CELL_BACKDROP;
        if (cell_ok(lv, c + k + width)) lv->layer[2][c + k + width] = CELL_BACKDROP;
    }
    switch (q->state) {
    case V_PAUSE_BOTTOM_1: q->state = V_PAUSE_BOTTOM_2; break;
    case V_PAUSE_BOTTOM_2: q->state = V_UP; break;
    case V_UP:
        q->y--;
        if (q->y < q->travel_min) {
            q->state = V_PAUSE_TOP_1;
            q->y++;
        }
        if (riding) {
            p->cell_y--;
            p->scr_y -= 8;
        }
        break;
    case V_DOWN:                       // the player falls with gravity
        q->y++;
        if (q->y > q->travel_max) {
            q->state = V_PAUSE_BOTTOM_1;
            q->y--;
        }
        break;
    case V_PAUSE_TOP_2: q->state = V_DOWN; break;
    case V_PAUSE_TOP_1: q->state = V_PAUSE_TOP_2; break;
    default: break;
    }
    set_floor(lv, q->x, q->y, 2, GRID_LADDER);
    c = (q->y / 2) * width + q->x / 2;           // the new position, this time
    if ((q->y + 1 - q->travel_min) % 2 != 0) {
        draw_cells(lv, c, k_half_off);
    } else {
        draw_cells(lv, c, k_aligned_v_top);
        draw_cells(lv, c + width, k_aligned_v_bottom);
    }
}

void pw_platforms_move(pw_platforms *pf, pw_level *lv, pw_player *p)
{
    pf->sfx = 0;
    p->squeeze = false;
    if (++pf->frame < 2) {
        return;
    }
    pf->frame = 0;
    p->busy_anim = false;
    for (int i = 0; i < pf->num_h; i++) {
        if (pf->h[i].active) {
            move_horizontal(&pf->h[i], lv, p);
        }
    }
    for (int i = 0; i < pf->num_v; i++) {
        if (pf->v[i].active) {
            move_vertical(&pf->v[i], lv, p);
        }
    }
}

// Takes entry n out of the list of cells redrawn every frame.
// The original also renumbers window aliens whose entries come after n. That
// never happens with the game's levels: every platform starts still, so a
// button's entry is always added after the window aliens' (which are added
// while the level loads), and removing it moves none of theirs. Like the
// original, other platforms' button entries are not renumbered.
static void remove_switch(pw_level *lv, int n)
{
    if (n < 0 || n >= lv->num_switches) {
        return;
    }
    for (int i = n + 1; i < lv->num_switches; i++) {
        lv->switches[i - 1] = lv->switches[i];
    }
    lv->num_switches--;
}

static bool near_button(const pw_platform *q, int col, int row)
{
    return q->button_y == row && col >= q->button_x - 1 && col <= q->button_x + 1;
}

// Starts or stops q if (col, row) is its button. While it moves, the button is
// animated (it is added to the list of cells redrawn every frame).
static bool toggle(pw_platform *q, pw_level *lv, int col, int row, int anim_counter)
{
    if (!near_button(q, col, row)) {
        return false;
    }
    int c = (q->button_y / 2) * lv->width + (q->button_x + 1) / 2;
    if (q->active) {
        remove_switch(lv, q->button_anim);
        if (cell_ok(lv, c)) {
            lv->layer[0][c] = BUTTON_OFF;
        }
    }
    q->active = !q->active;
    if (q->active && lv->num_switches < PW_MAX_SWITCHES) {
        lv->switches[lv->num_switches] = (uint16_t)c;
        if (cell_ok(lv, c)) {
            lv->layer[0][c] = (uint8_t)(anim_counter + BUTTON_OFF);
        }
        q->button_anim = lv->num_switches;
        lv->num_switches++;
    }
    return true;
}

void pw_platforms_start_all(pw_platforms *pf, pw_level *lv)
{
    for (int i = 0; i < pf->num_h; i++) {
        if (!pf->h[i].active) {
            toggle(&pf->h[i], lv, pf->h[i].button_x, pf->h[i].button_y, 0);
        }
    }
    for (int i = 0; i < pf->num_v; i++) {
        if (!pf->v[i].active) {
            toggle(&pf->v[i], lv, pf->v[i].button_x, pf->v[i].button_y, 0);
        }
    }
}

bool pw_platforms_button(pw_platforms *pf, pw_level *lv, int col, int row, int anim_counter)
{
    for (int i = 0; i < pf->num_h; i++) {
        if (toggle(&pf->h[i], lv, col, row, anim_counter)) {
            return true;                 // one button per press: vertical ones are not checked
        }
    }
    for (int i = 0; i < pf->num_v; i++) {
        if (pf->final_buttons && i <= 1 && near_button(&pf->v[i], col, row)) {
            pf->ending = 1 + i;
            return true;
        }
        if (toggle(&pf->v[i], lv, col, row, anim_counter)) {
            return true;
        }
    }
    return false;
}
