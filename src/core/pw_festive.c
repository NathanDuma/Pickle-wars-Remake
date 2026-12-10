/*
 * pw_festive.c - the Christmas version (see pw_festive.h). Not in the
 * original: everything here is new art, drawn as small templates of named
 * colours that are matched to the nearest colours of each level's palette.
 */
#include "pw_festive.h"
#include "pw_arena.h"
#include "pw_lang.h"
#include "../platform/platform.h"

#include <string.h>

static int s_style;                     /* PW_FESTIVE_* for this game */
static pw_bool s_active;

/* ------------------------------------------------------------------ colours */

typedef struct {
    char key;
    pw_u8 r, g, b;                      /* 8-bit */
} fcolour;

static const fcolour k_colours[] = {
    { 'R', 215,  30,  30 },             /* red        */
    { 'r', 140,  15,  15 },             /* dark red   */
    { 'W', 250, 250, 250 },             /* white      */
    { 'w', 205, 205, 210 },             /* light grey */
    { 'S', 160, 160, 170 },             /* silver     */
    { 'G',  40, 160,  50 },             /* green      */
    { 'g',  20,  95,  25 },             /* dark green */
    { 'O', 250, 140,  20 },             /* orange     */
    { 'o', 195,  85,  10 },             /* dark orange*/
    { 'Y', 255, 200,  90 },             /* highlight  */
    { 'L', 205, 210, 120 },             /* cabbage    */
    { 'l', 135, 145,  60 },             /* cabbage dk */
    { 't', 185,  45,  25 },             /* tomato     */
    { 'C', 225, 170,  80 },             /* pastry     */
    { 'c', 160, 100,  40 },             /* crust      */
    { 'B', 105,  60,  30 },             /* cocoa      */
    { 'm', 150,  80,  40 },             /* grilled meat */
    { 'M',  75,  35,  15 },             /* grill marks  */
    { 'U', 235, 200,  40 },             /* mustard      */
    { 'A',  30,  70, 200 },             /* soda blue    */
    { 'a',  15,  35, 120 },             /* dark blue    */
    { 'K',  25,  25,  25 }              /* black      */
};
#define NUM_COLOURS (sizeof(k_colours) / sizeof(k_colours[0]))

static pw_u8 s_map[NUM_COLOURS];        /* palette index of each colour */

static int nearest(const pw_u8 *pal, int r, int g, int b)
{
    long best = 0x7FFFFFFFL;
    int bi = 0;
    int i;
    long dr, dg, db, d;

    for (i = 1; i < 256; i++) {
        dr = (long)(pal[i * 3] << 2) - r;
        dg = (long)(pal[i * 3 + 1] << 2) - g;
        db = (long)(pal[i * 3 + 2] << 2) - b;
        d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < best) {
            best = d;
            bi = i;
        }
    }
    return bi;
}

static int colour_index(char key)
{
    unsigned i;
    for (i = 0; i < NUM_COLOURS; i++) {
        if (k_colours[i].key == key) return s_map[i];
    }
    return -1;
}

/* hue (0..359), saturation and value (0..100) of a palette entry */
static void hsv(const pw_u8 *pal, int idx, int *h, int *s, int *v)
{
    int r = pal[idx * 3], g = pal[idx * 3 + 1], b = pal[idx * 3 + 2];
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int d = mx - mn;

    *v = mx * 100 / 63;
    *s = mx == 0 ? 0 : d * 100 / mx;
    if (d == 0) {
        *h = 0;
    } else if (mx == r) {
        *h = (60 * (g - b) / d + 360) % 360;
    } else if (mx == g) {
        *h = 60 * (b - r) / d + 120;
    } else {
        *h = 60 * (r - g) / d + 240;
    }
}

/* ---------------------------------------------------------------- templates */

static const char *const k_clementine[16] = {
    "................",
    "................",
    ".........gg.....",
    "........gGg.....",
    "....ooOOoG......",
    "...oOOOOOOo.....",
    "..oOYYOOOOOo....",
    "..OYYOOOOOOo....",
    "..OYOOOOOOOo....",
    "..OOOOOOOOOo....",
    "..oOOOOOOOoo....",
    "...oOOOOOoo.....",
    "....ooooo.......",
    "................",
    "................",
    "................"
};

static const char *const k_can[16] = {          /* a blue soda can with red and white bands */
    "..SSSSSSSSS..",
    ".SwwwwwwwwwS.",
    ".aAAAAAAAAAa.",
    ".aAAWAAAAAAa.",
    ".aAAWAAAAAAa.",
    ".aWWWWWWWWWa.",
    ".rRRRRRRRRRr.",
    ".rRRRRRRRRRr.",
    ".aWWWWWWWWWa.",
    ".aAAWAAAAAAa.",
    ".aAAWAAAAAAa.",
    ".aAAAAAAAAAa.",
    ".aAAAAAAAAAa.",
    ".aAAAAAAAAAa.",
    ".SwwwwwwwwwS.",
    "..SSSSSSSSS.."
};

static const char *const k_sarmale[16] = {      /* three cabbage rolls, sour cream, plate */
    "................",
    "................",
    "................",
    "................",
    "......WW........",
    ".lll..WWl..lll..",
    "lLLLllLLLllLLLl.",
    "lLlLllLlLllLlLl.",
    "lLLLllLLLllLLLl.",
    "lLlLllLlLllLlLl.",
    ".lll..lll..lll..",
    "WttttttttttttttW",
    ".WwwwwwwwwwwwwW.",
    "..WWWWWWWWWWWW..",
    "................",
    "................"
};

static const char *const k_cornulete[16] = {      /* a sugared crescent */
    "................",
    "................",
    "................",
    ".WW..........WW.",
    "WCCc........cCCW",
    "CCCc........cCCC",
    "cCCCc......cCCCc",
    ".cCCCc....cCCCc.",
    ".cCWCCccccCCWCc.",
    "..cCCWCCCWCCCc..",
    "...ccCCCCCCcc...",
    ".....cccccc.....",
    "................",
    "................",
    "................",
    "................"
};

static const char *const k_mici[16] = {      /* three mici and mustard */
    "................",
    "................",
    "................",
    "..MmmmmmmmmmM...",
    ".MmMmmMmmMmmmM..",
    "..MmmmmmmmmmM...",
    "................",
    "...MmmmmmmmmmM..",
    "..MmmMmmMmmMmmM.",
    "...MmmmmmmmmmM..",
    "................",
    "..MmmmmmmmmmM...",
    ".MmMmmMmmMmmmMUU",
    "..MmmmmmmmmmM.UU",
    "................",
    "................"
};

static const char *const k_seminte[16] = {      /* a bag of seminte (sunflower seeds) */
    "................",
    "...SwSwSwSwS....",
    "...RRRRRRRRRr...",
    "...RRRUUURRRr...",
    "...RRUUBUURRr...",
    "...RUUBBBUURr...",
    "...RRUUBUURRr...",
    "...RRRUUURRRr...",
    "...RRRRGRRRRr...",
    "...RRRGGRRRRr...",
    "...RWRWRWRWRr...",
    "...RRRRRRRRRr...",
    "...SwSwSwSwSw...",
    "....K..K..K.....",
    "...K..K...K.K...",
    "................"
};

static const char *const k_cozonac[16] = {      /* a slice of cozonac */
    "................",
    "................",
    ".....cccccc.....",
    "...ccCCCCCCcc...",
    "..cCCCCCCCCCCc..",
    ".cCCBBBBBBBCCCc.",
    ".cCBCCCCCCCBCCc.",
    ".cCBCBBBBBCBCCc.",
    ".cCBCBCCCBCBCCc.",
    ".cCBCBCBCBCBCCc.",
    ".cCBCBBBCBCBCCc.",
    ".cCBCCCCCBCBCCc.",
    ".cCBBBBBBBCBCCc.",
    ".cCCCCCCCCCCCCc.",
    ".cccccccccccccc.",
    "................"
};

/* Santa hat, facing right: the last row sits on the hairline */
#define HAT_W 10
#define HAT_H 8
static const char *const k_hat[HAT_H] = {
    ".WW.......",
    "WWWr......",
    ".WWRRr....",
    "...RRRRr..",
    "..rRRRRRR.",
    ".rRRRRRRRR",
    "WWWWWWWWWW",
    "wWWWWWWWWw"
};
static const char *const k_hat_back[HAT_H] = {  /* seen from behind */
    "....WW....",
    "...WWWW...",
    "....RR....",
    "...rRRr...",
    "..rRRRRr..",
    ".rRRRRRRr.",
    "WWWWWWWWWW",
    "wWWWWWWWWw"
};

/* Make a new tile from a template (w = strlen of the rows). */
static void make_tile(pw_ctile *t, const char *const *rows, int h)
{
    int w = (int)strlen(rows[0]);
    pw_u8 *pix = (pw_u8 *)pw_arena_alloc((pw_u32)(w * h * 2));
    pw_u8 *mask;
    int x, y, c;

    if (pix == NULL) return;
    mask = pix + w * h;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            c = rows[y][x] == '.' ? -1 : colour_index(rows[y][x]);
            pix[y * w + x] = (pw_u8)(c < 0 ? 0 : c);
            mask[y * w + x] = (pw_u8)(c < 0 ? 0 : 1);
        }
    }
    t->w = (pw_u16)w;
    t->h = (pw_u16)h;
    t->pix = pix;
    t->mask = mask;
}

static void make_tile_rot180(pw_ctile *t, const char *const *rows, int h)
{
    static char buf[16][17];
    static const char *rp[16];
    int w = (int)strlen(rows[0]);
    int x, y;

    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) buf[y][x] = rows[h - 1 - y][w - 1 - x];
        buf[y][w] = '\0';
        rp[y] = buf[y];
    }
    make_tile(t, rp, h);
}

/* --------------------------------------------------------------- recolours */

/* white / cream appliance -> orange (the Fruit Shooter) */
static int to_orange(const pw_u8 *pal, int idx)
{
    int h, s, v;
    hsv(pal, idx, &h, &s, &v);
    if (s > 30 || v < 55) return idx;
    if (v > 85) return colour_index('Y');
    if (v > 68) return colour_index('O');
    return colour_index('o');
}

static void recolour_tile(pw_ctile *t, const pw_u8 *pal, int x0, int x1)
{
    pw_u8 *pix;
    int n, x, y;

    if (t->w == 0) return;
    n = t->w * t->h;
    pix = (pw_u8 *)pw_arena_alloc((pw_u32)(n * 2));
    if (pix == NULL) return;
    memcpy(pix, t->pix, (size_t)n);
    memcpy(pix + n, t->mask, (size_t)n);
    for (y = 0; y < t->h; y++) {
        for (x = x0 < 0 ? 0 : x0; x < t->w && x <= x1; x++) {
            if (pix[n + y * t->w + x]) pix[y * t->w + x] = (pw_u8)to_orange(pal, pix[y * t->w + x]);
        }
    }
    t->pix = pix;
    t->mask = pix + n;
}

/* HUD: recolour a rectangle of STATIC.SPR, leaving its background colour */
static void recolour_hud(pw_u8 *page, const pw_u8 *pal, int x0, int y0, int w, int h)
{
    int bg = page[y0 * PW_SCREEN_W + x0];
    int x, y;
    pw_u8 *p;

    for (y = y0; y < y0 + h; y++) {
        for (x = x0; x < x0 + w; x++) {
            p = page + y * PW_SCREEN_W + x;
            if (*p != bg) *p = (pw_u8)to_orange(pal, *p);
        }
    }
}

/* HUD: replace the carrot icon with a cozonac slice */
static void hud_cozonac(pw_u8 *page)
{
    /* the carrot sits at about x 10..24, rows 160..181 of STATIC.SPR */
    const int x0 = 8, y0 = 160, w = 18, h = 22;
    int bg = page[(y0 + 1) * PW_SCREEN_W + x0];
    int x, y, c;

    for (y = y0; y < y0 + h; y++) {
        for (x = x0; x < x0 + w; x++) page[y * PW_SCREEN_W + x] = (pw_u8)bg;
    }
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            if (k_cozonac[y][x] == '.') continue;
            c = colour_index(k_cozonac[y][x]);
            if (c >= 0) page[(y0 + 3 + y) * PW_SCREEN_W + x0 + 1 + x] = (pw_u8)c;
        }
    }
}

/* ------------------------------------------------------- BACK sheet items */

/* The BACK*.SPR sheets hold a second copy of the pickups (cells 235..239:
 * shooter, 56, 57, 58, 59) drawn over a background, used where the map puts
 * them as background cells. The item's pixels are where the original object
 * tile (masked) matches the cell; they are filled from the nearest other
 * pixel of the row, then the new sprite is drawn over them. */
#define BACK_CELL_X(n) (((n) % 20) * 16)
#define BACK_CELL_Y(n) (((n) / 20) * 16)

static void back_patch(pw_u8 *page, const pw_u8 *pal, int cell, const pw_ctile *orig,
                       const pw_ctile *repl, pw_bool orange, pw_bool green_fallback)
{
    static pw_u8 erase[16][16];
    int cx = BACK_CELL_X(cell), cy = BACK_CELL_Y(cell);
    int x, y, d, hit = 0, total = 0;
    pw_u8 *row;

    if (orig == NULL || orig->w == 0 || orig->w > 16 || orig->h > 16) return;
    memset(erase, 0, sizeof(erase));
    for (y = 0; y < orig->h; y++) {
        for (x = 0; x < orig->w; x++) {
            if (!orig->mask[y * orig->w + x]) continue;
            total++;
            erase[y][x] = 1;                            /* everything under the item */
            if (page[(cy + y) * PW_SCREEN_W + cx + x] == orig->pix[y * orig->w + x]) hit++;
        }
    }
    if (total == 0 || hit * 10 < total * 4) {
        /* drawn differently in the sheet (the pickle): take its green pixels */
        if (!green_fallback) return;
        memset(erase, 0, sizeof(erase));
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16; x++) {
                int h, sat, v;
                hsv(pal, page[(cy + y) * PW_SCREEN_W + cx + x], &h, &sat, &v);
                if (h >= 60 && h <= 170 && sat > 30) erase[y][x] = 1;
            }
        }
    }
    for (y = 0; y < 16; y++) {
        row = page + (cy + y) * PW_SCREEN_W + cx;
        for (x = 0; x < 16; x++) {
            if (!erase[y][x]) continue;
            if (orange) {
                if (y < orig->h && x < orig->w && row[x] == orig->pix[y * orig->w + x]) {
                    row[x] = (pw_u8)to_orange(pal, row[x]);
                }
                continue;
            }
            for (d = 1; d < 16; d++) {                  /* nearest background pixel */
                if (x - d >= 0 && !erase[y][x - d]) { row[x] = row[x - d]; break; }
                if (x + d < 16 && !erase[y][x + d]) { row[x] = row[x + d]; break; }
            }
        }
    }
    if (repl == NULL) return;
    for (y = 0; y < repl->h && y < 16; y++) {
        for (x = 0; x < repl->w && x < 16; x++) {
            if (repl->mask[y * repl->w + x]) {
                page[(cy + y) * PW_SCREEN_W + cx + x] = repl->pix[y * repl->w + x];
            }
        }
    }
}

/* ------------------------------------------------------------------- player */

#define MAX_FRAMES 32
static pw_s16 s_hat_x[MAX_FRAMES];      /* hat template origin in the frame */
static pw_s16 s_hat_y[MAX_FRAMES];
static signed char s_hat_dir[MAX_FRAMES];   /* 1 right, -1 left, 0 back */
static int s_frames;
static int s_player_pal_ok;
static pw_s16 s_frame_dx[MAX_FRAMES];   /* fat Santa frames are wider: draw shift */

#define FAT_PAD 4

/* Fat Santa: a round belly in front, a black belt with a gold buckle.
 * The frame gets FAT_PAD columns on each side (drawn FAT_PAD to the left). */
static void make_fat(pw_ctile *t, int f, int dir, int hy, int cx)

{
    static const pw_u8 k_bulge[10] = { 1, 3, 4, 5, 6, 6, 6, 5, 4, 2 };
    int w2 = t->w + 2 * FAT_PAD, h = t->h, n2 = w2 * h;
    pw_u8 *pix = (pw_u8 *)pw_arena_alloc((pw_u32)(n2 * 2));
    pw_u8 *mask;
    int x, y, k, a, lo, hi, red = colour_index('R'), dred = colour_index('r');
    int belt;

    if (pix == NULL) return;
    mask = pix + n2;
    memset(pix, 0, (size_t)(n2 * 2));
    for (y = 0; y < h; y++) {
        for (x = 0; x < t->w; x++) {
            pix[y * w2 + x + FAT_PAD] = t->pix[y * t->w + x];
            mask[y * w2 + x + FAT_PAD] = t->mask[y * t->w + x];
        }
    }
    cx += FAT_PAD;
    belt = hy + 20;
    for (k = 0; k < 10; k++) {
        y = hy + 13 + k;
        if (y < 0 || y >= h) continue;
        /* the widest run of red in the row is the body */
        {
            int run = 0, best = 0, bx;
            lo = hi = -1;
            for (bx = 0; bx <= w2; bx++) {
                if (bx < w2 && mask[y * w2 + bx] &&
                    (pix[y * w2 + bx] == red || pix[y * w2 + bx] == dred)) {
                    run++;
                } else {
                    if (run > best) { best = run; lo = bx - run; hi = bx - 1; }
                    run = 0;
                }
            }
            if (best < 3) continue;
        }
        a = k_bulge[k];
        for (x = 1; x <= a; x++) {
            int front = dir >= 0 ? hi + x : lo - x;
            int back = dir >= 0 ? lo - x : hi + x;
            if (front >= 0 && front < w2 && !mask[y * w2 + front]) {
                pix[y * w2 + front] = (pw_u8)(x == a ? dred : red);
                mask[y * w2 + front] = 1;
            }
            if ((dir == 0 ? x <= a / 2 : x <= a / 3) && back >= 0 && back < w2 && !mask[y * w2 + back]) {
                pix[y * w2 + back] = (pw_u8)(x == a / 2 ? dred : red);
                mask[y * w2 + back] = 1;
            }
        }
        if (dir >= 0) hi += a; else lo -= a;
        if (dir == 0) lo -= a / 2; else if (dir > 0) lo -= a / 3; else hi += a / 3;
        if (y == belt || y == belt + 1) {                   /* belt and buckle */
            for (x = lo; x <= hi; x++) {
                if (x >= 0 && x < w2 && mask[y * w2 + x]) pix[y * w2 + x] = (pw_u8)colour_index('K');
            }
            for (x = 0; x < 2; x++) {
                int bx = dir >= 0 ? hi - 2 - x : lo + 2 + x;
                if (dir == 0) bx = cx + x;
                if (bx >= 0 && bx < w2 && mask[y * w2 + bx]) pix[y * w2 + bx] = (pw_u8)colour_index('U');
            }
        }
    }
    t->w = (pw_u16)w2;
    t->pix = pix;
    t->mask = mask;
    s_frame_dx[f] = (pw_s16)-FAT_PAD;
}

int pw_festive_frame_dx(int frame)
{
    if (!s_active || frame < 0 || frame >= MAX_FRAMES || !s_player_pal_ok) return 0;
    return s_frame_dx[frame];
}

static pw_bool is_hair(const pw_u8 *hair, int idx) { return (pw_bool)(hair[idx] != 0); }

static void study_player(pw_ctileset *set, const pw_u8 *pal, int linda)
{
    static pw_u8 hair[256];
    const pw_ctile *t;
    int f, x, y, hy, hx0, hx1, h, s, v;
    int n;
    pw_u8 *pix;

    memset(hair, 0, sizeof(hair));
    s_frames = set->count < MAX_FRAMES ? set->count : MAX_FRAMES;
    memset(s_frame_dx, 0, sizeof(s_frame_dx));
    /* hair colours: the top rows of the standing frame (1) */
    t = &set->tile[1];
    for (y = 0, n = 0; y < t->h && n < 3; y++) {
        pw_bool any = PW_FALSE;
        for (x = 0; x < t->w; x++) {
            if (t->mask[y * t->w + x]) {
                hair[t->pix[y * t->w + x]] = 1;
                any = PW_TRUE;
            }
        }
        if (any) n++;
    }
    for (f = 0; f < s_frames; f++) {
        t = &set->tile[f];
        /* the head is the first row with a run of 4+ hair-coloured pixels
         * (raised hands share some of those colours but are narrower) */
        hy = -1; hx0 = 999; hx1 = -1;
        for (y = 0; y < t->h && hy < 0; y++) {
            int run = 0;
            for (x = 0; x < t->w; x++) {
                if (t->mask[y * t->w + x] && is_hair(hair, t->pix[y * t->w + x])) {
                    if (++run >= 4) hy = y;
                } else {
                    run = 0;
                }
            }
        }
        for (y = hy < 0 ? t->h : hy; y < t->h && y <= hy + 2; y++) {
            int run = 0;
            for (x = 0; x < t->w; x++) {
                if (t->mask[y * t->w + x] && is_hair(hair, t->pix[y * t->w + x])) {
                    run++;
                    if (run >= 3) {
                        if (x - run + 1 < hx0) hx0 = x - run + 1;
                        if (x > hx1) hx1 = x;
                    }
                } else {
                    run = 0;
                }
            }
        }
        if (hx1 < 0) hy = -1;
        if (hy < 0) { s_hat_dir[f] = 2; continue; }    /* no head found: no hat */
        s_hat_dir[f] = (signed char)((f == 9 || f == 22) ? 0 : (f < 13 ? 1 : -1));
        if (s_hat_dir[f] == 1) {
            s_hat_x[f] = (pw_s16)(hx1 + 2 - HAT_W);
        } else if (s_hat_dir[f] == -1) {
            s_hat_x[f] = (pw_s16)(hx0 - 1);
        } else {
            s_hat_x[f] = (pw_s16)((hx0 + hx1 + 1) / 2 - HAT_W / 2);
        }
        s_hat_y[f] = (pw_s16)(hy + 1 - (HAT_H - 1));

        if (s_style != PW_FESTIVE_SANTA) continue;
        /* Santa suit: clothes red, black boots; Dave gets white hair and a beard */
        n = t->w * t->h;
        pix = (pw_u8 *)pw_arena_alloc((pw_u32)(n * 2));
        if (pix == NULL) continue;
        memcpy(pix, t->pix, (size_t)n);
        memcpy(pix + n, t->mask, (size_t)n);
        for (y = 0; y < t->h; y++) {
            for (x = 0; x < t->w; x++) {
                int i = y * t->w + x;
                int c = pix[i];
                if (!pix[n + i]) continue;
                hsv(pal, c, &h, &s, &v);
                if (is_hair(hair, c) && y <= hy + 6 && x >= hx0 - 1 && x <= hx1 + 1) {
                    /* Santa's hair goes white; Mrs. Claus keeps her long hair,
                     * which would otherwise read as a beard */
                    if (!linda) pix[i] = (pw_u8)colour_index(v > 45 ? 'W' : 'w');
                } else if (!linda && h >= 10 && h <= 45 && s >= 20 && s <= 75 &&
                           y >= hy + 5 && y <= hy + 11 && x >= hx0 && x <= hx1 + 1) {
                    pix[i] = (pw_u8)colour_index(v > 70 ? 'W' : 'w');       /* beard */
                } else if ((f == 8 && x >= t->w - 10) || (f == 21 && x < 10)) {
                    pix[i] = (pw_u8)to_orange(pal, c);                       /* the Fruit Shooter */
                } else if ((s < 22 && v > 35) || (h >= 200 && h <= 335 && s > 20)) {
                    if (y >= t->h - 4) {
                        pix[i] = (pw_u8)colour_index('K');                   /* black boots */
                    } else {
                        pix[i] = (pw_u8)colour_index(v > 40 ? 'R' : 'r');
                    }
                }
            }
        }
        set->tile[f].pix = pix;
        set->tile[f].mask = pix + n;
        if (!linda) make_fat(&set->tile[f], f, s_hat_dir[f], hy, (hx0 + hx1) / 2);
    }
    s_player_pal_ok = 1;
}

void pw_festive_draw_hat(pw_u8 *fb, const pw_rect *clip, int frame, int x, int y)
{
    const char *const *rows;
    int dir, tx, ty, sx, px, py, c;

    if (!s_active || s_style == PW_FESTIVE_OFF || !s_player_pal_ok) return;
    if (frame < 0 || frame >= s_frames || s_hat_dir[frame] == 2) return;
    dir = s_hat_dir[frame];
    rows = dir == 0 ? k_hat_back : k_hat;
    for (ty = 0; ty < HAT_H; ty++) {
        for (tx = 0; tx < HAT_W; tx++) {
            sx = dir == -1 ? HAT_W - 1 - tx : tx;           /* facing left: mirrored */
            if (rows[ty][sx] == '.') continue;
            px = x + s_hat_x[frame] + tx;
            py = y + s_hat_y[frame] + ty;
            if (px < clip->x || py < clip->y || px >= clip->x + clip->w || py >= clip->y + clip->h) continue;
            c = colour_index(rows[ty][sx]);
            if (c >= 0) fb[py * PW_SCREEN_W + px] = (pw_u8)c;
        }
    }
}

/* -------------------------------------------------------------------- setup */

void pw_festive_init(void)
{
    int m = Platform_GetMonth();
    s_active = (pw_bool)(m == 12 || m == 1);
    s_style = s_active ? PW_FESTIVE_HAT : PW_FESTIVE_OFF;
}

pw_bool pw_festive_active(void) { return s_active; }

int pw_festive_style(void) { return s_style; }

void pw_festive_new_game(pw_u32 random)
{
    if (!s_active) return;
    s_style = (random & 1) ? PW_FESTIVE_SANTA : PW_FESTIVE_HAT;
}

void pw_festive_apply(pw_world *w)
{
    unsigned i;
    int set;

    s_player_pal_ok = 0;
    if (!s_active || !w->ok) return;
    for (i = 0; i < NUM_COLOURS; i++) {
        s_map[i] = (pw_u8)nearest(w->palette, k_colours[i].r, k_colours[i].g, k_colours[i].b);
    }
    set = w->lv.tile_set;
    if (w->objects.count > 59) {
        pw_ctile orig[5];
        orig[0] = w->objects.tile[39];
        orig[1] = w->objects.tile[56];
        orig[2] = w->objects.tile[57];
        orig[3] = w->objects.tile[58];
        orig[4] = w->objects.tile[59];
        make_tile(&w->objects.tile[35], k_clementine, 16);         /* thrown: clementines */
        make_tile_rot180(&w->objects.tile[36], k_clementine, 16);
        recolour_tile(&w->objects.tile[39], w->palette, 0, 99);     /* Fruit Shooter */
        make_tile(&w->objects.tile[57], k_can, 16);                 /* holiday soda */
        if (set == 3 || set == 4 || set == 10) {
            make_tile(&w->objects.tile[56], k_sarmale, 16);         /* burger -> sarmale */
        }
        if (set == 10) {
            make_tile(&w->objects.tile[58], k_cornulete, 16);       /* pickle -> cornulete */
        } else if (set == 3 || set == 4) {
            make_tile(&w->objects.tile[58], k_mici, 16);            /* ice cream -> mici */
        }
        if (set == 5 || set == 7 || set == 8) {
            make_tile(&w->objects.tile[56], k_seminte, 16);         /* gem -> bag of seminte */
        }
        make_tile(&w->objects.tile[59], k_cozonac, 16);             /* carrot -> cozonac */
        if (w->back != NULL) {                                      /* the same items in BACK*.SPR */
            back_patch(w->back, w->palette, 235, &orig[0], NULL, PW_TRUE, PW_FALSE);
            if (set == 3 || set == 4 || set == 10) {
                back_patch(w->back, w->palette, 236, &orig[1], &w->objects.tile[56], PW_FALSE, PW_FALSE);
                back_patch(w->back, w->palette, 238, &orig[3], &w->objects.tile[58], PW_FALSE, set == 10);
            }
            back_patch(w->back, w->palette, 237, &orig[2], &w->objects.tile[57], PW_FALSE, PW_FALSE);
            back_patch(w->back, w->palette, 239, &orig[4], &w->objects.tile[59], PW_FALSE, PW_FALSE);
        }
    }
    if (w->hud != NULL) {
        recolour_hud(w->hud, w->palette, 246, 158, 28, 24);        /* HUD Fruit Shooter */
        recolour_hud(w->hud, w->palette, 20, 96, 20, 20);          /* (kept by the original) */
        hud_cozonac(w->hud);
    }
    study_player(&w->player, w->palette, w->player_set == 1);
}

/* --------------------------------------------------------------------- text */

static const char *const k_from[] = {
    "SaladShooter", "Salad-Shooter", "Salad Shooter", "SALADSHOOTER",
    "SALAD", "Salad", "salad",
    "VEGETABLES", "Vegetables", "vegetables", "VEGETABLE", "Vegetable", "vegetable",
    "CARROTS", "Carrots", "carrots", "CARROT", "Carrot", "carrot",
    "hamburgers", "hamburger", "Hamburger", "burgers", "burger", "Burger",
    "ice cream", "Ice cream", "Ice Cream"
};
static const char *const k_to[] = {
    "FruitShooter", "Fruit-Shooter", "Fruit Shooter", "FRUITSHOOTER",
    "FRUIT", "Fruit", "fruit",
    "CLEMENTINES", "Clementines", "clementines", "CLEMENTINE", "Clementine", "clementine",
    "COZONAC", "Cozonac", "cozonac", "COZONAC", "Cozonac", "cozonac",
    "sarmale", "sarmale", "Sarmale", "sarmale", "sarmale", "Sarmale",
    "mici", "Mici", "Mici"
};
#define NUM_WORDS (sizeof(k_from) / sizeof(k_from[0]))

/* the same for the Romanian texts (0x80 = ă, see pw_font.h) */
static const char *const k_from_ro[] = {
    "legumele", "Legumele", "legume", "Legume", "legum\x80", "Legum\x80",
    "salata", "Salata", "salat\x80", "Salat\x80", "salate", "SALATA",
    "morcovii", "Morcovii", "morcovi", "Morcovi", "morcov", "Morcov"
};
static const char *const k_to_ro[] = {
    "clementinele", "Clementinele", "clementine", "Clementine", "clementin\x80", "Clementin\x80",
    "fructele", "Fructele", "fructe", "Fructe", "fructe", "FRUCTE",
    "cozonacii", "Cozonacii", "cozonaci", "Cozonaci", "cozonac", "Cozonac"
};
#define NUM_WORDS_RO (sizeof(k_from_ro) / sizeof(k_from_ro[0]))

const char *pw_festive_text(const char *s)
{
    static char bufs[4][256];
    static int next;
    char *out;
    int o = 0;
    unsigned k;
    size_t n;
    pw_bool changed = PW_FALSE;
    const char *start = s;

    if (!s_active || s == NULL) return s;
    out = bufs[next];
    while (*s && o < 255) {
        const char *from = NULL;
        const char *to = NULL;
        if (pw_lang_romanian()) {
            for (k = 0; k < NUM_WORDS_RO; k++) {
                n = strlen(k_from_ro[k]);
                if (strncmp(s, k_from_ro[k], n) == 0) {
                    from = k_from_ro[k];
                    to = k_to_ro[k];
                    break;
                }
            }
        }
        for (k = 0; from == NULL && k < NUM_WORDS; k++) {
            n = strlen(k_from[k]);
            if (strncmp(s, k_from[k], n) == 0) {
                from = k_from[k];
                to = k_to[k];
            }
        }
        if (from != NULL) {
            const char *t = to;
            int extra = (int)strlen(to) - (int)strlen(from);
            while (*t && o < 255) out[o++] = *t++;
            s += strlen(from);
            /* keep fixed-width lines (mail, help) the same length: a longer
             * word eats one of two or more spaces that follow it */
            while (extra > 0 && s[0] == ' ' && s[1] == ' ') {
                s++;
                extra--;
            }
            changed = PW_TRUE;
        } else {
            out[o++] = *s++;
        }
    }
    out[o] = '\0';
    if (!changed) return start;
    next = (next + 1) % 4;
    return out;
}
