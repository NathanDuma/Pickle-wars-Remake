// pw_monsters.c - monsters, thrown vegetables, drips and spheres (see pw_monsters.h).
#include <string.h>
#include "pw_monsters.h"
#include "pw_tiles.h"

// Size in 8x8 cells, per type.
static const int k_width[MOB_TYPES]  = { 4, 4, 2, 4, 8, 4, 6, 6, 6 };
static const int k_height[MOB_TYPES] = { 2, 3, 2, 4, 4, 3, 2, 6, 6 };

// First sprite (of PW1.12 / PW.12) for each type (0..6) and animation step.
static const int k_frames[7][24] = {
    {  0,  2,  4,  6,  0,  2,  4,  6,  0,  2,  4,  6,  0,  2,  4,  6,  0,  2,  4,  6,  0,  2,  4,  6 },
    { 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 29, 29, 31, 31 },
    { 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34, 33, 34 },
    {  8,  8,  8, 12, 12, 12,  8,  8,  8, 16, 16, 16,  8,  8,  8, 12, 12, 12,  8,  8,  8, 16, 16, 16 },
    { 35, 43, 51, 59, 35, 43, 51, 59, 35, 43, 51, 59, 35, 43, 51, 59, 35, 43, 51, 59, 35, 43, 51, 59 },
    { 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25, 23, 25 },
    { 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20 },
};

// Window alien picture (0..2) for each step of its timer (both types).
static const int k_window_frame[24] = { 0,0,0,0,1,1,2,2,1,1,2,2,1,1,2,2,1,1,2,0,0,0,0,0 };

// Window alien map tiles: 3 pictures of 3x3 tiles, per BACK sheet.
static const uint8_t k_win7_a[27] = { 184,5,184,24,25,26,184,45,184, 7,8,184,27,28,29,184,48,49, 184,11,12,30,31,32,50,51,184 };
static const uint8_t k_win8_a[27] = { 184,184,184,184,63,64,120,83,84, 65,66,67,85,86,87,105,106,107, 68,69,70,88,89,90,108,109,110 };
static const uint8_t k_win7_b[27] = { 143,5,143,24,25,26,143,45,143, 7,8,143,27,28,29,143,48,49, 143,11,12,30,31,32,50,51,143 };
static const uint8_t k_win8_b[27] = { 143,143,143,143,63,64,180,83,84, 65,66,67,85,86,87,105,106,107, 68,69,70,88,89,90,108,109,110 };
static const uint8_t k_win7_c[27] = { 140,5,140,24,25,26,140,45,140, 7,8,140,27,28,29,140,48,49, 140,11,12,30,31,32,50,51,140 };
static const uint8_t k_win8_c[27] = { 140,140,140,140,63,64,120,83,84, 65,66,67,85,86,87,105,106,107, 68,69,70,88,89,90,108,109,110 };

enum {
    SFX_HIT   = 1,
    SFX_THROW = 5,
    SFX_MAIL  = 9,
    SFX_BREAK = 14,
    SFX_OUCH  = 18,
};

enum {
    VIEW_W = 36,                   // cells of the level in view (for shots and the burst)
    VIEW_H = 16,
    MAX_SPAWNS = 6,
    WINDOW_ALIEN_TILE = 0xD7,      // map tile of a waiting window alien (+ animation frame)
    WINDOW_ALIEN_2_TILE = 0x68,
    TILE_BURST_1 = 16,             // object tiles 16..19: the burst
};

// The random number generator of Turbo C 2.0, which the original used.
static int random_number(pw_monsters *mo)
{
    mo->seed = mo->seed * 0x015A4E35u + 1u;
    return (int)((mo->seed >> 16) & 0x7FFF);
}

static int grid(const pw_level *lv, int col, int row)
{
    int h = 2 * lv->height;
    if (col < 0 || col >= 2 * lv->width) return GRID_WALL;
    if (row < 0 || row >= h) return GRID_EMPTY;
    return lv->grid[col * h + row];
}

static void set_grid(pw_level *lv, int col, int row, uint8_t v)
{
    int h = 2 * lv->height;
    if (col >= 0 && col < 2 * lv->width && row >= 0 && row < h) {
        lv->grid[col * h + row] = v;
    }
}

static void set_tile(pw_level *lv, int cell, int tile)
{
    if (cell >= 0 && cell < lv->width * lv->height) {
        lv->layer[0][cell] = (uint8_t)tile;
    }
}

static void play(pw_items *it, int sfx)
{
    if (it->num_sfx < 4) {
        it->sfx[it->num_sfx++] = sfx;
    }
}

static void start_burst(pw_monsters *mo, int x, int y)
{
    mo->effect = 1;
    mo->effect_x = x;
    mo->effect_y = y;
}

void pw_monsters_anim_remove(pw_monsters *mo, pw_level *lv, int n, int limit)
{
    if (n < 0 || n >= lv->num_switches) {
        return;
    }
    for (int i = n + 1; i < lv->num_switches; i++) {
        lv->switches[i - 1] = lv->switches[i];
    }
    lv->num_switches--;
    for (int i = 0; i < mo->count; i++) {
        if (mo->m[i].type == MOB_WINDOW_ALIEN && mo->m[i].aux > limit) {
            mo->m[i].aux--;
        }
    }
}

void pw_monsters_start_level(pw_monsters *mo, const pw_level *lv, int difficulty, uint32_t seed)
{
    memset(mo, 0, sizeof(*mo));
    mo->seed = seed;

    for (int i = 0; i < lv->num_monsters && mo->count < PW_MAX_MOBS; i++) {
        pw_mob *m = &mo->m[mo->count++];
        m->x = lv->monsters[i].x;
        m->y = lv->monsters[i].y;
        m->type = lv->monsters[i].type;
        if (m->type < MOB_FAINTED_ALIEN) m->y += 2;
        if (m->type >= MOB_TYPES) m->type = MOB_ALIEN;
        m->aux = lv->monster_anim[i] >= 0 ? lv->monster_anim[i] : 0;
    }
    mo->num_trucks = lv->num_trucks;
    for (int i = 0; i < lv->num_trucks && mo->count < PW_MAX_MOBS; i++) {
        mo->truck_min[i] = lv->trucks[i].x_min;
        mo->truck_max[i] = lv->trucks[i].x_max;
        mo->truck_dir[i] = 0;
        mo->m[mo->count++] = (pw_mob){ .type = MOB_TRUCK, .x = lv->trucks[i].x_min,
                                       .y = lv->trucks[i].y + 2, .aux = i };
    }
    for (int i = 0; i < mo->count; i++) {
        pw_mob *m = &mo->m[i];
        if (m->type == MOB_MAIL_MACHINE) mo->spawners_left++;
        m->timer = 0;
        m->state = MOB_NORMAL;
        m->fall = -1;
        if (m->type == MOB_PICKLE) m->aux = 0;
    }
    mo->num_drips = lv->num_drips;
    for (int i = 0; i < lv->num_drips; i++) {
        mo->drip_x[i] = lv->drips[i].x;
        mo->drip_top[i] = lv->drips[i].top;
        mo->drip_bottom[i] = lv->drips[i].bottom;
        mo->drip_y[i] = mo->drip_top[i];
    }
    mo->num_breaks = lv->num_breaks;
    for (int i = 0; i < lv->num_breaks; i++) {
        mo->breaks[i] = lv->breaks[i];
    }
    switch (difficulty) {
    case 1:  mo->speed_rand = 16; mo->speed_period = 4; break;
    case 2:  mo->speed_rand = 8;  mo->speed_period = 2; break;
    default: mo->speed_rand = 24; mo->speed_period = 8; break;
    }
    if (lv->back_set == 2 || lv->back_set == 5) {
        mo->win_hit = 0x8D; mo->win_empty = 0xB8; mo->win_low = 0x78;
        memcpy(mo->win7, k_win7_a, 27); memcpy(mo->win8, k_win8_a, 27);
    } else if (lv->back_set == 3) {
        mo->win_empty = 0x8F; mo->win_hit = 0x2B; mo->win_low = 0xB4;
        memcpy(mo->win7, k_win7_b, 27); memcpy(mo->win8, k_win8_b, 27);
    } else {
        mo->win_empty = 0x8C; mo->win_hit = 0x2B; mo->win_low = 0x78;
        memcpy(mo->win7, k_win7_c, 27); memcpy(mo->win8, k_win8_c, 27);
    }
}

// Removes monster i; the later ones move down a slot (the per-slot arrays do not).
static void remove_mob(pw_monsters *mo, int i)
{
    for (int k = i + 1; k < mo->count; k++) {
        mo->m[k - 1] = mo->m[k];
    }
    mo->count--;
}

static bool is_window_alien(int type)
{
    return type == MOB_WINDOW_ALIEN || type == MOB_WINDOW_ALIEN_2;
}

// The top-left map cell of a window alien's 3x3 block.
static int window_cell(const pw_level *lv, const pw_mob *m)
{
    int rows_up = m->type == MOB_WINDOW_ALIEN_2 ? 2 : 1;
    return (m->y / 2 - rows_up) * lv->width + m->x / 2 - 1;
}

// Fills a window's 3x3 block: one tile for each row.
static void fill_window(pw_level *lv, int cell, int top, int middle, int bottom)
{
    for (int c = 0; c < 3; c++) {
        set_tile(lv, cell + c, top);
        set_tile(lv, cell + lv->width + c, middle);
        set_tile(lv, cell + 2 * lv->width + c, bottom);
    }
}

// ---- thrown vegetables ------------------------------------------------------

static void break_sphere(pw_monsters *mo, pw_level *lv, pw_items *it, int b)
{
    int width = lv->width;
    if (mo->breaks[b] < width * lv->height) {
        lv->layer[2][mo->breaks[b]] &= 0x0F;           // the sphere picture goes
    }
    int row = (mo->breaks[b] / width) * 2;
    int col = (mo->breaks[b] * 2) % (2 * width);
    set_grid(lv, col, row, GRID_EMPTY);
    set_grid(lv, col, row + 1, GRID_EMPTY);
    set_grid(lv, col + 1, row, GRID_EMPTY);
    set_grid(lv, col + 1, row + 1, GRID_EMPTY);
    play(it, SFX_BREAK);
    mo->breaks[b] = -1;
    mo->broke_sphere = true;
    start_burst(mo, col - 1, row);
}

// Does vegetable s hit a sphere (in its map cell or the ones above and below)?
static bool shot_hits_sphere(pw_monsters *mo, pw_level *lv, pw_items *it, int s)
{
    int width = lv->width;
    int c = (mo->shot_y[s] / 2) * width + mo->shot_x[s] / 2 + width;
    for (int b = 0; b < mo->num_breaks; b++) {
        int at = mo->breaks[b];
        if (at >= 0 && (at == c - width || at == c || at == c + width)) {
            mo->shot_state[s] = 0;
            break_sphere(mo, lv, it, b);
            return true;
        }
    }
    return false;
}

static void move_shots(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it)
{
    for (int s = 0; s < PW_MAX_SHOTS; s++) {
        if (mo->shot_state[s] == 0 || shot_hits_sphere(mo, lv, it, s)) {
            continue;
        }
        if (mo->shot_x[s] < p->cam_x || mo->shot_x[s] >= p->cam_x + VIEW_W ||
            mo->shot_y[s] < p->cam_y || mo->shot_y[s] >= p->cam_y + VIEW_H) {
            mo->shot_state[s] = 0;                     // out of view
            continue;
        }
        bool right = mo->shot_state[s] == 1;
        int ahead = right ? mo->shot_x[s] + 1 : mo->shot_x[s];
        if (grid(lv, ahead, mo->shot_y[s]) == GRID_WALL) {
            mo->shot_state[s] = 0;
            start_burst(mo, mo->shot_x[s], mo->shot_y[s]);
        }
        if (right) {
            mo->shot_x[s]++;
            if (mo->shot_x[s] >= 2 * lv->width) mo->shot_x[s]--;
        } else {
            mo->shot_x[s]--;                           // never stopped at 0: the byte wraps
        }
    }
}

// ---- a vegetable hits monster i --------------------------------------------

static void popup_at(pw_items *it, const pw_mob *m, int kind)
{
    pw_items_score_popup(it, m->x, m->y - 6, kind);
}

static void hit_mob(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it, int i)
{
    pw_mob *m = &mo->m[i];
    bool penalty = false;

    play(it, SFX_HIT);
    m->state = MOB_HIT;
    switch (m->type) {
    case MOB_ALIEN:                    // faints and drops
        m->type = MOB_FAINTED_ALIEN;
        m->y--;
        m->timer = 0;
        m->fall = -1;
        popup_at(it, m, 2);
        break;
    case MOB_PICKLE:                   // faints for a while
        m->type = MOB_FAINTED_PICKLE;
        m->y--;
        m->timer = 0;
        m->aux = it->difficulty == 0 ? 600 : it->difficulty == 1 ? 100 : 50;
        m->fall = -1;
        popup_at(it, m, 2);
        break;
    case MOB_WINDOW_ALIEN:
        fill_window(lv, window_cell(lv, m), mo->win_empty, mo->win_empty, mo->win_empty);
        set_tile(lv, window_cell(lv, m) + lv->width + 1, mo->win_hit);
        m->timer = 0;
        popup_at(it, m, 2);
        break;
    case MOB_WINDOW_ALIEN_2:
        fill_window(lv, window_cell(lv, m), mo->win_empty, mo->win_empty, mo->win_low);
        popup_at(it, m, 2);
        m->timer = 0;
        break;
    case MOB_MAIL_MACHINE:
        mo->spawners_left--;
        if (mo->spawners_left == 0) {
            pw_items_post(it, PW_MSG_ALL_SPAWNERS);
            it->score += 5000;
        } else {
            pw_items_post(it, PW_MSG_OOPS_MACHINE);
            penalty = true;
        }
        break;
    case MOB_MAIL:
        pw_items_post(it, PW_MSG_OOPS_MAIL);
        penalty = true;
        break;
    case MOB_TRUCK:
        popup_at(it, m, 2);
        start_burst(mo, m->x + 2, m->y - 3);
        return;
    default:
        return;
    }
    if (m->type == MOB_MAIL_MACHINE || m->type == MOB_MAIL) {
        if (penalty) {
            play(it, SFX_OUCH);
            it->score -= 200;
            if (it->score < 0) it->score = 0;
        }
        popup_at(it, m, -1);
        start_burst(mo, m->x + p->facing_left, m->y - 4);
    }
    it->hud_dirty = true;
}

void pw_monsters_hit_all(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it)
{
    for (int i = 0; i < mo->count; i++) {
        hit_mob(mo, lv, p, it, i);
    }
}

// Does a vegetable hit monster m? If so, hits it and returns true.
static bool shots_hit(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it, int i)
{
    const pw_mob *m = &mo->m[i];
    int dy = m->type == MOB_WINDOW_ALIEN ? -2 : m->type == MOB_WINDOW_ALIEN_2 ? 0 : 2;
    for (int s = 0; s < PW_MAX_SHOTS; s++) {
        if (mo->shot_state[s] == 0) continue;
        if (!(m->x < mo->shot_x[s] && m->x + k_width[m->type] > mo->shot_x[s])) continue;
        if (!(m->y - k_height[m->type] <= mo->shot_y[s] + dy && m->y >= mo->shot_y[s] + dy)) continue;
        hit_mob(mo, lv, p, it, i);
        mo->shot_state[s] = 0;
        return true;
    }
    return false;
}

// ---- movement ---------------------------------------------------------------

// A fainted monster drops until it lands on a wall.
static void drop_fainted(pw_monsters *mo, const pw_level *lv, int i)
{
    pw_mob *m = &mo->m[i];
    if (m->fall == 0) {
        return;
    }
    mo->falling[i] = 1;
    for (int col = m->x; col < m->x + k_width[m->type]; col++) {
        if (grid(lv, col, m->y) == GRID_WALL) {
            m->fall = 0;
            mo->falling[i] = 0;
            break;
        }
    }
    if (m->fall == -1) {
        m->y++;
    }
}

static void move_truck(pw_monsters *mo, pw_mob *m)
{
    int t = m->aux;
    if (t < 0 || t >= mo->num_trucks) return;
    if (mo->truck_dir[t] == 1) {
        m->x++;
        if (m->x > mo->truck_max[t]) { mo->truck_dir[t] = 0; m->x--; }
    } else if (mo->truck_dir[t] == 0) {
        m->x--;
        if (m->x < mo->truck_min[t]) { mo->truck_dir[t] = 1; m->x++; }
    }
}

// Aliens fly and pickles walk at the player (away from them for a while after
// touching them), with a random step now and then.
static void chase(pw_monsters *mo, const pw_level *lv, const pw_player *p, int i, int r,
                  int old_x, int old_y, int *rand_used)
{
    pw_mob *m = &mo->m[i];
    int d = 1;
    if (mo->flee[i]) {
        if (m->x < p->cell_x) d = -1;
        mo->flee[i]--;
    } else {
        if (m->x > p->cell_x) d = -1;
        if (r == 0) {
            d = random_number(mo) % 3 - 1;
            *rand_used = 1;
        }
    }
    m->x += d;

    if (m->type == MOB_ALIEN) {
        d = m->y > p->cell_y ? -1 : 1;
        if (r == 0) d = random_number(mo) % 3 - 1;
        m->y += d;
        // flew into a wall: back where it was (the original only leaves the inner loop)
        for (int col = m->x; col < m->x + k_width[MOB_ALIEN]; col++) {
            for (int row = m->y - k_height[MOB_ALIEN] - 1; row < m->y; row++) {
                if (grid(lv, col, row) == GRID_WALL) {
                    m->x = old_x;
                    m->y = old_y;
                    break;
                }
            }
        }
        return;
    }
    // a pickle: blocked by walls, falls when there is no wall under it
    bool ground = false;
    for (int col = m->x; col < m->x + k_width[MOB_PICKLE]; col++) {
        int row = m->y - k_height[MOB_PICKLE];
        for (; row < m->y; row++) {
            if (grid(lv, col, row) == GRID_WALL) {
                m->x = old_x;
                mo->falling[i] = 0;
                break;
            }
        }
        // the row where the loop stopped: the wall it hit, or the row under it
        if (grid(lv, col, row) == GRID_WALL) ground = true;
    }
    if (!ground) {
        m->y++;
        mo->falling[i] = 1;
    }
}

// Mail machines and letters drift at random.
static void drift(pw_monsters *mo, const pw_level *lv, int i, int r, int old_x, int old_y)
{
    pw_mob *m = &mo->m[i];
    m->x += random_number(mo) % 3 - 1;
    m->y += random_number(mo) % 3 - 1;
    for (int col = m->x; col < m->x + k_width[m->type]; col++) {
        for (int row = m->y - k_height[m->type]; row < m->y + 2; row++) {
            if (grid(lv, col, row) == GRID_WALL) {
                m->x = old_x;
                m->y = old_y;
                if (m->y < row && r != 0) m->fall = 0;
                break;
            }
        }
    }
}

static void move_mob(pw_monsters *mo, pw_level *lv, const pw_player *p, int i,
                     int rel_x, int rel_y, int old_x, int old_y, int *rand_used)
{
    pw_mob *m = &mo->m[i];
    if (m->type == MOB_TRUCK) {
        move_truck(mo, m);
        return;
    }
    if (is_window_alien(m->type)) {
        return;
    }
    // Only near the view, every speed_period frames (or while falling).
    bool due = mo->move_ctr[i] > mo->speed_period && rel_x <= 0x29 && rel_y <= 0x15;
    if (!due && mo->falling[i] == 0) {
        return;
    }
    mo->move_ctr[i] = 0;
    int r = random_number(mo) % (26 - mo->speed_rand) + *rand_used;

    switch (m->type) {
    case MOB_ALIEN:
    case MOB_PICKLE:
        chase(mo, lv, p, i, r, old_x, old_y, rand_used);
        break;
    case MOB_MAIL_MACHINE:
    case MOB_MAIL:
        drift(mo, lv, i, r, old_x, old_y);
        break;
    case MOB_FAINTED_PICKLE:
        if (--m->aux == 0) {
            m->type = MOB_PICKLE;      // gets up
            m->state = MOB_NORMAL;
        } else {
            drop_fainted(mo, lv, i);
        }
        break;
    case MOB_FAINTED_ALIEN:
        drop_fainted(mo, lv, i);
        break;
    default:
        break;
    }
}

// ---- touching the player ----------------------------------------------------

// Returns true when monster i was removed (a letter was read).
static bool touch_player(pw_monsters *mo, pw_level *lv, pw_player *p, pw_items *it, int i)
{
    pw_mob *m = &mo->m[i];
    // How far it reaches, around its own size and the player's.
    int reach_w = k_width[m->type] - 2;
    int extra_w = -1;
    int reach_h = k_height[m->type] - 1;
    int extra_h = 0;

    switch (m->type) {
    case MOB_MAIL_MACHINE:
    case MOB_FAINTED_ALIEN:
    case MOB_FAINTED_PICKLE:
        return false;                  // harmless
    case MOB_WINDOW_ALIEN:
    case MOB_WINDOW_ALIEN_2:
        if (m->type == MOB_WINDOW_ALIEN) {
            extra_h = 2;
            reach_h -= 2;
        }
        if (m->timer == 0) {           // waiting in the window: reacts to a wider area
            reach_h += 2;
            extra_w += 4;
            extra_h = 4;
        } else if (m->timer == 1 || m->timer == 2 || m->timer == 22 || m->timer == 23) {
            reach_w = 0;               // coming out or going back: harmless
            reach_h = 0;
            extra_h = 0;
        }
        break;
    default:
        break;
    }
    if (m->state != MOB_NORMAL) return false;
    if (!(m->x + reach_w > p->cell_x && m->x < p->cell_x + extra_w + 3 &&
          m->y - reach_h < p->cell_y && m->y > p->cell_y - 5 - extra_h)) return false;
    if (it->invuln != 0) return false;

    if (m->type > MOB_FAINTED_PICKLE && m->timer < 2) {
        if (m->timer == 0) {           // the player woke a window alien
            m->timer = 1;
            if (m->type == MOB_WINDOW_ALIEN) {
                pw_monsters_anim_remove(mo, lv, m->aux, m->aux);
            }
        }
        return false;
    }
    if (m->type == MOB_MAIL) {         // read the letter
        it->talk_x = m->x;
        it->talk_y = m->y;
        pw_items_post(it, PW_MSG_TALK);
        play(it, SFX_MAIL);
        start_burst(mo, m->x, m->y);
        pw_items_score_popup(it, p->cell_x + 1, p->cell_y - 7, 1);
        remove_mob(mo, i);
        return true;
    }
    // ouch
    if (it->health == 0) it->dead = true;
    play(it, SFX_OUCH);
    if (!it->ouch_shown) {
        pw_items_post(it, PW_MSG_OUCH);
        it->ouch_shown = true;
    }
    it->health--;
    if (it->health <= 0) {
        it->health = 0;
    } else {
        it->invuln = 20;
        if (m->type != MOB_TRUCK) mo->flee[i] = 10;
    }
    it->hud_dirty = true;
    return false;
}

// ---- each frame --------------------------------------------------------------

static void fire(pw_monsters *mo, pw_player *p, pw_items *it, bool *fire_key)
{
    if (mo->fire_cooldown < 9) mo->fire_cooldown++;
    if (!*fire_key) {
        return;
    }
    *fire_key = false;
    if (mo->fire_cooldown < 6) {
        return;
    }
    mo->fire_cooldown = 0;
    if (it->ammo == 0) {
        if (!it->rats_shown) {
            pw_items_post(it, PW_MSG_NO_AMMO);
            it->rats_shown = true;
        }
        return;
    }
    p->frame = FRAME_THROW;
    it->ammo--;
    it->hud_dirty = true;
    for (int s = 0; s < PW_MAX_SHOTS; s++) {
        if (mo->shot_state[s] == 0) {
            mo->shot_x[s] = (uint8_t)(p->cell_x + 3 - (p->facing_left ? 2 : 0));
            mo->shot_y[s] = (uint8_t)(p->cell_y - 5);
            mo->shot_state[s] = (uint8_t)(p->facing_left + 1);
            break;
        }
    }
    play(it, SFX_THROW);
}

// Drips are invisible, and only deadly above the easiest difficulty.
static void move_drips(pw_monsters *mo, const pw_player *p, pw_items *it)
{
    for (int i = 0; i < mo->num_drips; i++) {
        mo->drip_y[i]++;
        if (mo->drip_state[i] == 0) {
            mo->drip_state[i] = 1;
            mo->drip_y[i] += 2;
        }
        if (mo->drip_y[i] > mo->drip_bottom[i]) {
            mo->drip_y[i] = mo->drip_top[i];
            mo->drip_state[i] = 0;
        }
        if (it->difficulty != 0 && mo->drip_x[i] > p->cell_x && mo->drip_x[i] < p->cell_x + 3 &&
            mo->drip_y[i] < p->cell_y - 1 && mo->drip_y[i] > p->cell_y - 4) {
            mo->drip_state[i] = 2;
            it->dead = true;
        }
    }
}

// The animation timer. When it comes round, a mail machine drops a letter
// and a window alien goes back into its window.
static void step_timer(pw_monsters *mo, pw_level *lv, int i, int anim_counter)
{
    pw_mob *m = &mo->m[i];
    if ((is_window_alien(m->type) || m->type == MOB_MAIL_MACHINE) && m->timer <= 0) {
        return;                        // these only animate once started
    }
    if (++m->timer < 24) {
        return;
    }
    m->timer = 0;
    if (m->type == MOB_MAIL_MACHINE && mo->count < PW_MAX_MOBS) {
        mo->m[mo->count++] = (pw_mob){ .type = MOB_MAIL, .x = m->x, .y = m->y + 2,
                                       .fall = -1, .state = MOB_NORMAL };
    } else if (m->type == MOB_WINDOW_ALIEN) {
        int cell = window_cell(lv, m);
        fill_window(lv, cell, mo->win_empty, mo->win_empty, mo->win_empty);
        cell += lv->width + 1;
        set_tile(lv, cell, anim_counter + WINDOW_ALIEN_TILE);
        if (lv->num_switches < PW_MAX_SWITCHES) {
            m->aux = lv->num_switches;
            lv->switches[lv->num_switches++] = (uint16_t)cell;
        }
    } else if (m->type == MOB_WINDOW_ALIEN_2) {
        int cell = window_cell(lv, m);
        fill_window(lv, cell, mo->win_empty, mo->win_empty, mo->win_low);
        set_tile(lv, cell + 2 * lv->width + 1, WINDOW_ALIEN_2_TILE);
    }
}

static void draw_window_alien(const pw_monsters *mo, pw_level *lv, const pw_mob *m)
{
    int cell = window_cell(lv, m);
    int f = k_window_frame[m->timer % 24] * 9;
    const uint8_t *tiles = m->type == MOB_WINDOW_ALIEN ? mo->win7 : mo->win8;
    for (int c = 0; c < 3; c++) {
        set_tile(lv, cell + c, tiles[f + c]);
        set_tile(lv, cell + lv->width + c, tiles[f + 3 + c]);
        set_tile(lv, cell + 2 * lv->width + c, tiles[f + 6 + c]);
    }
}

void pw_monsters_update(pw_monsters *mo, pw_level *lv, pw_player *p, pw_items *it,
                        bool *fire_key, int anim_counter)
{
    fire(mo, p, it, fire_key);
    move_drips(mo, p, it);

    for (int i = 0; i < mo->count; i++) {
        pw_mob *m = &mo->m[i];
        // position relative to the view; well off to the left or above counts as far away
        int rel_x = m->x - p->cam_x;
        if (rel_x < -4) rel_x = 50;
        int rel_y = m->y - p->cam_y;
        if (rel_y < -4) rel_y = 50;
        int old_x = m->x;
        int old_y = m->y;
        mo->move_ctr[i]++;

        // a mail machine in view starts dropping a letter now and then
        if (mo->spawns < MAX_SPAWNS && m->type == MOB_MAIL_MACHINE && m->aux < 3 && m->timer == 0 &&
            mo->count < 57 && rel_x < 0x25 && rel_y < 0x11 && random_number(mo) % 250 == 0) {
            mo->spawns++;
            m->timer = 1;
        }
        int rand_used = 0;
        step_timer(mo, lv, i, anim_counter);
        m = &mo->m[i];

        bool can_be_hit = m->type <= MOB_TRUCK || (is_window_alien(m->type) && m->timer != 0);
        if (!(can_be_hit && shots_hit(mo, lv, p, it, i))) {
            move_mob(mo, lv, p, i, rel_x, rel_y, old_x, old_y, &rand_used);
        }

        m = &mo->m[i];
        bool hit_and_gone = m->state == MOB_HIT && m->type != MOB_FAINTED_ALIEN && m->type != MOB_FAINTED_PICKLE;
        if (m->y > 2 * lv->height - 1 || hit_and_gone) {
            remove_mob(mo, i);
            i--;
            continue;
        }
        if (touch_player(mo, lv, p, it, i)) {
            i--;                       // the next monster moved into this slot
            continue;
        }
        if (m->timer > 0 && is_window_alien(m->type)) {
            draw_window_alien(mo, lv, m);
        }
    }
    move_shots(mo, lv, p, it);
}

// ---- drawing -----------------------------------------------------------------------

void pw_monsters_draw(const pw_monsters *mo, uint8_t *fb, const pw_rect *view,
                      const pw_ctileset *objects, const pw_ctileset *sprites,
                      int cam_x, int cam_y, int page)
{
    int ox = 12 - cam_x * 8;
    int oy = 20 - cam_y * 8;

    for (int s = 0; s < PW_MAX_SHOTS; s++) {
        if (mo->shot_state[s] && TILE_SHOT_RIGHT + page < objects->count) {
            pw_draw_ctile(fb, view, &objects->tile[TILE_SHOT_RIGHT + page],
                          mo->shot_x[s] * 8 + ox, mo->shot_y[s] * 8 + oy);
        }
    }
    if (mo->effect && mo->effect + TILE_BURST_1 - 1 < objects->count &&
        mo->effect_x >= cam_x && mo->effect_x < cam_x + VIEW_W &&
        mo->effect_y >= cam_y && mo->effect_y < cam_y + VIEW_H + 1) {
        pw_draw_ctile(fb, view, &objects->tile[mo->effect + TILE_BURST_1 - 1],
                      mo->effect_x * 8 + ox, mo->effect_y * 8 + oy);
    }
    // Types 0..6 are drawn from 16x16 sprites: one or two rows of up to four.
    for (int i = 0; i < mo->count; i++) {
        const pw_mob *m = &mo->m[i];
        if (m->type < 0 || m->type > MOB_FAINTED_PICKLE) continue;
        int w = k_width[m->type], h = k_height[m->type];
        int t = k_frames[m->type][m->timer % 24];
        int x = m->x * 8 + ox;
        int y = m->y * 8 + oy - h * 8 - 7;
        for (int row = 0; row < (h > 3 ? 2 : 1); row++) {
            for (int k = 0; k < 4; k++) {
                // a column is drawn when the monster is wide enough: 0 always, then w > 3, 5, 7
                if ((k == 0 || w > 2 * k + 1) && t + k < sprites->count) {
                    pw_draw_ctile(fb, view, &sprites->tile[t + k], x + 16 * k, y);
                }
            }
            t += (w - 2) / 2 + 1;
            y += 16;
        }
    }
}

void pw_monsters_end_frame(pw_monsters *mo, int cam_x, int cam_y)
{
    if (mo->effect == 0) {
        return;
    }
    if (mo->effect_x < cam_x || mo->effect_x >= cam_x + VIEW_W ||
        mo->effect_y < cam_y || mo->effect_y >= cam_y + VIEW_H + 1) {
        mo->effect = 0;                // out of view: stop
        return;
    }
    if (++mo->effect > 4) {
        mo->effect = 0;
    }
}
