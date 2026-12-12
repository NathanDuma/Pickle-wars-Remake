// pw_ui.h - the status bar numbers, message boxes, speech bubbles, text
// windows, menus and the other boxes of the original's interface.
//
//   - Message box: grows in 6 steps next to the player (or a mail machine)
//     and shows 12 lines of text (14 for a letter).
//   - Speech bubble: the comic bubble in STATIC.SPR, with up to three lines in
//     its own 6x6 capital letters.
//   - Text window: a centred framed window, scrolling 10 lines at a time
//     (help, ordering, About).
//   - Menus, the yes/no box, the high scores, name entry, keyboard redefine.
// Everything is drawn into the 320x200 screen; the caller decides when.
#ifndef PW_UI_H
#define PW_UI_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_font.h"
#include "pw_items.h"

// The status bar numbers and the level title (level_number counts from 0).
void pw_ui_draw_hud(uint8_t *fb, const pw_font *f, const pw_items *it, int level_number);

// ---- message box
#define PW_MSGBOX_STEPS 6
#define PW_MSGBOX_LINES 14

// Growth step k: moves the corner (x, y) and gives the size for that step.
void pw_ui_msgbox_step(int k, int *x, int *y, int *w, int *h);
void pw_ui_draw_msgbox(uint8_t *fb, const pw_font *f, int x, int y, int w, int h,
                       const char *const *lines, int n);

// ---- speech bubble (scr_x, scr_y: the player's screen position)
void pw_ui_draw_bubble(uint8_t *fb, const uint8_t *static_page, int scr_x, int scr_y,
                       const char *l1, const char *l2, const char *l3);

// ---- text window
#define PW_TEXTWIN_VISIBLE 10

typedef struct {
    int x, y, w, h;
    int line_h;                    // the tallest character of all the lines
    int char_w;                    // the widest average character width of a line
    int n;                         // number of lines
    int top;                       // first line shown
    bool ok;                       // false: does not fit (the original then shows nothing)
} pw_textwin;

// x or y < 0: centred.
void pw_ui_textwin_layout(pw_textwin *tw, const pw_font *f, const char *const *lines,
                          int n, int x, int y);
void pw_ui_draw_textwin(uint8_t *fb, const pw_font *f, const pw_textwin *tw,
                        const char *const *lines);

// ---- menu
#define PW_MENU_MAX 12
typedef struct {
    const char *title;
    const char *items[PW_MENU_MAX];
    int n;
    int sel;
    int x, y, w, h;                // the frame
    int line_h;
} pw_menu;

// Lays out the menu: the title, a blank line, then the items, centred.
void pw_ui_menu_layout(pw_menu *m, const pw_font *f);
void pw_ui_draw_menu(uint8_t *fb, const pw_font *f, const pw_menu *m);

// ---- other boxes
void pw_ui_draw_yesno(uint8_t *fb, const pw_font *f, const char *prompt);

void pw_ui_draw_scores(uint8_t *fb, const pw_font *f, const int32_t *score, const char (*name)[11]);

// Keyboard redefine: names[i] is shown after prompt i; step 5 adds "Save this? (Y/N)".
void pw_ui_draw_redefine(uint8_t *fb, const pw_font *f, const char *const *names, int step);

// One line of text entry ("What is your name?"), laid out like the yes/no box.
void pw_ui_draw_input(uint8_t *fb, const pw_font *f, const char *prompt, const char *text);

#endif // PW_UI_H
