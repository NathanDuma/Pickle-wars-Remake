/*
 * pw_ui.c - see pw_ui.h.
 */
#include <string.h>
#include "pw_ui.h"
#include "pw_festive.h"
#include "pw_lang.h"
#include "pw_bytes.h"
#include "pw_gfx.h"

/* colours (palette P5) */
#define HUD_BOX       0x83        /* setcolor before the box bars   */
#define HUD_TEXT      0x88
#define MSG_FILL      0x10        /* message box body and bands     */
#define MSG_BAND1     0x11
#define MSG_BAND2     0x12
#define MSG_BAND3     0x13
#define MSG_TEXT      0x00
#define WIN_FILL      0x40        /* DS:32CA */
#define WIN_FRAME1    0xFB        /* DS:32CC */
#define WIN_SHADE     0xF8        /* DS:32CE */
#define WIN_TEXT      0xFE        /* DS:32D0 */
#define WIN_STYLE     1           /* frame width unit: 1 in the game's video mode
                                     (DS:8FB4 = 0x14, set by the first cinematic) */

static const pw_rect k_screen = { 0, 0, PW_SCREEN_W, PW_SCREEN_H };

static void ltoa10(pw_s32 v, char *out)
{
    char tmp[12];
    int n;
    int neg;
    pw_u32 u;

    neg = v < 0;
    u = neg ? (pw_u32)(-(v + 1)) + 1u : (pw_u32)v;
    n = 0;
    do {
        tmp[n++] = (char)('0' + (int)(u % 10u));
        u /= 10u;
    } while (u != 0 && n < 11);
    if (neg) {
        *out++ = '-';
    }
    while (n > 0) {
        *out++ = tmp[--n];
    }
    *out = '\0';
}

static void hud_number(pw_u8 *fb, const pw_font *f, pw_s32 v, int x1, int x2)
{
    char buf[16];

    pw_fill_box(fb, x1, x2, 0xA4, 0xB1, HUD_BOX);
    ltoa10(v, buf);
    pw_font_draw(fb, &k_screen, f, buf, x1 + 2, 0xAD, HUD_TEXT);
}

void pw_ui_draw_hud(pw_u8 *fb, const pw_font *f, const pw_items *it, int level_number)
{
    char title[24];

    hud_number(fb, f, it->health, 0x1E, 0x3E);       /* 0xDDEA carrots */
    hud_number(fb, f, it->ammo, 0x10E, 0x12E);       /* 0xDCDE ammo    */
    hud_number(fb, f, it->score, 0x4C, 0x8F);        /* 0xDB46 score   */

    title[0] = '\0';
    pw_strcat(title, pw_tr("Level "), sizeof(title));    /* DS:09F0 */
    ltoa10((pw_s32)level_number + 1, title + strlen(title));
    pw_font_draw(fb, &k_screen, f, title, 0x82, 0x12, HUD_TEXT);
}

/* ------------------------------------------------------------ message box */
void pw_ui_msgbox_step(int k, int *x, int *y, int *w, int *h)
{
    *w = (k + 2) * 20;
    *h = (k + 2) * 18;
    *x -= 8;
    if (*x < 0x10) *x = 0x10;
    if (0x134 - *w - 4 < *x) *x = 0x134 - *w - 4;
    *y -= 8;
    if (*y < 0x18) *y = 0x18;
    if (0x9C - *h - 4 < *y) *y = 0x9C - *h - 4;
}

void pw_ui_draw_msgbox(pw_u8 *fb, const pw_font *f, int x, int y, int w, int h,
                       const char *const *lines, int n)
{
    int i;
    int r = x + w - 1;

    pw_fill_box(fb, x, r, y, y + h - 1, MSG_FILL);
    pw_fill_box(fb, x, r, y + h - 6, y + h - 5, MSG_BAND1);
    pw_fill_box(fb, x, r, y + h - 4, y + h - 3, MSG_BAND2);
    pw_fill_box(fb, x, r, y + h - 2, y + h - 1, MSG_BAND3);
    pw_fill_box(fb, x, r, y + 4, y + 5, MSG_BAND1);
    pw_fill_box(fb, x, r, y + 2, y + 3, MSG_BAND2);
    pw_fill_box(fb, x, r, y, y + 1, MSG_BAND3);
    for (i = 0; i < n; i++) {
        if (lines[i] != NULL) {
            pw_font_draw(fb, &k_screen, f, lines[i], x + 4, y + 14 + 8 * i, MSG_TEXT);
        }
    }
}

/* ---------------------------------------------------------- speech bubble */
/* STATIC.SPR holds the bubble (x 16..107, y 32..82) and the letters A..Z
 * (6x6 each at x 16 + 6*n, y 24..29), captured with getimage at load (0x419E). */
static int bubble_line(pw_u8 *fb, const pw_u8 *page, const char *s, int x, int y)
{
    int c;

    s = pw_festive_text(pw_tr(s));
    for (; s != NULL && *s != '\0'; s++) {
        if (*s == ' ') {
            x += 4;
            continue;
        }
        c = *s - 'A';
        if (c >= 0 && c < 26) {
            pw_put_image(fb, page, 16 + 6 * c, 24, 6, 6, x, y - 5);
        }
        x += 6;
    }
    return x;
}

void pw_ui_draw_bubble(pw_u8 *fb, const pw_u8 *static_page, int scr_x, int scr_y,
                       const char *l1, const char *l2, const char *l3)
{
    int x;
    int b;

    if (static_page == NULL) {
        return;
    }
    b = scr_y - 0x20;
    if (b < 0x46) b = 0x46;
    if (b > 0x9C) b = 0x9C;
    x = scr_x - 0x1E;
    if (x < 0) x = 0;
    if (x > 0xD4) x = 0xD4;
    pw_put_image(fb, static_page, 16, 32, 0x5C, 0x33, x, b - 0x32);
    bubble_line(fb, static_page, l1, x + 0x10, b - 0x24);
    bubble_line(fb, static_page, l2, x + 2, b - 0x1C);
    bubble_line(fb, static_page, l3, x + 0x10, b - 0x14);
}

/* ------------------------------------------------------------ text window */
void pw_ui_textwin_layout(pw_textwin *tw, const pw_font *f, const char *const *lines,
                          int n, int x, int y)
{
    int i;
    int len;
    int wid;
    int maxw;
    int v;

    memset(tw, 0, sizeof(*tw));
    tw->n = n;
    maxw = 0;
    for (i = 0; i < n; i++) {
        len = (int)strlen(lines[i]);
        if (len <= 0) continue;
        wid = pw_font_width(f, lines[i]);
        if (wid > maxw) maxw = wid;
        if (wid / len > tw->char_w) tw->char_w = wid / len;
        v = pw_font_height(f, lines[i]);
        if (v > tw->line_h) tw->line_h = v;
    }
    tw->w = maxw + tw->char_w;
    if (PW_SCREEN_W - 1 - 8 < tw->w || tw->w <= tw->char_w) return;
    tw->h = (n > PW_TEXTWIN_VISIBLE ? PW_TEXTWIN_VISIBLE : n) * tw->line_h + tw->line_h / 2;
    if (PW_SCREEN_H - 1 - 8 < tw->h || tw->h < 8) return;
    tw->x = x >= 0 ? x : (PW_SCREEN_W - 1 - 15 - tw->w) / 2;
    tw->y = y >= 0 ? y : (PW_SCREEN_H - 1 - 15 - tw->h) / 2;
    /* ours: keep a window that a longer translation made wider on screen */
    if (tw->x + tw->w + 8 > PW_SCREEN_W - 1) tw->x = PW_SCREEN_W - 1 - 8 - tw->w;
    if (tw->x < 8) tw->x = 8;
    tw->ok = PW_TRUE;
}

/* f_064D2 with style d (no zoom animation, no saved background) */
static void window_frame_d(pw_u8 *fb, int x, int y, int w, int h, int d)
{
    int s;

    pw_fill_box(fb, x, x + w, y, y + h, WIN_FILL);
    pw_frame_box(fb, x - 3 * d, x + w + 3 * d, y - 3 * d, y + h + 3 * d, 2 * d, 2 * d, WIN_FRAME1);
    pw_frame_box(fb, x - 4 * d, x + w + 4 * d, y - 4 * d, y + h + 4 * d, d, d, WIN_TEXT);
    pw_frame_box(fb, x - d, x + w + d, y - d, y + h + d, d, d, WIN_TEXT);
    for (s = 0; s <= d; s++) {
        pw_line_rel(fb, x - 4 * d + s, y - 4 * d + s, 8 * d + w - 2 * s, 0, WIN_SHADE);
        pw_line_rel(fb, x + w + 3 * d + s, y - 3 * d - s, 0, 6 * d + h + 2 * s, WIN_SHADE);
        pw_line_rel(fb, x - s, y + h + s, w + 2 * s, 0, WIN_SHADE);
        pw_line_rel(fb, x - s, y - s - 1, 0, h + 2 * s, WIN_SHADE);
    }
}

static void window_frame(pw_u8 *fb, int x, int y, int w, int h)
{
    window_frame_d(fb, x, y, w, h, WIN_STYLE);
}

void pw_ui_draw_textwin(pw_u8 *fb, const pw_font *f, const pw_textwin *tw,
                        const char *const *lines)
{
    int i;

    if (!tw->ok) {
        return;
    }
    window_frame(fb, tw->x, tw->y, tw->w, tw->h);
    pw_fill_box(fb, tw->x + 4, tw->x + tw->w, tw->y + 2, tw->y + tw->h - 1, WIN_FILL);
    for (i = tw->top; i < tw->top + PW_TEXTWIN_VISIBLE && i < tw->n; i++) {
        pw_font_draw(fb, &k_screen, f, lines[i], tw->x + tw->char_w / 2 + 2,
                     tw->y + (i + 1 - tw->top) * tw->line_h, WIN_TEXT);
    }
}

/* ------------------------------------------------------------------- menu */
#define MENU_MARGIN 17          /* DS:3298 */
#define MENU_LINE_H 15          /* DS:329A */
#define MENU_GAP    2           /* mode 0x14 values (f_07EF8 0x8009) */

void pw_ui_menu_layout(pw_menu *m, const pw_font *f)
{
    int i;
    int w;

    w = pw_font_width(f, m->title);
    for (i = 0; i < m->n; i++) {
        if (pw_font_width(f, m->items[i]) > w) w = pw_font_width(f, m->items[i]);
    }
    w += MENU_MARGIN;
    if (PW_SCREEN_W - 1 < w + MENU_MARGIN + 8) {
        w = PW_SCREEN_W - 1 - 8 - MENU_MARGIN;
    }
    m->w = w + MENU_MARGIN;
    /* line height = tallest glyph of all the strings */
    m->line_h = pw_font_height(f, m->title);
    for (i = 0; i < m->n; i++) {
        if (pw_font_height(f, m->items[i]) > m->line_h) m->line_h = pw_font_height(f, m->items[i]);
    }
    m->h = (m->line_h + MENU_GAP) * (m->n + 1) + m->line_h / 2;
    m->y = (PW_SCREEN_H - 1 - m->h) / 2 - 10;
    m->x = (PW_SCREEN_W - 1 - m->w) / 2;
}

void pw_ui_draw_menu(pw_u8 *fb, const pw_font *f, const pw_menu *m)
{
    int i;
    int x1;
    int x2;
    int top;
    char first[2];

    window_frame_d(fb, m->x, m->y, m->w, m->h, WIN_STYLE);
    pw_font_draw(fb, &k_screen, f, m->title, m->x + 4, m->y + m->line_h + 2, WIN_TEXT);
    x1 = m->x + 4;
    x2 = x1 + m->w - MENU_MARGIN - 8;
    for (i = 0; i < m->n; i++) {
        top = (i + 1) * (m->line_h + MENU_GAP) + m->y + m->line_h / 2 - MENU_GAP / 2;
        pw_font_draw(fb, &k_screen, f, m->items[i], x1 + 4, top + m->line_h, WIN_TEXT);
        first[0] = pw_festive_text(pw_tr(m->items[i]))[0];   /* the hotkey letter, as shown */
        first[1] = '\0';
        pw_font_draw(fb, &k_screen, f, first, x1 + 4, top + m->line_h, WIN_FRAME1);
        if (i == m->sel) {
            pw_frame_box(fb, x1, x2, top, top + m->line_h + MENU_GAP, WIN_STYLE, WIN_STYLE, WIN_TEXT);
        }
    }
}

/* ----------------------------------------------------------------- yes/no */
void pw_ui_draw_yesno(pw_u8 *fb, const pw_font *f, const char *prompt)
{
    int tw;
    int x;
    int y;
    int yes_x;
    int no_x;
    int top;
    int bot;

    tw = pw_font_width(f, prompt);
    x = (PW_SCREEN_W - 1 - tw) / 2 - MENU_MARGIN;
    if (x < 0) x = 0;
    y = (PW_SCREEN_H - 1) / 2 - MENU_LINE_H * 4;
    if (y < 0) y = 0;
    yes_x = tw / 4 + x;
    no_x = tw * 2 / 3 + x;
    top = 2 * MENU_LINE_H + y + 4;
    bot = 3 * MENU_LINE_H + y;
    window_frame_d(fb, x, y, tw + 2 * MENU_MARGIN, MENU_LINE_H * 4, 1);
    pw_frame_box(fb, no_x - 2, no_x + pw_font_width(f, "No") + 2, top, bot + 4, 1, 1, WIN_TEXT);
    pw_frame_box(fb, yes_x - 2, yes_x + pw_font_width(f, "Yes") + 2, top, bot + 4, 1, 1, WIN_TEXT);
    pw_font_draw(fb, &k_screen, f, prompt, x + MENU_MARGIN, y + MENU_LINE_H, WIN_TEXT);
    pw_font_draw(fb, &k_screen, f, "Yes", yes_x, bot, WIN_TEXT);
    pw_font_draw(fb, &k_screen, f, "No", no_x, bot, WIN_TEXT);
}

/* ------------------------------------------------------------ high scores */
void pw_ui_draw_scores(pw_u8 *fb, const pw_font *f, const pw_s32 *score, const char (*name)[11])
{
    int i;
    char buf[16];

    window_frame_d(fb, 0x34, 0x18, 0xD8, 0x80, 1);
    pw_font_draw(fb, &k_screen, f, "High Scores", 0x78, 0x24, WIN_TEXT);   /* DS:0DB6 */
    for (i = 0; i < 10; i++) {
        pw_font_draw(fb, &k_screen, f, name[i], 0x3C, 0x2C + 8 * i, WIN_TEXT);
        if (score[i] > 0) {
            ltoa10(score[i], buf);
            pw_font_draw(fb, &k_screen, f, buf, 0x104 - pw_font_width(f, buf), 0x2C + 8 * i, WIN_TEXT);
        }
    }
}

/* ------------------------------------------------------------- text entry */
void pw_ui_draw_input(pw_u8 *fb, const pw_font *f, const char *prompt, const char *text)
{
    int tw;
    int x;
    int y;
    char line[32];

    tw = pw_font_width(f, prompt);
    if (tw < 120) tw = 120;
    x = (PW_SCREEN_W - 1 - tw) / 2 - MENU_MARGIN;
    if (x < 0) x = 0;
    y = (PW_SCREEN_H - 1) / 2 - MENU_LINE_H * 4;
    window_frame_d(fb, x, y, tw + 2 * MENU_MARGIN, MENU_LINE_H * 4, 1);
    pw_font_draw(fb, &k_screen, f, prompt, x + MENU_MARGIN, y + MENU_LINE_H, WIN_TEXT);
    line[0] = '\0';
    strncat(line, text, sizeof(line) - 2);
    strcat(line, "_");
    pw_font_draw(fb, &k_screen, f, line, x + MENU_MARGIN, y + 3 * MENU_LINE_H, WIN_TEXT);
}

/* --------------------------------------------------------- keyboard redefine */
void pw_ui_draw_redefine(pw_u8 *fb, const pw_font *f, const char *const *names, int step)
{
    /* DS:373A.. -> DS:3CB8.. */
    static const char *const k_rows[7] = {
        "Keyboard Redefine", "Press Right Key", "Press Left Key", "Press Up key",
        "Press Down key", "Press Zap key", "Save this? (Y/N)"
    };
    int w;
    int kw;
    int x;
    int kx;
    int i;
    const int y = 0x1C;
    const int line = 10;                    /* mode 0x14 */

    /* width = text("Press Down key") + 3 margins + text("Lft"), centred
     * (ours: the widest prompt, so a translation still fits) */
    w = 0;
    for (i = 1; i <= 5; i++) {
        if (pw_font_width(f, k_rows[i]) > w) w = pw_font_width(f, k_rows[i]);
    }
    w += 3 * MENU_MARGIN;
    kw = pw_font_width(f, "Lft");
    x = (PW_SCREEN_W - 1 - w - kw) / 2;
    window_frame_d(fb, x - MENU_MARGIN / 2, y, w + kw, 0x78, 1);
    kx = w + x - MENU_MARGIN;
    pw_font_draw(fb, &k_screen, f, k_rows[0], x, y + line, WIN_TEXT);
    for (i = 0; i < 5 && i <= step; i++) {
        pw_font_draw(fb, &k_screen, f, k_rows[i + 1], x, y + line * (i + 3), WIN_TEXT);
        if (i < step) pw_font_draw(fb, &k_screen, f, names[i], kx, y + line * (i + 3), WIN_TEXT);
    }
    if (step >= 5) pw_font_draw(fb, &k_screen, f, k_rows[6], x, y + line * 8, WIN_TEXT);
}
