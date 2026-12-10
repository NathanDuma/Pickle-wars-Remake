/*
 * pw_font.c - see pw_font.h.
 */
#include "pw_font.h"
#include "pw_festive.h"

#define FONT_CHARS  96
#define FONT_BITS   194

pw_bool pw_font_parse(pw_font *f, const pw_u8 *data, pw_u32 len)
{
    f->ok = PW_FALSE;
    if (data == NULL || len < FONT_BITS + FONT_CHARS) {
        return PW_FALSE;
    }
    f->width = data + 2;
    f->rows = data + 2 + FONT_CHARS;
    f->bits = data + FONT_BITS;
    f->stride = (int)((len - FONT_BITS) / FONT_CHARS);
    f->ok = (f->stride > 0);
    return f->ok;
}

int pw_font_width(const pw_font *f, const char *s)
{
    int w;
    unsigned c;

    s = pw_festive_text(s);
    w = 0;
    if (!f->ok) {
        return 0;
    }
    for (; *s != '\0'; s++) {
        c = (unsigned char)*s;
        if (c == 0x7F) {
            if (s[1] == '\0') break;
            s++;
            continue;
        }
        if (c < 0x20 || c > 0x7F) {
            continue;
        }
        w += f->width[c - 0x20];
    }
    return w;
}

int pw_font_height(const pw_font *f, const char *s)
{
    int h;
    unsigned c;

    h = 0;
    if (!f->ok) {
        return 0;
    }
    for (; *s != '\0'; s++) {
        c = (unsigned char)*s;
        if (c == 0x7F) {
            if (s[1] == '\0') break;
            s++;
            continue;
        }
        if (c < 0x20 || c > 0x7F) {
            continue;
        }
        if (f->rows[c - 0x20] > h) {
            h = f->rows[c - 0x20];
        }
    }
    return h;
}

static void draw_glyph(pw_u8 *fb, const pw_rect *clip, const pw_font *f, int g,
                       int x, int y, pw_u8 colour)
{
    int w;
    int h;
    int bpr;
    int r;
    int b;
    int px;
    int py;
    const pw_u8 *src;

    w = f->width[g];
    h = f->rows[g];
    bpr = w / 8 + 1;
    if (h * bpr > f->stride) {
        h = f->stride / bpr;
    }
    src = f->bits + g * f->stride;
    for (r = 0; r < h; r++) {
        py = y - h + 1 + r;
        if (py < clip->y || py >= clip->y + clip->h) continue;
        for (b = 0; b < w; b++) {
            px = x + b;
            if (px < clip->x || px >= clip->x + clip->w) continue;
            if (src[r * bpr + b / 8] & (0x80 >> (b % 8))) {
                fb[py * PW_SCREEN_W + px] = colour;
            }
        }
    }
}

int pw_font_draw(pw_u8 *fb, const pw_rect *clip, const pw_font *f, const char *s,
                 int x, int y, pw_u8 colour)
{
    unsigned c;

    if (!f->ok) {
        return x;
    }
    s = pw_festive_text(s);
    for (; *s != '\0'; s++) {
        c = (unsigned char)*s;
        if (c == 0x7F) {
            if (s[1] == '\0') break;
            s++;
            continue;
        }
        if (c < 0x20 || c > 0x7F) {
            continue;
        }
        draw_glyph(fb, clip, f, (int)(c - 0x20), x, y, colour);
        x += f->width[c - 0x20];
    }
    return x;
}
