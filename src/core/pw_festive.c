// pw_festive.c - the Christmas version (see pw_festive.h).
//
// Three kinds of change:
//   - new pictures (assets/festive), with their colours matched to the level's
//     palette;
//   - recolouring original pictures (the Fruit Shooter, the Santa suit) with
//     the named colours below, also matched to the palette;
//   - word swaps in text.
#include <string.h>
#include "pw_festive.h"
#include "pw_arena.h"
#include "pw_bytes.h"
#include "pw_lang.h"
#include "pw_tiles.h"
#include "pw_types.h"
#include "../platform/platform.h"

static bool s_active;
static int s_mode = PW_FESTIVE_BY_DATE;  // the player's choice
static int s_style;                       // PW_FESTIVE_* for this game

// ---- colours ----------------------------------------------------------------

typedef struct {
    char key;
    uint8_t r, g, b;                      // 0..255
} named_colour;

static const named_colour k_colours[] = {
    { 'R', 215,  30,  30 },               // red
    { 'r', 140,  15,  15 },               // dark red
    { 'W', 250, 250, 250 },               // white
    { 'w', 205, 205, 210 },               // light grey
    { 'O', 250, 140,  20 },               // orange
    { 'o', 195,  85,  10 },               // dark orange
    { 'Y', 255, 200,  90 },               // orange highlight
    { 'U', 235, 200,  40 },               // mustard (the belt buckle)
    { 'K',  25,  25,  25 },               // black
};
enum { NUM_COLOURS = sizeof(k_colours) / sizeof(k_colours[0]) };

static uint8_t s_colour_index[NUM_COLOURS];   // in this level's palette

// The palette colour (1..255) closest to an RGB colour. The palette holds
// 6-bit VGA values, so they are scaled to 8 bits first. Green differences
// count most and blue least, roughly as the eye sees them.
static int nearest(const uint8_t *pal, int r, int g, int b)
{
    long best = 0x7FFFFFFFL;
    int best_index = 0;

    for (int i = 1; i < 256; i++) {
        long dr = (long)(pal[i * 3] << 2) - r;
        long dg = (long)(pal[i * 3 + 1] << 2) - g;
        long db = (long)(pal[i * 3 + 2] << 2) - b;
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < best) {
            best = d;
            best_index = i;
        }
    }
    return best_index;
}

static int colour(char key)
{
    for (int i = 0; i < NUM_COLOURS; i++) {
        if (k_colours[i].key == key) {
            return s_colour_index[i];
        }
    }
    return -1;
}

typedef struct {
    int hue;                              // 0..359
    int sat, val;                         // 0..100
} hsv;

static hsv to_hsv(const uint8_t *pal, int index)
{
    int r = pal[index * 3], g = pal[index * 3 + 1], b = pal[index * 3 + 2];
    int hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int range = hi - lo;
    hsv c = { .val = hi * 100 / 63, .sat = hi == 0 ? 0 : range * 100 / hi };

    if (range == 0) {
        c.hue = 0;
    } else if (hi == r) {
        c.hue = (60 * (g - b) / range + 360) % 360;
    } else if (hi == g) {
        c.hue = 60 * (b - r) / range + 120;
    } else {
        c.hue = 60 * (r - g) / range + 240;
    }
    return c;
}

// White and cream become orange; anything else stays. (The SaladShooter is a
// white appliance; the Fruit Shooter is orange.)
static int to_orange(const uint8_t *pal, int index)
{
    hsv c = to_hsv(pal, index);
    if (c.sat > 30 || c.val < 55) return index;
    if (c.val > 85) return colour('Y');
    if (c.val > 68) return colour('O');
    return colour('o');
}

// A tile's pixels and mask, copied into new memory so they can be changed.
static bool copy_tile(pw_ctile *t)
{
    int n = t->w * t->h;
    uint8_t *pix = pw_arena_alloc(n * 2);
    if (pix == NULL) {
        return false;
    }
    memcpy(pix, t->pix, n);
    memcpy(pix + n, t->mask, n);
    t->pix = pix;
    t->mask = pix + n;
    return true;
}

// ---- new pictures -------------------------------------------------------------

static uint8_t s_rise[256];               // per object tile, see pw_festive_rise

int pw_festive_rise(int tile)
{
    return (tile >= 0 && tile < 256) ? s_rise[tile] : 0;
}

// Replaces tile t with the picture ART/FESTIVE/<name> from the pak (width and
// height as 16-bit numbers, then RGBA pixels), its colours matched to pal.
// rotate: turned upside down and back to front. Leaves t alone if the picture
// is missing.
static bool load_art(pw_ctile *t, const char *name, const uint8_t *pal, bool rotate)
{
    enum { MAX_W = 16, MAX_H = 32 };
    static uint8_t buf[4 + MAX_W * MAX_H * 4];
    char asset[40] = "";

    pw_str_append(asset, "ART/FESTIVE/", sizeof(asset));
    pw_str_append(asset, name, sizeof(asset));
    int idx = Platform_AssetFind(asset);
    if (idx < 0 || Platform_AssetSize(idx) > sizeof(buf)) {
        return false;
    }
    Platform_LoadAsset(idx, buf, sizeof(buf));
    int w = pw_read_u16_le(buf);
    int h = pw_read_u16_le(buf + 2);
    if (w <= 0 || h <= 0 || w > MAX_W || h > MAX_H || 4 + w * h * 4 > (int)sizeof(buf)) {
        return false;
    }
    int n = w * h;
    uint8_t *pix = pw_arena_alloc(n * 2);
    if (pix == NULL) {
        return false;
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int sx = rotate ? w - 1 - x : x;
            int sy = rotate ? h - 1 - y : y;
            const uint8_t *rgba = buf + 4 + (sy * w + sx) * 4;
            bool opaque = rgba[3] >= 128;
            pix[n + y * w + x] = opaque;
            pix[y * w + x] = (uint8_t)(opaque ? nearest(pal, rgba[0], rgba[1], rgba[2]) : 0);
        }
    }
    *t = (pw_ctile){ .w = w, .h = h, .pix = pix, .mask = pix + n };
    return true;
}

// ---- the Fruit Shooter and the status bar ------------------------------------

static void make_orange(pw_ctile *t, const uint8_t *pal)
{
    if (t->w == 0 || !copy_tile(t)) {
        return;
    }
    uint8_t *pix = (uint8_t *)t->pix;
    for (int i = 0; i < t->w * t->h; i++) {
        if (t->mask[i]) {
            pix[i] = (uint8_t)to_orange(pal, pix[i]);
        }
    }
}

// Turns a part of the status bar picture (STATIC.SPR) orange, leaving its
// background colour (the colour of its top-left pixel).
static void make_hud_orange(uint8_t *page, const uint8_t *pal, int x0, int y0, int w, int h)
{
    int background = page[y0 * PW_SCREEN_W + x0];
    for (int y = y0; y < y0 + h; y++) {
        for (int x = x0; x < x0 + w; x++) {
            uint8_t *p = page + y * PW_SCREEN_W + x;
            if (*p != background) {
                *p = (uint8_t)to_orange(pal, *p);
            }
        }
    }
}

// Puts a cozonac slice over the status bar's carrot.
static void hud_cozonac(uint8_t *page, const pw_ctile *coz)
{
    // the carrot fills about x 10..24, y 160..181
    const int x0 = 8, y0 = 160, w = 18, h = 22;
    int background = page[(y0 + 1) * PW_SCREEN_W + x0];

    if (coz->w == 0) {
        return;
    }
    for (int y = y0; y < y0 + h; y++) {
        memset(page + y * PW_SCREEN_W + x0, background, w);
    }
    for (int y = 0; y < coz->h && y < 16; y++) {
        for (int x = 0; x < coz->w && x < 16; x++) {
            if (coz->mask[y * coz->w + x]) {
                page[(y0 + 3 + y) * PW_SCREEN_W + x0 + 1 + x] = coz->pix[y * coz->w + x];
            }
        }
    }
}

// ---- items in the BACK sheets ----------------------------------------------------
//
// The BACK sheets have their own copy of five pickups (see pw_tiles.h). To
// change one, its pixels are found (where the original object tile matches
// the cell) and covered with the nearest background pixel of the same row;
// then the new picture is drawn over them. For the Fruit Shooter they are
// turned orange instead.

typedef enum { PATCH_REPLACE, PATCH_ORANGE } patch_kind;

// Marks the item's pixels in erase. Returns false if they cannot be found.
static bool find_item(const uint8_t *cell, const uint8_t *pal, const pw_ctile *orig,
                      bool green_fallback, uint8_t erase[16][16])
{
    int matching = 0, total = 0;

    memset(erase, 0, 16 * 16);
    for (int y = 0; y < orig->h; y++) {
        for (int x = 0; x < orig->w; x++) {
            if (!orig->mask[y * orig->w + x]) {
                continue;
            }
            total++;
            erase[y][x] = 1;                              // everything under the item
            if (cell[y * PW_SCREEN_W + x] == orig->pix[y * orig->w + x]) {
                matching++;
            }
        }
    }
    if (total > 0 && matching * 10 >= total * 4) {
        return true;
    }
    // Drawn differently in the sheet (the pickle): take its green pixels.
    if (!green_fallback) {
        return false;
    }
    memset(erase, 0, 16 * 16);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            hsv c = to_hsv(pal, cell[y * PW_SCREEN_W + x]);
            if (c.hue >= 60 && c.hue <= 170 && c.sat > 30) {
                erase[y][x] = 1;
            }
        }
    }
    return true;
}

// Draws t into the 16x16 cell; a picture taller than 16 is shrunk to fit,
// standing on the cell's bottom.
static void draw_into_cell(uint8_t *cell, const pw_ctile *t)
{
    if (t->h > 16) {
        int w = t->w * 16 / t->h;
        int left = (16 - w) / 2;
        for (int y = 0; y < 16; y++) {
            int sy = y * t->h / 16;
            for (int x = 0; x < w; x++) {
                int sx = x * t->w / w;
                if (t->mask[sy * t->w + sx]) {
                    cell[y * PW_SCREEN_W + left + x] = t->pix[sy * t->w + sx];
                }
            }
        }
        return;
    }
    for (int y = 0; y < t->h && y < 16; y++) {
        for (int x = 0; x < t->w && x < 16; x++) {
            if (t->mask[y * t->w + x]) {
                cell[y * PW_SCREEN_W + x] = t->pix[y * t->w + x];
            }
        }
    }
}

static void patch_sheet(uint8_t *sheet, const uint8_t *pal, int cell_number, const pw_ctile *orig,
                        const pw_ctile *repl, patch_kind kind, bool green_fallback)
{
    static uint8_t erase[16][16];
    uint8_t *cell = sheet + (cell_number / 20) * 16 * PW_SCREEN_W + (cell_number % 20) * 16;

    if (orig == NULL || orig->w == 0 || orig->w > 16 || orig->h > 16) {
        return;
    }
    if (!find_item(cell, pal, orig, green_fallback, erase)) {
        return;
    }
    for (int y = 0; y < 16; y++) {
        uint8_t *row = cell + y * PW_SCREEN_W;
        for (int x = 0; x < 16; x++) {
            if (!erase[y][x]) {
                continue;
            }
            if (kind == PATCH_ORANGE) {
                if (y < orig->h && x < orig->w && row[x] == orig->pix[y * orig->w + x]) {
                    row[x] = (uint8_t)to_orange(pal, row[x]);
                }
                continue;
            }
            for (int d = 1; d < 16; d++) {                // nearest background pixel
                if (x - d >= 0 && !erase[y][x - d]) {
                    row[x] = row[x - d];
                    break;
                }
                if (x + d < 16 && !erase[y][x + d]) {
                    row[x] = row[x + d];
                    break;
                }
            }
        }
    }
    if (repl != NULL) {
        draw_into_cell(cell, repl);
    }
}

// ---- the player: the Santa hat (and the suit, turned off) --------------------------
//
// Player frames: 0..12 face right, 13..25 face left, 9 and 22 show the back
// (on a ladder). For each frame the head is found, and the hat is placed on it.

enum {
    MAX_FRAMES = 32,
    FRAME_BACK_RIGHT = 9,
    FRAME_BACK_LEFT = 22,
    FIRST_LEFT_FRAME = 13,
    FRAME_FIRING_RIGHT = 8,
    FRAME_FIRING_LEFT = 21,
};

typedef enum { FACING_LEFT = -1, FACING_BACK = 0, FACING_RIGHT = 1, NO_HEAD = 2 } facing;

typedef struct {
    int hat_x, hat_y;                     // where the hat goes, from the frame's corner
    facing facing;
    int dx;                               // Santa-suit frames are wider: draw this far left
} frame_info;

static frame_info s_frames[MAX_FRAMES];
static int s_num_frames;
static bool s_frames_ready;
static pw_ctile s_hat[2];                 // HAT and HAT_BACK, matched to this level's palette

static int hat_w(void) { return s_hat[0].w ? s_hat[0].w : 10; }
static int hat_h(void) { return s_hat[0].h ? s_hat[0].h : 8; }

// The hair colours: those in the top three rows of the standing frame (1).
static void find_hair_colours(const pw_ctile *standing, uint8_t hair[256])
{
    memset(hair, 0, 256);
    for (int y = 0, rows = 0; y < standing->h && rows < 3; y++) {
        bool any = false;
        for (int x = 0; x < standing->w; x++) {
            if (standing->mask[y * standing->w + x]) {
                hair[standing->pix[y * standing->w + x]] = 1;
                any = true;
            }
        }
        if (any) {
            rows++;
        }
    }
}

typedef struct {
    int top;                              // first row of the head; -1 if none
    int left, right;                      // its columns
} head;

static bool is_hair_pixel(const pw_ctile *t, const uint8_t hair[256], int x, int y)
{
    int i = y * t->w + x;
    return t->mask[i] && hair[t->pix[i]];
}

// The head: the first row with 4 or more hair-coloured pixels in a row (raised
// hands share some of those colours but are narrower), and the columns of the
// runs of 3 or more in that row and the two below.
static head find_head(const pw_ctile *t, const uint8_t hair[256])
{
    head hd = { .top = -1, .left = 999, .right = -1 };

    for (int y = 0; y < t->h && hd.top < 0; y++) {
        int run = 0;
        for (int x = 0; x < t->w; x++) {
            run = is_hair_pixel(t, hair, x, y) ? run + 1 : 0;
            if (run >= 4) {
                hd.top = y;
            }
        }
    }
    for (int y = hd.top < 0 ? t->h : hd.top; y < t->h && y <= hd.top + 2; y++) {
        int run = 0;
        for (int x = 0; x < t->w; x++) {
            run = is_hair_pixel(t, hair, x, y) ? run + 1 : 0;
            if (run >= 3) {
                if (x - run + 1 < hd.left) hd.left = x - run + 1;
                if (x > hd.right) hd.right = x;
            }
        }
    }
    if (hd.right < 0) {
        hd.top = -1;
    }
    return hd;
}

// -- the Santa suit (PW_FESTIVE_SANTA, not chosen at the moment) --

enum { SANTA_PAD = 4 };                   // extra columns each side for the belly

// A round belly in front and a black belt with a gold buckle. The frame gets
// SANTA_PAD more columns on each side and is drawn SANTA_PAD further left.
static void make_belly(pw_ctile *t, frame_info *fi, int head_top, int head_centre)
{
    static const uint8_t k_bulge[10] = { 1, 3, 4, 5, 6, 6, 6, 5, 4, 2 };
    int dir = fi->facing;
    int w2 = t->w + 2 * SANTA_PAD, h = t->h, n2 = w2 * h;
    int red = colour('R'), dark_red = colour('r');
    uint8_t *pix = pw_arena_alloc(n2 * 2);

    if (pix == NULL) {
        return;
    }
    uint8_t *mask = pix + n2;
    memset(pix, 0, n2 * 2);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < t->w; x++) {
            pix[y * w2 + x + SANTA_PAD] = t->pix[y * t->w + x];
            mask[y * w2 + x + SANTA_PAD] = t->mask[y * t->w + x];
        }
    }
    int cx = head_centre + SANTA_PAD;
    int belt = head_top + 20;
    for (int k = 0; k < 10; k++) {
        int y = head_top + 13 + k;
        if (y < 0 || y >= h) {
            continue;
        }
        // the widest run of red in the row is the body
        int run = 0, best = 0, lo = -1, hi = -1;
        for (int bx = 0; bx <= w2; bx++) {
            if (bx < w2 && mask[y * w2 + bx] && (pix[y * w2 + bx] == red || pix[y * w2 + bx] == dark_red)) {
                run++;
            } else {
                if (run > best) {
                    best = run;
                    lo = bx - run;
                    hi = bx - 1;
                }
                run = 0;
            }
        }
        if (best < 3) {
            continue;
        }
        int a = k_bulge[k];
        for (int x = 1; x <= a; x++) {
            int front = dir >= 0 ? hi + x : lo - x;
            int back = dir >= 0 ? lo - x : hi + x;
            if (front >= 0 && front < w2 && !mask[y * w2 + front]) {
                pix[y * w2 + front] = (uint8_t)(x == a ? dark_red : red);
                mask[y * w2 + front] = 1;
            }
            if ((dir == 0 ? x <= a / 2 : x <= a / 3) && back >= 0 && back < w2 && !mask[y * w2 + back]) {
                pix[y * w2 + back] = (uint8_t)(x == a / 2 ? dark_red : red);
                mask[y * w2 + back] = 1;
            }
        }
        if (dir >= 0) hi += a; else lo -= a;
        if (dir == 0) lo -= a / 2; else if (dir > 0) lo -= a / 3; else hi += a / 3;
        if (y == belt || y == belt + 1) {
            for (int x = lo; x <= hi; x++) {
                if (x >= 0 && x < w2 && mask[y * w2 + x]) {
                    pix[y * w2 + x] = (uint8_t)colour('K');
                }
            }
            for (int x = 0; x < 2; x++) {
                int bx = dir == 0 ? cx + x : dir > 0 ? hi - 2 - x : lo + 2 + x;
                if (bx >= 0 && bx < w2 && mask[y * w2 + bx]) {
                    pix[y * w2 + bx] = (uint8_t)colour('U');
                }
            }
        }
    }
    t->w = w2;
    t->pix = pix;
    t->mask = mask;
    fi->dx = -SANTA_PAD;
}

// Red suit, black boots; Dave also gets white hair, a beard and the belly.
// Linda (Mrs. Claus) keeps her long hair, which would otherwise look like a beard.
static void dress_santa(pw_ctile *t, frame_info *fi, int f, head hd, const uint8_t hair[256],
                        const uint8_t *pal, bool linda)
{
    if (!copy_tile(t)) {
        return;
    }
    uint8_t *pix = (uint8_t *)t->pix;
    for (int y = 0; y < t->h; y++) {
        for (int x = 0; x < t->w; x++) {
            int i = y * t->w + x;
            int c = pix[i];
            if (!t->mask[i]) {
                continue;
            }
            hsv k = to_hsv(pal, c);
            if (hair[c] && y <= hd.top + 6 && x >= hd.left - 1 && x <= hd.right + 1) {
                if (!linda) {
                    pix[i] = (uint8_t)colour(k.val > 45 ? 'W' : 'w');          // white hair
                }
            } else if (!linda && k.hue >= 10 && k.hue <= 45 && k.sat >= 20 && k.sat <= 75 &&
                       y >= hd.top + 5 && y <= hd.top + 11 && x >= hd.left && x <= hd.right + 1) {
                pix[i] = (uint8_t)colour(k.val > 70 ? 'W' : 'w');              // beard
            } else if ((f == FRAME_FIRING_RIGHT && x >= t->w - 10) || (f == FRAME_FIRING_LEFT && x < 10)) {
                pix[i] = (uint8_t)to_orange(pal, c);                            // the Fruit Shooter
            } else if ((k.sat < 22 && k.val > 35) || (k.hue >= 200 && k.hue <= 335 && k.sat > 20)) {
                pix[i] = (uint8_t)(y >= t->h - 4 ? colour('K') : colour(k.val > 40 ? 'R' : 'r'));
            }
        }
    }
    if (!linda) {
        make_belly(t, fi, hd.top, (hd.left + hd.right) / 2);
    }
}

// -- --

static void prepare_player(pw_ctileset *set, const uint8_t *pal, bool linda)
{
    static uint8_t hair[256];

    s_num_frames = set->count < MAX_FRAMES ? set->count : MAX_FRAMES;
    memset(s_frames, 0, sizeof(s_frames));
    find_hair_colours(&set->tile[1], hair);
    for (int f = 0; f < s_num_frames; f++) {
        frame_info *fi = &s_frames[f];
        head hd = find_head(&set->tile[f], hair);
        if (hd.top < 0) {
            fi->facing = NO_HEAD;
            continue;
        }
        fi->facing = (f == FRAME_BACK_RIGHT || f == FRAME_BACK_LEFT) ? FACING_BACK
                   : f < FIRST_LEFT_FRAME ? FACING_RIGHT : FACING_LEFT;
        if (fi->facing == FACING_RIGHT) {
            fi->hat_x = hd.right + 2 - hat_w();
        } else if (fi->facing == FACING_LEFT) {
            fi->hat_x = hd.left - 1;
        } else {
            fi->hat_x = (hd.left + hd.right + 1) / 2 - hat_w() / 2;
        }
        fi->hat_y = hd.top + 1 - (hat_h() - 1);
        if (s_style == PW_FESTIVE_SANTA) {
            dress_santa(&set->tile[f], fi, f, hd, hair, pal, linda);
        }
    }
    s_frames_ready = true;
}

int pw_festive_frame_dx(int frame)
{
    if (!s_active || frame < 0 || frame >= MAX_FRAMES || !s_frames_ready) {
        return 0;
    }
    return s_frames[frame].dx;
}

void pw_festive_draw_hat(uint8_t *fb, const pw_rect *clip, int frame, int x, int y)
{
    if (!s_active || s_style == PW_FESTIVE_OFF || !s_frames_ready) {
        return;
    }
    if (frame < 0 || frame >= s_num_frames || s_frames[frame].facing == NO_HEAD) {
        return;
    }
    const frame_info *fi = &s_frames[frame];
    const pw_ctile *t = &s_hat[fi->facing == FACING_BACK ? 1 : 0];
    if (t->w == 0) {
        return;
    }
    for (int ty = 0; ty < t->h; ty++) {
        for (int tx = 0; tx < t->w; tx++) {
            int sx = fi->facing == FACING_LEFT ? t->w - 1 - tx : tx;    // facing left: mirrored
            if (!t->mask[ty * t->w + sx]) {
                continue;
            }
            int px = x + fi->hat_x + tx;
            int py = y + fi->hat_y + ty;
            if (px >= clip->x && py >= clip->y && px < clip->x + clip->w && py < clip->y + clip->h) {
                fb[py * PW_SCREEN_W + px] = t->pix[ty * t->w + sx];
            }
        }
    }
}

// ---- setting up ---------------------------------------------------------------------

void pw_festive_set_mode(int mode)
{
    if (mode >= PW_FESTIVE_BY_DATE && mode <= PW_FESTIVE_NEVER) {
        s_mode = mode;
    }
}

int pw_festive_mode(void)
{
    return s_mode;
}

void pw_festive_init(void)
{
    int month = Platform_GetMonth();
    s_active = s_mode == PW_FESTIVE_ALWAYS ||
               (s_mode == PW_FESTIVE_BY_DATE && (month == 12 || month == 1));
    s_style = s_active ? PW_FESTIVE_HAT : PW_FESTIVE_OFF;
}

bool pw_festive_active(void)
{
    return s_active;
}

void pw_festive_new_game(uint32_t random)
{
    (void)random;                         // would choose between the hat and the suit
    if (s_active) {
        s_style = PW_FESTIVE_HAT;
    }
}

// The foods depend on the tile set, because tiles 56 and 58 differ between sets.
static void replace_foods(pw_world *w, int set)
{
    pw_ctile *tile = w->objects.tile;
    const uint8_t *pal = w->palette;
    bool food_set = set == 3 || set == 4 || set == 10;
    pw_ctile orig[5] = {
        tile[TILE_SHOOTER], tile[TILE_ITEM_56], tile[TILE_SODA], tile[TILE_ITEM_58], tile[TILE_CARROT],
    };

    load_art(&tile[TILE_SHOT_RIGHT], "CLEMENTINE", pal, false);
    load_art(&tile[TILE_SHOT_LEFT], "CLEMENTINE", pal, true);
    make_orange(&tile[TILE_SHOOTER], pal);
    load_art(&tile[TILE_SODA], "CAN", pal, false);
    if (food_set) {
        load_art(&tile[TILE_ITEM_56], "SARMALE", pal, false);       // hamburger
    }
    if (set == 10) {
        load_art(&tile[TILE_ITEM_58], "CORNULETE", pal, false);     // pickle
    } else if (set == 3 || set == 4) {
        load_art(&tile[TILE_ITEM_58], "MICI", pal, false);          // ice cream
    }
    if (set == 5 || set == 7 || set == 8) {
        load_art(&tile[TILE_ITEM_56], "SEMINTE", pal, false);       // purple gem
    }
    load_art(&tile[TILE_CARROT], "COZONAC", pal, false);

    if (w->back != NULL) {                // the same items in the BACK sheet
        patch_sheet(w->back, pal, SHEET_SHOOTER, &orig[0], NULL, PATCH_ORANGE, false);
        if (food_set) {
            patch_sheet(w->back, pal, SHEET_ITEM_56, &orig[1], &tile[TILE_ITEM_56], PATCH_REPLACE, false);
            patch_sheet(w->back, pal, SHEET_ITEM_58, &orig[3], &tile[TILE_ITEM_58], PATCH_REPLACE, set == 10);
        }
        patch_sheet(w->back, pal, SHEET_SODA, &orig[2], &tile[TILE_SODA], PATCH_REPLACE, false);
        patch_sheet(w->back, pal, SHEET_CARROT, &orig[4], &tile[TILE_CARROT], PATCH_REPLACE, false);
    }
    for (int i = 0; i < w->objects.count && i < 256; i++) {
        if (tile[i].h > 16) {
            s_rise[i] = (uint8_t)(tile[i].h - 16);
        }
    }
}

void pw_festive_apply(pw_world *w)
{
    s_frames_ready = false;
    memset(s_rise, 0, sizeof(s_rise));
    if (!s_active || !w->ok) {
        return;
    }
    for (int i = 0; i < NUM_COLOURS; i++) {
        s_colour_index[i] = (uint8_t)nearest(w->palette, k_colours[i].r, k_colours[i].g, k_colours[i].b);
    }
    if (w->objects.count > TILE_CARROT) {
        replace_foods(w, w->lv.tile_set);
    }
    if (w->hud != NULL) {
        make_hud_orange(w->hud, w->palette, 246, 158, 28, 24);    // the status bar's SaladShooter
        make_hud_orange(w->hud, w->palette, 20, 96, 20, 20);      // (an unused copy in STATIC.SPR)
        pw_ctile coz = { 0 };
        load_art(&coz, "COZONAC", w->palette, false);
        hud_cozonac(w->hud, &coz);
    }
    memset(s_hat, 0, sizeof(s_hat));
    load_art(&s_hat[0], "HAT", w->palette, false);
    load_art(&s_hat[1], "HAT_BACK", w->palette, false);
    prepare_player(&w->player, w->palette, w->player_set == 1);
}

// ---- words ---------------------------------------------------------------------------

typedef struct {
    const char *from, *to;
} swap;

static const swap k_swaps[] = {
    { "SaladShooter", "FruitShooter" }, { "Salad-Shooter", "Fruit-Shooter" },
    { "Salad Shooter", "Fruit Shooter" }, { "SALADSHOOTER", "FRUITSHOOTER" },
    { "SALAD", "FRUIT" }, { "Salad", "Fruit" }, { "salad", "fruit" },
    { "VEGETABLES", "CLEMENTINES" }, { "Vegetables", "Clementines" }, { "vegetables", "clementines" },
    { "VEGETABLE", "CLEMENTINE" }, { "Vegetable", "Clementine" }, { "vegetable", "clementine" },
    { "CARROTS", "COZONAC" }, { "Carrots", "Cozonac" }, { "carrots", "cozonac" },
    { "CARROT", "COZONAC" }, { "Carrot", "Cozonac" }, { "carrot", "cozonac" },
    { "hamburgers", "sarmale" }, { "hamburger", "sarmale" }, { "Hamburger", "Sarmale" },
    { "burgers", "sarmale" }, { "burger", "sarmale" }, { "Burger", "Sarmale" },
    { "ice cream", "mici" }, { "Ice cream", "Mici" }, { "Ice Cream", "Mici" },
};

// For the Romanian texts, tried first (0x80 = ă, see pw_font.h).
static const swap k_swaps_ro[] = {
    { "legumele", "clementinele" }, { "Legumele", "Clementinele" },
    { "legume", "clementine" }, { "Legume", "Clementine" },
    { "legum\x80", "clementin\x80" }, { "Legum\x80", "Clementin\x80" },
    { "salata", "fructele" }, { "Salata", "Fructele" }, { "salat\x80", "fructe" },
    { "Salat\x80", "Fructe" }, { "salate", "fructe" }, { "SALATA", "FRUCTE" },
    { "morcovii", "cozonacii" }, { "Morcovii", "Cozonacii" }, { "morcovi", "cozonaci" },
    { "Morcovi", "Cozonaci" }, { "morcov", "cozonac" }, { "Morcov", "Cozonac" },
};

// The first swap in the list whose word starts at s, or NULL.
static const swap *find_swap(const char *s, const swap *list, int count)
{
    for (int k = 0; k < count; k++) {
        if (strncmp(s, list[k].from, strlen(list[k].from)) == 0) {
            return &list[k];
        }
    }
    return NULL;
}

const char *pw_festive_text(const char *s)
{
    enum { BUFFERS = 4, SIZE = 256 };
    static char buffers[BUFFERS][SIZE];
    static int next;

    if (!s_active || s == NULL) {
        return s;
    }
    const char *start = s;
    char *out = buffers[next];
    int o = 0;
    bool changed = false;
    while (*s != '\0' && o < SIZE - 1) {
        const swap *sw = NULL;
        if (pw_lang_romanian()) {
            sw = find_swap(s, k_swaps_ro, sizeof(k_swaps_ro) / sizeof(k_swaps_ro[0]));
        }
        if (sw == NULL) {
            sw = find_swap(s, k_swaps, sizeof(k_swaps) / sizeof(k_swaps[0]));
        }
        if (sw == NULL) {
            out[o++] = *s++;
            continue;
        }
        for (const char *t = sw->to; *t != '\0' && o < SIZE - 1; ) {
            out[o++] = *t++;
        }
        s += strlen(sw->from);
        // Keep fixed-width lines (mail, help) the same length: a longer word
        // eats one of two or more spaces that follow it.
        int extra = (int)strlen(sw->to) - (int)strlen(sw->from);
        while (extra > 0 && s[0] == ' ' && s[1] == ' ') {
            s++;
            extra--;
        }
        changed = true;
    }
    out[o] = '\0';
    if (!changed) {
        return start;
    }
    next = (next + 1) % BUFFERS;
    return out;
}
