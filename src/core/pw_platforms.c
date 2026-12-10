/*
 * pw_platforms.c - moving platforms, ported from PW1.EXE (see pw_platforms.h).
 *
 * Platforms live in the map itself: every move clears the collision row and
 * the map cells they covered, steps the platform one 8-px cell, then writes the
 * collision row (value 1 = standable) and the platform tiles again. The tile
 * pattern depends on the position's parity because the platform moves in
 * 8-px steps while map tiles are 16 px.
 */
#include <string.h>
#include "pw_platforms.h"

static void gset(pw_level *lv, int col, int row, pw_u8 v)
{
    int h;
    h = 2 * lv->maxy;
    if (col >= 0 && col < 2 * lv->maxx && row >= 0 && row < h) {
        lv->grid[col * h + row] = v;
    }
}

static pw_bool cell_ok(const pw_level *lv, int c)
{
    return c >= 0 && c < lv->maxx * lv->maxy;
}

/* layer0 = tile, layer2 = (layer2 & 0xF0) + mode */
static void stamp(pw_level *lv, int c, int tile, int mode)
{
    if (cell_ok(lv, c)) {
        lv->layer[0][c] = (pw_u8)tile;
        lv->layer[2][c] = (pw_u8)((lv->layer[2][c] & 0xF0) + mode);
    }
}

void pw_platforms_start_level(pw_platforms *pf, const pw_level *lv)
{
    int i;
    memset(pf, 0, sizeof(*pf));
    pf->num_h = lv->num_hplats;
    for (i = 0; i < pf->num_h; i++) {          /* loader, image 0x2DB7 */
        pf->h[i].lo = pf->h[i].x = (pw_s16)lv->hplats[i][0];
        pf->h[i].y = (pw_s16)lv->hplats[i][1];
        pf->h[i].hi = (pw_s16)lv->hplats[i][2];
        pf->h[i].btn_x = (pw_s16)lv->hplats[i][3];
        pf->h[i].btn_y = (pw_s16)lv->hplats[i][4];
        pf->h[i].active = (pw_s16)lv->hplats[i][5];
        pf->h[i].rowbase = (pw_s16)((pf->h[i].y * 2 * lv->maxx) / 4);
    }
    pf->num_v = lv->num_vplats;
    for (i = 0; i < pf->num_v; i++) {          /* loader, image 0x2E8D */
        pf->v[i].x = (pw_s16)lv->vplats[i][0];
        pf->v[i].lo = pf->v[i].y = (pw_s16)lv->vplats[i][1];
        pf->v[i].hi = (pw_s16)lv->vplats[i][2];
        pf->v[i].btn_x = (pw_s16)lv->vplats[i][3];
        pf->v[i].btn_y = (pw_s16)lv->vplats[i][4];
        pf->v[i].active = (pw_s16)lv->vplats[i][5];
    }
}

static pw_bool riding(const pw_platform *q, const pw_player *p)
{
    return q->y + 1 == p->cell_y && q->x - 2 <= p->cell_x && q->x + 7 > p->cell_x;
}

static void move_hplat(pw_platform *q, pw_level *lv, pw_player *p)
{
    pw_bool ride;
    int si;
    int parity;
    int k;

    ride = riding(q, p);
    if (ride) {
        p->squeeze = 1;                         /* DS:8F52 */
    }
    si = q->rowbase + q->x / 2;                 /* computed before the move (as the original) */
    parity = (q->x - q->lo) % 2;
    for (k = 0; k < 7; k++) {
        gset(lv, q->x + k, q->y + 1, 0);
    }
    for (k = -1; k < 5; k++) {
        if (cell_ok(lv, si + k)) {
            lv->layer[2][si + k] = (pw_u8)((lv->layer[2][si + k] & 0xF0) | 1);
        }
    }
    switch (q->dir) {                           /* jump table CS:066A */
    case -1:                                    /* pause after the right end */
        q->dir = 0;
        q->x--;
        break;
    case 0:                                     /* moving left */
        q->x--;
        if (q->x < q->lo) {
            q->dir = 2;
            q->x++;
        }
        if (ride) {
            p->cell_x--;
            p->scr_x -= 8;
        }
        break;
    case 1:                                     /* moving right */
        q->x++;
        if (q->x > q->hi) {
            q->dir = -1;
            q->x--;
        }
        if (ride) {
            p->cell_x++;
            p->scr_x += 8;
        }
        break;
    case 2:                                     /* pause after the left end */
        q->dir = 1;
        q->x++;
        break;
    default:
        q->dir = 0;
        break;
    }
    for (k = 1; k < 7; k++) {
        gset(lv, q->x + k, q->y + 1, 1);
    }
    if (parity) {
        stamp(lv, si, 0x1B, 3);
        stamp(lv, si + 1, 0x00, 2);
        stamp(lv, si + 2, 0x00, 2);
        stamp(lv, si + 3, 0x1D, 3);
    } else {
        stamp(lv, si, 0x14, 3);
        stamp(lv, si + 1, 0x00, 2);
        stamp(lv, si + 2, 0x01, 2);
        stamp(lv, si + 3, 0x15, 3);
    }
}

static void move_vplat(pw_platform *q, pw_level *lv, pw_player *p)
{
    pw_bool ride;
    int si;
    int k;
    int maxx;

    maxx = lv->maxx;
    ride = riding(q, p);
    if (ride) {
        p->busy_anim = 1;                       /* DS:8E84 */
    }
    si = (q->y / 2) * maxx + q->x / 2;
    for (k = 0; k < 7; k++) {
        gset(lv, q->x + k, q->y + 1, 0);
    }
    for (k = 0; k < 4; k++) {
        if (cell_ok(lv, si + k)) lv->layer[2][si + k] = 1;
        if (cell_ok(lv, si + k + maxx)) lv->layer[2][si + k + maxx] = 1;
    }
    switch (q->dir) {                           /* jump table CS:0903, index dir+2 */
    case -2: q->dir = -1; break;                /* pauses at the bottom */
    case -1: q->dir = 0; break;
    case 0:                                     /* moving up */
        q->y--;
        if (q->y < q->lo) {
            q->dir = 3;
            q->y++;
        }
        if (ride) {
            p->cell_y--;
            p->scr_y -= 8;
        }
        break;
    case 1:                                     /* moving down */
        q->y++;
        if (q->y > q->hi) {
            q->dir = -2;
            q->y--;
        }
        break;
    case 2: q->dir = 1; break;                  /* pauses at the top */
    case 3: q->dir = 2; break;
    default: break;
    }
    for (k = 2; k < 7; k++) {
        gset(lv, q->x + k, q->y + 1, 1);
    }
    si = (q->y / 2) * maxx + q->x / 2;          /* recomputed after the move */
    if ((q->y + 1 - q->lo) % 2) {
        stamp(lv, si, 0x1B, 3);
        stamp(lv, si + 1, 0x00, 2);
        stamp(lv, si + 2, 0x00, 2);
        stamp(lv, si + 3, 0x1D, 3);
    } else {
        stamp(lv, si, 0x28, 3);
        stamp(lv, si + 1, 0x29, 3);
        stamp(lv, si + 2, 0x29, 3);
        stamp(lv, si + 3, 0x2A, 3);
        si += maxx;
        stamp(lv, si, 0x2B, 3);
        stamp(lv, si + 1, 0x2C, 3);
        stamp(lv, si + 2, 0x2C, 3);
        stamp(lv, si + 3, 0x2D, 3);
    }
}

void pw_platforms_move(pw_platforms *pf, pw_level *lv, pw_player *p)
{
    int i;

    pf->sfx = 0;
    p->squeeze = 0;
    if (++pf->tick < 2) {
        return;
    }
    p->busy_anim = 0;
    pf->tick = 0;
    for (i = 0; i < pf->num_h; i++) {
        if (pf->h[i].active) {
            move_hplat(&pf->h[i], lv, p);
        }
    }
    for (i = 0; i < pf->num_v; i++) {
        if (pf->v[i].active) {
            move_vplat(&pf->v[i], lv, p);
        }
    }
}

/* f_0E1B8(idx, limit): remove entry idx from the animated-cell list and
 * renumber the window aliens that point past it. (The platforms' own stored
 * indices are NOT renumbered in the original either.) */
static void anim_remove(pw_level *lv, int idx)
{
    int i;
    if (idx < 0 || idx >= lv->num_switches) {
        return;
    }
    for (i = idx + 1; i < lv->num_switches; i++) {
        lv->switches[i - 1] = lv->switches[i];
    }
    lv->num_switches--;
    /* TODO when monsters are ported: decrement the anim index of type-7 monsters above idx */
}

static pw_bool toggle(pw_platform *q, pw_level *lv, int col, int row, int anim_ctr)
{
    int c;
    if (q->btn_y != row || (q->btn_x != col && q->btn_x - 1 != col && q->btn_x + 1 != col)) {
        return PW_FALSE;
    }
    c = (q->btn_y / 2) * lv->maxx + (q->btn_x + 1) / 2;
    if (q->active) {
        anim_remove(lv, q->anim_idx);
        if (cell_ok(lv, c)) lv->layer[0][c] = 0x14;
    }
    q->active ^= 1;
    if (q->active && lv->num_switches < PW_MAX_SWITCHES) {
        lv->switches[lv->num_switches] = (pw_u16)c;
        if (cell_ok(lv, c)) lv->layer[0][c] = (pw_u8)(anim_ctr + 0x14);
        q->anim_idx = (pw_s16)lv->num_switches;
        lv->num_switches++;
    }
    return PW_TRUE;
}

pw_bool pw_platforms_button(pw_platforms *pf, pw_level *lv, int col, int row, int anim_ctr)
{
    int i;
    for (i = 0; i < pf->num_h; i++) {
        if (toggle(&pf->h[i], lv, col, row, anim_ctr)) {
            return PW_TRUE;                     /* the original skips the vplats then */
        }
    }
    for (i = 0; i < pf->num_v; i++) {
        if (pf->final_buttons && (i == 0 || i == 1) && pf->v[i].btn_y == row &&
            (pf->v[i].btn_x == col || pf->v[i].btn_x - 1 == col || pf->v[i].btn_x + 1 == col)) {
            pf->ending = 1 + i;                 /* PW3 0xB2B9: C6 or C5, then the game ends */
            return PW_TRUE;
        }
        if (toggle(&pf->v[i], lv, col, row, anim_ctr)) {
            return PW_TRUE;
        }
    }
    return PW_FALSE;
}
