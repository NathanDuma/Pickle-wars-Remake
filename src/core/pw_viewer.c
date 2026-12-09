/*
 * pw_viewer.c - asset viewer (start with --viewer).
 *
 * LEVEL mode: arrows scroll, PgUp/PgDn previous/next level, Enter -> SCREEN mode.
 * SCREEN mode: Left/Right screen, Up/Down palette, Enter -> LEVEL mode.
 * Esc quits. Called at 120 Hz like the game.
 */
#include <string.h>
#include "pw_viewer.h"
#include "pw_world.h"
#include "pw_spr.h"
#include "pw_bytes.h"
#include "pw_arena.h"
#include "../platform/platform.h"

#define MAX_LIST 256
#define SCROLL_EVERY 2          /* ticks per 8-px scroll step */

enum { MODE_LEVEL, MODE_SCREEN };

static pw_u8    s_fb[PW_SCREEN_W * PW_SCREEN_H];
static pw_u8    s_palette[PW_PALETTE_BYTES];
static pw_world s_world;
static int      s_mode;
static pw_bool  s_dirty;
static pw_bool  s_quit;
static pw_u32   s_prev_buttons;
static int      s_scroll_ctr;
static int      s_anim_ticks;
static int      s_anim_ctr;

static int s_screens[MAX_LIST];
static int s_num_screens;
static int s_palettes[MAX_LIST];
static int s_num_palettes;
static int s_cur_screen;
static int s_cur_palette;
static int s_cur_level;
static int s_cam_x;             /* cells */
static int s_cam_y;

static pw_bool ends_with(const char *s, const char *suffix)
{
    int ls;
    int lx;
    ls = (int)strlen(s);
    lx = (int)strlen(suffix);
    return lx <= ls && pw_strcmp(s + ls - lx, suffix) == 0;
}

static pw_bool is_palette(int index)
{
    const char *dot;
    if (Platform_AssetSize(index) != PW_PALETTE_BYTES) {
        return PW_FALSE;
    }
    dot = strrchr(Platform_AssetName(index), '.');
    return dot != NULL && dot[1] == 'P' && dot[2] >= '0' && dot[2] <= '9';
}

static void clamp_camera(void)
{
    int max_x;
    int max_y;
    max_x = 2 * s_world.lv.maxx - 37;
    max_y = 2 * s_world.lv.maxy - 17;
    if (s_cam_x > max_x) s_cam_x = max_x;
    if (s_cam_y > max_y) s_cam_y = max_y;
    if (s_cam_x < 0) s_cam_x = 0;
    if (s_cam_y < 0) s_cam_y = 0;
}

static void load_level(void)
{
    if (pw_world_load(&s_world, s_cur_level)) {
        s_cam_x = s_world.lv.start_x - 18;
        s_cam_y = s_world.lv.start_y - 10;
        clamp_camera();
        memcpy(s_palette, s_world.palette, PW_PALETTE_BYTES);
    }
    s_anim_ctr = 0;
}

static void pick_default_palette(void)
{
    int i;
    const char *scr;
    scr = Platform_AssetName(s_screens[s_cur_screen]);
    for (i = 0; i < s_num_palettes; i++) {
        if ((scr[2] == '1') == (Platform_AssetName(s_palettes[i])[2] == '1') &&
            ends_with(Platform_AssetName(s_palettes[i]), ".P5")) {
            s_cur_palette = i;
            return;
        }
    }
}

static void draw_screen(void)
{
    pw_u32 len;
    pw_u8 *raw;

    pw_arena_reset();
    s_world.ok = PW_FALSE;
    raw = pw_asset_load(s_screens[s_cur_screen], &len);
    if (raw != NULL) {
        pw_spr_decode(raw, len, s_fb);
    }
    Platform_LoadAsset(s_palettes[s_cur_palette], s_palette, PW_PALETTE_BYTES);
}

static void caption(void)
{
    char c[128];
    c[0] = '\0';
    if (s_mode == MODE_LEVEL) {
        pw_strcat(c, "Viewer - ", sizeof(c));
        pw_strcat(c, pw_world_level_name(s_cur_level), sizeof(c));
        if (!s_world.ok) pw_strcat(c, " (failed to load)", sizeof(c));
        pw_strcat(c, "   PgUp/PgDn level, arrows scroll, Enter screens", sizeof(c));
    } else {
        pw_strcat(c, "Viewer - ", sizeof(c));
        pw_strcat(c, Platform_AssetName(s_screens[s_cur_screen]), sizeof(c));
        pw_strcat(c, "  palette ", sizeof(c));
        pw_strcat(c, Platform_AssetName(s_palettes[s_cur_palette]), sizeof(c));
    }
    Platform_SetCaption(c);
}

pw_bool pw_viewer_init(void)
{
    int i;
    int n;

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
    if (pw_world_list_levels() == 0 || s_num_screens == 0 || s_num_palettes == 0) {
        return PW_FALSE;
    }
    s_cur_screen = 0;
    s_cur_level = 0;
    pick_default_palette();
    s_mode = MODE_LEVEL;
    s_dirty = PW_TRUE;
    s_quit = PW_FALSE;
    s_prev_buttons = 0;
    return PW_TRUE;
}

void pw_viewer_tick(pw_u32 buttons)
{
    pw_u32 pressed;

    pressed = buttons & ~s_prev_buttons;
    s_prev_buttons = buttons;

    if (pressed & PW_BTN_ESCAPE) {
        s_quit = PW_TRUE;
    }
    if (pressed & PW_BTN_ENTER) {
        s_mode = (s_mode == MODE_LEVEL) ? MODE_SCREEN : MODE_LEVEL;
        s_dirty = PW_TRUE;
        return;
    }
    if (s_mode == MODE_LEVEL) {
        if (pressed & PW_BTN_LOOK_DOWN) {
            s_cur_level = (s_cur_level + 1) % pw_world_level_count();
            s_dirty = PW_TRUE;
        }
        if (pressed & PW_BTN_LOOK_UP) {
            s_cur_level = (s_cur_level + pw_world_level_count() - 1) % pw_world_level_count();
            s_dirty = PW_TRUE;
        }
        if (++s_scroll_ctr >= SCROLL_EVERY) {
            s_scroll_ctr = 0;
            if (buttons & PW_BTN_LEFT)  s_cam_x--;
            if (buttons & PW_BTN_RIGHT) s_cam_x++;
            if (buttons & PW_BTN_UP)    s_cam_y--;
            if (buttons & PW_BTN_DOWN)  s_cam_y++;
            if (s_world.ok) clamp_camera();
        }
        if (++s_anim_ticks >= 8 && s_world.ok) {      /* animate at game speed */
            s_anim_ticks = 0;
            pw_world_animate(&s_world, &s_anim_ctr);
        }
    } else {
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
    }
}

void pw_viewer_draw(void)
{
    if (s_mode == MODE_LEVEL) {
        if (s_dirty) {
            load_level();
            caption();
            s_dirty = PW_FALSE;
        }
        pw_world_draw(&s_world, s_fb, s_cam_x, s_cam_y);
        pw_world_draw_front(&s_world, s_fb, s_cam_x, s_cam_y);
    } else if (s_dirty) {
        draw_screen();
        caption();
        s_dirty = PW_FALSE;
    }
    Platform_Present(s_fb, s_palette);
}

pw_bool pw_viewer_wants_quit(void)
{
    return s_quit;
}
