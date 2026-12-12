// pw_level.c - reading a level file (see pw_level.h).
#include <string.h>
#include "pw_level.h"
#include "pw_bytes.h"
#include "pw_arena.h"

// Reads little-endian words from a buffer; past the end it gives 0 and
// clears ok, so the caller can check once at the end.
typedef struct {
    const uint8_t *p;
    const uint8_t *end;
    bool ok;
} reader;

static int read_word(reader *r)
{
    if (r->end - r->p < 2) {
        r->ok = false;
        return 0;
    }
    int v = pw_read_u16_le(r->p);
    r->p += 2;
    return v;
}

// Run-length data: a word giving the length in bytes, then (count, value)
// pairs. Fills out (out_size bytes, the rest set to 0) and skips any pairs
// that do not fit.
static void read_rle(reader *r, uint8_t *out, int out_size)
{
    int length = read_word(r);
    int used = 0;
    int pos = 0;

    memset(out, 0, out_size);
    while (used < length && pos < out_size) {
        if (r->end - r->p < 2) {
            r->ok = false;
            return;
        }
        int count = r->p[0];
        uint8_t value = r->p[1];
        r->p += 2;
        used += 2;
        for (; count > 0 && pos < out_size; count--) {
            out[pos++] = value;
        }
    }
    if (used < length) {
        r->p += length - used;       // pairs left over once out is full
    }
}

// Each table starts with a word giving its number of entries.
// Returns false if there are more than the original allowed.
static bool read_count(reader *r, int *count, int limit)
{
    *count = read_word(r);
    return *count <= limit;
}

bool pw_level_parse(pw_level *lv, const uint8_t *src, int len)
{
    reader r = { .p = src, .end = src + len, .ok = true };

    memset(lv, 0, sizeof(*lv));
    lv->width      = read_word(&r);
    lv->height     = read_word(&r);
    lv->unknown_2  = read_word(&r);
    lv->back_set   = read_word(&r);
    lv->tile_set   = read_word(&r);
    lv->backdrop   = read_word(&r);
    lv->palette    = read_word(&r);
    lv->start_x    = read_word(&r);
    lv->start_y    = read_word(&r);
    lv->exit_x     = read_word(&r);
    lv->exit_y     = read_word(&r);
    if (!r.ok || 2 * lv->width > PW_MAX_GRID_W || 2 * lv->height > PW_MAX_GRID_H) {
        return false;                // the original: "Maxx or Maxy too big"
    }

    if (!read_count(&r, &lv->num_monsters, PW_MAX_MONSTERS)) return false;
    for (int i = 0; i < lv->num_monsters; i++) {
        pw_level_monster *m = &lv->monsters[i];
        m->x = read_word(&r);
        m->y = read_word(&r);
        m->type = read_word(&r);
    }
    if (!read_count(&r, &lv->num_drips, PW_MAX_SMALL)) return false;
    for (int i = 0; i < lv->num_drips; i++) {
        pw_level_drip *d = &lv->drips[i];
        d->x = read_word(&r);
        d->top = read_word(&r);
        d->bottom = read_word(&r);
    }
    for (int dir = 0; dir < 2; dir++) {           // horizontal, then vertical platforms
        int *count = dir == 0 ? &lv->num_hplats : &lv->num_vplats;
        pw_level_platform *list = dir == 0 ? lv->hplats : lv->vplats;
        if (!read_count(&r, count, PW_MAX_SMALL)) return false;
        for (int i = 0; i < *count; i++) {
            list[i].x = read_word(&r);
            list[i].y = read_word(&r);
            list[i].end = read_word(&r);
            list[i].button_x = read_word(&r);
            list[i].button_y = read_word(&r);
            list[i].active = read_word(&r);
        }
    }
    if (!read_count(&r, &lv->num_trucks, PW_MAX_SMALL)) return false;
    for (int i = 0; i < lv->num_trucks; i++) {
        pw_level_truck *t = &lv->trucks[i];
        t->x_min = read_word(&r);
        t->y = read_word(&r);
        t->x_max = read_word(&r);
    }
    if (!read_count(&r, &lv->num_warps, PW_MAX_SMALL)) return false;
    for (int i = 0; i < lv->num_warps; i++) {
        pw_level_warp *w = &lv->warps[i];
        w->x1 = read_word(&r);
        w->y1 = read_word(&r);
        w->x2 = read_word(&r);
        w->y2 = read_word(&r);
    }
    if (!read_count(&r, &lv->num_switches, PW_MAX_SWITCHES)) return false;
    for (int i = 0; i < lv->num_switches; i++) {
        lv->switches[i] = (uint16_t)read_word(&r);
    }
    if (!r.ok) return false;

    // Each window alien adds its map cell to the switch list, so its
    // animation is redrawn every frame.
    for (int i = 0; i < lv->num_monsters; i++) {
        const pw_level_monster *m = &lv->monsters[i];
        lv->monster_anim[i] = -1;
        if (m->type == 7 && lv->num_switches < PW_MAX_SWITCHES) {
            lv->monster_anim[i] = lv->num_switches;
            lv->switches[lv->num_switches++] = (uint16_t)((m->y / 2) * lv->width + m->x / 2);
        }
    }

    // Replacement groups: a count, then that many tile bytes and mode bytes.
    static const int group_limit[4] = { 16, 16, 16, 160 };
    for (int g = 0; g < 4; g++) {
        int n = read_word(&r);
        if (n > group_limit[g] || r.end - r.p < 2 * n) {
            return false;            // the original: "Bonus too big"
        }
        lv->repl_count[g] = n;
        memcpy(lv->repl_tile[g], r.p, n);
        memcpy(lv->repl_mode[g], r.p + n, n);
        r.p += 2 * n;
    }

    if (!read_count(&r, &lv->num_breaks, PW_MAX_BREAKS)) return false;
    for (int i = 0; i < lv->num_breaks; i++) {
        lv->breaks[i] = (uint16_t)read_word(&r);
    }

    int cells = lv->width * lv->height;
    for (int i = 0; i < 3; i++) {
        lv->layer[i] = pw_arena_alloc(cells);
        if (lv->layer[i] == NULL) {
            return false;
        }
        read_rle(&r, lv->layer[i], cells);
    }
    int grid_h = 2 * lv->height;
    lv->grid = pw_arena_alloc(cells * 4);
    if (lv->grid == NULL) {
        return false;
    }
    for (int col = 0; col < 2 * lv->width; col++) {
        read_rle(&r, lv->grid + col * grid_h, grid_h);
    }
    return r.ok;
}
