/*
 * pw_player.c - player movement, a line-by-line port of PW1.EXE.
 *
 * Collision grid values (level grid, 8-px cells): 0 empty, 1 ladder,
 * 2 solid wall, 3 and 4 ramps, >=5 not standable. The player is 3 cells
 * wide (cell_x .. cell_x+2) and 5 cells tall (cell_y-5 .. cell_y-1);
 * cell_y is the row the feet stand on.
 *
 * Image offsets in the comments refer to the unpacked PW1.EXE.
 */
#include <string.h>
#include "pw_player.h"

/* Walk cycle tables DS:0438 (left) and DS:044A (right): both 2..7 */
static const pw_s16 k_walk[6] = { 2, 3, 4, 5, 6, 7 };

#define FRAME_STAND        0
#define FRAME_THROW        8
#define FRAME_CLIMB        9
#define FRAME_LAND        10   /* DS:045C */
#define FRAME_JUMP_UP     11
#define FRAME_FALL        12   /* DS:0460 */

/* Grid lookup. Columns are stored column-major: grid[col * 2*maxy + row].
 * The original reads outside the map without checks; we return "wall" left
 * and right of the map and "empty" above and below it. */
static int G(const pw_level *lv, int col, int row)
{
    int w;
    int h;
    w = 2 * lv->maxx;
    h = 2 * lv->maxy;
    if (col < 0 || col >= w) {
        return 2;
    }
    if (row < 0 || row >= h) {
        return 0;
    }
    return lv->grid[col * h + row];
}

static void sfx(pw_player_events *ev, int id)
{
    if (ev->num_sfx < 4) {
        ev->sfx[ev->num_sfx++] = id;
    }
}

void pw_player_spawn(pw_player *p, const pw_level *lv)
{
    int max;

    memset(p, 0, sizeof(*p));
    /* load_level(): camera = start - (18,10), clamped to the map (image 0x2BBE..0x2C35) */
    p->cam_x = (pw_s16)(lv->start_x - 18);
    max = 2 * lv->maxx - 38;
    if (p->cam_x > max) p->cam_x = (pw_s16)max;
    if (p->cam_x < 0) p->cam_x = 0;
    p->cam_y = (pw_s16)(lv->start_y - 10);
    max = 2 * lv->maxy - 18;
    if (p->cam_y > max) p->cam_y = (pw_s16)max;
    if (p->cam_y < 0) p->cam_y = 0;

    /* screen position (image 0x2C38..0x2C5E) */
    p->scr_x = (pw_s16)((lv->start_x - p->cam_x) * 8 + 12);
    p->scr_y = (pw_s16)((lv->start_y - p->cam_y) * 8 + 20 + 8);

    /* cell position from screen position (f_03693, image 0x375A..0x377B) */
    p->cell_x = (pw_s16)((p->scr_x - 12) / 8 + p->cam_x - 1);
    p->cell_y = (pw_s16)((p->scr_y - 19) / 8 + p->cam_y);

    p->prev_scr_x = p->scr_x;
    p->prev_scr_y = p->scr_y;
    p->frame = FRAME_STAND;
    p->jump_ctr = 10;
    /* main loop prologue (image 0xBC29..0xBC5D) */
    p->right_step = -1;
    p->left_step = -1;
    p->idle_ctr = 3;
    p->climb_phase = 0;
    p->facing_left = 1;                 /* level start (f_03693): DS:84B2 = 1, facing left */
}

void pw_player_update(pw_player *p, const pw_level *lv, const pw_player_input *in,
                      pw_player_events *ev)
{
    int ground;
    int si;
    int v;
    int r;
    int di;

    memset(ev, 0, sizeof(*ev));

    /* 0xBE05: remember last screen position */
    p->prev_scr_x = p->scr_x;
    p->prev_scr_y = p->scr_y;

    /* 0xBE11: what are we standing on? columns x+1, then x+2, at the foot row */
    ground = 0;
    si = p->cell_x + 1;
    v = G(lv, si, p->cell_y);
    if (v != 0 && v < 5) {
        ground = v;
    } else {
        si++;
        v = G(lv, si, p->cell_y);
        if (v != 0 && v < 5) {
            ground = v;
        }
    }

    /* 0xBEB2: PgUp / PgDn shift the camera's look offset */
    if (in->look_up) {
        p->look = (pw_s8)(p->look + 8);
        if (p->look > 0x20) p->look = 0x20;
    }
    if (in->look_down) {
        p->look = (pw_s8)(p->look - 8);
        if (p->look < -0x20) p->look = -0x20;
    }

    if (in->jump || p->jump_buf) {
        /* ---------------------------------------------- 0xBEF3: jump / climb up */
        p->look = 0;
        if (p->jump_buf) {
            p->jump_buf--;
        }
        p->idle_ctr = 0;
        if ((ground == 1 && G(lv, si, p->cell_y - 2) == 1) ||
            (G(lv, si, p->cell_y - 1) == 1 && G(lv, si, p->cell_y - 3) == 1)) {
            /* 0xBF5D: on a ladder: climb, flipping the sprite every 2nd step */
            if (++p->climb_phase >= 2) {
                p->facing_left ^= 1;
                p->climb_phase = 0;
            }
            p->frame = FRAME_CLIMB;
            p->jump_ctr = 0;
        } else if (ground != 0) {
            /* 0xBF86: standing: start a jump */
            if (!p->busy_anim) p->frame = FRAME_LAND;
            p->jump_ctr = 0;
        } else {
            /* 0xBF9B: in the air */
            if (!p->busy_anim) p->frame = (p->jump_ctr < 10) ? FRAME_JUMP_UP : FRAME_FALL;
        }

        if (p->jump_ctr < 10) {
            /* 0xBFC1: rising */
            if (p->jump_ctr == 0) {
                if (p->frame == FRAME_CLIMB) {
                    if (p->climb_phase) {           /* climbs every other frame */
                        p->scr_y += 8;
                        p->cell_y++;
                    }
                } else {
                    sfx(ev, PW_SFX_JUMP);
                }
            }
            p->scr_y -= 8;                          /* 0xBFE8: one cell up */
            p->cell_y--;
            for (di = p->cell_x; di < p->cell_x + 3; di++) {
                if (G(lv, di, p->cell_y - 5) == 2) { /* 0xC012: head hits a wall */
                    p->scr_y += 8;
                    if (p->jump_ctr < 10) p->jump_ctr = 16;
                    p->cell_y++;
                    sfx(ev, PW_SFX_BUMP_HEAD);
                    break;
                }
            }
        } else {
            /* 0xC03F: jump used up: fall */
            p->idle_ctr = 0;
            p->scr_y += 8;
            p->cell_y++;
            p->look = (pw_s8)0xF0;
            if (!p->busy_anim) p->frame = FRAME_FALL;
        }
    } else {
        /* ------------------------------------------------ 0xC069: no jump key */
        p->jump_ctr = 10;
        if (ground == 0 || (in->down && ground == 1)) {
            /* 0xC088: falling, or climbing down a ladder */
            p->look = 0x10;
            if ((ground == 1 || G(lv, si, p->cell_y + 1) == 1) &&
                (G(lv, si, p->cell_y - 1) == 1 || G(lv, si, p->cell_y - 2) == 1)) {
                /* 0xC0E0: ladder */
                if (++p->climb_phase >= 2) {
                    p->climb_phase = 0;
                    p->facing_left ^= 1;
                }
                p->frame = FRAME_CLIMB;
            } else if (!p->busy_anim) {
                p->frame = FRAME_FALL;               /* 0xC0FD */
            }
            /* 0xC10A: don't fall into walls */
            if (G(lv, p->cell_x, p->cell_y - 1) == 2) {
                p->cell_x++;
                p->scr_x += 8;
            }
            if (G(lv, p->cell_x + 3, p->cell_y - 1) == 2) {
                p->cell_x--;
                p->scr_x -= 8;
            }
            /* 0xC153: move down one cell */
            if (!(p->frame == FRAME_LAND && p->climb_phase != 0)) {
                p->scr_y += 8;
                p->cell_y++;
            }
        }
    }

    /* 0xC169 */
    p->jump_ctr++;
    if (p->jump_ctr >= 17) {
        p->jump_ctr = 16;
    }

    /* 0xC17B: idle animation */
    if (!in->left && !in->right && !in->jump && !in->down && ground != 0) {
        p->idle_ctr++;
        if (p->idle_ctr > 26 && p->frame != FRAME_THROW) {
            p->idle_face ^= 1;
            p->idle_ctr = 0;
            if (p->frame != FRAME_CLIMB) {
                p->frame = FRAME_STAND;
            }
        } else if (p->frame > 1 && p->frame < 8) {
            p->frame = FRAME_STAND;
        } else if (p->frame == FRAME_FALL) {
            p->frame = FRAME_LAND;
        } else if (p->frame == FRAME_LAND && p->idle_ctr >= 4) {
            p->frame = FRAME_STAND;
        }
    }

    /* 0xC221: walk left */
    if (in->left) {
        p->idle_ctr = 0;
        p->scr_x -= 8;
        p->cell_x--;
        p->facing_left = 1;
        p->right_step = -1;
        if (++p->left_step > 5) p->left_step = 0;
        if (G(lv, p->cell_x + 3, p->cell_y + 1) == 4) {     /* ramp down */
            p->cell_y++;
            p->scr_y += 8;
            p->frame = k_walk[p->left_step];
        }
        for (r = p->cell_y - 5; r < p->cell_y; r++) {
            if (G(lv, p->cell_x, r) == 2) {                 /* wall: step back */
                p->cell_x++;
                p->scr_x += 8;
                goto left_done;
            }
        }
        if (G(lv, p->cell_x + 1, p->cell_y - 1) == 3) {     /* ramp up */
            p->cell_y--;
            p->scr_y -= 8;
            p->frame = k_walk[p->left_step];
        }
left_done:
        if (p->prev_scr_y == p->scr_y) {
            p->frame = k_walk[p->left_step];
        }
    }

    /* 0xC305: walk right */
    if (in->right) {
        p->scr_x += 8;
        p->cell_x++;
        p->idle_ctr = 0;
        p->facing_left = 0;
        p->left_step = -1;
        if (++p->right_step > 5) p->right_step = 0;
        if (G(lv, p->cell_x + 2, p->cell_y - 1) == 4) {     /* ramp up */
            p->cell_y--;
            p->scr_y -= 8;
            p->frame = k_walk[p->right_step];
        } else if (G(lv, p->cell_x, p->cell_y + 1) == 3) {  /* ramp down */
            p->cell_y++;
            p->scr_y += 8;
            p->frame = k_walk[p->right_step];
        }
        for (r = p->cell_y - 5; r < p->cell_y; r++) {
            if (G(lv, p->cell_x + 3, r) == 2) {             /* wall: step back */
                p->cell_x--;
                p->scr_x -= 8;
                break;
            }
        }
        if (p->prev_scr_y == p->scr_y) {
            p->frame = k_walk[p->right_step];
        }
    }

    /* 0xC3EF: squeeze out of walls on both sides */
    if (p->squeeze) {
        di = p->cell_x + 3;                 /* computed once, as in the original */
        for (r = p->cell_y - 5; r < p->cell_y; r++) {
            if (G(lv, p->cell_x, r) == 2) {
                p->cell_x++;
                p->scr_x += 8;
            }
            if (G(lv, di, r) == 2) {
                p->cell_x--;
                p->scr_x -= 8;
            }
        }
    }

    /* 0xC455: footsteps */
    if (p->frame == 2 || p->frame == 5) {
        sfx(ev, PW_SFX_FOOTSTEP);
    }

    /* 0xC46B: exit door (header words 9/10 = exit cell) + Enter */
    if (lv->unknown_9 + 2 >= p->cell_x && lv->unknown_9 - 2 <= p->cell_x &&
        lv->unknown_10 + 7 >= p->cell_y && lv->unknown_10 + 5 <= p->cell_y && in->enter) {
        ev->at_exit = PW_TRUE;
    }

    /* 0xC4C3: below the bottom of the map = dead */
    if (2 * lv->maxy - 1 < p->cell_y) {
        ev->fell_off = PW_TRUE;
        sfx(ev, PW_SFX_FALL_DEAD);
    }
}

void pw_player_camera(pw_player *p, const pw_level *lv)
{
    /* image 0xB584..0xB5FC: keep the player between x 140..148, y 88..112 (+look) */
    if (p->cam_x > 0 && p->scr_x < 0x8C) {
        p->cam_x--;
        p->scr_x += 8;
    } else if (2 * lv->maxx - 37 > p->cam_x && p->scr_x > 0x94) {
        p->cam_x++;
        p->scr_x -= 8;
    }
    if (p->cam_y > 0 && p->look + 0x58 > p->scr_y) {
        p->cam_y--;
        p->scr_y += 8;
    } else if (2 * lv->maxy - 17 > p->cam_y && p->look + 0x70 < p->scr_y) {
        p->cam_y++;
        p->scr_y -= 8;
    }
}

int pw_player_sprite(const pw_player *p)
{
    /* image 0xBAA3: frame 1 uses the idle facing, others the walking facing */
    int left;
    left = (p->frame == 1) ? p->idle_face : p->facing_left;
    return p->frame + (left ? 13 : 0);
}
