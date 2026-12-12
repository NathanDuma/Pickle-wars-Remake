// pw_ui.c - the interface boxes (see pw_ui.h).
#include <string.h>
#include "pw_ui.h"
#include "pw_festive.h"
#include "pw_lang.h"
#include "pw_bytes.h"
#include "pw_gfx.h"

// Colours (palette entries).
enum {
    HUD_BOX    = 0x83,             // behind the status bar numbers
    HUD_TEXT   = 0x88,
    MSG_FILL   = 0x10,             // message box, and its bands top and bottom
    MSG_BAND1  = 0x11,
    MSG_BAND2  = 0x12,
    MSG_BAND3  = 0x13,
    MSG_TEXT   = 0x00,
    WIN_FILL   = 0x40,             // windows and menus
    WIN_FRAME1 = 0xFB,             // their frame, and the menus' hotkey letters
    WIN_SHADE  = 0xF8,
    WIN_TEXT   = 0xFE,
    WIN_STYLE  = 1,                // frame width unit in the game's video mode
};

static const pw_rect k_screen = { 0, 0, PW_SCREEN_W, PW_SCREEN_H };

// A number in its box in the status bar, from x1 to x2.
static void hud_number(uint8_t *fb, const pw_font *f, int32_t v, int x1, int x2)
{
    char buf[16] = "";
    pw_fill_box(fb, x1, x2, 164, 177, HUD_BOX);
    pw_str_append_int(buf, (int)v, sizeof(buf));
    pw_font_draw(fb, &k_screen, f, buf, x1 + 2, 173, HUD_TEXT);
}

void pw_ui_draw_hud(uint8_t *fb, const pw_font *f, const pw_items *it, int level_number)
{
    hud_number(fb, f, it->health, 30, 62);           // carrots
    hud_number(fb, f, it->ammo, 270, 302);           // vegetables
    hud_number(fb, f, it->score, 76, 143);

    char title[24] = "";
    pw_str_append(title, pw_tr("Level "), sizeof(title));
    pw_str_append_int(title, level_number + 1, sizeof(title));
    pw_font_draw(fb, &k_screen, f, title, 130, 18, HUD_TEXT);
}

// ---- message box
void pw_ui_msgbox_step(int k, int *x, int *y, int *w, int *h)
{
    // Each step grows the box and moves its corner 8 up and left, keeping it
    // inside the level view (x 16..308, y 24..156).
    *w = (k + 2) * 20;
    *h = (k + 2) * 18;
    *x -= 8;
    if (*x < 16) *x = 16;
    if (*x > 308 - *w - 4) *x = 308 - *w - 4;
    *y -= 8;
    if (*y < 24) *y = 24;
    if (*y > 156 - *h - 4) *y = 156 - *h - 4;
}

void pw_ui_draw_msgbox(uint8_t *fb, const pw_font *f, int x, int y, int w, int h,
                       const char *const *lines, int n)
{
    int r = x + w - 1;

    pw_fill_box(fb, x, r, y, y + h - 1, MSG_FILL);
    pw_fill_box(fb, x, r, y + h - 6, y + h - 5, MSG_BAND1);
    pw_fill_box(fb, x, r, y + h - 4, y + h - 3, MSG_BAND2);
    pw_fill_box(fb, x, r, y + h - 2, y + h - 1, MSG_BAND3);
    pw_fill_box(fb, x, r, y + 4, y + 5, MSG_BAND1);
    pw_fill_box(fb, x, r, y + 2, y + 3, MSG_BAND2);
    pw_fill_box(fb, x, r, y, y + 1, MSG_BAND3);
    for (int i = 0; i < n; i++) {
        if (lines[i] != NULL) {
            pw_font_draw(fb, &k_screen, f, lines[i], x + 4, y + 14 + 8 * i, MSG_TEXT);
        }
    }
}

// ---- speech bubble
//
// STATIC.SPR holds the bubble (x 16..107, y 32..82) and the letters A..Z
// (6x6 each, at x 16 + 6 * n, y 24..29).
static int bubble_line(uint8_t *fb, const uint8_t *page, const char *s, int x, int y)
{
    s = pw_festive_text(pw_tr(s));
    for (; s != NULL && *s != '\0'; s++) {
        if (*s == ' ') {
            x += 4;
            continue;
        }
        int c = *s - 'A';
        if (c >= 0 && c < 26) {
            pw_put_image(fb, page, 16 + 6 * c, 24, 6, 6, x, y - 5);
        }
        x += 6;
    }
    return x;
}

void pw_ui_draw_bubble(uint8_t *fb, const uint8_t *static_page, int scr_x, int scr_y,
                       const char *l1, const char *l2, const char *l3)
{
    if (static_page == NULL) {
        return;
    }
    // Above the player's head, kept on the screen.
    int bottom = scr_y - 32;
    if (bottom < 70) bottom = 70;
    if (bottom > 156) bottom = 156;
    int x = scr_x - 30;
    if (x < 0) x = 0;
    if (x > 212) x = 212;
    pw_put_image(fb, static_page, 16, 32, 92, 51, x, bottom - 50);
    bubble_line(fb, static_page, l1, x + 16, bottom - 36);
    bubble_line(fb, static_page, l2, x + 2, bottom - 28);
    bubble_line(fb, static_page, l3, x + 16, bottom - 20);
}

// ---- text window
void pw_ui_textwin_layout(pw_textwin *tw, const pw_font *f, const char *const *lines,
                          int n, int x, int y)
{
    memset(tw, 0, sizeof(*tw));
    tw->n = n;
    int maxw = 0;
    for (int i = 0; i < n; i++) {
        int len = (int)strlen(lines[i]);
        if (len <= 0) continue;
        int wid = pw_font_width(f, lines[i]);
        if (wid > maxw) maxw = wid;
        if (wid / len > tw->char_w) tw->char_w = wid / len;
        int h = pw_font_height(f, lines[i]);
        if (h > tw->line_h) tw->line_h = h;
    }
    tw->w = maxw + tw->char_w;
    if (PW_SCREEN_W - 1 - 8 < tw->w || tw->w <= tw->char_w) return;
    tw->h = (n > PW_TEXTWIN_VISIBLE ? PW_TEXTWIN_VISIBLE : n) * tw->line_h + tw->line_h / 2;
    if (PW_SCREEN_H - 1 - 8 < tw->h || tw->h < 8) return;
    tw->x = x >= 0 ? x : (PW_SCREEN_W - 1 - 15 - tw->w) / 2;
    tw->y = y >= 0 ? y : (PW_SCREEN_H - 1 - 15 - tw->h) / 2;
    // not in the original: keep a window that a longer translation made wider on the screen
    if (tw->x + tw->w + 8 > PW_SCREEN_W - 1) tw->x = PW_SCREEN_W - 1 - 8 - tw->w;
    if (tw->x < 8) tw->x = 8;
    tw->ok = true;
}

// A window: filled, with a double frame and a shadow; d is the frame width unit.
// (The original also zooms it open and saves what was behind it.)
static void window_frame_d(uint8_t *fb, int x, int y, int w, int h, int d)
{
    pw_fill_box(fb, x, x + w, y, y + h, WIN_FILL);
    pw_frame_box(fb, x - 3 * d, x + w + 3 * d, y - 3 * d, y + h + 3 * d, 2 * d, 2 * d, WIN_FRAME1);
    pw_frame_box(fb, x - 4 * d, x + w + 4 * d, y - 4 * d, y + h + 4 * d, d, d, WIN_TEXT);
    pw_frame_box(fb, x - d, x + w + d, y - d, y + h + d, d, d, WIN_TEXT);
    for (int s = 0; s <= d; s++) {
        pw_line_rel(fb, x - 4 * d + s, y - 4 * d + s, 8 * d + w - 2 * s, 0, WIN_SHADE);
        pw_line_rel(fb, x + w + 3 * d + s, y - 3 * d - s, 0, 6 * d + h + 2 * s, WIN_SHADE);
        pw_line_rel(fb, x - s, y + h + s, w + 2 * s, 0, WIN_SHADE);
        pw_line_rel(fb, x - s, y - s - 1, 0, h + 2 * s, WIN_SHADE);
    }
}

static void window_frame(uint8_t *fb, int x, int y, int w, int h)
{
    window_frame_d(fb, x, y, w, h, WIN_STYLE);
}

void pw_ui_draw_textwin(uint8_t *fb, const pw_font *f, const pw_textwin *tw,
                        const char *const *lines)
{
    if (!tw->ok) {
        return;
    }
    window_frame(fb, tw->x, tw->y, tw->w, tw->h);
    pw_fill_box(fb, tw->x + 4, tw->x + tw->w, tw->y + 2, tw->y + tw->h - 1, WIN_FILL);
    for (int i = tw->top; i < tw->top + PW_TEXTWIN_VISIBLE && i < tw->n; i++) {
        pw_font_draw(fb, &k_screen, f, lines[i], tw->x + tw->char_w / 2 + 2,
                     tw->y + (i + 1 - tw->top) * tw->line_h, WIN_TEXT);
    }
}

// ---- menu

enum {
    MENU_MARGIN = 17,
    MENU_LINE_H = 15,
    MENU_GAP    = 2,               // between items, in the game's video mode
};

void pw_ui_menu_layout(pw_menu *m, const pw_font *f)
{
    int w = pw_font_width(f, m->title);
    for (int i = 0; i < m->n; i++) {
        if (pw_font_width(f, m->items[i]) > w) w = pw_font_width(f, m->items[i]);
    }
    w += MENU_MARGIN;
    if (PW_SCREEN_W - 1 < w + MENU_MARGIN + 8) {
        w = PW_SCREEN_W - 1 - 8 - MENU_MARGIN;
    }
    m->w = w + MENU_MARGIN;
    // line height: the tallest character of all the strings
    m->line_h = pw_font_height(f, m->title);
    for (int i = 0; i < m->n; i++) {
        if (pw_font_height(f, m->items[i]) > m->line_h) m->line_h = pw_font_height(f, m->items[i]);
    }
    m->h = (m->line_h + MENU_GAP) * (m->n + 1) + m->line_h / 2;
    m->y = (PW_SCREEN_H - 1 - m->h) / 2 - 10;
    m->x = (PW_SCREEN_W - 1 - m->w) / 2;
}

void pw_ui_draw_menu(uint8_t *fb, const pw_font *f, const pw_menu *m)
{
    window_frame_d(fb, m->x, m->y, m->w, m->h, WIN_STYLE);
    pw_font_draw(fb, &k_screen, f, m->title, m->x + 4, m->y + m->line_h + 2, WIN_TEXT);
    int x1 = m->x + 4;
    int x2 = x1 + m->w - MENU_MARGIN - 8;
    for (int i = 0; i < m->n; i++) {
        int top = (i + 1) * (m->line_h + MENU_GAP) + m->y + m->line_h / 2 - MENU_GAP / 2;
        pw_font_draw(fb, &k_screen, f, m->items[i], x1 + 4, top + m->line_h, WIN_TEXT);
        // the hotkey: the first letter as shown (translated), in the frame colour
        char first[2] = { pw_festive_text(pw_tr(m->items[i]))[0], '\0' };
        pw_font_draw(fb, &k_screen, f, first, x1 + 4, top + m->line_h, WIN_FRAME1);
        if (i == m->sel) {
            pw_frame_box(fb, x1, x2, top, top + m->line_h + MENU_GAP, WIN_STYLE, WIN_STYLE, WIN_TEXT);
        }
    }
}

// ---- other boxes

void pw_ui_draw_yesno(uint8_t *fb, const pw_font *f, const char *prompt)
{
    int tw = pw_font_width(f, prompt);
    int x = (PW_SCREEN_W - 1 - tw) / 2 - MENU_MARGIN;
    if (x < 0) x = 0;
    int y = (PW_SCREEN_H - 1) / 2 - MENU_LINE_H * 4;
    if (y < 0) y = 0;
    int yes_x = tw / 4 + x;
    int no_x = tw * 2 / 3 + x;
    int top = 2 * MENU_LINE_H + y + 4;
    int bot = 3 * MENU_LINE_H + y;
    window_frame_d(fb, x, y, tw + 2 * MENU_MARGIN, MENU_LINE_H * 4, 1);
    pw_frame_box(fb, no_x - 2, no_x + pw_font_width(f, "No") + 2, top, bot + 4, 1, 1, WIN_TEXT);
    pw_frame_box(fb, yes_x - 2, yes_x + pw_font_width(f, "Yes") + 2, top, bot + 4, 1, 1, WIN_TEXT);
    pw_font_draw(fb, &k_screen, f, prompt, x + MENU_MARGIN, y + MENU_LINE_H, WIN_TEXT);
    pw_font_draw(fb, &k_screen, f, "Yes", yes_x, bot, WIN_TEXT);
    pw_font_draw(fb, &k_screen, f, "No", no_x, bot, WIN_TEXT);
}

void pw_ui_draw_scores(uint8_t *fb, const pw_font *f, const int32_t *score, const char (*name)[11])
{
    window_frame_d(fb, 52, 24, 216, 128, 1);
    pw_font_draw(fb, &k_screen, f, "High Scores", 120, 36, WIN_TEXT);
    for (int i = 0; i < 10; i++) {
        pw_font_draw(fb, &k_screen, f, name[i], 60, 44 + 8 * i, WIN_TEXT);
        if (score[i] > 0) {
            char buf[16] = "";
            pw_str_append_int(buf, (int)score[i], sizeof(buf));
            pw_font_draw(fb, &k_screen, f, buf, 260 - pw_font_width(f, buf), 44 + 8 * i, WIN_TEXT);
        }
    }
}

void pw_ui_draw_input(uint8_t *fb, const pw_font *f, const char *prompt, const char *text)
{
    int tw = pw_font_width(f, prompt);
    if (tw < 120) tw = 120;
    int x = (PW_SCREEN_W - 1 - tw) / 2 - MENU_MARGIN;
    if (x < 0) x = 0;
    int y = (PW_SCREEN_H - 1) / 2 - MENU_LINE_H * 4;
    window_frame_d(fb, x, y, tw + 2 * MENU_MARGIN, MENU_LINE_H * 4, 1);
    pw_font_draw(fb, &k_screen, f, prompt, x + MENU_MARGIN, y + MENU_LINE_H, WIN_TEXT);
    char line[32];
    pw_str_copy(line, text, sizeof(line) - 1);     // leave room for the cursor
    pw_str_append(line, "_", sizeof(line));
    pw_font_draw(fb, &k_screen, f, line, x + MENU_MARGIN, y + 3 * MENU_LINE_H, WIN_TEXT);
}

void pw_ui_draw_redefine(uint8_t *fb, const pw_font *f, const char *const *names, int step)
{
    static const char *const k_rows[7] = {
        "Keyboard Redefine", "Press Right Key", "Press Left Key", "Press Up key",
        "Press Down key", "Press Zap key", "Save this? (Y/N)"
    };
    const int y = 28;
    const int line = 10;

    // The original's width is the "Press Down key" text; here it is the widest
    // prompt, so a translation still fits. Then 3 margins and room for a key name.
    int w = 0;
    for (int i = 1; i <= 5; i++) {
        if (pw_font_width(f, k_rows[i]) > w) w = pw_font_width(f, k_rows[i]);
    }
    w += 3 * MENU_MARGIN;
    int kw = pw_font_width(f, "Lft");
    int x = (PW_SCREEN_W - 1 - w - kw) / 2;
    window_frame_d(fb, x - MENU_MARGIN / 2, y, w + kw, 120, 1);
    int kx = w + x - MENU_MARGIN;
    pw_font_draw(fb, &k_screen, f, k_rows[0], x, y + line, WIN_TEXT);
    for (int i = 0; i < 5 && i <= step; i++) {
        pw_font_draw(fb, &k_screen, f, k_rows[i + 1], x, y + line * (i + 3), WIN_TEXT);
        if (i < step) pw_font_draw(fb, &k_screen, f, names[i], kx, y + line * (i + 3), WIN_TEXT);
    }
    if (step >= 5) pw_font_draw(fb, &k_screen, f, k_rows[6], x, y + line * 8, WIN_TEXT);
}
