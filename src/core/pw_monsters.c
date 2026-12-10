/*
 * pw_monsters.c - monsters, thrown vegetables, drips, breakable spheres.
 * Line-by-line port of PW1.EXE update_objects() (image 0xC566) and helpers;
 * see pw_monsters.h. Image offsets in comments refer to the unpacked PW1.EXE.
 */
#include <string.h>
#include "pw_monsters.h"

/* Monster size in cells per type: DS:0494 (width), DS:04A6 (height) */
static const pw_s16 W[9] = { 4, 4, 2, 4, 8, 4, 6, 6, 6 };
static const pw_s16 H[9] = { 2, 3, 2, 4, 4, 3, 2, 6, 6 };

/* First sprite (PW1.12) per type and timer: DS:04BE, 24 words per type */
static const pw_s16 FRAMES[7][24] = {
    { 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6 },
    { 27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,29,29,31,31 },
    { 33,34,33,34,33,34,33,34,33,34,33,34,33,34,33,34,33,34,33,34,33,34,33,34 },
    { 8, 8, 8,12,12,12, 8, 8, 8,16,16,16, 8, 8, 8,12,12,12, 8, 8, 8,16,16,16 },
    { 35,43,51,59,35,43,51,59,35,43,51,59,35,43,51,59,35,43,51,59,35,43,51,59 },
    { 23,25,23,25,23,25,23,25,23,25,23,25,23,25,23,25,23,25,23,25,23,25,23,25 },
    { 20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20 }
};

/* Window-alien frame per timer: DS:060E (type 7) and DS:063E (type 8), identical */
static const pw_s16 WIN_FRAME[24] = { 0,0,0,0,1,1,2,2,1,1,2,2,1,1,2,2,1,1,2,0,0,0,0,0 };

/* 3 frames x 3x3 tiles per BACK set (DS:06F0 .. 0777) */
static const pw_u8 WIN7_A[27] = { 184,5,184,24,25,26,184,45,184, 7,8,184,27,28,29,184,48,49, 184,11,12,30,31,32,50,51,184 };
static const pw_u8 WIN8_A[27] = { 184,184,184,184,63,64,120,83,84, 65,66,67,85,86,87,105,106,107, 68,69,70,88,89,90,108,109,110 };
static const pw_u8 WIN7_B[27] = { 143,5,143,24,25,26,143,45,143, 7,8,143,27,28,29,143,48,49, 143,11,12,30,31,32,50,51,143 };
static const pw_u8 WIN8_B[27] = { 143,143,143,143,63,64,180,83,84, 65,66,67,85,86,87,105,106,107, 68,69,70,88,89,90,108,109,110 };
static const pw_u8 WIN7_C[27] = { 140,5,140,24,25,26,140,45,140, 7,8,140,27,28,29,140,48,49, 140,11,12,30,31,32,50,51,140 };
static const pw_u8 WIN8_C[27] = { 140,140,140,140,63,64,120,83,84, 65,66,67,85,86,87,105,106,107, 68,69,70,88,89,90,108,109,110 };

#define SFX_HIT     1
#define SFX_THROW   5
#define SFX_BREAK  14
#define SFX_OUCH   18

/* Turbo C 2.0 rand() (image 0x2156B): seed = seed*0x015A4E35 + 1, return bits 16..30 */
static int rnd(pw_monsters *mo)
{
    mo->seed = mo->seed * 0x015A4E35UL + 1UL;
    return (int)((mo->seed >> 16) & 0x7FFF);
}

static int G(const pw_level *lv, int col, int row)
{
    int h;
    h = 2 * lv->maxy;
    if (col < 0 || col >= 2 * lv->maxx) return 2;
    if (row < 0 || row >= h) return 0;
    return lv->grid[col * h + row];
}

static void gset(pw_level *lv, int col, int row, pw_u8 v)
{
    int h;
    h = 2 * lv->maxy;
    if (col >= 0 && col < 2 * lv->maxx && row >= 0 && row < h) {
        lv->grid[col * h + row] = v;
    }
}

static void l0set(pw_level *lv, int cell, int v)
{
    if (cell >= 0 && cell < lv->maxx * lv->maxy) {
        lv->layer[0][cell] = (pw_u8)v;
    }
}

static void sfx(pw_items *it, int id)
{
    if (it->num_sfx < 4) {
        it->sfx[it->num_sfx++] = id;
    }
}

void pw_monsters_anim_remove(pw_monsters *mo, pw_level *lv, int idx, int limit)
{
    int i;
    if (idx < 0 || idx >= lv->num_switches) {
        return;
    }
    for (i = idx + 1; i < lv->num_switches; i++) {
        lv->switches[i - 1] = lv->switches[i];
    }
    lv->num_switches--;
    for (i = 0; i < mo->count; i++) {
        if (mo->m[i].type == 7 && mo->m[i].aux > limit) {
            mo->m[i].aux--;
        }
    }
}

void pw_monsters_start_level(pw_monsters *mo, const pw_level *lv, int difficulty, pw_u32 seed)
{
    int i;
    pw_mob *m;

    memset(mo, 0, sizeof(*mo));
    mo->seed = seed;

    /* load_level (0x2CAA): monsters; y+2 for types < 5, types > 8 become 0 */
    for (i = 0; i < lv->num_monsters && mo->count < PW_MAX_MOBS; i++) {
        m = &mo->m[mo->count++];
        m->x = (pw_s16)lv->monsters[i][0];
        m->y = (pw_s16)lv->monsters[i][1];
        m->type = (pw_s16)lv->monsters[i][2];
        if (m->type < 5) m->y += 2;
        if (m->type > 8) m->type = 0;
        m->aux = lv->monster_anim[i] >= 0 ? lv->monster_anim[i] : 0;
    }
    /* load_level (0x2F62): trucks become type-4 monsters */
    mo->num_trucks = lv->num_trucks;
    for (i = 0; i < lv->num_trucks && mo->count < PW_MAX_MOBS; i++) {
        mo->truck_min[i] = (pw_s16)lv->trucks[i][0];
        mo->truck_max[i] = (pw_s16)lv->trucks[i][2];
        mo->truck_dir[i] = 0;
        m = &mo->m[mo->count++];
        m->x = (pw_s16)lv->trucks[i][0];
        m->y = (pw_s16)(lv->trucks[i][1] + 2);
        m->type = 4;
        m->aux = (pw_s16)i;
    }
    /* level start (0x351E): live table */
    for (i = 0; i < mo->count; i++) {
        m = &mo->m[i];
        if (m->type == 1) mo->spawners_left++;
        m->timer = 0;
        m->state = -1;
        m->fall = -1;
        if (m->type == 3) m->aux = 0;
    }
    mo->num_drips = lv->num_drips;
    for (i = 0; i < lv->num_drips; i++) {
        mo->drip_x[i] = (pw_s16)lv->drips[i][0];
        mo->drip_top[i] = (pw_s16)lv->drips[i][1];
        mo->drip_bot[i] = (pw_s16)lv->drips[i][2];
        mo->drip_y[i] = mo->drip_top[i];
    }
    mo->num_breaks = lv->num_breaks;
    for (i = 0; i < lv->num_breaks; i++) {
        mo->breaks[i] = (pw_s16)lv->breaks[i];
    }
    /* f_05B6A: monster pace by difficulty */
    if (difficulty == 1)      { mo->speed_rand = 16; mo->speed_period = 4; }
    else if (difficulty == 2) { mo->speed_rand = 8;  mo->speed_period = 2; }
    else                      { mo->speed_rand = 24; mo->speed_period = 8; }

    /* load_level (0x2A84): window-alien tiles by BACK set */
    if (lv->back_set == 2 || lv->back_set == 5) {
        mo->win_hit = 0x8D; mo->win_empty = 0xB8; mo->win_low = 0x78;
        memcpy(mo->win7, WIN7_A, 27); memcpy(mo->win8, WIN8_A, 27);
    } else if (lv->back_set == 3) {
        mo->win_empty = 0x8F; mo->win_hit = 0x2B; mo->win_low = 0xB4;
        memcpy(mo->win7, WIN7_B, 27); memcpy(mo->win8, WIN8_B, 27);
    } else {
        mo->win_empty = 0x8C; mo->win_hit = 0x2B; mo->win_low = 0x78;
        memcpy(mo->win7, WIN7_C, 27); memcpy(mo->win8, WIN8_C, 27);
    }
}

/* f_0DAA7: remove monster i (7 fields shift; move_ctr/flee/falling do not) */
static void remove_mob(pw_monsters *mo, int i)
{
    int k;
    for (k = i + 1; k < mo->count; k++) {
        mo->m[k - 1] = mo->m[k];
    }
    mo->count--;
}

/* map cell of a window alien's 3x3 block (type 7: one row up, type 8: two rows up) */
static int win_cell(const pw_level *lv, const pw_mob *m)
{
    int rows_up;
    rows_up = (m->type == 8) ? 2 : 1;
    return (m->y / 2 - rows_up) * lv->maxx + m->x / 2 - 1;
}

static void win_fill(pw_level *lv, int cell, int top, int mid, int bot)
{
    int c;
    for (c = 0; c < 3; c++) {
        l0set(lv, cell + c, top);
        l0set(lv, cell + lv->maxx + c, mid);
        l0set(lv, cell + 2 * lv->maxx + c, bot);
    }
}

/* ---------------------------------------------------------------- shots (0xD775) */
static void update_shots(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it)
{
    int s;
    int b;
    int c;
    int maxx;
    int col;
    int row;
    pw_bool done;

    maxx = lv->maxx;
    for (s = 0; s < PW_MAX_SHOTS; s++) {
        if (mo->shot_state[s] == 0) {
            continue;
        }
        /* breakable spheres: the shot's map cell, or the one above/below */
        c = (mo->shot_y[s] / 2) * maxx + mo->shot_x[s] / 2 + maxx;
        done = PW_FALSE;
        for (b = 0; b < mo->num_breaks; b++) {
            if (mo->breaks[b] < 0) {
                continue;
            }
            if (mo->breaks[b] == c - maxx || mo->breaks[b] == c || mo->breaks[b] == c + maxx) {
                mo->shot_state[s] = 0;
                if (mo->breaks[b] < maxx * lv->maxy) {
                    lv->layer[2][mo->breaks[b]] &= 0x0F;    /* sphere overlay gone */
                }
                row = (mo->breaks[b] / maxx) * 2;
                col = (mo->breaks[b] * 2) % (2 * maxx);
                gset(lv, col, row, 0);
                gset(lv, col, row + 1, 0);
                gset(lv, col + 1, row, 0);
                gset(lv, col + 1, row + 1, 0);
                sfx(it, SFX_BREAK);
                mo->breaks[b] = -1;
                mo->broke_sphere = PW_TRUE;
                mo->effect = 1;
                mo->effect_x = (pw_s16)(col - 1);
                mo->effect_y = (pw_s16)row;
                done = PW_TRUE;
                break;
            }
        }
        if (done) {
            continue;
        }
        if (mo->shot_x[s] < p->cam_x || mo->shot_x[s] >= p->cam_x + 36 ||
            mo->shot_y[s] < p->cam_y || mo->shot_y[s] >= p->cam_y + 16) {
            mo->shot_state[s] = 0;                  /* left the view */
            continue;
        }
        if (mo->shot_state[s] == 1) {               /* flying right */
            if (G(lv, mo->shot_x[s] + 1, mo->shot_y[s]) == 2) {
                mo->shot_state[s] = 0;
                mo->effect = 1;
                mo->effect_x = mo->shot_x[s];
                mo->effect_y = mo->shot_y[s];
            }
            mo->shot_x[s]++;
            if (mo->shot_x[s] >= 2 * maxx) mo->shot_x[s]--;
        } else {                                    /* flying left */
            if (G(lv, mo->shot_x[s], mo->shot_y[s]) == 2) {
                mo->shot_state[s] = 0;
                mo->effect = 1;
                mo->effect_x = mo->shot_x[s];
                mo->effect_y = mo->shot_y[s];
            }
            mo->shot_x[s]--;                        /* the original never clamps (byte wraps) */
        }
    }
}

/* ------------------------------------------------- a vegetable hits monster i */
static void hit_mob(pw_monsters *mo, pw_level *lv, const pw_player *p, pw_items *it,
                    int i, int difficulty)
{
    pw_mob *m;
    pw_bool penalty;

    m = &mo->m[i];
    sfx(it, SFX_HIT);
    m->state = -2;
    penalty = PW_FALSE;
    switch (m->type) {
    case 0:                                         /* 0xCAFC: alien faints */
        m->type = 5;
        m->y--;
        m->timer = 0;
        m->fall = -1;
        pw_items_score_popup(it, m->x, m->y - 6, 2);
        break;
    case 3:                                         /* 0xCB49: pickle faints for a while */
        m->type = 6;
        m->y--;
        m->timer = 0;
        m->aux = (difficulty == 0) ? 600 : (difficulty == 1) ? 100 : 50;
        m->fall = -1;
        pw_items_score_popup(it, m->x, m->y - 6, 2);
        break;
    case 7:                                         /* 0xCBD0 */
        win_fill(lv, win_cell(lv, m), mo->win_empty, mo->win_empty, mo->win_empty);
        l0set(lv, win_cell(lv, m) + lv->maxx + 1, mo->win_hit);
        m->timer = 0;
        pw_items_score_popup(it, m->x, m->y - 6, 2);
        break;
    case 8:                                         /* 0xCC9A */
        win_fill(lv, win_cell(lv, m), mo->win_empty, mo->win_empty, mo->win_low);
        pw_items_score_popup(it, m->x, m->y - 6, 2);
        m->timer = 0;
        break;
    case 1:                                         /* 0xCD4B: spawner */
        mo->spawners_left--;
        if (mo->spawners_left == 0) {
            pw_items_post(it, PW_MSG_ALL_SPAWNERS);
            it->score += 5000;
        } else {
            pw_items_post(it, PW_MSG_OOPS_MACHINE);
            penalty = PW_TRUE;
        }
        break;
    case 2:                                         /* 0xCD8C: hit the talking creature */
        pw_items_post(it, PW_MSG_OOPS_MAIL);
        penalty = PW_TRUE;
        break;
    case 4:                                         /* 0xCE1C: truck */
        pw_items_score_popup(it, m->x, m->y - 6, 2);
        mo->effect = 1;
        mo->effect_x = (pw_s16)(m->x + 2);
        mo->effect_y = (pw_s16)(m->y - 3);
        return;
    default:
        return;
    }
    if (m->type == 1 || m->type == 2) {
        if (penalty) {                              /* 0xCDA3 */
            sfx(it, SFX_OUCH);
            it->score -= 200;
            if (it->score < 0) it->score = 0;
        }
        pw_items_score_popup(it, m->x, m->y - 6, -1);
        mo->effect = 1;
        mo->effect_x = (pw_s16)(m->x + p->facing_left);
        mo->effect_y = (pw_s16)(m->y - 4);
    }
    it->hud_dirty = PW_TRUE;
}

/* 0xD2A2: a fainted monster drops to the ground */
static void drop_fainted(pw_monsters *mo, const pw_level *lv, int i)
{
    pw_mob *m;
    int col;

    m = &mo->m[i];
    if (m->fall == 0) {
        return;
    }
    mo->falling[i] = 1;
    for (col = m->x; m->x + W[m->type] > col; col++) {
        if (G(lv, col, m->y) == 2) {
            m->fall = 0;
            mo->falling[i] = 0;
            break;
        }
    }
    if (m->fall == -1) {
        m->y++;
    }
}

/* ------------------------------------------------------- movement (0xCE72) */
static void move_mob(pw_monsters *mo, pw_level *lv, const pw_player *p, int i,
                     int rel_x, int rel_y, int old_x, int old_y, int *rand_used)
{
    pw_mob *m;
    int t;
    int r;
    int d;
    int col;
    int row;
    pw_bool ground;

    m = &mo->m[i];
    if (m->type == 4) {                             /* truck: back and forth */
        t = m->aux;
        if (t < 0 || t >= mo->num_trucks) return;
        if (mo->truck_dir[t] == 1) {
            m->x++;
            if (m->x > mo->truck_max[t]) { mo->truck_dir[t] = 0; m->x--; }
        } else if (mo->truck_dir[t] == 0) {
            m->x--;
            if (m->x < mo->truck_min[t]) { mo->truck_dir[t] = 1; m->x++; }
        }
        return;
    }
    if (m->type >= 7) {
        return;
    }
    if (!((mo->move_ctr[i] > mo->speed_period && rel_x <= 0x29 && rel_y <= 0x15) || mo->falling[i] != 0)) {
        return;
    }
    mo->move_ctr[i] = 0;
    r = rnd(mo) % (26 - mo->speed_rand) + *rand_used;

    switch (m->type) {
    case 0:                                         /* 0xCF82: flying alien */
    case 3:                                         /* 0xD174: walking pickle */
        d = 1;
        if (mo->flee[i]) {
            if (m->x < p->cell_x) d = -1;           /* run away */
            mo->flee[i]--;
        } else {
            if (m->x > p->cell_x) d = -1;           /* go for the player */
            if (r == 0) {
                d = rnd(mo) % 3 - 1;
                *rand_used = 1;
            }
        }
        m->x += d;
        if (m->type == 0) {
            d = (m->y > p->cell_y) ? -1 : 1;
            if (r == 0) d = rnd(mo) % 3 - 1;
            m->y += d;
            for (col = m->x; m->x + W[0] > col; col++) {
                for (row = m->y - H[0] - 1; m->y > row; row++) {
                    if (G(lv, col, row) == 2) {
                        m->x = (pw_s16)old_x;
                        m->y = (pw_s16)old_y;
                        break;
                    }
                }
            }
        } else {
            ground = PW_FALSE;
            for (col = m->x; m->x + W[3] > col; col++) {
                for (row = m->y - H[3]; m->y > row; row++) {
                    if (G(lv, col, row) == 2) {
                        m->x = (pw_s16)old_x;
                        mo->falling[i] = 0;
                        break;
                    }
                }
                if (G(lv, col, row) == 2) ground = PW_TRUE;
            }
            if (!ground) {
                m->y++;
                mo->falling[i] = 1;
            }
        }
        break;
    case 1:
    case 2:                                         /* 0xD094: random drift */
        m->x += rnd(mo) % 3 - 1;
        m->y += rnd(mo) % 3 - 1;
        for (col = m->x; m->x + W[m->type] > col; col++) {
            for (row = m->y - H[m->type]; m->y + 2 > row; row++) {
                if (G(lv, col, row) == 2) {
                    m->x = (pw_s16)old_x;
                    m->y = (pw_s16)old_y;
                    if (m->y < row && r != 0) m->fall = 0;
                    break;
                }
            }
        }
        break;
    case 6:                                         /* 0xD27E: fainted pickle recovers */
        if (--m->aux == 0) {
            m->type = 3;
            m->state = -1;
        } else {
            drop_fainted(mo, lv, i);                /* still fainted: like type 5 */
        }
        break;
    case 5:                                         /* 0xD2A2 */
        drop_fainted(mo, lv, i);
        break;
    default:
        break;
    }
}

/* ------------------------------------------- touching the player (0xD37C) */
/* returns PW_TRUE when monster i was removed (mail read) */
static pw_bool touch_player(pw_monsters *mo, pw_level *lv, pw_player *p, pw_items *it, int i)
{
    pw_mob *m;
    int reach_w;     /* di */
    int extra_w;     /* [bp-16h] */
    int reach_h;     /* si */
    int extra_h;     /* [bp-14h] */

    m = &mo->m[i];
    reach_w = W[m->type] - 2;
    extra_w = -1;
    reach_h = H[m->type] - 1;
    extra_h = 0;
    switch (m->type) {
    case 1: case 5: case 6:
        return PW_FALSE;                                     /* harmless */
    case 7:
    case 8:
        if (m->type == 7) {                         /* 0xD3D3 (type 8 enters at 0xD3DA) */
            extra_h = 2;
            reach_h -= 2;
        }
        if (m->timer == 0) {
            reach_h += 2;
            extra_w += 4;
            extra_h = 4;
        } else if (m->timer == 1 || m->timer == 2 || m->timer == 22 || m->timer == 23) {
            reach_w = 0;
            reach_h = 0;
            extra_h = 0;
        }
        break;
    default:
        break;
    }
    if (m->state != -1) return PW_FALSE;
    if (!(m->x + reach_w > p->cell_x && m->x < p->cell_x + extra_w + 3 &&
          m->y - reach_h < p->cell_y && m->y > p->cell_y - 5 - extra_h)) return PW_FALSE;
    if (it->invuln != 0) return PW_FALSE;

    if (m->type > 6 && m->timer < 2) {
        if (m->timer == 0) {                        /* a window alien wakes up */
            m->timer = 1;
            if (m->type == 7) {
                pw_monsters_anim_remove(mo, lv, m->aux, m->aux);
            }
        }
        return PW_FALSE;
    }
    if (m->type == 2) {
        /* 0x1B3F: read the mail - message box, sound 9, +200 popup next to the
         * player, burst at the machine, and the machine is removed */
        it->talk_x = m->x;
        it->talk_y = m->y;
        pw_items_post(it, PW_MSG_TALK);
        sfx(it, 9);
        mo->effect = 1;
        mo->effect_x = m->x;
        mo->effect_y = m->y;
        pw_items_score_popup(it, p->cell_x + 1, p->cell_y - 7, 1);
        remove_mob(mo, i);
        return PW_TRUE;
    }
    /* 0xD51A: ouch */
    if (it->health == 0) it->dead = PW_TRUE;
    sfx(it, SFX_OUCH);
    if (!it->ouch_shown) {                          /* 0xD535 */
        pw_items_post(it, PW_MSG_OUCH);
        it->ouch_shown = PW_TRUE;
    }
    it->health--;
    if (it->health <= 0) {
        it->health = 0;
    } else {
        it->invuln = 20;
        if (m->type != 4) mo->flee[i] = 10;
    }
    it->hud_dirty = PW_TRUE;
    return PW_FALSE;
}

/* --------------------------------------------------------- update (0xC566) */
void pw_monsters_update(pw_monsters *mo, pw_level *lv, pw_player *p, pw_items *it,
                        pw_bool *fire, int anim_ctr)
{
    int i;
    int s;
    int rel_x;
    int rel_y;
    int old_x;
    int old_y;
    int rand_used;
    int dy;
    pw_mob *m;
    int cell;
    int f;
    int c;

    /* fire (0xC56C) */
    if (mo->fire_cooldown < 9) mo->fire_cooldown++;
    if (*fire) {
        *fire = PW_FALSE;
        if (mo->fire_cooldown >= 6) {
            mo->fire_cooldown = 0;
            if (it->ammo) {
                p->frame = 8;
                it->ammo--;
                it->hud_dirty = PW_TRUE;
                for (s = 0; s < PW_MAX_SHOTS; s++) {
                    if (mo->shot_state[s] == 0) {
                        mo->shot_x[s] = (pw_u8)(p->cell_x + 3 - (p->facing_left ? 2 : 0));
                        mo->shot_y[s] = (pw_u8)(p->cell_y - 5);
                        mo->shot_state[s] = (pw_u8)(p->facing_left + 1);
                        break;
                    }
                }
                sfx(it, SFX_THROW);
            } else if (!it->rats_shown) {
                pw_items_post(it, PW_MSG_NO_AMMO);  /* 0xC60D */
                it->rats_shown = PW_TRUE;
            }
        }
    }

    /* drips (0xC638): invisible; only deadly above the easiest difficulty */
    for (i = 0; i < mo->num_drips; i++) {
        mo->drip_y[i]++;
        if (mo->drip_state[i] == 0) {
            mo->drip_state[i] = 1;
            mo->drip_y[i] += 2;
        }
        if (mo->drip_y[i] > mo->drip_bot[i]) {
            mo->drip_y[i] = mo->drip_top[i];
            mo->drip_state[i] = 0;
        }
        if (it->difficulty != 0 && mo->drip_x[i] > p->cell_x && mo->drip_x[i] < p->cell_x + 3 &&
            mo->drip_y[i] < p->cell_y - 1 && mo->drip_y[i] > p->cell_y - 4) {
            mo->drip_state[i] = 2;
            it->dead = PW_TRUE;
        }
    }

    /* monsters (0xC70B) */
    for (i = 0; i < mo->count; i++) {
        m = &mo->m[i];
        rel_x = m->x - p->cam_x;
        if (rel_x < -4) rel_x = 50;
        rel_y = m->y - p->cam_y;
        if (rel_y < -4) rel_y = 50;
        old_x = m->x;
        old_y = m->y;
        mo->move_ctr[i]++;

        /* 0xC760: a spawner starts dropping a creature now and then */
        if (mo->spawns < 6 && m->type == 1 && m->aux < 3 && m->timer == 0 &&
            mo->count < 57 && rel_x < 0x25 && rel_y < 0x11 && rnd(mo) % 250 == 0) {
            mo->spawns++;
            m->timer = 1;
        }
        rand_used = 0;

        /* 0xC7BC: animation timer, with actions when it wraps */
        if (!((m->type >= 7 || m->type == 1) && m->timer <= 0)) {
            if (++m->timer >= 24) {
                m->timer = 0;
                if (m->type == 1 && mo->count < PW_MAX_MOBS) {        /* drop a creature */
                    pw_mob *n = &mo->m[mo->count];
                    n->type = 2;
                    n->x = m->x;
                    n->y = (pw_s16)(m->y + 2);
                    n->timer = 0;
                    n->fall = -1;
                    n->state = -1;
                    n->aux = 0;
                    mo->count++;
                    m = &mo->m[i];
                } else if (m->type == 7) {                            /* back into the window */
                    cell = win_cell(lv, m);
                    win_fill(lv, cell, mo->win_empty, mo->win_empty, mo->win_empty);
                    cell += lv->maxx + 1;
                    l0set(lv, cell, anim_ctr + 0xD7);
                    if (lv->num_switches < PW_MAX_SWITCHES) {
                        m->aux = (pw_s16)lv->num_switches;
                        lv->switches[lv->num_switches++] = (pw_u16)cell;
                    }
                } else if (m->type == 8) {
                    cell = win_cell(lv, m);
                    win_fill(lv, cell, mo->win_empty, mo->win_empty, mo->win_low);
                    l0set(lv, cell + 2 * lv->maxx + 1, 0x68);
                }
            }
        }

        /* 0xC9E1: thrown vegetables hit it? */
        dy = (m->type == 7) ? -2 : (m->type == 8) ? 0 : 2;
        if (m->type <= 4 || (m->type >= 7 && m->timer != 0)) {
            for (s = 0; s < PW_MAX_SHOTS; s++) {
                if (mo->shot_state[s] == 0) continue;
                if (!(m->x < mo->shot_x[s] && m->x + W[m->type] > mo->shot_x[s])) continue;
                if (!(m->y - H[m->type] <= mo->shot_y[s] + dy && m->y >= mo->shot_y[s] + dy)) continue;
                hit_mob(mo, lv, p, it, i, it->difficulty);
                mo->shot_state[s] = 0;
                break;
            }
            if (s < PW_MAX_SHOTS) {
                goto post;
            }
        }

        move_mob(mo, lv, p, i, rel_x, rel_y, old_x, old_y, &rand_used);

post:
        m = &mo->m[i];
        /* 0xD337: gone? */
        if (m->y > 2 * lv->maxy - 1 ||
            (m->state == -2 && !(m->type == 5 || m->type == 6))) {
            remove_mob(mo, i);
            i--;
            continue;
        }
        if (touch_player(mo, lv, p, it, i)) {
            i--;                                    /* 0xDB3F: the index steps back */
            continue;
        }

        /* 0xD58E: window-alien animation frames */
        if (m->timer > 0 && (m->type == 7 || m->type == 8)) {
            cell = win_cell(lv, m);
            f = WIN_FRAME[m->timer % 24] * 9;
            for (c = 0; c < 3; c++) {
                const pw_u8 *t = (m->type == 7) ? mo->win7 : mo->win8;
                l0set(lv, cell + c, t[f + c]);
                l0set(lv, cell + lv->maxx + c, t[f + 3 + c]);
                l0set(lv, cell + 2 * lv->maxx + c, t[f + 6 + c]);
            }
        }
    }

    /* 0xD6FD */
    update_shots(mo, lv, p, it);
}

/* ------------------------------------------------------- drawing (0xB723) */
void pw_monsters_draw(const pw_monsters *mo, pw_u8 *fb, const pw_rect *view,
                      const pw_ctileset *objects, const pw_ctileset *sprites,
                      int cam_x, int cam_y, int page)
{
    int ox;
    int oy;
    int i;
    int s;
    int t;
    int x;
    int y;
    int row;
    const pw_mob *m;

    ox = 12 - cam_x * 8;
    oy = 20 - cam_y * 8;

    /* shots: T tile 35/36 alternating */
    for (s = 0; s < PW_MAX_SHOTS; s++) {
        if (mo->shot_state[s] && 35 + page < objects->count) {
            pw_draw_ctile(fb, view, &objects->tile[35 + page], mo->shot_x[s] * 8 + ox, mo->shot_y[s] * 8 + oy);
        }
    }
    /* burst effect: T tiles 16..19 */
    if (mo->effect && mo->effect + 15 < objects->count &&
        mo->effect_x >= cam_x && mo->effect_x < cam_x + 36 &&
        mo->effect_y >= cam_y && mo->effect_y < cam_y + 17) {
        pw_draw_ctile(fb, view, &objects->tile[mo->effect + 15], mo->effect_x * 8 + ox, mo->effect_y * 8 + oy);
    }
    /* monsters of type 0..6: grid of 16x16 sprites from PW1.12 */
    for (i = 0; i < mo->count; i++) {
        m = &mo->m[i];
        if (m->type < 0 || m->type > 6) continue;
        t = FRAMES[m->type][m->timer % 24];
        x = m->x * 8 + ox;
        y = m->y * 8 + oy - H[m->type] * 8 - 7;
        for (row = 0; row < (H[m->type] > 3 ? 2 : 1); row++) {
            if (t < sprites->count) pw_draw_ctile(fb, view, &sprites->tile[t], x, y);
            if (W[m->type] > 3 && t + 1 < sprites->count) pw_draw_ctile(fb, view, &sprites->tile[t + 1], x + 16, y);
            if (W[m->type] > 5 && t + 2 < sprites->count) pw_draw_ctile(fb, view, &sprites->tile[t + 2], x + 32, y);
            if (W[m->type] > 7 && t + 3 < sprites->count) pw_draw_ctile(fb, view, &sprites->tile[t + 3], x + 48, y);
            t += (W[m->type] - 2) / 2 + 1;
            y += 16;
        }
    }
}

/* Per-frame part of the frame routine (0xB769): the burst advances one step per
 * frame and is cancelled when outside the view. */
void pw_monsters_end_frame(pw_monsters *mo, int cam_x, int cam_y)
{
    if (mo->effect == 0) {
        return;
    }
    if (mo->effect_x < cam_x || mo->effect_x >= cam_x + 36 ||
        mo->effect_y < cam_y || mo->effect_y >= cam_y + 17) {
        mo->effect = 0;
        return;
    }
    if (++mo->effect > 4) {
        mo->effect = 0;
    }
}
