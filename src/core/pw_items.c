/*
 * pw_items.c - touch_cells() and its handlers, ported from PW1.EXE.
 *
 * Grid values (8-px collision cells) handled here:
 *   0x10..0x1F  warp (value-0x10), at (x, y-2), needs Enter
 *   0x20..0x2F  keys (odd) and doors (even), colour = (value-0x20)/2,
 *               anywhere in columns x-2..x+4 of row y-2
 *   6           hazard (costs a carrot)
 *   9           red button + Enter: toggles a moving platform (pw_platforms.c)
 *   0x30..0x3F  SaladShooter n = value-0x30 (replacement group 0)
 *   0x60..0xFF  pickup n = value-0x60 (replacement group 3)
 * Image offsets in comments refer to the unpacked PW1.EXE.
 */
#include <string.h>
#include "pw_items.h"
#include "pw_festive.h"

static const pw_s16 k_points[4] = { 100, 200, 300, 1000 };   /* DS:03F0 */
static const pw_s16 k_popup[4]  = { 47, 49, 68, 73 };        /* DS:03C4 */

static int grid_h(const pw_level *lv) { return 2 * lv->maxy; }

static pw_u8 *gcell(pw_level *lv, int col, int row)
{
    static pw_u8 dummy;
    if (col < 0 || col >= 2 * lv->maxx || row < 0 || row >= grid_h(lv)) {
        dummy = 0;
        return &dummy;
    }
    return &lv->grid[col * grid_h(lv) + row];
}

/* map cell (16-px) that contains grid cell (col,row): (row/2)*maxx + col/2 */
static int map_cell(const pw_level *lv, int col, int row)
{
    return (row / 2) * lv->maxx + col / 2;
}

static void sfx(pw_items *it, int id)
{
    if (it->num_sfx < 4) {
        it->sfx[it->num_sfx++] = id;
    }
}

void pw_items_new_game(pw_items *it)
{
    memset(it, 0, sizeof(*it));
    it->health = 5;
    it->ammo = 5;
    it->difficulty = 0;
}

void pw_items_start_level(pw_items *it, const pw_level *lv)
{
    memset(it->keys, 0, sizeof(it->keys));
    it->key_panel = PW_FALSE;
    memset(it->key_msg_shown, 0, sizeof(it->key_msg_shown));
    it->shooters = 0;
    it->shooters_needed = (pw_s16)lv->repl_count[0];
    it->items = 0;
    it->invuln = 0;
    it->popup_timer = 0;
    it->dead = PW_FALSE;
    it->num_msgs = 0;
    it->door_step = -1;
    it->warp_pending = -1;
    it->hud_dirty = PW_TRUE;
    /* load_level(), image 0x2B4B: key icon tiles depend on the tile set */
    if (lv->tile_set == 10) {
        it->key_tile[0] = 0x58; it->key_tile[1] = 0x60; it->key_tile[2] = 0x33; it->key_tile[3] = 0x5F;
    } else {
        it->key_tile[0] = 0x3C; it->key_tile[1] = 0x3D; it->key_tile[2] = 0x3E; it->key_tile[3] = 0x3F;
    }
}

/* f_0DB46: add points and start the score popup at grid (col,row) */
void pw_items_post(pw_items *it, int msg)
{
    if (it->num_msgs < PW_MAX_MSGS) {
        it->msgq[it->num_msgs++] = msg;
    }
}

void pw_items_score_popup(pw_items *it, int col, int row, int kind)
{
    if (kind >= 0) {
        it->score += k_points[kind];
        it->popup_timer = 30;
        it->popup_tile = k_popup[kind];
    }
    it->popup_x = (pw_s16)(col * 8);
    it->popup_y = (pw_s16)(row * 8);
    it->hud_dirty = PW_TRUE;
}

/* f_0DBD6: SaladShooter */
static void take_shooter(pw_items *it, pw_level *lv, const pw_player *p, int col, int row)
{
    int n;
    int c;

    it->shooters++;
    n = *gcell(lv, col, row) - 0x30;
    *gcell(lv, col, row) = 0;
    c = map_cell(lv, col, row);
    if (lv->layer[0][c] == 0xEB || lv->layer[0][c] == 0x27) {
        it->ammo += 3;
        if (it->ammo > 9999) it->ammo = 9999;
    }
    if (n >= 0 && n < lv->repl_count[0]) {
        lv->layer[0][c] = lv->repl_tile[0][n];
        lv->layer[2][c] = lv->repl_mode[0][n];
    }
    sfx(it, PW_SFX_SHOOTER);
    pw_items_score_popup(it, p->cell_x + 1, p->cell_y - 7, 1);
    if (it->shooters >= it->shooters_needed) {
        pw_items_post(it, PW_MSG_ALL_SHOOTERS);
    }
}

/* f_0DD2B: pickup (food, carrots ...) */
static void take_pickup(pw_items *it, pw_level *lv, const pw_player *p, int col, int row)
{
    int n;
    int c;

    n = *gcell(lv, col, row) - 0x60;
    *gcell(lv, col, row) = 0;
    c = map_cell(lv, col, row);
    if (n >= 0 && n < lv->repl_count[3]) {
        lv->layer[2][c] = lv->repl_mode[3][n];
    }
    if (lv->layer[0][c] == 0x3B || lv->layer[0][c] == 0xEF) {     /* carrot */
        it->health++;
        if (it->health > 999) it->health = 999;
    }
    it->items++;
    if (n >= 0 && n < lv->repl_count[3]) {
        lv->layer[0][c] = lv->repl_tile[3][n];
    }
    sfx(it, PW_SFX_PICKUP);
    pw_items_score_popup(it, p->cell_x + 1, p->cell_y - 7, 0);
}

/* f_0DE34: key (odd) or door (even) */
static void key_or_door(pw_items *it, pw_level *lv, const pw_player *p, int col, int row)
{
    int n;
    int colour;
    int r;

    n = *gcell(lv, col, row) - 0x20;
    colour = n / 2;
    if (colour < 0 || colour > 3) {
        return;
    }
    if (n % 2) {
        /* key: the first one puts the key box over the HUD title (0xDE89) */
        it->key_panel = PW_TRUE;
        it->keys[colour]++;
        *gcell(lv, col, row) = 0;
        lv->layer[2][map_cell(lv, col, row)] = 1;          /* key graphic gone: backdrop */
        sfx(it, PW_SFX_KEY);
        pw_items_score_popup(it, p->cell_x + 1, p->cell_y - 7, 1);
        return;
    }
    /* door */
    if (it->keys[colour] == 0) {
        if (!it->key_msg_shown[colour]) {
            pw_items_post(it, PW_MSG_NEED_KEY);
            it->key_msg_shown[colour] = 1;
        }
        return;
    }
    it->keys[colour]--;
    it->hud_dirty = PW_TRUE;
    /* open it: clear the collision cells of columns col, col+1, rows row-9..row+1 */
    for (r = row - 9; r <= row + 1; r++) {
        *gcell(lv, col, r) = 0;
        *gcell(lv, col + 1, r) = 0;
    }
    sfx(it, PW_SFX_DOOR);
    /* image 0xDFEF..0xE0EB: the door graphic is a foreground overlay (layer-2 high
     * nibble) stripped row by row while tile 0x5D slides down: 5 steps with
     * delay(20) (timer ticks) and a redraw between them. Step 0 runs now; the
     * game loop runs the rest through pw_items_door_step(). */
    it->door_si = (row / 2 - 5) * lv->maxx + col / 2;
    it->door_step = 0;
    pw_items_door_step(it, lv);
}

pw_bool pw_items_door_step(pw_items *it, pw_level *lv)
{
    pw_u8 *m;
    int k;
    int si;
    int cells;

    k = it->door_step;
    if (k < 0) {
        return PW_FALSE;
    }
    si = it->door_si;
    cells = lv->maxx * lv->maxy;
    if (si < 0 || si + lv->maxx >= cells) {
        it->door_step = -1;
        return PW_FALSE;
    }
    m = &lv->layer[2][si];
    *m &= 0x0F;
    if (*m == 0 || lv->layer[0][si] > 0xEF) *m = 1;
    si += lv->maxx;
    m = &lv->layer[2][si];
    *m &= 0x0F;
    if (k == 4) {
        if (*m == 0 || lv->layer[0][si] > 0xEF) *m = 1;
    } else {
        if (*m == 0 || lv->layer[0][si] > 0xEF) *m = 0x31;
        else *m |= 0x30;
        lv->layer[1][si] = 0x5D;
    }
    it->door_si = si;
    if (k < 4) {
        it->door_step = k + 1;
        return PW_TRUE;
    }
    /* 0xE0C7: the cell below the last one */
    m = &lv->layer[2][si];
    *m &= 0x0F;
    if (lv->layer[0][si] > 0xF0 || *m == 0) *m = 1;
    it->door_step = -1;
    return PW_FALSE;
}

/* f_01E91: warp n */
static void warp(pw_items *it, pw_level *lv, int n)
{
    const pw_u16 *w;

    if (n < 0 || n >= lv->num_warps) {
        return;
    }
    w = lv->warps[n];                         /* x1, y1, x2, y2 */
    if (w[0] - 1 == w[2] && w[1] == w[3]) {
        return;
    }
    /* sound 13, then the palette flash (image 0x1EEE, run by the game loop),
     * then the move (pw_items_finish_warp) */
    sfx(it, PW_SFX_DOOR);
    it->warp_pending = n;
    it->warp_ticks = 0;
}

void pw_items_finish_warp(pw_items *it, pw_level *lv, pw_player *p)
{
    const pw_u16 *w;
    int max;
    int n;

    n = it->warp_pending;
    it->warp_pending = -1;
    if (n < 0 || n >= lv->num_warps) {
        return;
    }
    w = lv->warps[n];
    if (w[0] >= p->cell_x - 2 && w[0] <= p->cell_x + 2 && w[1] == p->cell_y - 2) {
        p->cell_x = (pw_s16)(w[2] - 2);
        p->cell_y = (pw_s16)w[3];
    } else {
        p->cell_x = (pw_s16)(w[0] + 2);
        p->cell_y = (pw_s16)w[1];
    }
    p->cam_x = (pw_s16)(p->cell_x - 18);
    if (p->cam_x < 0) p->cam_x = 0;
    max = 2 * lv->maxx - 38;
    if (p->cam_x > max) p->cam_x = (pw_s16)max;
    p->cam_y = (pw_s16)(p->cell_y - 10);
    if (p->cam_y < 0) p->cam_y = 0;
    max = 2 * lv->maxy - 18;
    if (p->cam_y > max) p->cam_y = (pw_s16)max;
    p->scr_x = (pw_s16)((p->cell_x - p->cam_x + 1) * 8 + 12);
    p->scr_y = (pw_s16)((p->cell_y - p->cam_y) * 8 + 19);
}

void pw_items_touch(pw_items *it, pw_level *lv, pw_player *p, pw_bool *enter,
                    pw_platforms *pf, int anim_ctr)
{
    int row;
    int col;
    int v;
    int r;
    int c0;
    int r0;
    int c;
    int rise;

    it->num_sfx = 0;

    /* image 0xAFC3: warp at (x, y-2) */
    row = p->cell_y - 2;
    v = *gcell(lv, p->cell_x, row);
    if (v >= 0x10 && v <= 0x1F && *enter) {
        warp(it, lv, v - 0x10);
        *enter = PW_FALSE;
        return;
    }

    /* image 0xB02C: keys/doors in columns x-2 .. x+4 of row y-2 */
    for (col = (p->cell_x - 2 > 0) ? p->cell_x - 2 : 0;
         col < p->cell_x + 5 && col < 2 * lv->maxx - 1; col++) {
        v = *gcell(lv, col, row);
        if (v >= 0x20 && v < 0x2F) {
            key_or_door(it, lv, p, col, row);
            return;
        }
    }

    /* image 0xB090: everything in rows y-6 .. y-1, columns x .. x+3 */
    r0 = (p->cell_y - 6 > 0) ? p->cell_y - 6 : 0;
    for (r = r0; r < p->cell_y && r < grid_h(lv) - 1; r++) {
        c0 = (p->cell_x > 0) ? p->cell_x : 0;
        for (col = c0; col <= p->cell_x + 3 && col < 2 * lv->maxx - 1; col++) {
            v = *gcell(lv, col, r);
            if (v <= 9) {
                if (v == 6 && it->invuln == 0) {
                    /* image 0xB0FB: hazard */
                    sfx(it, PW_SFX_HURT);
                    if (it->difficulty == 2) {
                        it->dead = PW_TRUE;
                    } else {
                        it->health--;
                        if (it->health <= 0) {
                            it->health = 0;
                            it->dead = PW_TRUE;
                        }
                        it->hud_dirty = PW_TRUE;
                    }
                    it->invuln = (it->difficulty != 0) ? 10 : 20;
                }
                if (v == 9 && *enter) {
                    /* image 0xB14E: red button: Enter is consumed even if no platform matches */
                    *enter = PW_FALSE;
                    if (pw_platforms_button(pf, lv, col, r, anim_ctr)) {
                        sfx(it, PW_SFX_SHOOTER);        /* sound 9 */
                    }
                }
                continue;
            }
            switch (v >> 4) {
            case 2:
                key_or_door(it, lv, p, col, r);
                break;
            case 3:
                take_shooter(it, lv, p, col, r);
                break;
            case 0: case 1: case 4: case 5:
                break;
            default:
                take_pickup(it, lv, p, col, r);
                break;
            }
        }
    }

    /* Festive art taller than its cell (pw_festive_rise): the part above
     * the cell counts too, so a pickup just below the player's feet is
     * taken when its picture reaches the player. */
    for (r = (p->cell_y > 0) ? p->cell_y : 0; r < p->cell_y + 4 && r < grid_h(lv) - 1; r++) {
        c0 = (p->cell_x > 0) ? p->cell_x : 0;
        for (col = c0; col <= p->cell_x + 3 && col < 2 * lv->maxx - 1; col++) {
            v = *gcell(lv, col, r);
            if (v < 0x60) continue;
            c = map_cell(lv, col, r);
            if ((lv->layer[2][c] & 0x0F) != 3) continue;    /* drawn from the sheet: 16 tall */
            rise = pw_festive_rise(lv->layer[0][c]);
            if (rise > 0 && (r & ~1) - (rise + 7) / 8 < p->cell_y) {
                take_pickup(it, lv, p, col, r);
            }
        }
    }
}
