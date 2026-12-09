/*
 * pw_viewer.c - asset viewer: browse the original .SPR screens with any palette.
 *
 *   Left / Right : previous / next screen
 *   Up / Down    : previous / next palette
 *   Escape       : quit
 *
 * This is the Phase 2 milestone and a quick way to eyeball which palette
 * belongs to which screen. It implements the pw_game.h interface.
 */
#include <string.h>
#include "pw_game.h"
#include "pw_spr.h"
#include "pw_bytes.h"
#include "pw_arena.h"
#include "../platform/platform.h"

#define MAX_LIST 256

static pw_u8  s_fb[PW_SCREEN_W * PW_SCREEN_H];
static pw_u8  s_palette[PW_PALETTE_BYTES];

static int    s_screens[MAX_LIST];
static int    s_num_screens;
static int    s_palettes[MAX_LIST];
static int    s_num_palettes;
static int    s_cur_screen;
static int    s_cur_palette;
static pw_bool s_dirty;
static pw_bool s_quit;
static pw_u32 s_prev_buttons;

static pw_bool ends_with(const char *s, const char *suffix)
{
    int ls;
    int lx;
    ls = (int)strlen(s);
    lx = (int)strlen(suffix);
    if (lx > ls) {
        return PW_FALSE;
    }
    return pw_strcmp(s + ls - lx, suffix) == 0;
}

/* Palettes are entries named "<x>.P<digits>" with a size of 768 */
static pw_bool is_palette(int index)
{
    const char *name;
    const char *dot;

    if (Platform_AssetSize(index) != PW_PALETTE_BYTES) {
        return PW_FALSE;
    }
    name = Platform_AssetName(index);
    dot = strrchr(name, '.');
    return dot != NULL && dot[1] == 'P' && dot[2] >= '0' && dot[2] <= '9';
}

/* Same folder prefix ("PW1.MIS/" vs "PW.MIS/") = same episode set */
static pw_bool same_set(const char *screen, const char *palette)
{
    return (screen[2] == '1') == (palette[2] == '1');
}

static void pick_default_palette(void)
{
    int i;
    const char *scr;
    scr = Platform_AssetName(s_screens[s_cur_screen]);
    for (i = 0; i < s_num_palettes; i++) {
        if (same_set(scr, Platform_AssetName(s_palettes[i])) &&
            ends_with(Platform_AssetName(s_palettes[i]), ".P0")) {
            s_cur_palette = i;
            return;
        }
    }
}

static void load_current(void)
{
    pw_u32 mark;
    pw_u32 size;
    pw_u8 *buf;
    int idx;

    idx = s_screens[s_cur_screen];
    size = Platform_AssetSize(idx);
    mark = pw_arena_mark();
    buf = (pw_u8 *)pw_arena_alloc(size);
    if (buf != NULL) {
        Platform_LoadAsset(idx, buf, size);
        pw_spr_decode(buf, size, s_fb);
    } else {
        memset(s_fb, 0, sizeof(s_fb));
    }
    pw_arena_release(mark);

    Platform_LoadAsset(s_palettes[s_cur_palette], s_palette, PW_PALETTE_BYTES);
    s_dirty = PW_FALSE;
}

pw_bool pw_game_init(void)
{
    int i;
    int n;

    pw_arena_reset();
    s_num_screens = 0;
    s_num_palettes = 0;
    n = Platform_AssetCount();
    for (i = 0; i < n; i++) {
        if (ends_with(Platform_AssetName(i), ".SPR") && s_num_screens < MAX_LIST) {
            s_screens[s_num_screens++] = i;
        } else if (is_palette(i) && s_num_palettes < MAX_LIST) {
            s_palettes[s_num_palettes++] = i;
        }
    }
    if (s_num_screens == 0 || s_num_palettes == 0) {
        return PW_FALSE;
    }
    s_cur_screen = 0;
    s_cur_palette = 0;
    pick_default_palette();
    s_dirty = PW_TRUE;
    s_quit = PW_FALSE;
    s_prev_buttons = 0;
    return PW_TRUE;
}

void pw_game_tick(pw_u32 buttons)
{
    pw_u32 pressed;

    pressed = buttons & ~s_prev_buttons;   /* edge-triggered */
    s_prev_buttons = buttons;

    if (pressed & PW_BTN_RIGHT) {
        s_cur_screen = (s_cur_screen + 1) % s_num_screens;
        pick_default_palette();
        s_dirty = PW_TRUE;
    }
    if (pressed & PW_BTN_LEFT) {
        s_cur_screen = (s_cur_screen + s_num_screens - 1) % s_num_screens;
        pick_default_palette();
        s_dirty = PW_TRUE;
    }
    if (pressed & PW_BTN_DOWN) {
        s_cur_palette = (s_cur_palette + 1) % s_num_palettes;
        s_dirty = PW_TRUE;
    }
    if (pressed & PW_BTN_UP) {
        s_cur_palette = (s_cur_palette + s_num_palettes - 1) % s_num_palettes;
        s_dirty = PW_TRUE;
    }
    if (pressed & PW_BTN_ESCAPE) {
        s_quit = PW_TRUE;
    }
}

void pw_game_draw(void)
{
    char caption[128];
    const char *a;
    const char *b;
    int len;

    if (s_dirty) {
        load_current();
        a = Platform_AssetName(s_screens[s_cur_screen]);
        b = Platform_AssetName(s_palettes[s_cur_palette]);
        pw_strncpy(caption, "Pickle Wars viewer - ", sizeof(caption));
        len = (int)strlen(caption);
        pw_strncpy(caption + len, a, (int)sizeof(caption) - len);
        len = (int)strlen(caption);
        pw_strncpy(caption + len, "  palette ", (int)sizeof(caption) - len);
        len = (int)strlen(caption);
        pw_strncpy(caption + len, b, (int)sizeof(caption) - len);
        Platform_SetCaption(caption);
    }
    Platform_Present(s_fb, s_palette);
}

pw_bool pw_game_wants_quit(void)
{
    return s_quit;
}
