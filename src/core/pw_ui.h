/*
 * pw_ui.h - HUD numbers, message boxes, speech bubbles and text windows.
 *
 * Port of PW1.EXE (unpacked image offsets):
 *   0xD707  hud_redraw(): restores the HUD strips, then carrots (0xDDEA),
 *           ammo (0xDCDE) and score (0xDB46) in their boxes
 *   0x3693  "Level N" title at (0x82, 0x12)
 *   0x1B3F  message_box(): a box that grows in 6 steps next to the player
 *           (or a mail machine) and shows 12 (or 14 mail) lines of text
 *   0x5092  speech_bubble(): the comic bubble from STATIC.SPR with up to
 *           three lines in its own 6x6 capital letters
 *   0x70C1  text_window(): centred framed window, scrolls 10 lines at a time
 *   0x64D2  window_frame()
 *
 * All drawing goes into the 320x200 framebuffer; the callers decide when.
 */
#ifndef PW_UI_H
#define PW_UI_H

#include "pw_types.h"
#include "pw_font.h"
#include "pw_items.h"

/* HUD numbers and the level title (level_number is 0-based, shown +1). */
void pw_ui_draw_hud(pw_u8 *fb, const pw_font *f, const pw_items *it, int level_number);

/* ---- message box (0x1B3F) ---- */
#define PW_MSGBOX_STEPS 6
#define PW_MSGBOX_LINES 14

/* One growth step: moves the anchor (x,y) and returns the size for step k. */
void pw_ui_msgbox_step(int k, int *x, int *y, int *w, int *h);
void pw_ui_draw_msgbox(pw_u8 *fb, const pw_font *f, int x, int y, int w, int h,
                       const char *const *lines, int n);

/* ---- speech bubble (0x5092) ---- */
/* scr_x, scr_y: the player's screen position (DS:6B7C, 6BA6) */
void pw_ui_draw_bubble(pw_u8 *fb, const pw_u8 *static_page, int scr_x, int scr_y,
                       const char *l1, const char *l2, const char *l3);

/* ---- text window (0x70C1) ---- */
#define PW_TEXTWIN_VISIBLE 10

typedef struct {
    int x, y, w, h;
    int line_h;          /* tallest glyph of all lines */
    int char_w;          /* widest average character width */
    int n;               /* number of lines */
    int top;             /* first visible line */
    pw_bool ok;          /* PW_FALSE: does not fit, the original shows nothing */
} pw_textwin;

/* x or y < 0: centre it */
void pw_ui_textwin_layout(pw_textwin *tw, const pw_font *f, const char *const *lines,
                          int n, int x, int y);
void pw_ui_draw_textwin(pw_u8 *fb, const pw_font *f, const pw_textwin *tw,
                        const char *const *lines);

/* ---- menu (0x7EF8) ---- */
#define PW_MENU_MAX 12
typedef struct {
    const char *title;
    const char *items[PW_MENU_MAX];
    int n;
    int sel;
    int x, y, w, h;      /* frame */
    int line_h;
} pw_menu;

/* lays out the menu: title, a blank line, then the items, centred */
void pw_ui_menu_layout(pw_menu *m, const pw_font *f);
void pw_ui_draw_menu(pw_u8 *fb, const pw_font *f, const pw_menu *m);

/* ---- yes/no box (0x7864) ---- */
void pw_ui_draw_yesno(pw_u8 *fb, const pw_font *f, const char *prompt);

/* ---- high score table (f_047DA, 0x4BFA) ---- */
void pw_ui_draw_scores(pw_u8 *fb, const pw_font *f, const pw_s32 *score, const char (*name)[11]);

/* ---- one-line text entry (0x1F16 "What is your name?") ----
 * Layout follows the yes/no box; the typed text gets a cursor. */
/* f_0ABFE: the keyboard redefine window; names[i] is shown after prompt i,
 * step 5 adds "Save this? (Y/N)" */
void pw_ui_draw_redefine(pw_u8 *fb, const pw_font *f, const char *const *names, int step);

void pw_ui_draw_input(pw_u8 *fb, const pw_font *f, const char *prompt, const char *text);

#endif /* PW_UI_H */
