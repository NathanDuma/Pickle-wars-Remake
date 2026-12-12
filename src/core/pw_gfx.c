// pw_gfx.c - drawing into the 320x200 screen (see pw_gfx.h).
#include <string.h>
#include "pw_gfx.h"
#include "pw_bytes.h"
#include "pw_types.h"

static inline int min_int(int a, int b) { return a < b ? a : b; }
static inline int max_int(int a, int b) { return a > b ? a : b; }

static inline bool on_screen(int x, int y)
{
    return x >= 0 && x < PW_SCREEN_W && y >= 0 && y < PW_SCREEN_H;
}

bool pw_ctileset_parse(pw_ctileset *set, const uint8_t *data, int len)
{
    if (len < 2) {
        return false;
    }
    int n = pw_read_u16_le(data);
    if (n > PW_MAX_CTILES) {
        return false;
    }
    set->count = n;
    int pos = 2;
    for (int i = 0; i < n; i++) {
        pw_ctile *t = &set->tile[i];
        if (pos + 4 > len) {
            return false;
        }
        t->w = pw_read_u16_le(data + pos);
        t->h = pw_read_u16_le(data + pos + 2);
        pos += 4;
        int area = t->w * t->h;
        if (pos + 2 * area > len) {
            return false;
        }
        t->pix = data + pos;
        t->mask = data + pos + area;
        pos += 2 * area;
    }
    return true;
}

// The part of a w x h box at (dx, dy) that falls inside clip.
typedef struct {
    int src_x, src_y;              // offset into the box
    int x, y;                      // where it lands on the screen
    int w, h;
} visible_part;

static bool clip_box(const pw_rect *clip, int dx, int dy, int w, int h, visible_part *v)
{
    int x0 = max_int(dx, clip->x);
    int y0 = max_int(dy, clip->y);
    int x1 = min_int(dx + w, clip->x + clip->w);
    int y1 = min_int(dy + h, clip->y + clip->h);

    if (x1 <= x0 || y1 <= y0) {
        return false;
    }
    *v = (visible_part){ .src_x = x0 - dx, .src_y = y0 - dy, .x = x0, .y = y0,
                         .w = x1 - x0, .h = y1 - y0 };
    return true;
}

void pw_draw_sheet_cell(uint8_t *fb, const pw_rect *clip, const uint8_t *sheet,
                        int index, int dx, int dy)
{
    visible_part v;

    if (!clip_box(clip, dx, dy, 16, 16, &v)) {
        return;
    }
    int cell_x = (index % 20) * 16;
    int cell_y = (index / 20) * 16;
    const uint8_t *src = sheet + (cell_y + v.src_y) * PW_SCREEN_W + cell_x + v.src_x;
    for (int y = 0; y < v.h; y++) {
        memcpy(fb + (v.y + y) * PW_SCREEN_W + v.x, src + y * PW_SCREEN_W, (size_t)v.w);
    }
}

void pw_draw_ctile(uint8_t *fb, const pw_rect *clip, const pw_ctile *t, int dx, int dy)
{
    visible_part v;

    if (t->w == 0 || !clip_box(clip, dx, dy, t->w, t->h, &v)) {
        return;
    }
    for (int y = 0; y < v.h; y++) {
        const uint8_t *pix = t->pix + (v.src_y + y) * t->w + v.src_x;
        const uint8_t *mask = t->mask + (v.src_y + y) * t->w + v.src_x;
        uint8_t *dst = fb + (v.y + y) * PW_SCREEN_W + v.x;
        for (int x = 0; x < v.w; x++) {
            if (mask[x]) {
                dst[x] = pix[x];
            }
        }
    }
}

// a mod n, always 0..n-1 (C's % can give a negative result)
static inline int wrap(int a, int n)
{
    int r = a % n;
    return r < 0 ? r + n : r;
}

void pw_draw_wrapped_page(uint8_t *fb, const pw_rect *clip, const uint8_t *page, int ox, int oy)
{
    for (int y = 0; y < clip->h; y++) {
        uint8_t *dst = fb + (clip->y + y) * PW_SCREEN_W + clip->x;
        const uint8_t *src = page + wrap(oy + y, PW_SCREEN_H) * PW_SCREEN_W;
        for (int x = 0; x < clip->w; x++) {
            dst[x] = src[wrap(ox + x, PW_SCREEN_W)];
        }
    }
}

void pw_draw_page(uint8_t *fb, const uint8_t *page)
{
    memcpy(fb, page, (size_t)PW_SCREEN_W * PW_SCREEN_H);
}

void pw_fill_box(uint8_t *fb, int x1, int x2, int y1, int y2, uint8_t colour)
{
    x1 = max_int(x1, 0);
    y1 = max_int(y1, 0);
    x2 = min_int(x2, PW_SCREEN_W - 1);
    y2 = min_int(y2, PW_SCREEN_H - 1);
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            fb[y * PW_SCREEN_W + x] = colour;
        }
    }
}

void pw_frame_box(uint8_t *fb, int x1, int x2, int y1, int y2, int tw, int th, uint8_t colour)
{
    pw_fill_box(fb, x1, x2, y1, min_int(y1 + th - 1, y2), colour);            // top
    pw_fill_box(fb, x1, x2, max_int(y2 - th + 1, y1), y2, colour);            // bottom
    pw_fill_box(fb, x1, min_int(x1 + tw - 1, x2), y1, y2, colour);            // left
    pw_fill_box(fb, max_int(x2 - tw + 1, x1), x2, y1, y2, colour);            // right
}

static inline int sign(int a) { return (a > 0) - (a < 0); }

void pw_line_rel(uint8_t *fb, int x, int y, int dx, int dy, uint8_t colour)
{
    // The game only draws horizontal and vertical lines.
    int length = dx != 0 ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int step_x = sign(dx);
    int step_y = sign(dy);

    for (int i = 0; i <= length; i++, x += step_x, y += step_y) {
        if (on_screen(x, y)) {
            fb[y * PW_SCREEN_W + x] = colour;
        }
    }
}

void pw_put_image(uint8_t *fb, const uint8_t *page, int sx, int sy, int w, int h, int dx, int dy)
{
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (!on_screen(dx + x, dy + y) || !on_screen(sx + x, sy + y)) {
                continue;
            }
            uint8_t c = page[(sy + y) * PW_SCREEN_W + sx + x];
            if (c != 0) {
                fb[(dy + y) * PW_SCREEN_W + dx + x] = c;
            }
        }
    }
}
