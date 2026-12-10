/*
 * pw_world.c - level + asset loading and static drawing.
 */
#include <string.h>
#include "pw_world.h"
#include "pw_lang.h"
#include "pw_festive.h"
#include "pw_spr.h"
#include "pw_bytes.h"
#include "pw_arena.h"
#include "../platform/platform.h"

static int s_levels[PW_MAX_LEVELS];
static int s_num_levels;

/* "PW1.ARC/PW1.S3" -> episode 1, number 3.  "PW.ARC/PW2.S14" -> 2, 14. */
static pw_bool level_id(const char *name, int *episode, int *number)
{
    const char *slash;
    const char *p;
    int n;

    slash = strchr(name, '/');
    if (slash == NULL || strncmp(slash + 1, "PW", 2) != 0) {
        return PW_FALSE;
    }
    p = slash + 3;
    if (*p < '1' || *p > '3' || p[1] != '.' || p[2] != 'S') {
        return PW_FALSE;
    }
    *episode = *p - '0';
    p += 3;
    if (*p < '0' || *p > '9') {
        return PW_FALSE;
    }
    n = 0;
    while (*p >= '0' && *p <= '9') {
        n = n * 10 + (*p - '0');
        p++;
    }
    if (*p != '\0') {
        return PW_FALSE;
    }
    *number = n;
    return PW_TRUE;
}

static int level_key(int asset)
{
    int e;
    int n;
    e = 0;
    n = 0;
    level_id(Platform_AssetName(asset), &e, &n);
    return e * 100 + n;
}

/* f_027F4: which player sprite set (.10 or .11) a level uses (DS:0414 in PW1,
 * DS:040C in PW2/PW3), from the switch at the start of each level. */
int pw_world_player_set(int episode, int number)
{
    /* PW3: levels 0..13 from its jump table, later levels use .10 */
    static const signed char k_pw3[14] = { 1, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0, 1 };

    if (episode == 1) return number >= 7 ? 1 : 0;        /* 0..6 -> .10 */
    if (episode == 2) return number <= 7 ? 1 : 0;        /* 0..7 -> .11 */
    return (number >= 0 && number < 14) ? k_pw3[number] : 0;
}

int pw_world_mails_per_level(int episode)
{
    return episode == 1 ? 6 : 4;                         /* DS:02FA capped at 5 / 3 */
}

/* f_028BD (0x3297): the .15 file is read as lines; level n uses its block of
 * mails x 14 lines (84 in PW1, 56 in PW2/PW3) when the file is long enough,
 * otherwise PW1 uses lines 84..167 (PW2/PW3 do something odd that their
 * files never need), otherwise nothing. */
static void load_mail(pw_world *w, int idx)
{
    pw_u8 *raw;
    pw_u32 len;
    pw_u32 i;
    int line;
    int col;
    int first;
    int count;
    int block;

    memset(w->mail, 0, sizeof(w->mail));
    raw = pw_asset_load(idx, &len);
    if (raw == NULL) {
        return;
    }
    count = 0;
    for (i = 0; i < len; i++) {
        if (raw[i] == '\n') count++;
    }
    if (len > 0 && raw[len - 1] != '\n') count++;
    block = pw_world_mails_per_level(w->episode) * 14;
    if ((w->number + 1) * block - 1 <= count) {
        first = w->number * block;
    } else if (count >= PW_MAIL_LINES - 1 && w->episode == 1) {
        first = PW_MAIL_LINES;
    } else {
        return;
    }
    line = 0;
    col = 0;
    for (i = 0; i < len; i++) {
        if (raw[i] == '\n') {
            line++;
            col = 0;
            continue;
        }
        if (raw[i] == '\r' || line < first || line >= first + block) {
            continue;
        }
        if (col < PW_MAIL_LINE_LEN - 1) {
            w->mail[line - first][col++] = (char)raw[i];
        }
    }
}

int pw_world_list_levels(void)
{
    int i;
    int j;
    int n;
    int e;
    int num;
    int tmp;

    s_num_levels = 0;
    n = Platform_AssetCount();
    for (i = 0; i < n && s_num_levels < PW_MAX_LEVELS; i++) {
        if (level_id(Platform_AssetName(i), &e, &num)) {
            s_levels[s_num_levels++] = i;
        }
    }
    for (i = 1; i < s_num_levels; i++) {          /* play order */
        tmp = s_levels[i];
        j = i - 1;
        while (j >= 0 && level_key(s_levels[j]) > level_key(tmp)) {
            s_levels[j + 1] = s_levels[j];
            j--;
        }
        s_levels[j + 1] = tmp;
    }
    return s_num_levels;
}

int pw_world_level_count(void)
{
    return s_num_levels;
}

const char *pw_world_level_name(int index)
{
    if (index < 0 || index >= s_num_levels) {
        return "";
    }
    return Platform_AssetName(s_levels[index]);
}

int pw_asset_find2(const char *entry, const char *arc_a, const char *arc_b)
{
    char name[64];
    int idx;

    name[0] = '\0';
    pw_strcat(name, arc_a, sizeof(name));
    pw_strcat(name, "/", sizeof(name));
    pw_strcat(name, entry, sizeof(name));
    idx = Platform_AssetFind(name);
    if (idx >= 0 || arc_b == NULL) {
        return idx;
    }
    name[0] = '\0';
    pw_strcat(name, arc_b, sizeof(name));
    pw_strcat(name, "/", sizeof(name));
    pw_strcat(name, entry, sizeof(name));
    return Platform_AssetFind(name);
}

pw_u8 *pw_asset_load(int idx, pw_u32 *len)
{
    pw_u8 *buf;
    if (idx < 0) {
        return NULL;
    }
    *len = Platform_AssetSize(idx);
    buf = (pw_u8 *)pw_arena_alloc(*len);
    if (buf != NULL) {
        Platform_LoadAsset(idx, buf, *len);
    }
    return buf;
}

pw_u8 *pw_asset_load_page(int idx)
{
    pw_u32 mark;
    pw_u32 len;
    pw_u8 *page;
    pw_u8 *raw;

    if (idx < 0) {
        return NULL;
    }
    page = (pw_u8 *)pw_arena_alloc(PW_SCREEN_W * PW_SCREEN_H);
    if (page == NULL) {
        return NULL;
    }
    mark = pw_arena_mark();
    raw = pw_asset_load(idx, &len);
    if (raw != NULL) {
        pw_spr_decode(raw, len, page);
    }
    pw_arena_release(mark);
    return page;
}

static void make_name(char *dst, int max, const char *a, int n, const char *b)
{
    dst[0] = '\0';
    pw_strcat(dst, a, max);
    pw_strcat_int(dst, n, max);
    pw_strcat(dst, b, max);
}

static pw_bool load_ctiles(pw_ctileset *set, int idx)
{
    pw_u32 len;
    pw_u8 *raw;
    set->count = 0;
    raw = pw_asset_load(idx, &len);
    return raw != NULL && pw_ctileset_parse(set, raw, len);
}

pw_bool pw_world_load(pw_world *w, int index)
{
    char entry[32];
    const char *arc_a;
    const char *arc_b;
    const char *mis;
    const char *prefix;
    int idx;
    pw_u32 len;
    pw_u8 *raw;

    pw_arena_reset();
    memset(w, 0, sizeof(*w));
    if (index < 0 || index >= s_num_levels) {
        return PW_FALSE;
    }
    level_id(Platform_AssetName(s_levels[index]), &w->episode, &w->number);
    if (w->episode == 1) {
        arc_a = "PW1.ARC"; arc_b = "PW.ARC"; mis = "PW1.MIS"; prefix = "PW1.";
    } else {
        arc_a = "PW.ARC"; arc_b = "PW1.ARC"; mis = "PW.MIS"; prefix = "PW.";
    }

    raw = pw_asset_load(s_levels[index], &len);
    if (raw == NULL || !pw_level_parse(&w->lv, raw, len)) {
        return PW_FALSE;
    }
    w->hud = pw_asset_load_page(pw_asset_find2("STATIC.SPR", arc_a, arc_b));
    make_name(entry, sizeof(entry), "BACK", w->lv.back_set, ".SPR");
    w->back = pw_asset_load_page(pw_asset_find2(entry, arc_a, arc_b));
    make_name(entry, sizeof(entry), "DROP", w->lv.backdrop, ".SPR");
    w->drop = pw_asset_load_page(pw_asset_find2(entry, arc_a, arc_b));

    make_name(entry, sizeof(entry), w->episode == 1 ? "PW1.T" : "PW.T", w->lv.tile_set, ".CT");
    idx = pw_asset_find2(entry, arc_a, NULL);
    if (idx < 0) {
        make_name(entry, sizeof(entry), "PW.T", w->lv.tile_set, ".CT");
        idx = pw_asset_find2(entry, "PW.ARC", NULL);
    }
    load_ctiles(&w->objects, idx);
    w->player_set = pw_world_player_set(w->episode, w->number);
    load_ctiles(&w->player, pw_asset_find2(w->episode == 1
                                           ? (w->player_set ? "PW1.11.CT" : "PW1.10.CT")
                                           : (w->player_set ? "PW.11.CT" : "PW.10.CT"), arc_a, NULL));
    load_ctiles(&w->sprites, pw_asset_find2(w->episode == 1 ? "PW1.12.CT" : "PW.12.CT", arc_a, NULL));

    entry[0] = '\0';
    pw_strcat(entry, prefix, sizeof(entry));
    pw_strcat(entry, "P", sizeof(entry));
    pw_strcat_int(entry, w->lv.palette, sizeof(entry));
    idx = pw_asset_find2(entry, mis, NULL);
    if (idx >= 0) {
        Platform_LoadAsset(idx, w->palette, PW_PALETTE_BYTES);
        /* colour 0 is black on screen in the original (the strip under the
         * HUD and the inside of the key box; the P5 file says dark teal) */
        w->palette[0] = 0;
        w->palette[1] = 0;
        w->palette[2] = 0;
    }
    entry[0] = '\0';
    pw_strcat(entry, w->episode == 1 ? "PW1.FT0" : "PW.FT0", sizeof(entry));
    idx = pw_asset_find2(entry, mis, NULL);
    if (idx >= 0) {
        raw = pw_asset_load(idx, &len);
        pw_font_parse(&w->font, raw, len);
    }
    entry[0] = '\0';
    pw_strcat(entry, "PW", sizeof(entry));
    pw_strcat_int(entry, w->episode, sizeof(entry));
    pw_strcat(entry, ".15", sizeof(entry));
    pw_world_reload_mail(w);

    w->ok = (w->hud != NULL && w->back != NULL && w->drop != NULL);
    return w->ok;
}

/* the mail of this level, in the language in use (pw_lang) */
void pw_world_reload_mail(pw_world *w)
{
    char entry[24];
    int idx;

    entry[0] = '\0';
    pw_strcat(entry, "PW", sizeof(entry));
    pw_strcat_int(entry, w->episode, sizeof(entry));
    pw_strcat(entry, ".15", sizeof(entry));
    idx = pw_lang_asset(entry);
    if (idx < 0) idx = pw_asset_find2(entry, w->episode == 1 ? "PW1.MIS" : "PW.MIS", NULL);
    load_mail(w, idx);
}

void pw_world_animate(pw_world *w, int *counter)
{
    int i;
    pw_u32 cells;
    pw_u16 c;

    cells = (pw_u32)w->lv.maxx * w->lv.maxy;
    (*counter)++;
    if (*counter > 3) {
        *counter = 0;
        for (i = 0; i < w->lv.num_switches; i++) {
            c = w->lv.switches[i];
            if (c < cells) {
                w->lv.layer[0][c] = (pw_u8)(w->lv.layer[0][c] - 3);
            }
        }
    } else {
        for (i = 0; i < w->lv.num_switches; i++) {
            c = w->lv.switches[i];
            if (c < cells) {
                w->lv.layer[0][c]++;
            }
        }
    }
}

/* The original draws a 19 x 9 block of 16x16 cells starting at tile (cam/2),
 * offset by 8 px when the camera cell is odd (image 0xB3CE and 0xAE9F). */
#define DRAW_COLS 19
#define DRAW_ROWS 9

/* Copy a 16x16 piece of the backdrop. Port of draw mode 1 (image 0xB44E):
 * source x = (cam_x*4 + screen x) mod 304, source y = cam_y*54/(2*maxy) + screen y. */
/* An object tile in its cell. Festive art taller than the cell stands on
 * the cell's bottom and reaches into the cell above, centred. */
static void draw_object(pw_u8 *fb, const pw_rect *view, const pw_ctile *t, int v,
                        int dx, int dy)
{
    int rise = pw_festive_rise(v);

    if (rise > 0) {
        dx += (16 - t->w) / 2;
        dy -= rise;
    }
    pw_draw_ctile(fb, view, t, dx, dy);
}

static void draw_backdrop_cell(const pw_world *w, pw_u8 *fb, const pw_rect *view,
                               int cam_cell_x, int cam_cell_y, int dx, int dy)
{
    int src_x;
    int off_y;
    int x;
    int y;
    int sy;
    int fy;
    int fx;

    src_x = (cam_cell_x * 4 + dx) % 304;
    off_y = (cam_cell_y * 54) / (2 * w->lv.maxy);
    for (y = 0; y < 16; y++) {
        fy = dy + y;
        if (fy < view->y || fy >= view->y + view->h) {
            continue;
        }
        sy = off_y + fy;
        if (sy < 0 || sy >= PW_SCREEN_H) {
            continue;
        }
        for (x = 0; x < 16; x++) {
            fx = dx + x;
            if (fx < view->x || fx >= view->x + view->w || src_x + x >= PW_SCREEN_W) {
                continue;
            }
            fb[fy * PW_SCREEN_W + fx] = w->drop[sy * PW_SCREEN_W + src_x + x];
        }
    }
}

static void cell_origin(const pw_world *w, int cam_cell_x, int cam_cell_y,
                        int *first_cell, int *x0, int *y0)
{
    *first_cell = (cam_cell_y / 2) * w->lv.maxx + cam_cell_x / 2;
    *x0 = PW_MAP_ORIGIN_X - (cam_cell_x & 1) * 8;
    *y0 = PW_MAP_ORIGIN_Y - (cam_cell_y & 1) * 8;
}

void pw_world_draw(const pw_world *w, pw_u8 *fb, int cam_cell_x, int cam_cell_y)
{
    pw_rect view;
    int base;
    int x0;
    int y0;
    int r;
    int c;
    int cell;
    int dx;
    int dy;
    int mode;
    int v;

    if (!w->ok) {
        memset(fb, 0, PW_SCREEN_W * PW_SCREEN_H);
        return;
    }
    view.x = PW_VIEW_X; view.y = PW_VIEW_Y; view.w = PW_VIEW_W; view.h = PW_VIEW_H;
    pw_draw_page(fb, w->hud);
    cell_origin(w, cam_cell_x, cam_cell_y, &base, &x0, &y0);

    /* Background pass (image 0xB3CE): mode = layer 2 low nibble */
    for (r = 0; r < DRAW_ROWS; r++) {
        for (c = 0; c < DRAW_COLS; c++) {
            if (cam_cell_x / 2 + c >= w->lv.maxx || cam_cell_y / 2 + r >= w->lv.maxy) {
                continue;
            }
            cell = base + r * w->lv.maxx + c;
            dx = x0 + c * 16;
            dy = y0 + r * 16;
            mode = w->lv.layer[2][cell] & 0x0F;
            v = w->lv.layer[0][cell];
            if (mode == 1) {                        /* backdrop shows through */
                draw_backdrop_cell(w, fb, &view, cam_cell_x, cam_cell_y, dx, dy);
            } else if (mode == 2) {                 /* solid background tile */
                if (v < 240) {
                    pw_draw_sheet_cell(fb, &view, w->back, v, dx, dy);
                }
            } else if (mode == 3) {                 /* backdrop + compiled tile on top */
                draw_backdrop_cell(w, fb, &view, cam_cell_x, cam_cell_y, dx, dy);
                if (v < w->objects.count) {
                    draw_object(fb, &view, &w->objects.tile[v], v, dx, dy);
                }
            }                                       /* mode 0: nothing */
        }
    }
}

void pw_world_draw_front(const pw_world *w, pw_u8 *fb, int cam_cell_x, int cam_cell_y)
{
    pw_rect view;
    int base;
    int x0;
    int y0;
    int r;
    int c;
    int cell;
    int dx;
    int dy;
    int mode;
    int v;

    if (!w->ok) {
        return;
    }
    view.x = PW_VIEW_X; view.y = PW_VIEW_Y; view.w = PW_VIEW_W; view.h = PW_VIEW_H;
    cell_origin(w, cam_cell_x, cam_cell_y, &base, &x0, &y0);

    /* Foreground pass (image 0xAE9F): layer 1, mode = layer 2 high nibble */
    for (r = 0; r < DRAW_ROWS; r++) {
        for (c = 0; c < DRAW_COLS; c++) {
            if (cam_cell_x / 2 + c >= w->lv.maxx || cam_cell_y / 2 + r >= w->lv.maxy) {
                continue;
            }
            cell = base + r * w->lv.maxx + c;
            dx = x0 + c * 16;
            dy = y0 + r * 16;
            mode = w->lv.layer[2][cell] & 0xF0;
            v = w->lv.layer[1][cell];
            if (mode == 0x20) {
                if (v < 240) {
                    pw_draw_sheet_cell(fb, &view, w->back, v, dx, dy);
                }
            } else if (mode == 0x30) {
                if (v < w->objects.count) {
                    draw_object(fb, &view, &w->objects.tile[v], v, dx, dy);
                }
            }
        }
    }
}
