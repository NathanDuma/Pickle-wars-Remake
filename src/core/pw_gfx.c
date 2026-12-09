/*
 * pw_gfx.c - clipped blits into the 320x200 framebuffer.
 */
#include <string.h>
#include "pw_gfx.h"
#include "pw_bytes.h"

pw_bool pw_ctileset_parse(pw_ctileset *set, const pw_u8 *data, pw_u32 len)
{
    pw_u32 pos;
    pw_u32 n;
    pw_u32 i;
    pw_u32 area;

    if (len < 2) {
        return PW_FALSE;
    }
    n = pw_read_u16_le(data);
    if (n > PW_MAX_CTILES) {
        return PW_FALSE;
    }
    set->count = (pw_u16)n;
    pos = 2;
    for (i = 0; i < n; i++) {
        if (pos + 4 > len) {
            return PW_FALSE;
        }
        set->tile[i].w = pw_read_u16_le(data + pos);
        set->tile[i].h = pw_read_u16_le(data + pos + 2);
        pos += 4;
        area = (pw_u32)set->tile[i].w * set->tile[i].h;
        if (pos + 2 * area > len) {
            return PW_FALSE;
        }
        set->tile[i].pix = data + pos;
        set->tile[i].mask = data + pos + area;
        pos += 2 * area;
    }
    return PW_TRUE;
}

/* Intersect [dx, dx+w) x [dy, dy+h) with clip. Returns PW_FALSE if empty.
 * Outputs the source offset and visible size. */
static pw_bool clip_box(const pw_rect *clip, int dx, int dy, int w, int h,
                        int *sx, int *sy, int *ox, int *oy, int *cw, int *ch)
{
    int x0;
    int y0;
    int x1;
    int y1;

    x0 = dx > clip->x ? dx : clip->x;
    y0 = dy > clip->y ? dy : clip->y;
    x1 = dx + w < clip->x + clip->w ? dx + w : clip->x + clip->w;
    y1 = dy + h < clip->y + clip->h ? dy + h : clip->y + clip->h;
    if (x1 <= x0 || y1 <= y0) {
        return PW_FALSE;
    }
    *sx = x0 - dx;
    *sy = y0 - dy;
    *ox = x0;
    *oy = y0;
    *cw = x1 - x0;
    *ch = y1 - y0;
    return PW_TRUE;
}

void pw_draw_sheet_cell(pw_u8 *fb, const pw_rect *clip, const pw_u8 *sheet,
                        int index, int dx, int dy)
{
    int sx, sy, ox, oy, cw, ch;
    int y;
    const pw_u8 *src;

    if (!clip_box(clip, dx, dy, 16, 16, &sx, &sy, &ox, &oy, &cw, &ch)) {
        return;
    }
    src = sheet + ((index / 20) * 16 + sy) * PW_SCREEN_W + (index % 20) * 16 + sx;
    for (y = 0; y < ch; y++) {
        memcpy(fb + (oy + y) * PW_SCREEN_W + ox, src + y * PW_SCREEN_W, (size_t)cw);
    }
}

void pw_draw_ctile(pw_u8 *fb, const pw_rect *clip, const pw_ctile *t, int dx, int dy)
{
    int sx, sy, ox, oy, cw, ch;
    int x;
    int y;
    const pw_u8 *pix;
    const pw_u8 *mask;
    pw_u8 *dst;

    if (t->w == 0 || !clip_box(clip, dx, dy, t->w, t->h, &sx, &sy, &ox, &oy, &cw, &ch)) {
        return;
    }
    for (y = 0; y < ch; y++) {
        pix = t->pix + (sy + y) * t->w + sx;
        mask = t->mask + (sy + y) * t->w + sx;
        dst = fb + (oy + y) * PW_SCREEN_W + ox;
        for (x = 0; x < cw; x++) {
            if (mask[x]) {
                dst[x] = pix[x];
            }
        }
    }
}

void pw_draw_wrapped_page(pw_u8 *fb, const pw_rect *clip, const pw_u8 *page, int ox, int oy)
{
    int x;
    int y;
    int sx;
    int sy;
    pw_u8 *dst;
    const pw_u8 *src;

    for (y = 0; y < clip->h; y++) {
        sy = (oy + y) % PW_SCREEN_H;
        if (sy < 0) {
            sy += PW_SCREEN_H;
        }
        dst = fb + (clip->y + y) * PW_SCREEN_W + clip->x;
        src = page + sy * PW_SCREEN_W;
        for (x = 0; x < clip->w; x++) {
            sx = (ox + x) % PW_SCREEN_W;
            if (sx < 0) {
                sx += PW_SCREEN_W;
            }
            dst[x] = src[sx];
        }
    }
}

void pw_draw_page(pw_u8 *fb, const pw_u8 *page)
{
    memcpy(fb, page, (size_t)PW_SCREEN_W * PW_SCREEN_H);
}
