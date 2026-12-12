// pw_cine.c - the cinematic player (see pw_cine.h).
//
// A script is a list of opcodes (one byte each) followed by their arguments
// (signed bytes and 16-bit words). run() carries out opcodes until one has
// to wait (a pause, a key, an animation, the wipe); pw_cine_tick() then
// advances that one tick at a time and resumes the script when it is done.
#include <string.h>
#include "pw_cine.h"
#include "pw_bytes.h"
#include "pw_spr.h"
#include "pw_font.h"
#include "pw_audio.h"
#include "pw_music.h"
#include "../platform/platform.h"

#define PAGES        4
#define PAGE_BYTES   (PW_SCREEN_W * PW_SCREEN_H)
#define MAX_SLOTS    31
#define POOL_BYTES   (3u * 65536u)
#define SCRIPT_MAX   8192
#define SPR_MAX      (96u * 1024u)
#define MAX_ITEMS    16

#define ESC_KEYS     (PW_BTN_ESCAPE | PW_BTN_QUIT)

// ---- state
static uint8_t   s_page[PAGES][PAGE_BYTES];
static uint8_t   s_pool[POOL_BYTES];
static uint32_t  s_pool_used;
static struct { uint32_t off; int w, h; } s_slot[MAX_SLOTS];

static uint8_t   s_script[SCRIPT_MAX];
static uint32_t  s_len;
static uint32_t  s_pc;
static int     s_episode;

static uint8_t   s_sprbuf[SPR_MAX];
static uint8_t   s_tmp[PAGE_BYTES];
static uint8_t   s_fontdata[2048];
static pw_font s_font;

static int     s_active;
static int     s_visual;
static int     s_clip_x1, s_clip_x2, s_clip_y1, s_clip_y2;   // where put_image may draw
static int     s_colour;

static uint8_t   s_pal[PW_PALETTE_BYTES];        // the palette loaded by the script
static uint8_t   s_dac[PW_PALETTE_BYTES];        // the palette on screen (after cycling)

// palette cycling: up to three ranges of colours rotating
static struct {
    bool on;
    int start, count, step, off, last;
} s_cyc[3];
static int     s_cyc_speed = 4;                // ticks between cycling steps
static bool s_cycling;                       // cycling runs during waits
static int     s_cyc_a, s_cyc_b;

static uint32_t  s_ticks;                         // ticks since the current step began
static uint32_t  s_ticks_aa;                      // ticks since start (for cycling)
static uint32_t  s_seed = 1;                      // Turbo C rand() state, for the wipe
static int     s_music_file = -1;

// What the script is waiting for.
enum { BUSY_NONE, BUSY_WAIT, BUSY_WAITKEY, BUSY_ANIM, BUSY_MOVE, BUSY_FRAMES, BUSY_WIPE };
static int     s_busy;
static uint32_t  s_wait;

// The opcodes.
enum {
    OP_LOAD_PICTURE  = 1,      // picture, page, x, y: an .SPR picture with its bottom-left at (x, y)
    OP_SHOW_PAGE     = 2,      // page
    OP_CLEAR_PAGE    = 3,      // page (also makes it the page drawn on)
    OP_WAIT_KEY      = 4,
    OP_WAIT          = 5,      // ticks
    OP_CAPTION       = 6,      // page, colour, 3 strings: clears the bottom strip and writes them
    OP_ANIMATE       = 7,      // mode, frames, delay, repeat, items, [background], frame data
    OP_MUSIC         = 11,     // command, value: 0x704 picks the song file, 0x702/0x703 plays song n
    OP_END           = 13,
    OP_WIPE          = 16,     // 8 words: the "rain" wipe from one page to another
    OP_COPY_PAGE     = 17,     // from, to
    OP_GRAB          = 18,     // slot, x1, x2, y1, y2, page: keep part of a page as an image
    OP_CLIP          = 19,     // x1, x2, y1, y2
    OP_MOVE          = 20,     // items, delay, once, background, then per item: slot, start, end, step
    OP_SKIP_1        = 21,     // one byte, ignored
    OP_PALETTE_CYCLE = 22,     // 0x17 start (first, count) / 0x18 stop (first) / 0x20 speed
    OP_START_MUSIC   = 25,     // song: plays it if no music is playing
    OP_NOTHING       = 26,
    OP_SKIP_1B       = 27,
    OP_PUT           = 30,     // slot, x, y, page
    OP_FRAMES        = 31,     // frames, delay, -, items, background, then per frame: (slot, x, y) per item
    OP_SOUND         = 33,     // sound effect
    OP_SKIP_2        = 34,
    OP_TEXT          = 43,     // page, colour, x, y, lines, then the strings
    OP_LOAD_PALETTE  = 56,     // palette number
};

// shared by OP_ANIMATE, OP_MOVE and OP_FRAMES
static int     s_mode, s_frames, s_delay, s_repeat, s_items, s_count, s_frame;
static int16_t  s_bg[8];
static uint32_t  s_data;                          // where the frame data starts in the script
static int     s_back;
static bool s_once;
static struct { int16_t slot, x, y, xe, ye, dx, dy, x0, y0; } s_act[MAX_ITEMS];
static bool s_moved;

// the wipe
static int16_t  s_wp[8];
static int     s_wpass;
static uint16_t  s_rowpos[100];
static uint16_t  s_colpos[160];
static bool s_wfade;

// ---- reading the script
static int rd8(void)
{
    int v = 0;

    if (s_pc < s_len) {
        v = (signed char)s_script[s_pc];
        s_pc++;
    }
    return v;
}

static int rd16(void)
{
    int v = 0;

    if (s_pc + 1 < s_len) {
        v = (int16_t)pw_read_u16_le(s_script + s_pc);
        s_pc += 2;
    }
    return v;
}

static int at16(uint32_t off)
{
    return off + 1 < s_len ? (int16_t)pw_read_u16_le(s_script + off) : 0;
}

static int rand_tc(void)
{
    s_seed = s_seed * 0x015A4E35uL + 1u;
    return (int)((s_seed >> 16) & 0x7FFF);
}

static int find_asset(const char *a, const char *b)
{
    int i = Platform_AssetFind(a);

    if (i < 0 && b != NULL) i = Platform_AssetFind(b);
    return i;
}

static int page_ok(int p)
{
    return p >= 0 && p < PAGES;
}

// ---- drawing on the pages

// Copies x1..x2, y1..y2 of page src to page dst with its bottom-left corner at
// (dx, dy); transparent: colour 0 is skipped.
static void copy_rect(int x1, int x2, int y1, int y2, int dx, int dy,
                      int src, int dst, bool transparent)
{
    int x;
    int y;
    int ty;
    int tx;
    uint8_t c;

    if (!page_ok(src) || !page_ok(dst)) return;
    ty = dy - (y2 - y1);
    for (y = y1; y <= y2; y++, ty++) {
        if (y < 0 || y >= PW_SCREEN_H || ty < 0 || ty >= PW_SCREEN_H) continue;
        for (x = x1, tx = dx; x <= x2; x++, tx++) {
            if (x < 0 || x >= PW_SCREEN_W || tx < 0 || tx >= PW_SCREEN_W) continue;
            c = s_page[src][y * PW_SCREEN_W + x];
            if (transparent && c == 0) continue;
            s_page[dst][ty * PW_SCREEN_W + tx] = c;
        }
    }
}

// Draws image `slot` with its bottom-left corner at (x, y), inside the clip
// rectangle; colour 0 is see-through.
static void put_image(int slot, int x, int y)
{
    int w;
    int h;
    int r;
    int c;
    int py;
    int px;
    const uint8_t *src;
    uint8_t *dst;

    if (slot < 0 || slot >= MAX_SLOTS || s_slot[slot].w <= 0 || !page_ok(s_active)) return;
    w = s_slot[slot].w;
    h = s_slot[slot].h;
    src = s_pool + s_slot[slot].off;
    dst = s_page[s_active];
    for (r = 0; r < h; r++) {
        py = y - h + 1 + r;
        if (py < s_clip_y1 || py > s_clip_y2 || py < 0 || py >= PW_SCREEN_H) continue;
        for (c = 0; c < w; c++) {
            px = x + c;
            if (px < s_clip_x1 || px > s_clip_x2 || px < 0 || px >= PW_SCREEN_W) continue;
            if (src[r * w + c] != 0) dst[py * PW_SCREEN_W + px] = src[r * w + c];
        }
    }
}

// Keeps x1..x2, y1..y2 of the page drawn on as image `slot`.
static void get_image(int slot, int x1, int x2, int y1, int y2)
{
    int w = x2 - x1 + 1;
    int h = y2 - y1 + 1;
    int r;
    int c;
    uint8_t *dst;

    if (slot < 0 || slot >= MAX_SLOTS || w <= 0 || h <= 0 || !page_ok(s_active)) return;
    if (s_pool_used + (uint32_t)(w * h) > POOL_BYTES) return;     // the original: "Ran out of image memory"
    s_slot[slot].off = s_pool_used;
    s_slot[slot].w = w;
    s_slot[slot].h = h;
    dst = s_pool + s_pool_used;
    s_pool_used += (uint32_t)(w * h);
    for (r = 0; r < h; r++) {
        for (c = 0; c < w; c++) {
            int sx = x1 + c;
            int sy = y1 + r;
            dst[r * w + c] = (sx >= 0 && sx < PW_SCREEN_W && sy >= 0 && sy < PW_SCREEN_H)
                ? s_page[s_active][sy * PW_SCREEN_W + sx] : 0;
        }
    }
}

static void load_spr(int n, int x, int y)
{
    char a[32];
    char b[32];
    int idx;
    uint32_t len;
    int r;
    int ty;
    int c;

    a[0] = '\0';
    pw_str_append(a, s_episode == 1 ? "PW1.GF/F" : "PW.GF/F", sizeof(a));
    pw_str_append_int(a, n, sizeof(a));
    pw_str_append(a, ".SPR", sizeof(a));
    b[0] = '\0';
    pw_str_append(b, s_episode == 1 ? "PW.GF/F" : "PW1.GF/F", sizeof(b));
    pw_str_append_int(b, n, sizeof(b));
    pw_str_append(b, ".SPR", sizeof(b));
    idx = find_asset(a, b);
    if (idx < 0 || Platform_AssetSize(idx) > SPR_MAX || !page_ok(s_active)) return;
    len = Platform_LoadAsset(idx, s_sprbuf, SPR_MAX);
    pw_spr_decode(s_sprbuf, len, s_tmp);
    // the picture's bottom row lands on y
    for (r = 0; r < PW_SCREEN_H; r++) {
        ty = r + (y - (PW_SCREEN_H - 1));
        if (ty < 0 || ty >= PW_SCREEN_H) continue;
        for (c = 0; c < PW_SCREEN_W; c++) {
            int tx = c + x;
            if (tx < 0 || tx >= PW_SCREEN_W) continue;
            s_page[s_active][ty * PW_SCREEN_W + tx] = s_tmp[r * PW_SCREEN_W + c];
        }
    }
}

// Palette P<n>, with colour 0 black.
static void load_palette(int n)
{
    char a[32];
    char b[32];
    int idx;
    int i;

    a[0] = '\0';
    pw_str_append(a, s_episode == 1 ? "PW1.MIS/PW1.P" : "PW.MIS/PW.P", sizeof(a));
    pw_str_append_int(a, n, sizeof(a));
    b[0] = '\0';
    pw_str_append(b, s_episode == 1 ? "PW.MIS/PW.P" : "PW1.MIS/PW1.P", sizeof(b));
    pw_str_append_int(b, n, sizeof(b));
    idx = find_asset(a, b);
    if (idx < 0) return;
    Platform_LoadAsset(idx, s_pal, PW_PALETTE_BYTES);
    s_pal[0] = s_pal[1] = s_pal[2] = 0;
    for (i = 0; i < 3; i++) s_cyc[i].on = false;
    memcpy(s_dac, s_pal, sizeof(s_dac));
}

// ---- palette cycling
static void cycle_start(int start, int count)
{
    int i;

    for (i = 0; i < 3 && s_cyc[i].on; i++) { }
    if (i > 2) i = 0;
    s_cyc[i].on = true;
    s_cyc[i].step = 3;
    if (count < 0) {
        s_cyc[i].step = -3;
        count = -count;
    }
    s_cyc[i].count = count;
    s_cyc[i].last = (int)s_ticks_aa;
    s_cyc[i].off = 0;
    s_cyc[i].start = start;
}

static void cycle_stop(int start)
{
    int i;

    for (i = 0; i < 3; i++) {
        if (s_cyc[i].on && s_cyc[i].start == start) break;
    }
    if (i > 2) {
        memcpy(s_dac, s_pal, sizeof(s_dac));
        for (i = 0; i < 3; i++) s_cyc[i].on = false;
        return;
    }
    memcpy(s_dac + start * 3, s_pal + start * 3, (size_t)s_cyc[i].count * 3);
    s_cyc[i].on = false;
}

static void cycle_update(void)
{
    int i;
    int k;
    int p;
    int lo;
    int hi;
    uint8_t tmp[PW_PALETTE_BYTES];

    for (i = 0; i < 3; i++) {
        if (!s_cyc[i].on) continue;
        if ((int)s_ticks_aa - s_cyc[i].last <= s_cyc_speed) continue;
        s_cyc[i].last = (int)s_ticks_aa;
        lo = s_cyc[i].start * 3;
        hi = lo + s_cyc[i].count * 3 - 3;
        if (lo < 0 || hi + 3 > PW_PALETTE_BYTES) continue;
        if (s_cyc[i].step < 0) {
            p = hi - s_cyc[i].off;
            for (k = s_cyc[i].count - 1; k >= 0; k--) {
                memcpy(tmp + k * 3, s_pal + p, 3);
                p += 3;
                if (p > hi) p = lo;
            }
        } else {
            p = lo + s_cyc[i].off;
            for (k = 0; k < s_cyc[i].count; k++) {
                memcpy(tmp + k * 3, s_pal + p, 3);
                p -= 3;
                if (p < lo) p = hi;
            }
        }
        memcpy(s_dac + lo, tmp, (size_t)s_cyc[i].count * 3);
        s_cyc[i].off += 3;
        if (s_cyc[i].off >= s_cyc[i].count * 3) s_cyc[i].off = 0;
    }
}

// ---- text
static void draw_text(const char *s, int x, int y)
{
    static const pw_rect full = { 0, 0, PW_SCREEN_W, PW_SCREEN_H };

    if (page_ok(s_active)) {
        pw_font_draw(s_page[s_active], &full, &s_font, s, x, y, (uint8_t)s_colour);
    }
}

// Reads a string from the script (a length byte, the characters, a 0).
static void rd_str(char *buf, int max)
{
    int n = (uint8_t)rd8();
    int i;

    buf[0] = '\0';
    if (n <= 0) return;
    for (i = 0; i < n && i < max - 1 && s_pc + (uint32_t)i < s_len; i++) {
        buf[i] = (char)s_script[s_pc + (uint32_t)i];
    }
    buf[i] = '\0';
    s_pc += (uint32_t)n + 1;
}

// ---- the wipe
//
// The "rain" wipe copies the new page over the old in 80 passes: each pass,
// every pair of rows grows from both ends and every pair of columns from top
// and bottom by a random 1..8 pixels.
static void wipe_pass(void)
{
    int w = s_wp[1] - s_wp[0];
    int h = s_wp[3] - s_wp[2];
    int off = s_wp[5] - s_wp[3];
    int y1 = s_wp[2];
    int src = s_wp[6];
    int dst = s_wp[7];
    int si;
    int r;
    int k;
    int a;
    int b;

    for (si = 0; si < w; si += 2) {
        r = rand_tc() % 8 + 1;
        k = si / 2;
        if (si < h && k < 100) {
            a = s_rowpos[k];
            b = a + r;
            if (a > w) a = w;
            if (b > w) b = w;
            copy_rect(a, b, si + y1, si + y1, a, si + y1 + off, src, dst, false);
            b = w - s_rowpos[k];
            a = b - r;
            if (a < 0) a = 0;
            if (b < 0) b = 0;
            copy_rect(a, b, si + 1 + y1, si + 1 + y1, a, si + 1 + y1 + off, src, dst, false);
            s_rowpos[k] = (uint16_t)(s_rowpos[k] + r);
        }
        if (k < 160) {
            a = s_colpos[k];
            b = a + r;
            if (a > h) a = h;
            if (b > h) b = h;
            copy_rect(si, si, a + y1, b + y1, si, b + y1 + off, src, dst, false);
            b = h - s_colpos[k];
            a = b - r;
            if (a < 0) a = 0;
            if (b < 0) b = 0;
            copy_rect(si + 1, si + 1, a + y1, b + y1, si + 1, b + y1 + off, src, dst, false);
            s_colpos[k] = (uint16_t)(s_colpos[k] + r);
        }
    }
}

// ---- animations
static void restore_bg(void)
{
    copy_rect(s_bg[0], s_bg[1], s_bg[2], s_bg[3], s_bg[4], s_bg[5], s_bg[6], s_back, false);
}

// An animation ended with page 1 on screen: copy it to 0 and show 0.
static void end_double_buffer(void)
{
    if (s_back == 0) {
        memcpy(s_page[0], s_page[1], PAGE_BYTES);
        s_visual = 0;
    }
}

// OP_ANIMATE: draws frame s_frame. Each item is 8 words: an image slot, or a
// rectangle to copy from a page.
static void anim_draw(void)
{
    int i;
    uint32_t p;
    int it[8];
    int k;
    int pg;
    int save_active = s_active;

    s_ticks = 0;
    if (s_mode >= 3) {
        s_active = s_back;
        restore_bg();
    }
    p = s_data + (uint32_t)(s_frame * s_items) * 16u;
    for (i = 0; i < s_items; i++, p += 16) {
        for (k = 0; k < 8; k++) it[k] = at16(p + (uint32_t)k * 2);
        pg = s_mode >= 3 ? s_back : it[7];
        if (it[1] == 0) {
            put_image(it[0], it[4], it[5]);
        } else {
            copy_rect(it[0], it[1], it[2], it[3], it[4], it[5], it[6], pg,
                      (bool)(s_mode != 0 && s_mode != 4));
        }
    }
    if (s_mode >= 3) {
        s_visual = s_back;
        s_back ^= 1;
    } else {
        s_active = save_active;
    }
}

// OP_MOVE: one step: every item moves towards its end position.
static void move_draw(void)
{
    int i;

    s_active = s_back;
    s_ticks = 0;
    restore_bg();
    s_moved = false;
    for (i = 0; i < s_items; i++) {
        put_image(s_act[i].slot, s_act[i].x, s_act[i].y);
        if (s_act[i].x != s_act[i].xe) {
            s_moved = true;
            s_act[i].x = (int16_t)(s_act[i].x + s_act[i].dx);
        }
        if (s_act[i].y != s_act[i].ye) {
            s_moved = true;
            s_act[i].y = (int16_t)(s_act[i].y + s_act[i].dy);
        }
    }
    s_visual = s_back;
    s_back ^= 1;
}

// OP_FRAMES: draws frame s_frame: an image per item.
static void frames_draw(void)
{
    int i;
    uint32_t p;

    s_active = s_back;
    s_ticks = 0;
    restore_bg();
    p = s_data + (uint32_t)(s_frame * s_items) * 6u;
    for (i = 0; i < s_items; i++, p += 6) {
        put_image(at16(p), at16(p + 2), at16(p + 4));
    }
    s_visual = s_back;
    s_back ^= 1;
}

// ---- the interpreter

// Carries out opcodes until one has to wait. Returns PW_CINE_DONE at the end.
static int run(void)
{
    int op;
    int a;
    int b;
    int c;
    int d;
    int i;
    char line[96];

    while (s_busy == BUSY_NONE) {
        if (s_pc >= s_len) return PW_CINE_DONE;
        op = (uint8_t)rd8();
        switch (op) {
        case OP_LOAD_PICTURE:
            a = rd8();
            b = rd8();
            c = rd16();
            d = rd16();
            if (page_ok(b)) s_active = b;
            load_spr(a, c, d);
            break;
        case OP_SHOW_PAGE:
            a = rd16();
            if (page_ok(a)) s_visual = a;
            break;
        case OP_CLEAR_PAGE:
            a = rd16();
            if (page_ok(a)) {
                s_active = a;
                memset(s_page[a], 0, PAGE_BYTES);
            }
            break;
        case OP_WAIT_KEY:
            s_busy = BUSY_WAITKEY;
            break;
        case OP_WAIT:
            s_wait = (uint32_t)(uint16_t)rd16();
            s_ticks = 0;
            s_busy = BUSY_WAIT;
            break;
        case OP_CAPTION:
            a = rd16();
            b = rd16();
            if (page_ok(a)) s_active = a;
            if (page_ok(s_active)) {
                memset(s_page[s_active] + 0x9C * PW_SCREEN_W, 0,
                       (size_t)(PW_SCREEN_H - 0x9C) * PW_SCREEN_W);
            }
            s_colour = b;
            for (i = 0; i < 3; i++) {
                rd_str(line, sizeof(line));
                if (line[0] != '\0') draw_text(line, 0, 0xA4 + 10 * i);
            }
            break;
        case OP_ANIMATE:
            s_mode = rd8();
            s_frames = rd8();
            s_delay = rd16();
            s_repeat = rd16();
            s_items = rd16();
            if (s_mode >= 3) {
                for (i = 0; i < 8; i++) s_bg[i] = (int16_t)rd16();
                s_back = s_visual ^ 1;
            } else {
                s_active = 1;
            }
            s_data = s_pc;
            s_pc += (uint32_t)(s_frames * s_items) * 16u;
            s_count = 1;
            s_frame = 0;
            if (s_frames <= 0 || s_items <= 0) break;
            anim_draw();
            s_busy = BUSY_ANIM;
            break;
        case OP_MUSIC:
            a = rd16();
            b = rd8();
            (void)rd8();
            if (a == 0x704) {
                s_music_file = b;
            } else if ((a == 0x702 || a == 0x703) && s_music_file >= 0) {
                pw_music_play(s_episode == 1 ? "PW1.MIS" : "PW.MIS", s_music_file, b);
            }
            break;
        case OP_END:
            return PW_CINE_DONE;
        case OP_WIPE:
            for (i = 0; i < 8; i++) s_wp[i] = (int16_t)rd16();
            memset(s_rowpos, 0, sizeof(s_rowpos));
            memset(s_colpos, 0, sizeof(s_colpos));
            s_wpass = 0;
            s_wfade = s_cycling;
            s_ticks = 0;
            s_busy = BUSY_WIPE;
            break;
        case OP_COPY_PAGE:
            a = rd8();
            b = rd8();
            if (page_ok(a) && page_ok(b) && a != b) memcpy(s_page[b], s_page[a], PAGE_BYTES);
            break;
        case OP_GRAB:
            a = rd8();
            b = rd16();
            c = rd16();
            d = rd16();
            i = rd16();
            op = rd16();
            if (page_ok(op)) s_active = op;
            get_image(a, b, c, d, i);
            break;
        case OP_CLIP:
            s_clip_x1 = rd16();
            s_clip_x2 = rd16();
            s_clip_y1 = rd16();
            s_clip_y2 = rd16();
            break;
        case OP_MOVE:
            s_items = rd8();
            s_delay = rd8();
            s_once = (bool)(rd8() != 0);
            for (i = 0; i < 7; i++) s_bg[i] = (int16_t)rd16();
            if (s_items > MAX_ITEMS) s_items = MAX_ITEMS;
            for (i = 0; i < s_items; i++) {
                s_act[i].slot = (int16_t)rd16();
                s_act[i].x = s_act[i].x0 = (int16_t)rd16();
                s_act[i].y = s_act[i].y0 = (int16_t)rd16();
                s_act[i].xe = (int16_t)rd16();
                s_act[i].ye = (int16_t)rd16();
                s_act[i].dx = (int16_t)rd16();
                s_act[i].dy = (int16_t)rd16();
            }
            s_back = s_visual ^ 1;
            move_draw();
            s_busy = BUSY_MOVE;
            break;
        case OP_SKIP_1:
            (void)rd8();
            break;
        case OP_SKIP_2:
            (void)rd8();
            (void)rd8();
            break;
        case OP_PALETTE_CYCLE:
            a = rd8();
            if (a == 0x17) {
                s_cycling = true;
                s_cyc_a = (uint8_t)rd8();
                s_cyc_b = rd8();
                cycle_start(s_cyc_a, s_cyc_b);
            } else if (a == 0x18) {
                s_cycling = false;
                cycle_stop(rd16());
            } else if (a == 0x20) {
                s_cyc_speed = rd16();
            }
            break;
        case OP_START_MUSIC:
            a = rd8();
            if (!pw_music_playing() && s_music_file >= 0) {
                pw_music_play(s_episode == 1 ? "PW1.MIS" : "PW.MIS", s_music_file, a);
            }
            break;
        case OP_NOTHING:
            break;
        case OP_SKIP_1B:
            (void)rd8();
            break;
        case OP_PUT:
            a = rd8();
            b = rd16();
            c = rd16();
            d = rd16();
            if (page_ok(d)) s_active = d;
            put_image(a, b, c);
            break;
        case OP_FRAMES:
            s_frames = rd8();
            s_delay = rd8();
            (void)rd8();
            s_items = rd8();
            for (i = 0; i < 7; i++) s_bg[i] = (int16_t)rd16();
            s_data = s_pc;
            s_pc += (uint32_t)(s_frames * s_items) * 6u;
            s_back = s_visual ^ 1;
            s_frame = 0;
            if (s_frames <= 0) break;
            frames_draw();
            s_busy = BUSY_FRAMES;
            break;
        case OP_SOUND:
            a = rd8();
            Platform_AudioLock(true);
            pw_audio_play(a);
            Platform_AudioLock(false);
            break;
        case OP_TEXT:
            a = rd16();
            s_colour = rd16();
            b = rd16();
            c = rd16();
            d = rd16();
            if (page_ok(a)) s_active = a;
            for (i = 0; i < d; i++) {
                rd_str(line, sizeof(line));
                if (line[0] != '\0') draw_text(line, b, c + 10 * i);
            }
            break;
        case OP_LOAD_PALETTE:
            s_cycling = false;
            load_palette(rd16());
            break;
        default:                       // the original: "mistake in action"
            return PW_CINE_DONE;
        }
    }
    return PW_CINE_RUNNING;
}

// ---- the public functions
bool pw_cine_start(int episode, int n)
{
    char name[32];
    int idx;
    int i;

    s_episode = episode;
    name[0] = '\0';
    if (episode == 1) {
        pw_str_append(name, "PW1.MIS/PW1.C", sizeof(name));
    } else {
        pw_str_append(name, "PW.MIS/PW", sizeof(name));
        pw_str_append_int(name, episode, sizeof(name));
        pw_str_append(name, ".C", sizeof(name));
    }
    pw_str_append_int(name, n, sizeof(name));
    idx = Platform_AssetFind(name);
    if (idx < 0 || Platform_AssetSize(idx) > SCRIPT_MAX) return false;
    s_len = Platform_LoadAsset(idx, s_script, SCRIPT_MAX);
    if (s_len < 6) return false;
    s_pc = pw_read_u16_le(s_script + 2);

    idx = find_asset(episode == 1 ? "PW1.MIS/PW1.FT0" : "PW.MIS/PW.FT0", "PW1.MIS/PW1.FT0");
    if (idx >= 0 && Platform_AssetSize(idx) <= sizeof(s_fontdata)) {
        pw_font_parse(&s_font, s_fontdata, Platform_LoadAsset(idx, s_fontdata, sizeof(s_fontdata)));
    }
    s_pool_used = 0;
    for (i = 0; i < MAX_SLOTS; i++) s_slot[i].w = 0;
    for (i = 0; i < 3; i++) s_cyc[i].on = false;
    s_cycling = false;
    s_clip_x1 = 0;
    s_clip_x2 = PW_SCREEN_W - 1;
    s_clip_y1 = 0;
    s_clip_y2 = PW_SCREEN_H - 1;
    s_busy = BUSY_NONE;
    s_music_file = -1;
    // The pages keep what the game left: page 0 is the last game screen.
    return true;
}

void pw_cine_seed(const uint8_t *screen, const uint8_t *palette)
{
    memcpy(s_page[0], screen, PAGE_BYTES);
    memcpy(s_pal, palette, PW_PALETTE_BYTES);
    memcpy(s_dac, palette, PW_PALETTE_BYTES);
    s_visual = 0;
}

void pw_cine_start_wipe(void)
{
    static const int16_t k_wp[8] = { 0, 319, 0, 199, 0, 199, 1, 0 };
    int i;

    s_len = 0;                              // no script: done after the wipe
    s_pc = 0;
    for (i = 0; i < 3; i++) s_cyc[i].on = false;
    s_cycling = false;
    s_clip_x1 = 0;
    s_clip_x2 = PW_SCREEN_W - 1;
    s_clip_y1 = 0;
    s_clip_y2 = PW_SCREEN_H - 1;
    memset(s_page[1], 0, PAGE_BYTES);       // the hidden page, cleared
    s_visual = 0;
    s_active = 1;
    for (i = 0; i < 8; i++) s_wp[i] = k_wp[i];
    memset(s_rowpos, 0, sizeof(s_rowpos));
    memset(s_colpos, 0, sizeof(s_colpos));
    s_wpass = 0;
    s_wfade = false;
    s_ticks = 0;
    s_busy = BUSY_WIPE;
}

// Waits keep the palette cycling going, like the loops in the original.
static void wait_tick(void)
{
    if (s_cycling) cycle_update();
}

int pw_cine_tick(uint32_t held, uint32_t pressed, bool any_key)
{
    int r;

    (void)held;
    s_ticks++;
    s_ticks_aa++;
    if (pressed & PW_BTN_QUIT) {
        memcpy(s_dac, s_pal, sizeof(s_dac));
        return PW_CINE_QUIT;
    }
    if (pressed & PW_BTN_ESCAPE) {
        memcpy(s_dac, s_pal, sizeof(s_dac));
        return PW_CINE_SKIPPED;
    }
    switch (s_busy) {
    case BUSY_WAIT:
        wait_tick();
        if (s_ticks >= s_wait) s_busy = BUSY_NONE;
        break;
    case BUSY_WAITKEY:
        wait_tick();
        if (any_key) s_busy = BUSY_NONE;
        break;
    case BUSY_WIPE:
        wipe_pass();
        if (s_wfade) cycle_update();
        if (++s_wpass >= 80) {
            copy_rect(s_wp[0], s_wp[1], s_wp[2], s_wp[3], s_wp[4], s_wp[5], s_wp[6], s_wp[7], false);
            s_busy = BUSY_NONE;
        }
        break;
    case BUSY_ANIM:
        wait_tick();
        if (s_ticks < (uint32_t)s_delay) break;
        if (++s_frame >= s_frames) {
            s_frame = 0;
            if (s_count < s_repeat || s_repeat == 0x9B) {
                s_count++;
            } else {
                if (s_mode >= 3) end_double_buffer();
                s_busy = BUSY_NONE;
                break;
            }
        }
        anim_draw();
        break;
    case BUSY_MOVE:
        wait_tick();
        if (s_ticks < (uint32_t)s_delay) break;
        if (!s_moved) {
            if (s_once) {
                end_double_buffer();
                s_busy = BUSY_NONE;
                break;
            }
            for (r = 0; r < s_items; r++) {
                s_act[r].x = s_act[r].x0;
                s_act[r].y = s_act[r].y0;
            }
        }
        move_draw();
        break;
    case BUSY_FRAMES:
        wait_tick();
        if (s_ticks < (uint32_t)s_delay) break;
        if (++s_frame >= s_frames) {
            end_double_buffer();
            s_busy = BUSY_NONE;
            break;
        }
        frames_draw();
        break;
    default:
        break;
    }
    if (s_busy == BUSY_NONE) {
        r = run();
        if (r != PW_CINE_RUNNING) {
            memcpy(s_dac, s_pal, sizeof(s_dac));
            return r;
        }
    }
    return PW_CINE_RUNNING;
}

const uint8_t *pw_cine_frame(void)
{
    return s_page[s_visual];
}

const uint8_t *pw_cine_palette(void)
{
    return s_dac;
}
