/*
 * pw_font.c - see pw_font.h.
 */
#include "pw_font.h"
#include "pw_festive.h"
#include "pw_lang.h"

#include <string.h>

#define FONT_CHARS  96
#define FONT_BITS   194

/* ---- Romanian letters ---------------------------------------------------- */

#define MARK_BREVE 1
#define MARK_CIRC  2
#define MARK_COMMA 3

static const char k_extra_base[PW_FONT_EXTRA] = { 'a', 'a', 'i', 's', 't', 'A', 'A', 'I', 'S', 'T' };
static const char k_extra_mark[PW_FONT_EXTRA] = {
    MARK_BREVE, MARK_CIRC, MARK_CIRC, MARK_COMMA, MARK_COMMA,
    MARK_BREVE, MARK_CIRC, MARK_CIRC, MARK_COMMA, MARK_COMMA
};

static int get_bit(const pw_u8 *g, int bpr, int r, int b)
{
    return (g[r * bpr + b / 8] & (0x80 >> (b % 8))) != 0;
}

static void put_bit(pw_u8 *g, int bpr, int r, int b)
{
    if (b >= 0 && b < bpr * 8) g[r * bpr + b / 8] |= (pw_u8)(0x80 >> (b % 8));
}

static void make_extra(pw_font *f)
{
    int e, g, w, h, bpr, r, b, top, minb, maxb, cx, out;
    pw_u8 *dst;
    const pw_u8 *src;
    int skip;

    for (e = 0; e < PW_FONT_EXTRA; e++) {
        g = k_extra_base[e] - 0x20;
        w = f->width[g];
        h = f->rows[g];
        bpr = w / 8 + 1;
        if (h * bpr > f->stride) h = f->stride / bpr;
        src = f->bits + g * f->stride;
        dst = f->xbits + e * PW_FONT_EXTRA_STRIDE;
        memset(dst, 0, PW_FONT_EXTRA_STRIDE);
        f->xwidth[e] = (pw_u8)w;
        f->xbase_rows[e] = (pw_u8)h;
        f->xdrop[e] = 0;
        /* ink columns, for centring the mark */
        minb = w; maxb = -1;
        for (r = 0; r < h; r++) {
            for (b = 0; b < w; b++) {
                if (get_bit(src, bpr, r, b)) {
                    if (b < minb) minb = b;
                    if (b > maxb) maxb = b;
                }
            }
        }
        if (maxb < 0) { minb = 0; maxb = w - 1; }
        cx = (minb + maxb) / 2;
        /* 'i' / 'I' with a circumflex: drop the dot (rows above the first gap) */
        skip = 0;
        if (k_extra_base[e] == 'i') {
            pw_bool ink = PW_FALSE;
            for (r = 0; r < h; r++) {
                pw_bool any = PW_FALSE;
                for (b = 0; b < w; b++) if (get_bit(src, bpr, r, b)) any = PW_TRUE;
                if (any) ink = PW_TRUE;
                else if (ink) { skip = r + 1; break; }
            }
        }
        if (k_extra_mark[e] == MARK_COMMA) {
            if ((h + 2) * bpr > PW_FONT_EXTRA_STRIDE) { f->xrows[e] = 0; continue; }
            for (r = 0; r < h; r++) memcpy(dst + r * bpr, src + r * bpr, (size_t)bpr);
            put_bit(dst, bpr, h, cx);                   /* comma below */
            put_bit(dst, bpr, h + 1, cx - 1);
            f->xrows[e] = (pw_u8)(h + 2);
            f->xdrop[e] = 2;
            continue;
        }
        top = 3;                                        /* mark, mark, gap */
        out = h - skip + top;
        if (out * bpr > PW_FONT_EXTRA_STRIDE) { f->xrows[e] = 0; continue; }
        for (r = skip; r < h; r++) memcpy(dst + (r - skip + top) * bpr, src + r * bpr, (size_t)bpr);
        if (k_extra_mark[e] == MARK_BREVE) {
            put_bit(dst, bpr, 0, cx - 1);
            put_bit(dst, bpr, 0, cx + 2);
            put_bit(dst, bpr, 1, cx);
            put_bit(dst, bpr, 1, cx + 1);
        } else {
            put_bit(dst, bpr, 0, cx);
            put_bit(dst, bpr, 1, cx - 1);
            put_bit(dst, bpr, 1, cx + 1);
        }
        f->xrows[e] = (pw_u8)out;
    }
}

/* advance width / line height of byte c, or -1 if it draws nothing */
static int char_width(const pw_font *f, unsigned c)
{
    if (c >= 0x20 && c <= 0x7F) return f->width[c - 0x20];
    if (c >= 0x80 && c < 0x80 + PW_FONT_EXTRA) return f->xwidth[c - 0x80];
    return -1;
}

static int char_height(const pw_font *f, unsigned c)
{
    if (c >= 0x20 && c <= 0x7F) return f->rows[c - 0x20];
    if (c >= 0x80 && c < 0x80 + PW_FONT_EXTRA) return f->xbase_rows[c - 0x80];
    return 0;
}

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
    if (f->ok) make_extra(f);
    return f->ok;
}

int pw_font_width(const pw_font *f, const char *s)
{
    int w;
    unsigned c;

    s = pw_festive_text(pw_tr(s));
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
        if (char_width(f, c) > 0) w += char_width(f, c);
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
    s = pw_festive_text(pw_tr(s));
    for (; *s != '\0'; s++) {
        c = (unsigned char)*s;
        if (c == 0x7F) {
            if (s[1] == '\0') break;
            s++;
            continue;
        }
        if (char_height(f, c) > h) h = char_height(f, c);
    }
    return h;
}

static void draw_glyph(pw_u8 *fb, const pw_rect *clip, const pw_font *f, unsigned c,
                       int x, int y, pw_u8 colour)
{
    int w;
    int h;
    int drop = 0;
    int bpr;
    int r;
    int b;
    int px;
    int py;
    const pw_u8 *src;

    if (c >= 0x80) {
        w = f->xwidth[c - 0x80];
        h = f->xrows[c - 0x80];
        drop = f->xdrop[c - 0x80];
        bpr = w / 8 + 1;
        src = f->xbits + (c - 0x80) * PW_FONT_EXTRA_STRIDE;
    } else {
        w = f->width[c - 0x20];
        h = f->rows[c - 0x20];
        bpr = w / 8 + 1;
        if (h * bpr > f->stride) {
            h = f->stride / bpr;
        }
        src = f->bits + (c - 0x20) * f->stride;
    }
    for (r = 0; r < h; r++) {
        py = y - h + 1 + r + drop;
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
    s = pw_festive_text(pw_tr(s));
    for (; *s != '\0'; s++) {
        c = (unsigned char)*s;
        if (c == 0x7F) {
            if (s[1] == '\0') break;
            s++;
            continue;
        }
        if (char_width(f, c) < 0) {
            continue;
        }
        draw_glyph(fb, clip, f, c, x, y, colour);
        x += char_width(f, c);
    }
    return x;
}
