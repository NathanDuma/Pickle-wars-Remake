/*
 * pw_level.c - level parser (port of load_level(), PW1.EXE image 0x28BD).
 */
#include <string.h>
#include "pw_level.h"
#include "pw_bytes.h"
#include "pw_arena.h"

typedef struct {
    const pw_u8 *p;
    const pw_u8 *end;
    pw_bool ok;
} reader;

static pw_u16 rd_u16(reader *r)
{
    pw_u16 v;
    if (r->p + 2 > r->end) {
        r->ok = PW_FALSE;
        return 0;
    }
    v = pw_read_u16_le(r->p);
    r->p += 2;
    return v;
}

static void rd_words(reader *r, pw_u16 *dst, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        dst[i] = rd_u16(r);
    }
}

/* Original: image 0x2668. u16 byte length, then (count, value) pairs. */
static void rd_rle(reader *r, pw_u8 *dst, pw_u32 out_size)
{
    pw_u16 length;
    pw_u32 used;
    pw_u32 out;
    pw_u8 count;
    pw_u8 value;

    length = rd_u16(r);
    used = 0;
    out = 0;
    memset(dst, 0, out_size);
    while (used < length && out < out_size) {
        if (r->p + 2 > r->end) {
            r->ok = PW_FALSE;
            return;
        }
        count = r->p[0];
        value = r->p[1];
        r->p += 2;
        used += 2;
        while (count > 0 && out < out_size) {
            dst[out++] = value;
            count--;
        }
    }
    if (used < length) {                 /* output full: skip unread pairs */
        r->p += length - used;
    }
}

static pw_bool rd_table(reader *r, pw_u16 *count, pw_u16 *dst, int limit, int words)
{
    *count = rd_u16(r);
    if (*count > limit) {
        return PW_FALSE;
    }
    rd_words(r, dst, *count * words);
    return r->ok;
}

pw_bool pw_level_parse(pw_level *lv, const pw_u8 *src, pw_u32 len)
{
    reader r;
    pw_u16 n;
    pw_u16 limits[4];
    pw_u32 cells;
    int i;

    limits[0] = 16; limits[1] = 16; limits[2] = 16; limits[3] = 160;
    memset(lv, 0, sizeof(*lv));
    r.p = src;
    r.end = src + len;
    r.ok = PW_TRUE;

    lv->maxx = rd_u16(&r);
    lv->maxy = rd_u16(&r);
    lv->unknown_2 = rd_u16(&r);
    lv->back_set = rd_u16(&r);
    lv->tile_set = rd_u16(&r);
    lv->backdrop = rd_u16(&r);
    lv->palette = rd_u16(&r);
    lv->start_x = rd_u16(&r);
    lv->start_y = rd_u16(&r);
    lv->unknown_9 = rd_u16(&r);
    lv->unknown_10 = rd_u16(&r);
    if (!r.ok || 2 * lv->maxx > 222 || 2 * lv->maxy > 138) {
        return PW_FALSE;                 /* "Maxx or Maxy too big" */
    }

    if (!rd_table(&r, &lv->num_monsters, &lv->monsters[0][0], PW_MAX_MONSTERS, 3)) return PW_FALSE;
    if (!rd_table(&r, &lv->num_drips,    &lv->drips[0][0],    PW_MAX_SMALL, 3))    return PW_FALSE;
    if (!rd_table(&r, &lv->num_hplats,   &lv->hplats[0][0],   PW_MAX_SMALL, 6))    return PW_FALSE;
    if (!rd_table(&r, &lv->num_vplats,   &lv->vplats[0][0],   PW_MAX_SMALL, 6))    return PW_FALSE;
    if (!rd_table(&r, &lv->num_trucks,   &lv->trucks[0][0],   PW_MAX_SMALL, 3))    return PW_FALSE;
    if (!rd_table(&r, &lv->num_warps,    &lv->warps[0][0],    PW_MAX_SMALL, 4))    return PW_FALSE;
    if (!rd_table(&r, &lv->num_switches, lv->switches,        PW_MAX_SWITCHES, 1)) return PW_FALSE;

    /* image 0x3090: every type-7 monster (window alien) adds its cell
     * (y/2)*maxx + x/2 to the animated-cell list */
    for (i = 0; i < lv->num_monsters; i++) {
        lv->monster_anim[i] = -1;
        if (lv->monsters[i][2] == 7 && lv->num_switches < PW_MAX_SWITCHES) {
            lv->monster_anim[i] = (pw_s16)lv->num_switches;
            lv->switches[lv->num_switches++] =
                (pw_u16)((lv->monsters[i][1] / 2) * lv->maxx + lv->monsters[i][0] / 2);
        }
    }

    /* replacement groups: count, count tile bytes, count mode bytes */
    for (i = 0; i < 4; i++) {
        n = rd_u16(&r);
        if (n > limits[i] || r.p + 2u * n > r.end) {
            return PW_FALSE;                 /* "Bonus too big" */
        }
        lv->repl_count[i] = n;
        memcpy(lv->repl_tile[i], r.p, n);
        memcpy(lv->repl_mode[i], r.p + n, n);
        r.p += 2u * n;
    }
    if (!rd_table(&r, &lv->num_breaks, lv->breaks, PW_MAX_BREAKS, 1)) return PW_FALSE;

    cells = (pw_u32)lv->maxx * lv->maxy;
    for (i = 0; i < 3; i++) {
        lv->layer[i] = (pw_u8 *)pw_arena_alloc(cells);
        if (lv->layer[i] == NULL) {
            return PW_FALSE;
        }
        rd_rle(&r, lv->layer[i], cells);
    }
    lv->grid = (pw_u8 *)pw_arena_alloc(cells * 4u);
    if (lv->grid == NULL) {
        return PW_FALSE;
    }
    for (i = 0; i < 2 * lv->maxx; i++) {
        rd_rle(&r, lv->grid + (pw_u32)i * 2u * lv->maxy, 2u * lv->maxy);
    }
    return r.ok;
}
