/*
 * pw_play.c - the game loop (port of main_loop(), f_0AE7C in PW1.EXE).
 *
 * Timing, as in the original: a 120.03 Hz timer (PIT divisor 0x26D5, set by
 * f_0198D) increments a counter (DS:00A8); a game frame runs whenever the
 * counter reaches the speed setting (DS:6E0A, default 8, f_04F40), so the
 * game runs at ~15 frames per second. The platform calls pw_play_tick() at
 * 120 Hz (PW_TICK_HZ).
 *
 * Implemented so far: player movement, camera, animated cells, SaladShooters,
 * pickups, carrots, keys and doors, hazards, warps, score popups, the exit rule,
 * moving platforms and their red buttons, monsters, throwing vegetables,
 * breakable spheres, drips, dying (restores the level-start stats),
 * falling off the map, continuous level order (PW1 -> PW2 -> PW3).
 * Not yet: HUD numbers and
 * message boxes (messages go to the window title for now), sound, menus.
 */
#include <string.h>
#include "pw_play.h"
#include "pw_world.h"
#include "pw_player.h"
#include "pw_items.h"
#include "pw_platforms.h"
#include "pw_monsters.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

#define DEFAULT_SPEED 8          /* DS:6E0A */

static pw_u8     s_fb[PW_SCREEN_W * PW_SCREEN_H];
static pw_world  s_world;
static pw_player s_player;
static pw_items  s_items;
static pw_platforms s_plat;
static pw_monsters s_mon;
static pw_u32    s_total_ticks;  /* seeds rand() like the original's time-based randomize() */
static pw_bool   s_fire_flag;    /* DS:3E56, with typematic repeat */
static int       s_fire_held;
static pw_s32    s_saved_score;  /* DS:8F60: restored when you die */
static pw_s16    s_saved_health; /* DS:0492 */
static pw_s16    s_saved_ammo;   /* DS:8F68 */
static int       s_page;         /* DS:6DA4 / 911E: flips every frame (popup flash, hit blink) */
static pw_bool   s_enter_flag;   /* key table DS:92E4+1Ch (Enter), with typematic repeat */
static int       s_enter_held;   /* frames Enter has been held */
static int       s_message;      /* message shown in the caption */
static int       s_message_frames;
static int       s_popup_draw;   /* popup timer value for this frame's draw (0 = hidden) */
static pw_bool   s_player_hidden;/* hit blink: player not drawn this frame */
static int       s_level;
static int       s_ticks;        /* DS:00A8 */
static int       s_speed;        /* DS:6E0A */
static int       s_anim_ctr;     /* DS:3D46 */
static pw_u32    s_buttons;
static pw_u32    s_prev_buttons;
static pw_bool   s_quit;
static pw_bool   s_need_caption;

static void start_level(int index)
{
    s_level = index;
    if (!pw_world_load(&s_world, index)) {
        s_world.ok = PW_FALSE;
        s_need_caption = PW_TRUE;
        return;
    }
    pw_player_spawn(&s_player, &s_world.lv);
    pw_items_start_level(&s_items, &s_world.lv);
    pw_platforms_start_level(&s_plat, &s_world.lv);
    pw_monsters_start_level(&s_mon, &s_world.lv, s_items.difficulty, s_total_ticks + 1);
    /* level start (0x34FE): remember score/carrots/ammo for when the player dies */
    s_saved_score = s_items.score;
    s_saved_health = s_items.health;
    s_saved_ammo = s_items.ammo;
    s_anim_ctr = 0;
    s_need_caption = PW_TRUE;
}

pw_bool pw_play_init(void)
{
    if (pw_world_list_levels() == 0) {
        return PW_FALSE;
    }
    s_speed = DEFAULT_SPEED;
    s_ticks = 0;
    s_quit = PW_FALSE;
    s_prev_buttons = 0;
    pw_items_new_game(&s_items);
    start_level(0);
    return PW_TRUE;
}

/* Per-frame bookkeeping the original does inside its draw routine (0xB57E). */
static void end_of_frame(void)
{
    int cx;
    int cy;

    pw_monsters_end_frame(&s_mon, s_player.cam_x, s_player.cam_y);
    s_page ^= 1;                                   /* page flip (DS:6DA4) */

    /* image 0xBA8F: invulnerability blink */
    if (s_items.invuln > 0) {
        s_items.invuln--;
    }
    s_player_hidden = (s_items.invuln > 0 && s_page);

    /* image 0xBAEE: popup visible only while inside the view, rises 1 px per frame */
    s_popup_draw = 0;
    if (s_items.popup_timer > 0) {
        cx = s_player.cam_x * 8;
        cy = s_player.cam_y * 8;
        if (s_items.popup_x < cx || s_items.popup_x > cx + 37 * 8 - 16 ||
            s_items.popup_y < cy || s_items.popup_y > cy + 17 * 8 - 24) {
            s_items.popup_timer = 0;
        } else {
            s_popup_draw = s_items.popup_timer;
            s_items.popup_timer--;
        }
    }
    if (s_message_frames > 0 && --s_message_frames == 0) {
        s_message = PW_MSG_NONE;
        s_need_caption = PW_TRUE;
    }
}

static void game_frame(void)
{
    pw_player_input in;
    pw_player_events ev;
    pw_u32 pressed;
    int i;
    int n0;

    pressed = s_buttons & ~s_prev_buttons;
    s_prev_buttons = s_buttons;

    if (pressed & PW_BTN_ESCAPE) {
        s_quit = PW_TRUE;              /* TODO: the original opens its menu */
        return;
    }
    if (!s_world.ok) {
        return;
    }

    in.jump = (s_buttons & (PW_BTN_JUMP | PW_BTN_UP)) != 0;
    in.left = (s_buttons & PW_BTN_LEFT) != 0;
    in.right = (s_buttons & PW_BTN_RIGHT) != 0;
    in.down = (s_buttons & PW_BTN_DOWN) != 0;
    /* Enter: the original's key table entry is set on key-down, cleared when a warp
     * or switch uses it, and set again by keyboard auto-repeat while held. */
    if (s_buttons & PW_BTN_ENTER) {
        if (s_enter_held == 0 || (s_enter_held >= 4 && (s_enter_held & 1) == 0)) {
            s_enter_flag = PW_TRUE;
        }
        s_enter_held++;
    } else {
        s_enter_flag = PW_FALSE;
        s_enter_held = 0;
    }
    in.enter = s_enter_flag;
    /* fire (Alt/Space): same key-table behaviour as Enter */
    if (s_buttons & PW_BTN_FIRE) {
        if (s_fire_held == 0 || (s_fire_held >= 4 && (s_fire_held & 1) == 0)) {
            s_fire_flag = PW_TRUE;
        }
        s_fire_held++;
    } else {
        s_fire_flag = PW_FALSE;
        s_fire_held = 0;
    }
    in.look_up = (s_buttons & PW_BTN_LOOK_UP) != 0;
    in.look_down = (s_buttons & PW_BTN_LOOK_DOWN) != 0;

    /* image 0xBE00: move platforms (every 2nd frame), then the player */
    pw_platforms_move(&s_plat, &s_world.lv, &s_player);
    pw_player_update(&s_player, &s_world.lv, &in, &ev);
    for (i = 0; i < ev.num_sfx; i++) {
        Platform_PlaySFX(ev.sfx[i]);
    }

    if (ev.fell_off) {
        start_level(s_level);          /* TODO: lose a life / carrots like the original */
        return;
    }
    if (ev.at_exit) {
        /* image 0xC4A1: the exit needs every SaladShooter of the level */
        if (s_items.shooters >= s_items.shooters_needed) {
            start_level((s_level + 1) % pw_world_level_count());   /* continuous: PW1 -> PW2 -> PW3 */
            return;
        }
        s_items.message = PW_MSG_NEED_SHOOTERS;
    }

    /* image 0xC4CD: touch_cells() */
    pw_items_touch(&s_items, &s_world.lv, &s_player, &s_enter_flag, &s_plat, s_anim_ctr);
    for (i = 0; i < s_items.num_sfx; i++) {
        Platform_PlaySFX(s_items.sfx[i]);
    }
    /* image 0xC4D2: monsters, thrown vegetables, drips, breakable spheres */
    n0 = s_items.num_sfx;
    pw_monsters_update(&s_mon, &s_world.lv, &s_player, &s_items, &s_fire_flag, s_anim_ctr);
    for (i = n0; i < s_items.num_sfx; i++) {
        Platform_PlaySFX(s_items.sfx[i]);
    }
    if (s_items.message != PW_MSG_NONE) {
        s_message = s_items.message;
        s_message_frames = 60;
        s_items.message = PW_MSG_NONE;
        s_need_caption = PW_TRUE;
    }
    if (s_items.dead) {
        /* level start (0x36CE): dying restores what you had when the level began
         * and restarts the level. TODO: the original's death animation. */
        s_items.score = s_saved_score;
        s_items.health = s_saved_health;
        s_items.ammo = s_saved_ammo;
        start_level(s_level);
        return;
    }

    pw_player_camera(&s_player, &s_world.lv);
    pw_world_animate(&s_world, &s_anim_ctr);
    end_of_frame();
}

void pw_play_tick(pw_u32 buttons)
{
    s_total_ticks++;
    s_buttons = buttons;
    s_ticks++;
    if (s_ticks >= s_speed) {
        s_ticks = 0;
        game_frame();
    }
}

static const char *message_text(int id)
{
    switch (id) {
    case PW_MSG_NEED_SHOOTERS: return "You must collect all the SaladShooters before you can pass through this";
    case PW_MSG_NEED_KEY:      return "You need a color-coded key to get through this door.";
    case PW_MSG_ALL_SHOOTERS:  return "Congratulations! You have found all the Salad-Shooters! Now find the exit and press Enter to activate it.";
    case PW_MSG_TALK:          return "(a creature talks to you - text not ported yet)";
    case PW_MSG_ALL_SPAWNERS:  return "(all spawners hit: +5000 - message text not ported yet)";
    case PW_MSG_NO_AMMO:       return "(out of vegetables)";
    default:                   return "";
    }
}

/* image 0xBB24: score popup, flashes between two tiles */
static void draw_popup(const pw_rect *view)
{
    int t;

    if (s_popup_draw == 0) {
        return;
    }
    t = s_items.popup_tile + s_page;
    if (t < s_world.objects.count) {
        pw_draw_ctile(s_fb, view, &s_world.objects.tile[t],
                      s_items.popup_x - s_player.cam_x * 8 + 12,
                      s_items.popup_y - s_player.cam_y * 8 + s_popup_draw + 20);
    }
}

/* HUD: key icons (image 0xDEBA: x = 0xA0 + 20*colour, y = 0xA2) */
static void draw_hud(void)
{
    pw_rect all;
    int c;
    all.x = 0; all.y = 0; all.w = PW_SCREEN_W; all.h = PW_SCREEN_H;
    for (c = 0; c < 4; c++) {
        if (s_items.keys[c] && s_items.key_tile[c] < s_world.objects.count) {
            pw_draw_ctile(s_fb, &all, &s_world.objects.tile[s_items.key_tile[c]], 0xA0 + 20 * c, 0xA2);
        }
    }
}

void pw_play_draw(void)
{
    pw_rect view;
    int spr;
    char caption[192];

    if (s_need_caption) {
        caption[0] = '\0';
        pw_strcat(caption, "Pickle Wars - ", sizeof(caption));
        pw_strcat(caption, pw_world_level_name(s_level), sizeof(caption));
        if (!s_world.ok) {
            pw_strcat(caption, " (failed to load)", sizeof(caption));
        }
        pw_strcat(caption, "   carrots ", sizeof(caption));
        pw_strcat_int(caption, s_items.health, sizeof(caption));
        pw_strcat(caption, "  score ", sizeof(caption));
        pw_strcat_int(caption, (int)s_items.score, sizeof(caption));
        pw_strcat(caption, "  SaladShooters ", sizeof(caption));
        pw_strcat_int(caption, s_items.shooters, sizeof(caption));
        pw_strcat(caption, "/", sizeof(caption));
        pw_strcat_int(caption, s_items.shooters_needed, sizeof(caption));
        if (s_message != PW_MSG_NONE) {
            pw_strcat(caption, "   >> ", sizeof(caption));
            pw_strcat(caption, message_text(s_message), sizeof(caption));
        }
        Platform_SetCaption(caption);
        s_need_caption = PW_FALSE;
    }

    pw_world_draw(&s_world, s_fb, s_player.cam_x, s_player.cam_y);
    if (s_world.ok) {
        view.x = PW_VIEW_X; view.y = PW_VIEW_Y; view.w = PW_VIEW_W; view.h = PW_VIEW_H;
        pw_monsters_draw(&s_mon, s_fb, &view, &s_world.objects, &s_world.sprites,
                         s_player.cam_x, s_player.cam_y, s_page);
        spr = pw_player_sprite(&s_player);
        if (spr >= 0 && spr < s_world.player.count && !s_player_hidden) {
            /* image 0xBABD: drawn at (screen x, screen y - 44) */
            pw_draw_ctile(s_fb, &view, &s_world.player.tile[spr], s_player.scr_x, s_player.scr_y - 44);
        }
        pw_world_draw_front(&s_world, s_fb, s_player.cam_x, s_player.cam_y);
        draw_popup(&view);
        draw_hud();
        if (s_items.hud_dirty) {
            s_items.hud_dirty = PW_FALSE;
            s_need_caption = PW_TRUE;
        }
    }
    Platform_Present(s_fb, s_world.palette);
}

pw_bool pw_play_wants_quit(void)
{
    return s_quit;
}
