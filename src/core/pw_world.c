// pw_world.c - loading a level and drawing the map (see pw_world.h).
#include <string.h>
#include "pw_world.h"
#include "pw_arena.h"
#include "pw_bytes.h"
#include "pw_festive.h"
#include "pw_lang.h"
#include "pw_spr.h"
#include "../platform/platform.h"

static int s_levels[PW_MAX_LEVELS];     // asset numbers, in play order
static int s_num_levels;

// ---- the list of levels -----------------------------------------------------------

// "PW1.ARC/PW1.S3" -> episode 1, number 3; "PW.ARC/PW2.S14" -> episode 2, number 14.
static bool level_id(const char *name, int *episode, int *number)
{
    const char *slash = strchr(name, '/');
    if (slash == NULL || strncmp(slash + 1, "PW", 2) != 0) {
        return false;
    }
    const char *p = slash + 3;
    if (*p < '1' || *p > '3' || p[1] != '.' || p[2] != 'S') {
        return false;
    }
    *episode = *p - '0';
    p += 3;
    if (*p < '0' || *p > '9') {
        return false;
    }
    int n = 0;
    for (; *p >= '0' && *p <= '9'; p++) {
        n = n * 10 + (*p - '0');
    }
    if (*p != '\0') {
        return false;
    }
    *number = n;
    return true;
}

static int play_order(int asset)
{
    int episode = 0, number = 0;
    level_id(Platform_AssetName(asset), &episode, &number);
    return episode * 100 + number;
}

int pw_world_list_levels(void)
{
    s_num_levels = 0;
    int n = Platform_AssetCount();
    for (int i = 0; i < n && s_num_levels < PW_MAX_LEVELS; i++) {
        int episode, number;
        if (level_id(Platform_AssetName(i), &episode, &number)) {
            s_levels[s_num_levels++] = i;
        }
    }
    for (int i = 1; i < s_num_levels; i++) {      // insertion sort by play order
        int asset = s_levels[i];
        int j = i - 1;
        for (; j >= 0 && play_order(s_levels[j]) > play_order(asset); j--) {
            s_levels[j + 1] = s_levels[j];
        }
        s_levels[j + 1] = asset;
    }
    return s_num_levels;
}

int pw_world_level_count(void)
{
    return s_num_levels;
}

const char *pw_world_level_name(int index)
{
    return index >= 0 && index < s_num_levels ? Platform_AssetName(s_levels[index]) : "";
}

// ---- episode differences ----------------------------------------------------------

int pw_world_player_set(int episode, int number)
{
    // Episode 3: levels 0..13 as listed (from the original's switch); later ones use .10.
    static const int k_episode3[14] = { 1, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0, 1 };

    if (episode == 1) return number >= 7 ? 1 : 0;
    if (episode == 2) return number <= 7 ? 1 : 0;
    return number >= 0 && number < 14 ? k_episode3[number] : 0;
}

int pw_world_mails_per_level(int episode)
{
    return episode == 1 ? 6 : 4;
}

// ---- assets -------------------------------------------------------------------------

int pw_asset_find2(const char *entry, const char *arc_a, const char *arc_b)
{
    for (int k = 0; k < 2; k++) {
        const char *arc = k == 0 ? arc_a : arc_b;
        if (arc == NULL) {
            break;
        }
        char name[64] = "";
        pw_str_append(name, arc, sizeof(name));
        pw_str_append(name, "/", sizeof(name));
        pw_str_append(name, entry, sizeof(name));
        int idx = Platform_AssetFind(name);
        if (idx >= 0 || k == 1) {
            return idx;
        }
    }
    return -1;
}

uint8_t *pw_asset_load(int idx, uint32_t *len)
{
    if (idx < 0) {
        return NULL;
    }
    *len = Platform_AssetSize(idx);
    uint8_t *buf = pw_arena_alloc(*len);
    if (buf != NULL) {
        Platform_LoadAsset(idx, buf, *len);
    }
    return buf;
}

uint8_t *pw_asset_load_page(int idx)
{
    if (idx < 0) {
        return NULL;
    }
    uint8_t *page = pw_arena_alloc(PW_SCREEN_W * PW_SCREEN_H);
    if (page == NULL) {
        return NULL;
    }
    size_t mark = pw_arena_mark();               // the compressed file is only needed briefly
    uint32_t len;
    uint8_t *raw = pw_asset_load(idx, &len);
    if (raw != NULL) {
        pw_spr_decode(raw, (int)len, page);
    }
    pw_arena_release(mark);
    return page;
}

// "<a><n><b>", e.g. "BACK" 2 ".SPR"
static void numbered_name(char *dst, int size, const char *a, int n, const char *b)
{
    dst[0] = '\0';
    pw_str_append(dst, a, size);
    pw_str_append_int(dst, n, size);
    pw_str_append(dst, b, size);
}

static bool load_tiles(pw_ctileset *set, int idx)
{
    uint32_t len;
    set->count = 0;
    uint8_t *raw = pw_asset_load(idx, &len);
    return raw != NULL && pw_ctileset_parse(set, raw, (int)len);
}

// ---- the letters ---------------------------------------------------------------------
//
// The mail file (PW<e>.15) is read as lines. Level n has a block of
// letters x 14 lines. If the file is too short for that, episode 1 uses lines
// 84..167, and episodes 2 and 3 get no letters (their files are always long
// enough).

static void load_mail(pw_world *w, int idx)
{
    memset(w->mail, 0, sizeof(w->mail));
    uint32_t len;
    const uint8_t *raw = pw_asset_load(idx, &len);
    if (raw == NULL) {
        return;
    }
    int count = 0;
    for (uint32_t i = 0; i < len; i++) {
        if (raw[i] == '\n') count++;
    }
    if (len > 0 && raw[len - 1] != '\n') count++;   // a last line with no line end

    int block = pw_world_mails_per_level(w->episode) * 14;
    int first;
    if ((w->number + 1) * block - 1 <= count) {
        first = w->number * block;
    } else if (count >= PW_MAIL_LINES - 1 && w->episode == 1) {
        first = PW_MAIL_LINES;
    } else {
        return;
    }
    int line = 0, col = 0;
    for (uint32_t i = 0; i < len; i++) {
        if (raw[i] == '\n') {
            line++;
            col = 0;
        } else if (raw[i] != '\r' && line >= first && line < first + block &&
                   col < PW_MAIL_LINE_LEN - 1) {
            w->mail[line - first][col++] = (char)raw[i];
        }
    }
}

void pw_world_reload_mail(pw_world *w)
{
    char entry[24];
    numbered_name(entry, sizeof(entry), "PW", w->episode, ".15");
    int idx = pw_lang_asset(entry);                  // the Romanian version, if in use
    if (idx < 0) {
        idx = pw_asset_find2(entry, w->episode == 1 ? "PW1.MIS" : "PW.MIS", NULL);
    }
    load_mail(w, idx);
}

// ---- loading a level -----------------------------------------------------------------

bool pw_world_load(pw_world *w, int index)
{
    pw_arena_reset();
    memset(w, 0, sizeof(*w));
    if (index < 0 || index >= s_num_levels) {
        return false;
    }
    level_id(Platform_AssetName(s_levels[index]), &w->episode, &w->number);
    bool ep1 = w->episode == 1;
    // Episode 1 has its own archives; episodes 2 and 3 share PW.*. Pictures
    // missing from one are taken from the other.
    const char *arc = ep1 ? "PW1.ARC" : "PW.ARC";
    const char *other_arc = ep1 ? "PW.ARC" : "PW1.ARC";
    const char *mis = ep1 ? "PW1.MIS" : "PW.MIS";
    char entry[32];
    uint32_t len;

    uint8_t *raw = pw_asset_load(s_levels[index], &len);
    if (raw == NULL || !pw_level_parse(&w->lv, raw, (int)len)) {
        return false;
    }
    w->hud = pw_asset_load_page(pw_asset_find2("STATIC.SPR", arc, other_arc));
    numbered_name(entry, sizeof(entry), "BACK", w->lv.back_set, ".SPR");
    w->back = pw_asset_load_page(pw_asset_find2(entry, arc, other_arc));
    numbered_name(entry, sizeof(entry), "DROP", w->lv.backdrop, ".SPR");
    w->drop = pw_asset_load_page(pw_asset_find2(entry, arc, other_arc));

    numbered_name(entry, sizeof(entry), ep1 ? "PW1.T" : "PW.T", w->lv.tile_set, ".CT");
    int idx = pw_asset_find2(entry, arc, NULL);
    if (idx < 0) {
        numbered_name(entry, sizeof(entry), "PW.T", w->lv.tile_set, ".CT");
        idx = pw_asset_find2(entry, "PW.ARC", NULL);
    }
    load_tiles(&w->objects, idx);
    w->player_set = pw_world_player_set(w->episode, w->number);
    const char *player_file = ep1 ? (w->player_set ? "PW1.11.CT" : "PW1.10.CT")
                                  : (w->player_set ? "PW.11.CT" : "PW.10.CT");
    load_tiles(&w->player, pw_asset_find2(player_file, arc, NULL));
    load_tiles(&w->sprites, pw_asset_find2(ep1 ? "PW1.12.CT" : "PW.12.CT", arc, NULL));

    numbered_name(entry, sizeof(entry), ep1 ? "PW1.P" : "PW.P", w->lv.palette, "");
    idx = pw_asset_find2(entry, mis, NULL);
    if (idx >= 0) {
        Platform_LoadAsset(idx, w->palette, PW_PALETTE_BYTES);
        // Colour 0 shows as black in the original (under the status bar, inside
        // the key box), although the P5 file says dark teal.
        memset(w->palette, 0, 3);
    }
    idx = pw_asset_find2(ep1 ? "PW1.FT0" : "PW.FT0", mis, NULL);
    if (idx >= 0) {
        raw = pw_asset_load(idx, &len);
        pw_font_parse(&w->font, raw, (int)len);
    }
    pw_world_reload_mail(w);

    w->ok = w->hud != NULL && w->back != NULL && w->drop != NULL;
    return w->ok;
}

// ---- animation --------------------------------------------------------------------------

void pw_world_animate(pw_world *w, int *counter)
{
    uint32_t cells = (uint32_t)w->lv.width * w->lv.height;
    // Steps 1, 2, 3 move each animated cell to its next tile; then back 3 to the first.
    int step = ++*counter > 3 ? -3 : 1;
    if (step < 0) {
        *counter = 0;
    }
    for (int i = 0; i < w->lv.num_switches; i++) {
        uint16_t c = w->lv.switches[i];
        if (c < cells) {
            w->lv.layer[0][c] = (uint8_t)(w->lv.layer[0][c] + step);
        }
    }
}

// ---- drawing ------------------------------------------------------------------------------
//
// A block of 19 x 9 map cells is drawn, starting at the cell holding the
// camera, half a cell (8 pixels) further left or up when the camera is on an
// odd 8x8 cell.

enum { DRAW_COLS = 19, DRAW_ROWS = 9 };

static const pw_rect k_view = { PW_VIEW_X, PW_VIEW_Y, PW_VIEW_W, PW_VIEW_H };

// An object tile in its cell. A festive picture taller than the cell stands
// on the cell's bottom, centred, reaching into the cell above.
static void draw_object(const pw_world *w, uint8_t *fb, int tile, int dx, int dy)
{
    if (tile >= w->objects.count) {
        return;
    }
    const pw_ctile *t = &w->objects.tile[tile];
    int rise = pw_festive_rise(tile);
    if (rise > 0) {
        dx += (16 - t->w) / 2;
        dy -= rise;
    }
    pw_draw_ctile(fb, &k_view, t, dx, dy);
}

static void draw_sheet_cell(const pw_world *w, uint8_t *fb, int cell, int dx, int dy)
{
    if (cell < 240) {                              // the sheet's 20 x 12 cells
        pw_draw_sheet_cell(fb, &k_view, w->back, cell, dx, dy);
    }
}

// A 16x16 piece of the far background. It scrolls slower than the map: a
// quarter of the speed sideways (wrapping at 304), and over the level's height
// only 54 pixels up and down.
static void draw_backdrop_cell(const pw_world *w, uint8_t *fb, int cam_cell_x, int cam_cell_y,
                               int dx, int dy)
{
    int src_x = (cam_cell_x * 4 + dx) % 304;
    int off_y = (cam_cell_y * 54) / (2 * w->lv.height);
    for (int y = 0; y < 16; y++) {
        int fy = dy + y;
        int sy = off_y + fy;
        if (fy < k_view.y || fy >= k_view.y + k_view.h || sy < 0 || sy >= PW_SCREEN_H) {
            continue;
        }
        for (int x = 0; x < 16; x++) {
            int fx = dx + x;
            if (fx >= k_view.x && fx < k_view.x + k_view.w && src_x + x < PW_SCREEN_W) {
                fb[fy * PW_SCREEN_W + fx] = w->drop[sy * PW_SCREEN_W + src_x + x];
            }
        }
    }
}

typedef void draw_cell_fn(const pw_world *w, uint8_t *fb, int cell, int cam_cell_x, int cam_cell_y,
                          int dx, int dy);

// Calls draw for every map cell in view.
static void for_each_cell(const pw_world *w, uint8_t *fb, int cam_cell_x, int cam_cell_y,
                          draw_cell_fn *draw)
{
    int first = (cam_cell_y / 2) * w->lv.width + cam_cell_x / 2;
    int x0 = PW_MAP_ORIGIN_X - (cam_cell_x & 1) * 8;
    int y0 = PW_MAP_ORIGIN_Y - (cam_cell_y & 1) * 8;

    for (int r = 0; r < DRAW_ROWS; r++) {
        for (int c = 0; c < DRAW_COLS; c++) {
            if (cam_cell_x / 2 + c >= w->lv.width || cam_cell_y / 2 + r >= w->lv.height) {
                continue;
            }
            draw(w, fb, first + r * w->lv.width + c, cam_cell_x, cam_cell_y, x0 + c * 16, y0 + r * 16);
        }
    }
}

static void draw_back_cell(const pw_world *w, uint8_t *fb, int cell, int cam_cell_x, int cam_cell_y,
                           int dx, int dy)
{
    int tile = w->lv.layer[0][cell];
    switch (w->lv.layer[2][cell] & 0x0F) {
    case CELL_BACKDROP:
        draw_backdrop_cell(w, fb, cam_cell_x, cam_cell_y, dx, dy);
        break;
    case CELL_SHEET:
        draw_sheet_cell(w, fb, tile, dx, dy);
        break;
    case CELL_OBJECT:
        draw_backdrop_cell(w, fb, cam_cell_x, cam_cell_y, dx, dy);
        draw_object(w, fb, tile, dx, dy);
        break;
    default:                                        // CELL_EMPTY
        break;
    }
}

static void draw_front_cell(const pw_world *w, uint8_t *fb, int cell, int cam_cell_x, int cam_cell_y,
                            int dx, int dy)
{
    (void)cam_cell_x;
    (void)cam_cell_y;
    int tile = w->lv.layer[1][cell];
    switch (w->lv.layer[2][cell] & 0xF0) {          // the high nibble: front mode
    case CELL_SHEET << 4:
        draw_sheet_cell(w, fb, tile, dx, dy);
        break;
    case CELL_OBJECT << 4:
        draw_object(w, fb, tile, dx, dy);
        break;
    default:
        break;
    }
}

void pw_world_draw(const pw_world *w, uint8_t *fb, int cam_cell_x, int cam_cell_y)
{
    if (!w->ok) {
        memset(fb, 0, PW_SCREEN_W * PW_SCREEN_H);
        return;
    }
    pw_draw_page(fb, w->hud);
    for_each_cell(w, fb, cam_cell_x, cam_cell_y, draw_back_cell);
}

void pw_world_draw_front(const pw_world *w, uint8_t *fb, int cam_cell_x, int cam_cell_y)
{
    if (w->ok) {
        for_each_cell(w, fb, cam_cell_x, cam_cell_y, draw_front_cell);
    }
}
