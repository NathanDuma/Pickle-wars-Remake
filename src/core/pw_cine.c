/*
 * pw_cine.c - see pw_cine.h. Port of the interpreter f_08C10 (PW1.EXE) and
 * the helpers it calls: the rain wipe f_0A3DC, palette cycling f_06BE1,
 * palette loading f_06EB4, and the page/blit primitives of the graphics
 * library. Original addresses are given per opcode.
 */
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

/* ---------------------------------------------------------------- state */
static pw_u8   s_page[PAGES][PAGE_BYTES];
static pw_u8   s_pool[POOL_BYTES];
static pw_u32  s_pool_used;
static struct { pw_u32 off; int w, h; } s_slot[MAX_SLOTS];

static pw_u8   s_script[SCRIPT_MAX];
static pw_u32  s_len;
static pw_u32  s_pc;
static int     s_episode;

static pw_u8   s_sprbuf[SPR_MAX];
static pw_u8   s_tmp[PAGE_BYTES];
static pw_u8   s_fontdata[2048];
static pw_font s_font;

static int     s_active;
static int     s_visual;
static int     s_clip_x1, s_clip_x2, s_clip_y1, s_clip_y2;   /* DS:40E0, 40DE, 40E4, 40E2 */
static int     s_colour;

static pw_u8   s_pal[PW_PALETTE_BYTES];        /* DS:8FB0: the loaded palette */
static pw_u8   s_dac[PW_PALETTE_BYTES];        /* what is on screen          */

/* palette cycling (f_06BE1): three slots */
static struct {
    pw_bool on;
    int start, count, step, off, last;
} s_cyc[3];
static int     s_cyc_speed = 4;                /* DS:8F70 */
static pw_bool s_cycling;                       /* [bp-0x32] */
static int     s_cyc_a, s_cyc_b;                /* [bp-0x30], [bp-0x2e] */

static pw_u32  s_ticks;                         /* DS:00A8 */
static pw_u32  s_ticks_aa;                      /* DS:00AA */
static pw_u32  s_seed = 1;                      /* Turbo C rand() */
static int     s_music_file = -1;

/* the blocking operation in progress */
enum { OP_NONE, OP_WAIT, OP_WAITKEY, OP_ANIM, OP_MOVE, OP_FRAMES, OP_WIPE };
static int     s_op;
static pw_u32  s_wait;

/* op 7 / 20 / 31 shared */
static int     s_mode, s_frames, s_delay, s_repeat, s_items, s_count, s_frame;
static pw_s16  s_bg[8];
static pw_u32  s_data;                          /* offset of the frame data */
static int     s_back;
static pw_bool s_once;
static struct { pw_s16 slot, x, y, xe, ye, dx, dy, x0, y0; } s_act[MAX_ITEMS];
static pw_bool s_moved;

/* wipe */
static pw_s16  s_wp[8];
static int     s_wpass;
static pw_u16  s_rowpos[100];
static pw_u16  s_colpos[160];
static pw_bool s_wfade;

/* --------------------------------------------------------------- helpers */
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
        v = (pw_s16)pw_read_u16_le(s_script + s_pc);
        s_pc += 2;
    }
    return v;
}

static int at16(pw_u32 off)
{
    return off + 1 < s_len ? (pw_s16)pw_read_u16_le(s_script + off) : 0;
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

/* f_1E2B8 / f_1D50E: copy x1..x2, y1..y2 of page src to page dst with the
 * bottom-left corner at (dx, dy); transparent skips colour 0 */
static void copy_rect(int x1, int x2, int y1, int y2, int dx, int dy,
                      int src, int dst, pw_bool transparent)
{
    int x;
    int y;
    int ty;
    int tx;
    pw_u8 c;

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

/* f_16547: putimage at (x, y) = bottom-left, clipped to the clip rect;
 * colour 0 is transparent (checked against the title screen sprites) */
static void put_image(int slot, int x, int y)
{
    int w;
    int h;
    int r;
    int c;
    int py;
    int px;
    const pw_u8 *src;
    pw_u8 *dst;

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

/* f_1A0C7: getimage of x1..x2, y1..y2 of the active page */
static void get_image(int slot, int x1, int x2, int y1, int y2)
{
    int w = x2 - x1 + 1;
    int h = y2 - y1 + 1;
    int r;
    int c;
    pw_u8 *dst;

    if (slot < 0 || slot >= MAX_SLOTS || w <= 0 || h <= 0 || !page_ok(s_active)) return;
    if (s_pool_used + (pw_u32)(w * h) > POOL_BYTES) return;     /* "Ran out of image memory" */
    s_slot[slot].off = s_pool_used;
    s_slot[slot].w = w;
    s_slot[slot].h = h;
    dst = s_pool + s_pool_used;
    s_pool_used += (pw_u32)(w * h);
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
    pw_u32 len;
    int r;
    int ty;
    int c;

    a[0] = '\0';
    pw_strcat(a, s_episode == 1 ? "PW1.GF/F" : "PW.GF/F", sizeof(a));
    pw_strcat_int(a, n, sizeof(a));
    pw_strcat(a, ".SPR", sizeof(a));
    b[0] = '\0';
    pw_strcat(b, s_episode == 1 ? "PW.GF/F" : "PW1.GF/F", sizeof(b));
    pw_strcat_int(b, n, sizeof(b));
    pw_strcat(b, ".SPR", sizeof(b));
    idx = find_asset(a, b);
    if (idx < 0 || Platform_AssetSize(idx) > SPR_MAX || !page_ok(s_active)) return;
    len = Platform_LoadAsset(idx, s_sprbuf, SPR_MAX);
    pw_spr_decode(s_sprbuf, len, s_tmp);
    /* the file is a bottom-up screen: its bottom row lands on y */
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

/* f_06EB4: palette "pw1.p<n>", colour 0 forced to black */
static void load_palette(int n)
{
    char a[32];
    char b[32];
    int idx;
    int i;

    a[0] = '\0';
    pw_strcat(a, s_episode == 1 ? "PW1.MIS/PW1.P" : "PW.MIS/PW.P", sizeof(a));
    pw_strcat_int(a, n, sizeof(a));
    b[0] = '\0';
    pw_strcat(b, s_episode == 1 ? "PW.MIS/PW.P" : "PW1.MIS/PW1.P", sizeof(b));
    pw_strcat_int(b, n, sizeof(b));
    idx = find_asset(a, b);
    if (idx < 0) return;
    Platform_LoadAsset(idx, s_pal, PW_PALETTE_BYTES);
    s_pal[0] = s_pal[1] = s_pal[2] = 0;
    for (i = 0; i < 3; i++) s_cyc[i].on = PW_FALSE;
    memcpy(s_dac, s_pal, sizeof(s_dac));
}

/* ------------------------------------------------- palette cycling (6BE1) */
static void cycle_start(int start, int count)
{
    int i;

    for (i = 0; i < 3 && s_cyc[i].on; i++) { }
    if (i > 2) i = 0;
    s_cyc[i].on = PW_TRUE;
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
        for (i = 0; i < 3; i++) s_cyc[i].on = PW_FALSE;
        return;
    }
    memcpy(s_dac + start * 3, s_pal + start * 3, (size_t)s_cyc[i].count * 3);
    s_cyc[i].on = PW_FALSE;
}

static void cycle_update(void)
{
    int i;
    int k;
    int p;
    int lo;
    int hi;
    pw_u8 tmp[PW_PALETTE_BYTES];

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

/* ------------------------------------------------------------ text (640E) */
static void draw_text(const char *s, int x, int y)
{
    static const pw_rect full = { 0, 0, PW_SCREEN_W, PW_SCREEN_H };

    if (page_ok(s_active)) {
        pw_font_draw(s_page[s_active], &full, &s_font, s, x, y, (pw_u8)s_colour);
    }
}

/* reads a (len, chars, NUL) string; returns it in buf ("" for len 0) */
static void rd_str(char *buf, int max)
{
    int n = (pw_u8)rd8();
    int i;

    buf[0] = '\0';
    if (n <= 0) return;
    for (i = 0; i < n && i < max - 1 && s_pc + (pw_u32)i < s_len; i++) {
        buf[i] = (char)s_script[s_pc + (pw_u32)i];
    }
    buf[i] = '\0';
    s_pc += (pw_u32)n + 1;
}

/* ------------------------------------------------------------- the wipe */
/* f_0A3DC, one pass of its 80 */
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
            copy_rect(a, b, si + y1, si + y1, a, si + y1 + off, src, dst, PW_FALSE);
            b = w - s_rowpos[k];
            a = b - r;
            if (a < 0) a = 0;
            if (b < 0) b = 0;
            copy_rect(a, b, si + 1 + y1, si + 1 + y1, a, si + 1 + y1 + off, src, dst, PW_FALSE);
            s_rowpos[k] = (pw_u16)(s_rowpos[k] + r);
        }
        if (k < 160) {
            a = s_colpos[k];
            b = a + r;
            if (a > h) a = h;
            if (b > h) b = h;
            copy_rect(si, si, a + y1, b + y1, si, b + y1 + off, src, dst, PW_FALSE);
            b = h - s_colpos[k];
            a = b - r;
            if (a < 0) a = 0;
            if (b < 0) b = 0;
            copy_rect(si + 1, si + 1, a + y1, b + y1, si + 1, b + y1 + off, src, dst, PW_FALSE);
            s_colpos[k] = (pw_u16)(s_colpos[k] + r);
        }
    }
}

/* ------------------------------------------------------------ animation */
static void restore_bg(void)
{
    copy_rect(s_bg[0], s_bg[1], s_bg[2], s_bg[3], s_bg[4], s_bg[5], s_bg[6], s_back, PW_FALSE);
}

/* a665: the animation ended with page 1 on screen: copy it to 0 and show 0 */
static void end_double_buffer(void)
{
    if (s_back == 0) {
        memcpy(s_page[0], s_page[1], PAGE_BYTES);
        s_visual = 0;
    }
}

/* op 7: draw frame s_frame */
static void anim_draw(void)
{
    int i;
    pw_u32 p;
    int it[8];
    int k;
    int pg;
    int save_active = s_active;

    s_ticks = 0;
    if (s_mode >= 3) {
        s_active = s_back;
        restore_bg();
    }
    p = s_data + (pw_u32)(s_frame * s_items) * 16u;
    for (i = 0; i < s_items; i++, p += 16) {
        for (k = 0; k < 8; k++) it[k] = at16(p + (pw_u32)k * 2);
        pg = s_mode >= 3 ? s_back : it[7];
        if (it[1] == 0) {
            put_image(it[0], it[4], it[5]);
        } else {
            copy_rect(it[0], it[1], it[2], it[3], it[4], it[5], it[6], pg,
                      (pw_bool)(s_mode != 0 && s_mode != 4));
        }
    }
    if (s_mode >= 3) {
        s_visual = s_back;
        s_back ^= 1;
    } else {
        s_active = save_active;
    }
}

/* op 20: one step */
static void move_draw(void)
{
    int i;

    s_active = s_back;
    s_ticks = 0;
    restore_bg();
    s_moved = PW_FALSE;
    for (i = 0; i < s_items; i++) {
        put_image(s_act[i].slot, s_act[i].x, s_act[i].y);
        if (s_act[i].x != s_act[i].xe) {
            s_moved = PW_TRUE;
            s_act[i].x = (pw_s16)(s_act[i].x + s_act[i].dx);
        }
        if (s_act[i].y != s_act[i].ye) {
            s_moved = PW_TRUE;
            s_act[i].y = (pw_s16)(s_act[i].y + s_act[i].dy);
        }
    }
    s_visual = s_back;
    s_back ^= 1;
}

/* op 31: frame s_frame */
static void frames_draw(void)
{
    int i;
    pw_u32 p;

    s_active = s_back;
    s_ticks = 0;
    restore_bg();
    p = s_data + (pw_u32)(s_frame * s_items) * 6u;
    for (i = 0; i < s_items; i++, p += 6) {
        put_image(at16(p), at16(p + 2), at16(p + 4));
    }
    s_visual = s_back;
    s_back ^= 1;
}

/* ------------------------------------------------------------- opcodes */
/* runs opcodes until one blocks; returns PW_CINE_DONE at the end */
static int run(void)
{
    int op;
    int a;
    int b;
    int c;
    int d;
    int i;
    char line[96];

    while (s_op == OP_NONE) {
        if (s_pc >= s_len) return PW_CINE_DONE;
        op = (pw_u8)rd8();
        switch (op) {
        case 1:                                           /* 0x92D3 */
            a = rd8();
            b = rd8();
            c = rd16();
            d = rd16();
            if (page_ok(b)) s_active = b;
            load_spr(a, c, d);
            break;
        case 2:                                           /* 0x938B */
            a = rd16();
            if (page_ok(a)) s_visual = a;
            break;
        case 3:                                           /* 0x93EF */
            a = rd16();
            if (page_ok(a)) {
                s_active = a;
                memset(s_page[a], 0, PAGE_BYTES);
            }
            break;
        case 4:                                           /* 0x9FBE */
            s_op = OP_WAITKEY;
            break;
        case 5:                                           /* 0xA00B */
            s_wait = (pw_u32)(pw_u16)rd16();
            s_ticks = 0;
            s_op = OP_WAIT;
            break;
        case 6:                                           /* 0xA070 */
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
        case 7:                                           /* 0x9C1E */
            s_mode = rd8();
            s_frames = rd8();
            s_delay = rd16();
            s_repeat = rd16();
            s_items = rd16();
            if (s_mode >= 3) {
                for (i = 0; i < 8; i++) s_bg[i] = (pw_s16)rd16();
                s_back = s_visual ^ 1;
            } else {
                s_active = 1;
            }
            s_data = s_pc;
            s_pc += (pw_u32)(s_frames * s_items) * 16u;
            s_count = 1;
            s_frame = 0;
            if (s_frames <= 0 || s_items <= 0) break;
            anim_draw();
            s_op = OP_ANIM;
            break;
        case 11:                                          /* 0xA32F */
            a = rd16();
            b = rd8();
            (void)rd8();
            if (a == 0x704) {
                s_music_file = b;
            } else if ((a == 0x702 || a == 0x703) && s_music_file >= 0) {
                pw_music_play(s_episode == 1 ? "PW1.MIS" : "PW.MIS", s_music_file, b);
            }
            break;
        case 13:
            return PW_CINE_DONE;
        case 16:                                          /* 0x9004 */
            for (i = 0; i < 8; i++) s_wp[i] = (pw_s16)rd16();
            memset(s_rowpos, 0, sizeof(s_rowpos));
            memset(s_colpos, 0, sizeof(s_colpos));
            s_wpass = 0;
            s_wfade = s_cycling;
            s_ticks = 0;
            s_op = OP_WIPE;
            break;
        case 17:                                          /* 0x941B: copy page */
            a = rd8();
            b = rd8();
            if (page_ok(a) && page_ok(b) && a != b) memcpy(s_page[b], s_page[a], PAGE_BYTES);
            break;
        case 18:                                          /* 0x951F */
            a = rd8();
            b = rd16();
            c = rd16();
            d = rd16();
            i = rd16();
            op = rd16();
            if (page_ok(op)) s_active = op;
            get_image(a, b, c, d, i);
            break;
        case 19:                                          /* 0x944B */
            s_clip_x1 = rd16();
            s_clip_x2 = rd16();
            s_clip_y1 = rd16();
            s_clip_y2 = rd16();
            break;
        case 20:                                          /* 0x9680 */
            s_items = rd8();
            s_delay = rd8();
            s_once = (pw_bool)(rd8() != 0);
            for (i = 0; i < 7; i++) s_bg[i] = (pw_s16)rd16();
            if (s_items > MAX_ITEMS) s_items = MAX_ITEMS;
            for (i = 0; i < s_items; i++) {
                s_act[i].slot = (pw_s16)rd16();
                s_act[i].x = s_act[i].x0 = (pw_s16)rd16();
                s_act[i].y = s_act[i].y0 = (pw_s16)rd16();
                s_act[i].xe = (pw_s16)rd16();
                s_act[i].ye = (pw_s16)rd16();
                s_act[i].dx = (pw_s16)rd16();
                s_act[i].dy = (pw_s16)rd16();
            }
            s_back = s_visual ^ 1;
            move_draw();
            s_op = OP_MOVE;
            break;
        case 21:                                          /* 0x946E */
            (void)rd8();
            break;
        case 34:
            (void)rd8();
            (void)rd8();
            break;
        case 22:                                          /* 0x8F25 */
            a = rd8();
            if (a == 0x17) {
                s_cycling = PW_TRUE;
                s_cyc_a = (pw_u8)rd8();
                s_cyc_b = rd8();
                cycle_start(s_cyc_a, s_cyc_b);
            } else if (a == 0x18) {
                s_cycling = PW_FALSE;
                cycle_stop(rd16());
            } else if (a == 0x20) {
                s_cyc_speed = rd16();
            }
            break;
        case 25:                                          /* 0xA2F1 */
            a = rd8();
            if (!pw_music_playing() && s_music_file >= 0) {
                pw_music_play(s_episode == 1 ? "PW1.MIS" : "PW.MIS", s_music_file, a);
            }
            break;
        case 26:
            break;
        case 27:
            (void)rd8();
            break;
        case 30:                                          /* 0x947D */
            a = rd8();
            b = rd16();
            c = rd16();
            d = rd16();
            if (page_ok(d)) s_active = d;
            put_image(a, b, c);
            break;
        case 31:                                          /* 0x9A53 */
            s_frames = rd8();
            s_delay = rd8();
            (void)rd8();
            s_items = rd8();
            for (i = 0; i < 7; i++) s_bg[i] = (pw_s16)rd16();
            s_data = s_pc;
            s_pc += (pw_u32)(s_frames * s_items) * 6u;
            s_back = s_visual ^ 1;
            s_frame = 0;
            if (s_frames <= 0) break;
            frames_draw();
            s_op = OP_FRAMES;
            break;
        case 33:                                          /* 0x8E78 */
            a = rd8();
            Platform_AudioLock(PW_TRUE);
            pw_audio_play(a);
            Platform_AudioLock(PW_FALSE);
            break;
        case 43:                                          /* 0xA16C */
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
        case 56:                                          /* 0x8FC3 */
            s_cycling = PW_FALSE;
            load_palette(rd16());
            break;
        default:                                          /* 0xA392: "mistake in action" */
            return PW_CINE_DONE;
        }
    }
    return PW_CINE_RUNNING;
}

/* ---------------------------------------------------------------- public */
pw_bool pw_cine_start(int episode, int n)
{
    char name[32];
    int idx;
    int i;

    s_episode = episode;
    name[0] = '\0';
    if (episode == 1) {
        pw_strcat(name, "PW1.MIS/PW1.C", sizeof(name));
    } else {
        pw_strcat(name, "PW.MIS/PW", sizeof(name));
        pw_strcat_int(name, episode, sizeof(name));
        pw_strcat(name, ".C", sizeof(name));
    }
    pw_strcat_int(name, n, sizeof(name));
    idx = Platform_AssetFind(name);
    if (idx < 0 || Platform_AssetSize(idx) > SCRIPT_MAX) return PW_FALSE;
    s_len = Platform_LoadAsset(idx, s_script, SCRIPT_MAX);
    if (s_len < 6) return PW_FALSE;
    s_pc = pw_read_u16_le(s_script + 2);

    idx = find_asset(episode == 1 ? "PW1.MIS/PW1.FT0" : "PW.MIS/PW.FT0", "PW1.MIS/PW1.FT0");
    if (idx >= 0 && Platform_AssetSize(idx) <= sizeof(s_fontdata)) {
        pw_font_parse(&s_font, s_fontdata, Platform_LoadAsset(idx, s_fontdata, sizeof(s_fontdata)));
    }
    s_pool_used = 0;
    for (i = 0; i < MAX_SLOTS; i++) s_slot[i].w = 0;
    for (i = 0; i < 3; i++) s_cyc[i].on = PW_FALSE;
    s_cycling = PW_FALSE;
    s_clip_x1 = 0;
    s_clip_x2 = PW_SCREEN_W - 1;
    s_clip_y1 = 0;
    s_clip_y2 = PW_SCREEN_H - 1;
    s_op = OP_NONE;
    s_music_file = -1;
    /* the pages keep what the game left: page 0 is the last game screen */
    return PW_TRUE;
}

void pw_cine_seed(const pw_u8 *screen, const pw_u8 *palette)
{
    memcpy(s_page[0], screen, PAGE_BYTES);
    memcpy(s_pal, palette, PW_PALETTE_BYTES);
    memcpy(s_dac, palette, PW_PALETTE_BYTES);
    s_visual = 0;
}

void pw_cine_start_wipe(void)
{
    static const pw_s16 k_wp[8] = { 0, 319, 0, 199, 0, 199, 1, 0 };
    int i;

    s_len = 0;                              /* no script: done after the wipe */
    s_pc = 0;
    for (i = 0; i < 3; i++) s_cyc[i].on = PW_FALSE;
    s_cycling = PW_FALSE;
    s_clip_x1 = 0;
    s_clip_x2 = PW_SCREEN_W - 1;
    s_clip_y1 = 0;
    s_clip_y2 = PW_SCREEN_H - 1;
    memset(s_page[1], 0, PAGE_BYTES);       /* cleardevice() on the hidden page */
    s_visual = 0;
    s_active = 1;
    for (i = 0; i < 8; i++) s_wp[i] = k_wp[i];
    memset(s_rowpos, 0, sizeof(s_rowpos));
    memset(s_colpos, 0, sizeof(s_colpos));
    s_wpass = 0;
    s_wfade = PW_FALSE;
    s_ticks = 0;
    s_op = OP_WIPE;
}

/* waits keep the palette cycling going, like the loops in the original */
static void wait_tick(void)
{
    if (s_cycling) cycle_update();
}

int pw_cine_tick(pw_u32 held, pw_u32 pressed, pw_bool any_key)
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
    switch (s_op) {
    case OP_WAIT:
        wait_tick();
        if (s_ticks >= s_wait) s_op = OP_NONE;
        break;
    case OP_WAITKEY:
        wait_tick();
        if (any_key) s_op = OP_NONE;
        break;
    case OP_WIPE:
        wipe_pass();
        if (s_wfade) cycle_update();
        if (++s_wpass >= 80) {
            copy_rect(s_wp[0], s_wp[1], s_wp[2], s_wp[3], s_wp[4], s_wp[5], s_wp[6], s_wp[7], PW_FALSE);
            s_op = OP_NONE;
        }
        break;
    case OP_ANIM:
        wait_tick();
        if (s_ticks < (pw_u32)s_delay) break;
        if (++s_frame >= s_frames) {
            s_frame = 0;
            if (s_count < s_repeat || s_repeat == 0x9B) {
                s_count++;
            } else {
                if (s_mode >= 3) end_double_buffer();
                s_op = OP_NONE;
                break;
            }
        }
        anim_draw();
        break;
    case OP_MOVE:
        wait_tick();
        if (s_ticks < (pw_u32)s_delay) break;
        if (!s_moved) {
            if (s_once) {
                end_double_buffer();
                s_op = OP_NONE;
                break;
            }
            for (r = 0; r < s_items; r++) {
                s_act[r].x = s_act[r].x0;
                s_act[r].y = s_act[r].y0;
            }
        }
        move_draw();
        break;
    case OP_FRAMES:
        wait_tick();
        if (s_ticks < (pw_u32)s_delay) break;
        if (++s_frame >= s_frames) {
            end_double_buffer();
            s_op = OP_NONE;
            break;
        }
        frames_draw();
        break;
    default:
        break;
    }
    if (s_op == OP_NONE) {
        r = run();
        if (r != PW_CINE_RUNNING) {
            memcpy(s_dac, s_pal, sizeof(s_dac));
            return r;
        }
    }
    return PW_CINE_RUNNING;
}

const pw_u8 *pw_cine_frame(void)
{
    return s_page[s_visual];
}

const pw_u8 *pw_cine_palette(void)
{
    return s_dac;
}
