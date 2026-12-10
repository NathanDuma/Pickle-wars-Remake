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
 * HUD numbers, the level title, message boxes, mail, speech bubbles and the
 * bonus text window (pw_ui.c). They are modal like in the original: while one
 * is up no game frames run.
 * Not yet: sound playback, music, menus, the death animation.
 */
#include <string.h>
#include "pw_play.h"
#include "pw_world.h"
#include "pw_player.h"
#include "pw_items.h"
#include "pw_platforms.h"
#include "pw_monsters.h"
#include "pw_bytes.h"
#include "pw_ui.h"
#include "pw_audio.h"
#include "pw_music.h"
#include "pw_cine.h"
#include "pw_keys.h"
#include "pw_festive.h"
#include "pw_lang.h"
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
/* modal message box / bubble / text window */
enum { MODAL_NONE, MODAL_MSGBOX, MODAL_BUBBLE, MODAL_TEXTWIN, MODAL_MENU, MODAL_YESNO,
       MODAL_INPUT, MODAL_SCORES, MODAL_NOTE, MODAL_REDEFINE, MODAL_CHEAT };
/* what a menu / yes-no box / input is for */
enum { ASK_QUIT, ASK_SOUND, ASK_MAIN, ASK_OPTIONS, ASK_DIFFICULTY, ASK_SAVE, ASK_RESTORE,
       ASK_SAVE_NAME, ASK_HIGH_NAME, ASK_TRY_AGAIN, ASK_JOYSTICK, ASK_LANGUAGE };
static pw_bool s_try_again;          /* restart the final level without asking */
static void open_menu_id(int ask);
static void modal_tick(pw_u32 pressed);
static void start_level(int index);
static void start_level_music(void);
static pw_bool s_quit_after;         /* quit once the high score name is in */
static int  s_best_level;            /* DS:030A */
static int  s_difficulty = 1;        /* DS:3288 */
static int  s_next_level;
static pw_bool s_intro = PW_TRUE;

/* PW3 level 13 (episode 3, number 12): the Doomsday Machine */
static int     s_boss_fall;          /* steps of the fall after the machine broke */
static const char *s_yesno_prompt = "Are you sure you want to quit?";    /* DS:090F */
static pw_bool is_final_level(void);
static void restart_level(void);
static void game_over(void);
static void play_ending(int cine);
static void play_try_again(void);
static void boss_fall_step(void);
static void play_sfx(int id);
static void next_modal(void);
static pw_bool write_save(int n, const char *name);

/* demo playback (f_04CE4 / f_037FA): PW1.R<n> holds one input byte per game
 * frame: 1 jump, 2 down, 4 right, 8 left, 0x10 fire, 0x40 Enter, 0x20 end */
static pw_bool s_demo;
static pw_bool s_in_cine;
static pw_u8   s_demo_buf[8192];
static pw_u32  s_demo_len;
static pw_u32  s_demo_pos;
static struct { pw_s32 score; int health, ammo, level, mail, difficulty; } s_demo_save;
static int     s_attract = -1;       /* step of the attract loop (f_04E03), -1 = off */
static pw_bool s_attract_key;
static void attract_next(void);
static int  s_attract_ep = 1;        /* the attract loop shows the current episode */
static void start_cines(int after);
static int  s_mstack[4];             /* menus to come back to */
static int  s_msp;
static int       s_ask;
static pw_menu   s_menu;
static const char *s_textwin_lines[8];
#define HELP_LINES 301                    /* 0x4B4 bytes of far pointers */
#define HELP_LINE_LEN 48
static char      s_help[HELP_LINES][HELP_LINE_LEN];
static const char *s_help_lines[HELP_LINES];
static int       s_help_n;
static const char *const *s_textwin_src = s_textwin_lines;
static int       s_sound_mode = 2;   /* DS:009E: 0 off, 1 sound, 2 sound + music */

/* CONFIG.PW1 (f_05329 / f_053FC): u16 sound card, u16 custom keys, then if
 * custom: right, left, up, down, zap scan codes (DS:93E7, 93E6, 92E3, 93E5,
 * 93E4), then u16 joystick (DS:329C). Ours stores the sound mode first. */
static pw_bool   s_custom_keys;      /* DS:92E1 */
static pw_u8     s_keys[5];          /* right, left, up, down, zap */
static pw_bool   s_joystick;         /* DS:329C */
static int       s_redef_step;       /* keyboard redefine: 0..4 keys, 5 = "Save this?" */
static pw_u8     s_redef_keys[5];
static char      s_cheat_buf[10];    /* A-R-C cheat: typed digits */
static int       s_cheat_len;
static char      s_cheat_note[16];   /* "Level n" */
static pw_bool   s_elm_held;
static int       s_modal;
static int       s_modal_msg;
static int       s_modal_phase;  /* msgbox: 0..5 growing, 6 hold, 7 wait key, 8 settle */
static int       s_modal_timer;
static int       s_box_x, s_box_y, s_box_w, s_box_h;
static pw_textwin s_textwin;
static const char *s_box_lines[PW_MSGBOX_LINES];
static int       s_box_n;
static int       s_mail_index;   /* DS:02FA: which of the level's 6 mail texts is next */
static int       s_door_ticks;
static int       s_audio_episode;
static int       s_music_level = -1;
static pw_bool   s_restart;      /* death or fall: restart once the modals are closed */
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

/* f_028BD: M(30 + level % 4), sequence 0 */
static void start_level_music(void)
{
    s_music_level = s_level;
    /* PW1: M30..M33 by level % 4; PW2/PW3: M30..M37 by level % 8 (0x29D5) */
    pw_music_play(s_world.episode == 1 ? "PW1.MIS" : "PW.MIS",
                  30 + s_world.number % (s_world.episode == 1 ? 4 : 8), 0);
}

static void start_level(int index)
{
    s_level = index;
    if (!pw_world_load(&s_world, index)) {
        s_world.ok = PW_FALSE;
        s_need_caption = PW_TRUE;
        return;
    }
    pw_festive_apply(&s_world);             /* December / January only */
    if (s_audio_episode != (s_world.episode == 1 ? 1 : 2)) {
        s_audio_episode = s_world.episode == 1 ? 1 : 2;
        Platform_AudioLock(PW_TRUE);
        pw_audio_load(s_audio_episode);
        Platform_AudioLock(PW_FALSE);
    }
    if (s_music_level != index) {
        start_level_music();
    }
    if (index > s_best_level) s_best_level = index;
    pw_player_spawn(&s_player, &s_world.lv);
    pw_items_start_level(&s_items, &s_world.lv);
    pw_platforms_start_level(&s_plat, &s_world.lv);
    s_plat.final_buttons = is_final_level();
    s_boss_fall = 0;
    /* the demo calls srand(200) before every (re)start (0xBDA7) */
    pw_monsters_start_level(&s_mon, &s_world.lv, s_items.difficulty,
                            s_demo ? 200u : s_total_ticks + 1);
    s_mail_index = 0;
    s_modal = MODAL_NONE;
    s_restart = PW_FALSE;
    /* level start (0x34FE): remember score/carrots/ammo for when the player dies */
    s_saved_score = s_items.score;
    s_saved_health = s_items.health;
    s_saved_ammo = s_items.ammo;
    s_anim_ctr = 0;
    s_need_caption = PW_TRUE;
}

static void save_config(void)
{
    pw_u8 b[13];
    int n = 0;
    int i;

    b[n++] = (pw_u8)s_sound_mode; b[n++] = 0;
    b[n++] = (pw_u8)(s_custom_keys ? 1 : 0); b[n++] = 0;
    if (s_custom_keys) {
        for (i = 0; i < 5; i++) b[n++] = s_keys[i];
    }
    b[n++] = (pw_u8)(s_joystick ? 1 : 0); b[n++] = 0;
    b[n++] = (pw_u8)pw_lang_setting(); b[n++] = 0;          /* ours: language */
    Platform_FileWrite("CONFIG.PW1", b, (pw_u32)n);
}

static void load_config(void)
{
    pw_u8 b[13];
    pw_u32 len = Platform_FileRead("CONFIG.PW1", b, sizeof(b));
    int n = 4;
    int i;

    if (len < 6) return;
    if (b[0] <= 2) s_sound_mode = b[0];
    s_custom_keys = (pw_bool)(b[2] != 0);
    if (s_custom_keys) {
        if (len < 11) { s_custom_keys = PW_FALSE; return; }
        for (i = 0; i < 5; i++) s_keys[i] = b[n++];
    }
    s_joystick = (pw_bool)(b[n] != 0);
    if (len >= (pw_u32)n + 4) pw_lang_set(b[n + 2]);           /* ours: language */
}

/* the custom keys (0xE25E: they are checked before the fixed ones, which keep
 * working) and the joystick (f_07598) as extra buttons */
static pw_u32 extra_buttons(void)
{
    static const pw_u32 k_bit[5] = { PW_BTN_RIGHT, PW_BTN_LEFT, PW_BTN_UP, PW_BTN_DOWN, PW_BTN_FIRE };
    pw_u32 b = 0;
    int i;

    if (s_custom_keys) {
        for (i = 0; i < 5; i++) {
            if (s_keys[i] != 0 && Platform_KeyHeld(s_keys[i])) b |= k_bit[i];
        }
    }
    if (s_joystick) b |= Platform_Joystick();
    return b;
}

/* f_0388B: level-end sound (13 on the first level, else 6), the wipe, then
 * the cinematic for this level, if it has one */
static void finish_level(void)
{
    play_sfx(s_world.number == 0 ? 13 : 6);
    s_next_level = (s_level + 1) % pw_world_level_count();  /* continuous: PW1 -> PW2 -> PW3 */
    write_save(10, "");                     /* f_03693 saves at every level start */
    start_cines(2);
}

/* 0x266:0x14B3, E+L+M held: score back to 0, 20 carrots, 20 more vegetables */
static void cheat_elm(void)
{
    s_items.score = 0;
    s_items.health = 20;
    s_items.ammo = (pw_s16)(s_items.ammo + 20);
    if (s_items.ammo > 9999) s_items.ammo = 9999;
    s_need_caption = PW_TRUE;
}

/* 0x266:0x13C6, A, R and C: keys typed blind; F = finish the level,
 * L = show "Level n", digits + Enter = go to that level of this episode */
static void cheat_arc_tick(void)
{
    int c;
    int n;
    int i;
    int count;

    while ((c = Platform_GetChar()) != 0) {
        s_cheat_note[0] = '\0';
        if (c == 'F' || c == 'f') {
            s_modal = MODAL_NONE;
            finish_level();
            return;
        }
        if (c == 'L' || c == 'l') {
            s_cheat_note[0] = '\0';
            pw_strcat(s_cheat_note, "Level ", sizeof(s_cheat_note));   /* DS:0A05 */
            pw_strcat_int(s_cheat_note, s_world.number + 1, sizeof(s_cheat_note));
            continue;
        }
        if (c >= '0' && c <= '9' && s_cheat_len < 8) {
            s_cheat_buf[s_cheat_len++] = (char)c;
            s_cheat_buf[s_cheat_len] = '\0';
            if (s_cheat_len < 8) continue;
        } else if (c != 13 && c != 27) {
            continue;
        }
        /* Enter (or 8 digits): atoi, then 1..levels jumps */
        n = 0;
        for (i = 0; i < s_cheat_len; i++) n = n * 10 + (s_cheat_buf[i] - '0');
        s_modal = MODAL_NONE;
        count = s_world.episode == 1 ? 12 : 15;
        if (n >= 1 && n <= count) {
            int target = s_level - s_world.number + n - 1;
            if (target > s_best_level) s_best_level = target;     /* DS:030A */
            play_sfx(10);
            start_level(target);
        }
        next_modal();
        return;
    }
}

static void open_redefine(void)
{
    while (Platform_GetScan() != 0) {}      /* the Enter that chose the menu item */
    s_redef_step = 0;
    memset(s_redef_keys, 0, sizeof(s_redef_keys));
    s_modal = MODAL_REDEFINE;
}

/* f_0ABFE: Right, Left, Up, Down, Zap (f_0AB9F takes scan codes below 0x59,
 * not Left Shift), then "Save this? (Y/N)": Y uses them (DS:92E1 = 1) */
static void redefine_tick(pw_u32 pressed)
{
    int sc;

    while ((sc = Platform_GetScan()) != 0) {
        if (s_redef_step < 5) {
            if (sc == PW_SC_LSHIFT || sc >= PW_SC_MAX) continue;
            s_redef_keys[s_redef_step++] = (pw_u8)sc;
            continue;
        }
        if (sc == 0x15) {                   /* Y */
            memcpy(s_keys, s_redef_keys, sizeof(s_keys));
            s_custom_keys = PW_TRUE;
        } else {
            s_custom_keys = PW_FALSE;
        }
        save_config();
        while (Platform_GetChar() != 0) {}
        s_modal = MODAL_NONE;
        next_modal();
        return;
    }
    (void)pressed;
}

pw_bool pw_play_init(void)
{
    if (pw_world_list_levels() == 0) {
        return PW_FALSE;
    }
    s_speed = DEFAULT_SPEED;
    pw_lang_init();
    load_config();
    pw_festive_init();
    pw_festive_new_game(Platform_Seed());
    s_ticks = 0;
    s_quit = PW_FALSE;
    s_prev_buttons = 0;
    pw_items_new_game(&s_items);
    s_items.difficulty = s_difficulty;
    start_level(0);
    if (s_intro) {
        start_cines(0);                 /* f_03B9B: C0, C1, then the main menu */
    }
    return PW_TRUE;
}

void pw_play_set_intro(pw_bool on)
{
    s_intro = on;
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
}

static void play_sfx(int id)
{
    Platform_AudioLock(PW_TRUE);
    pw_audio_play(id);
    Platform_AudioLock(PW_FALSE);
}

/* ------------------------------------------------------------------ modals */
/* DS:0322: message-box texts, 12 lines each (index -id-1) */
static const char *const k_messages[3][12] = {
    { "", "", "", "You must collect", "all the            ", "SaladShooters     ",
      "before you can", "pass through this", "door.", "", "", "" },
    { "", "You need a color-", "coded key to get", "through this door.",
      "", "", "", "", "", "", "", "" },
    { "Congratulations!", "", "You have found", "all the Salad-", "Shooters!", "",
      "Now find the exit", "and press Enter", "to activate it.", "", "", "" }
};

/* DS:3D4A: the bonus text window */
static const char *const k_bonus[4] = {
    "Aha! That was the last", "of those pesky junk mail",
    "machines!  You get a", "Bonus of 5,000 points!"
};

static void start_modal(int msg)
{
    int i;

    s_modal_msg = msg;
    s_modal_phase = 0;
    s_modal_timer = 0;
    switch (msg) {
    case PW_MSG_NEED_SHOOTERS:
    case PW_MSG_NEED_KEY:
    case PW_MSG_ALL_SHOOTERS:
        s_modal = MODAL_MSGBOX;
        s_box_x = s_player.scr_x;
        s_box_y = s_player.scr_y;
        s_box_n = 12;
        for (i = 0; i < 12; i++) s_box_lines[i] = k_messages[-msg - 1][i];
        if (msg == PW_MSG_NEED_SHOOTERS) {
            /* f_028BD: lines 4 and 5 depend on the episode and level
             * (PW1 DS:0312..031E, PW2/PW3 DS:030A/030E) */
            int n = s_world.number;
            if (s_world.episode == 1) {
                s_box_lines[4] = n < 4 ? "all the" : "all Ancient Weapons";
                s_box_lines[5] = n < 4 ? "SaladShooters" : "and SaladShooters";
            } else if (s_world.episode == 2) {
                s_box_lines[4] = (n == 5 || n == 6) ? "all credits and" : "all the";
            } else {
                s_box_lines[4] = n <= 2 ? "all fuel and" : "all the";
            }
        }
        break;
    case PW_MSG_TALK:
        s_modal = MODAL_MSGBOX;
        s_box_x = (s_items.talk_x - s_player.cam_x) * 8 + 12;
        s_box_y = (s_items.talk_y - s_player.cam_y - 3) * 8 + 20;
        s_box_n = PW_MSGBOX_LINES;
        for (i = 0; i < PW_MSGBOX_LINES; i++) {
            s_box_lines[i] = s_world.mail[s_mail_index * PW_MSGBOX_LINES + i];
        }
        if (++s_mail_index >= pw_world_mails_per_level(s_world.episode)) {   /* 0x1E82 */
            s_mail_index = pw_world_mails_per_level(s_world.episode) - 1;
        }
        break;
    case PW_MSG_ALL_SPAWNERS:
        for (i = 0; i < 4; i++) s_textwin_lines[i] = k_bonus[i];
        s_textwin_src = s_textwin_lines;
        pw_ui_textwin_layout(&s_textwin, &s_world.font, s_textwin_lines, 4, -1, -1);
        s_modal = s_textwin.ok ? MODAL_TEXTWIN : MODAL_NONE;
        break;
    default:
        s_modal = MODAL_BUBBLE;
        break;
    }
    if (s_modal == MODAL_MSGBOX) {
        pw_ui_msgbox_step(0, &s_box_x, &s_box_y, &s_box_w, &s_box_h);
    }
}

static void next_modal(void)
{
    int i;

    s_modal = MODAL_NONE;
    while (s_modal == MODAL_NONE && s_items.num_msgs > 0) {
        i = s_items.msgq[0];
        s_items.num_msgs--;
        memmove(s_items.msgq, s_items.msgq + 1, (size_t)s_items.num_msgs * sizeof(int));
        start_modal(i);
    }
    if (s_modal == MODAL_NONE && s_msp > 0 && !s_demo && !s_in_cine && s_attract < 0) {
        /* back to the menu this came from (the original's menu loops) */
        open_menu_id(s_mstack[--s_msp]);
    }
    if (s_modal == MODAL_NONE) {
        /* 0x1DEA / 0x529F: the fire and Enter flags are cleared afterwards */
        s_fire_flag = PW_FALSE;
        s_enter_flag = PW_FALSE;
    }
}

/* DS:3101: "Choose new soundcard" */
static const char *const k_soundcard[5] = {
    "Your CONFIG.PW* file has been flagged", "so that next time you restart the",
    "game you will be prompted for sound", "card information.",
    "You need to Quit and restart now."
};

static void apply_sound_mode(int mode)
{
    s_sound_mode = mode;
    Platform_AudioLock(PW_TRUE);
    pw_audio_enable(mode != 0);
    Platform_AudioLock(PW_FALSE);
    pw_music_enable(mode == 2);
}

/* ---------------------------------------------------------- saves (0x568D) */
/* SAVEn.PW1, 37 bytes: char name[21] (DOS: 20 chars + NUL), then u16 level
 * (DS:048A), u16 best level (DS:030A), u16 mail index (DS:02FA), u32 score,
 * u16 difficulty (DS:3288), u16 ammo, u16 carrots. SAVE0 = "Last game
 * played" (written on quit), SAVE10 = written at every level start, 1..9 are
 * the player's slots. */
#define SAVE_BYTES 37

static char s_save_names[10][24];   /* "Unused" or the stored name */
static char s_edit[24];             /* the line being typed */
static int  s_edit_max;
static int  s_edit_slot;
static int  s_restore_slot[10];     /* restore menu row -> save number */

static void save_name(int n, char *out)
{
    out[0] = '\0';
    pw_strcat(out, "SAVE", 12);
    pw_strcat_int(out, n, 12);
    pw_strcat(out, ".PW1", 12);
}

static pw_bool write_save(int n, const char *name)
{
    pw_u8 b[SAVE_BYTES];
    char fn[16];
    int i;
    int level;

    memset(b, 0, sizeof(b));
    for (i = 0; i < 20 && name[i] != '\0'; i++) b[i] = (pw_u8)name[i];
    level = s_level;
    b[21] = (pw_u8)(level & 0xFF);  b[22] = (pw_u8)(level >> 8);
    b[23] = (pw_u8)(s_best_level & 0xFF); b[24] = (pw_u8)(s_best_level >> 8);
    b[25] = (pw_u8)(s_mail_index & 0xFF); b[26] = (pw_u8)(s_mail_index >> 8);
    b[27] = (pw_u8)(s_items.score & 0xFF);
    b[28] = (pw_u8)((s_items.score >> 8) & 0xFF);
    b[29] = (pw_u8)((s_items.score >> 16) & 0xFF);
    b[30] = (pw_u8)((s_items.score >> 24) & 0xFF);
    b[31] = (pw_u8)s_difficulty;
    b[33] = (pw_u8)(s_items.ammo & 0xFF); b[34] = (pw_u8)(s_items.ammo >> 8);
    b[35] = (pw_u8)(s_items.health & 0xFF); b[36] = (pw_u8)(s_items.health >> 8);
    save_name(n, fn);
    return Platform_FileWrite(fn, b, SAVE_BYTES);
}

/* f_05560: load save n and restart its level */
static pw_bool read_save(int n)
{
    pw_u8 b[SAVE_BYTES];
    char fn[16];

    save_name(n, fn);
    if (Platform_FileRead(fn, b, SAVE_BYTES) != SAVE_BYTES) return PW_FALSE;
    s_best_level = b[23] | (b[24] << 8);
    s_difficulty = b[31] | (b[32] << 8);
    if (s_difficulty < 0 || s_difficulty > 2) s_difficulty = 1;
    s_items.difficulty = s_difficulty;
    s_items.score = (pw_s32)((pw_u32)b[27] | ((pw_u32)b[28] << 8) | ((pw_u32)b[29] << 16) | ((pw_u32)b[30] << 24));
    s_items.ammo = b[33] | (b[34] << 8);
    s_items.health = b[35] | (b[36] << 8);
    start_level(b[21] | (b[22] << 8));
    s_mail_index = b[25] | (b[26] << 8);
    s_saved_score = s_items.score;
    s_saved_health = s_items.health;
    s_saved_ammo = s_items.ammo;
    return PW_TRUE;
}

/* reads the names of SAVE0..SAVE9; returns PW_TRUE for those present */
static pw_bool peek_save(int n, char *name)
{
    pw_u8 b[SAVE_BYTES];
    char fn[16];
    int i;

    save_name(n, fn);
    if (Platform_FileRead(fn, b, SAVE_BYTES) < 21) {
        strcpy(name, "Unused");                    /* DS:2FC9 */
        return PW_FALSE;
    }
    for (i = 0; i < 20 && b[i] != 0; i++) name[i] = (char)b[i];
    name[i] = '\0';
    return PW_TRUE;
}

/* ------------------------------------------------------- high scores (47DA) */
/* HIGH.PW1: 10 x { u32 score; char name[10]; } = 140 bytes, best first */
static pw_s32 s_hs_score[10];
static pw_s32 s_hs_value;           /* the score being entered */
static char   s_hs_name[10][11];

static void load_scores(void)
{
    pw_u8 b[140];
    int i;
    int k;

    memset(b, 0, sizeof(b));
    Platform_FileRead("HIGH.PW1", b, sizeof(b));
    for (i = 0; i < 10; i++) {
        s_hs_score[i] = (pw_s32)((pw_u32)b[i * 14] | ((pw_u32)b[i * 14 + 1] << 8) |
                                 ((pw_u32)b[i * 14 + 2] << 16) | ((pw_u32)b[i * 14 + 3] << 24));
        for (k = 0; k < 10; k++) s_hs_name[i][k] = (char)b[i * 14 + 4 + k];
        s_hs_name[i][10] = '\0';
        if (s_hs_name[i][0] == '\0') s_hs_score[i] = 0;
    }
}

static void store_score(const char *name)
{
    pw_u8 b[140];
    int i;
    int k;
    int at;

    for (at = 0; at < 10 && s_hs_score[at] >= s_hs_value; at++) { }
    if (at >= 10) return;
    for (i = 9; i > at; i--) {
        s_hs_score[i] = s_hs_score[i - 1];
        memcpy(s_hs_name[i], s_hs_name[i - 1], 11);
    }
    s_hs_score[at] = s_hs_value;
    memset(s_hs_name[at], 0, 11);
    for (k = 0; k < 9 && name[k] != '\0'; k++) s_hs_name[at][k] = name[k];
    memset(b, 0, sizeof(b));
    for (i = 0; i < 10; i++) {
        b[i * 14] = (pw_u8)(s_hs_score[i] & 0xFF);
        b[i * 14 + 1] = (pw_u8)((s_hs_score[i] >> 8) & 0xFF);
        b[i * 14 + 2] = (pw_u8)((s_hs_score[i] >> 16) & 0xFF);
        b[i * 14 + 3] = (pw_u8)((s_hs_score[i] >> 24) & 0xFF);
        for (k = 0; k < 10; k++) b[i * 14 + 4 + k] = (pw_u8)s_hs_name[i][k];
    }
    Platform_FileWrite("HIGH.PW1", b, sizeof(b));
}

/* 0x217A(show): a score that beats the 10th asks for a name; show = also
 * display the table */
static void high_scores(pw_bool show)
{
    load_scores();
    s_hs_value = s_items.score;
    if (s_hs_value > s_hs_score[9]) {
        s_edit[0] = '\0';
        s_edit_max = 9;
        s_ask = ASK_HIGH_NAME;
        s_modal = MODAL_INPUT;
        while (Platform_GetChar() != 0) { }     /* drop keys typed while playing */
        if (show) {
            s_mstack[s_msp < 4 ? s_msp++ : 3] = -2;     /* -2: the table afterwards */
        }
        return;
    }
    if (show) s_modal = MODAL_SCORES;
}

/* ----------------------------------------------------------- text helpers */
/* load an asset as lines into s_help (shared buffer for every long text) */
static int load_lines(const char *a, const char *b, int first, int max)
{
    static pw_u8 buf[16384];
    pw_u32 len;
    pw_u32 i;
    int line;
    int col;
    int idx;

    idx = pw_lang_asset(a);                         /* Romanian version, if in use */
    if (idx < 0) idx = Platform_AssetFind(a);
    if (idx < 0 && b != NULL) idx = Platform_AssetFind(b);
    s_help_n = 0;
    if (idx < 0 || Platform_AssetSize(idx) > sizeof(buf)) return 0;
    len = Platform_LoadAsset(idx, buf, sizeof(buf));
    memset(s_help, 0, sizeof(s_help));
    line = 0;
    col = 0;
    for (i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            line++;
            col = 0;
            continue;
        }
        if (buf[i] == '\r' || buf[i] == 0x1A) continue;
        if (line >= first && line - first < max && line - first < HELP_LINES && col < HELP_LINE_LEN - 1) {
            s_help[line - first][col++] = (char)buf[i];
        }
    }
    if (len > 0 && buf[len - 1] != '\n') line++;
    s_help_n = line - first;
    if (s_help_n > max) s_help_n = max;
    if (s_help_n > HELP_LINES) s_help_n = HELP_LINES;
    if (s_help_n < 0) s_help_n = 0;
    for (i = 0; i < (pw_u32)s_help_n; i++) s_help_lines[i] = s_help[i];
    return s_help_n;
}

static void show_lines(int n, int x, int y)
{
    if (n <= 0) return;
    pw_ui_textwin_layout(&s_textwin, &s_world.font, s_help_lines, n, x, y);
    if (s_textwin.ok) {
        s_modal = MODAL_TEXTWIN;
        s_modal_msg = 0;
        s_modal_phase = 0;
        s_textwin_src = s_help_lines;
    }
}

static const char *s_note;

static void show_note(const char *text)
{
    s_note = text;
    s_modal = MODAL_NOTE;
}

/* ------------------------------------------------------------------ menus */
static void set_menu(const char *title, const char *const *items, int n)
{
    int i;

    memset(&s_menu, 0, sizeof(s_menu));
    s_menu.title = title;
    for (i = 0; i < n && i < PW_MENU_MAX; i++) s_menu.items[i] = items[i];
    s_menu.n = n;
    pw_ui_menu_layout(&s_menu, &s_world.font);
    s_modal = MODAL_MENU;
}

static pw_bool s_played;            /* main menu item 0 says "Back to game" */

static void open_menu_id(int ask)
{
    /* DS:356C, DS:359C, DS:35C0, DS:2302 */
    static const char *const k_main[10] = {
        "Play game      ", "Instructions", "Ordering", "Game options", "Demo",
        "Story", "High scores", "About", "Read mail", "Quit"
    };
    static const char *const k_opts[8] = {
        "Back to game", "Save game", "Restore game", "Difficulty",
        "Keyboard redefine", "Joystick", "Music & sound",
        "Language"                                  /* ours */
    };
    static const char *const k_lang[2] = { "English", "Romanian" };
    static const char *const k_diff[3] = { "Easy", "Medium", "Hard" };
    static const char *const k_sound[4] = {
        "Sound & music on", "Music off", "All sound off", "Choose new soundcard"
    };
    static const char *rows[10];
    int i;

    s_ask = ask;
    switch (ask) {
    case -2:
        s_modal = MODAL_SCORES;
        break;
    case ASK_MAIN:
        for (i = 0; i < 10; i++) rows[i] = k_main[i];
        if (s_played) rows[0] = "Back to game";      /* DS:3B5B */
        set_menu("   MAIN MENU", rows, 10);
        break;
    case ASK_OPTIONS:
        set_menu("  OPTIONS", k_opts, 8);
        break;
    case ASK_LANGUAGE:
        set_menu("LANGUAGE", k_lang, 2);
        s_menu.sel = pw_lang_romanian() ? 1 : 0;
        break;
    case ASK_DIFFICULTY:
        set_menu("DIFFICULTY", k_diff, 3);
        s_menu.sel = s_difficulty;
        break;
    case ASK_SOUND:
        set_menu("Sound & Music", k_sound, 4);
        break;
    case ASK_SAVE:                                  /* 0x5762: slots 1..9 */
        for (i = 1; i < 10; i++) {
            peek_save(i, s_save_names[i]);
            rows[i - 1] = s_save_names[i];
        }
        set_menu("     Saved Games", rows, 9);
        break;
    case ASK_RESTORE: {                             /* 0x5DC8: existing SAVE0..SAVE9 */
        int n = 0;
        for (i = 0; i < 10; i++) {
            if (peek_save(i, s_save_names[i])) {
                if (i == 0) strcpy(s_save_names[0], "Last game played");
                s_restore_slot[n] = i;
                rows[n++] = s_save_names[i];
            }
        }
        if (n == 0) {
            show_note("No saved games to restore");      /* DS:31C0 */
            break;
        }
        set_menu("    Restore Game", rows, n);
        break;
    }
    default:
        break;
    }
}

/* push the menu to come back to, then open the sub-thing */
static void from_menu(int back)
{
    if (s_msp < 4) s_mstack[s_msp++] = back;
}

/* a menu or yes/no box closed with result r (-1 = Esc) */
static void menu_done(int r)
{
    int i;

    s_modal = MODAL_NONE;
    switch (s_ask) {
    case ASK_QUIT:                                  /* 0x288C */
        if (r == 1) {
            /* f_05A36: high score check, save "Last game played", quit */
            write_save(0, "Last game played");
            load_scores();
            if (s_items.score > s_hs_score[9]) {
                s_quit_after = PW_TRUE;
                high_scores(PW_FALSE);
                return;
            }
            s_quit = PW_TRUE;
        }
        break;
    case ASK_SOUND:                                 /* f_05C09 */
        if (r == 0) apply_sound_mode(2);
        else if (r == 1) apply_sound_mode(1);
        else if (r == 2) apply_sound_mode(0);
        else if (r == 3) {
            for (i = 0; i < 5; i++) s_textwin_lines[i] = k_soundcard[i];
            s_textwin_src = s_textwin_lines;
            pw_ui_textwin_layout(&s_textwin, &s_world.font, s_textwin_lines, 5, -1, -1);
            if (s_textwin.ok) {
                s_modal = MODAL_TEXTWIN;
                s_modal_phase = 0;
            }
        }
        break;
    case ASK_MAIN:                                  /* f_0A783 */
        switch (r) {
        case -1:
        case 0:
            s_played = PW_TRUE;                     /* back to the game */
            break;
        case 1:                                     /* Instructions */
            from_menu(ASK_MAIN);
            show_lines(load_lines(s_world.episode == 1 ? "PW1.MIS/PW1.H0" : "PW.MIS/PW.H0",
                                  NULL, 0, HELP_LINES), -1, 30);
            break;
        case 2:                                     /* Ordering (0xAE22) */
            from_menu(ASK_MAIN);
            show_lines(load_lines("EXE/PW1.ORDER", NULL, 0, HELP_LINES), 0x20, 0x28);
            break;
        case 3:                                     /* Game options */
            from_menu(ASK_MAIN);
            open_menu_id(ASK_OPTIONS);
            break;
        case 4:                                     /* Demo (f_04E03) */
            from_menu(ASK_MAIN);
            s_attract = 0;
            s_attract_ep = s_world.episode >= 1 ? s_world.episode : 1;
            s_attract_key = PW_FALSE;
            attract_next();
            break;
        case 5:                                     /* Story (f_04E6F) */
            from_menu(ASK_MAIN);
            start_cines(1);
            break;
        case 6:                                     /* High scores */
            from_menu(ASK_MAIN);
            high_scores(PW_TRUE);
            break;
        case 7:                                     /* About (DS:34E8) */
            from_menu(ASK_MAIN);
            show_lines(load_lines("EXE/PW1.ABOUT", NULL, 0, 18), 0x20, 0x28);
            break;
        case 8:                                     /* Read mail */
            from_menu(ASK_MAIN);
            if (s_mail_index > 0 || s_world.number > 0) {
                char a[24];
                a[0] = '\0';
                pw_strcat(a, s_world.episode == 1 ? "PW1.MIS/PW1.15" : "PW.MIS/PW", sizeof(a));
                if (s_world.episode != 1) {
                    pw_strcat_int(a, s_world.episode, sizeof(a));
                    pw_strcat(a, ".15", sizeof(a));
                }
                show_lines(load_lines(a, NULL, 0, s_world.number * pw_world_mails_per_level(s_world.episode) * PW_MSGBOX_LINES +
                                      s_mail_index * PW_MSGBOX_LINES), -1, 0x20);
            } else {
                show_note("No mail yet!");          /* DS:3B73 */
            }
            break;
        case 9:                                     /* Quit */
            from_menu(ASK_MAIN);
            s_yesno_prompt = "Are you sure you want to quit?";
            s_ask = ASK_QUIT;
            s_modal = MODAL_YESNO;
            break;
        default:
            break;
        }
        break;
    case ASK_OPTIONS:                               /* f_0A97E */
        switch (r) {
        case 1:
            from_menu(ASK_OPTIONS);
            open_menu_id(ASK_SAVE);
            break;
        case 2:
            from_menu(ASK_OPTIONS);
            open_menu_id(ASK_RESTORE);
            break;
        case 3:
            from_menu(ASK_OPTIONS);
            open_menu_id(ASK_DIFFICULTY);
            break;
        case 4:                                     /* f_0ABFE */
            from_menu(ASK_OPTIONS);
            open_redefine();
            break;
        case 5:                                     /* f_0A924 */
            from_menu(ASK_OPTIONS);
            s_yesno_prompt = "Use a Joystick? (Y/N)";   /* DS:3B9F */
            s_ask = ASK_JOYSTICK;
            s_modal = MODAL_YESNO;
            break;
        case 6:
            from_menu(ASK_OPTIONS);
            open_menu_id(ASK_SOUND);
            break;
        case 7:                                     /* ours: Language */
            from_menu(ASK_OPTIONS);
            open_menu_id(ASK_LANGUAGE);
            break;
        default:                                    /* Back / Esc */
            break;
        }
        break;
    case ASK_LANGUAGE:
        if (r >= 0) {
            pw_lang_set(r == 1 ? PW_LANG_ROMANIAN : PW_LANG_ENGLISH);
            save_config();
            pw_world_reload_mail(&s_world);
        }
        break;
    case ASK_DIFFICULTY:
        if (r >= 0) {
            s_difficulty = r;                       /* DS:3288, used from the next level */
            s_items.difficulty = r;
        }
        break;
    case ASK_SAVE:
        if (r >= 0) {
            /* 0x588D: edit the name in place, then write SAVE(r+1) */
            s_edit_slot = r + 1;
            strcpy(s_edit, strcmp(s_save_names[r + 1], "Unused") == 0 ? "" : s_save_names[r + 1]);
            s_edit_max = 20;
            s_ask = ASK_SAVE_NAME;
            s_modal = MODAL_INPUT;
            while (Platform_GetChar() != 0) { }     /* drop keys typed while playing */
        }
        break;
    case ASK_RESTORE:
        if (r >= 0) {
            if (read_save(s_restore_slot[r])) {
                write_save(10, "");
                s_msp = 0;                          /* straight back into the game */
                s_played = PW_TRUE;
            }
        }
        break;
    case ASK_SAVE_NAME:
        if (r >= 0 && !write_save(s_edit_slot, s_edit)) {
            show_note("Problem writing save file");      /* DS:2FD0 */
        }
        break;
    case ASK_JOYSTICK:
        s_joystick = (pw_bool)(r == 1);
        save_config();
        if (s_joystick) show_note("Center Joystick and press 'J'");   /* DS:3BB5 */
        break;
    case ASK_TRY_AGAIN:                             /* PW3 0xC5E7 */
        if (r == 1) {
            s_try_again = PW_TRUE;
            restart_level();
        } else {
            game_over();
        }
        break;
    case ASK_HIGH_NAME:
        if (r >= 0) store_score(s_edit);
        if (s_quit_after) s_quit = PW_TRUE;
        break;
    default:
        break;
    }
    if (s_modal == MODAL_NONE && !s_quit) {
        next_modal();
    }
}

/* F1 / H (0xBC88): f_06B85 loads "PW1.H0" as lines and shows them in the
 * text window at y = 30, centred, scrolling */
static void open_help(void)
{
    show_lines(load_lines(s_world.episode == 1 ? "PW1.MIS/PW1.H0" : "PW.MIS/PW.H0",
                          NULL, 0, HELP_LINES), -1, 30);
}

static void open_quit_box(void)
{
    s_yesno_prompt = "Are you sure you want to quit?";
    s_ask = ASK_QUIT;
    s_modal = MODAL_YESNO;
}

static void open_sound_menu(void)
{
    open_menu_id(ASK_SOUND);
}

static void open_main_menu(void)
{
    s_msp = 0;
    open_menu_id(ASK_MAIN);
}

/* ------------------------------------------------------------ cinematics */
/* f_0388B: cinematic after level L, by L + 1. Jump tables at CS:12B1 (PW1),
 * CS:12BF (PW2), CS:12C2 (PW3) of segment 0x266. */
static const signed char k_level_cine[3][16] = {
    { -1, -1, 2, -1, 3, -1, 4, 5, -1, 6, -1, 7, 8, -1, -1, -1 },
    { -1, -1, -1, 2, -1, 3, -1, -1, 4, -1, -1, 5, -1, 6, -1, 7 },
    { -1, -1, -1, 2, -1, -1, 3, -1, 4, -1, -1, -1, -1, -1, -1, 9 }
};
/* DS:0792: "Story" plays C1 up to (not including) this, by best level */
static const signed char k_story[13] = { 2, 2, 2, 3, 3, 4, 5, 5, 6, 6, 7, 8, 8 };

enum { AFTER_MENU, AFTER_LEVEL, AFTER_STORY, AFTER_ATTRACT, AFTER_GAME_END, AFTER_TRY_AGAIN };
static signed char s_cq[12];
static signed char s_cqe[12];        /* episode of each queued cinematic */
static int  s_cq_len;
static int  s_cq_pos;
static int  s_cq_episode;
#define CQ_WIPE (-2)                        /* queue item: the level-end wipe */
static int  s_cq_after;

static void cines_done(void)
{
    s_in_cine = PW_FALSE;
    s_music_level = -1;
    switch (s_cq_after) {
    case AFTER_MENU:                    /* startup: the main menu over level 1 */
        start_level(s_level);
        open_main_menu();
        break;
    case AFTER_LEVEL:
        start_level(s_next_level);
        break;
    case AFTER_ATTRACT:
        start_level_music();
        attract_next();
        break;
    case AFTER_TRY_AGAIN:
        start_level_music();
        s_yesno_prompt = "Want to try again?";       /* PW3 DS:3C7B */
        s_ask = ASK_TRY_AGAIN;
        s_modal = MODAL_YESNO;
        break;
    case AFTER_GAME_END:
        game_over();
        break;
    default:                            /* back to the menu it came from */
        start_level_music();
        next_modal();
        break;
    }
}

/* all three episodes done (or a PW3 ending): high scores (0x217A(1)), then a
 * new game from the main menu ("Play new game") */
static void game_over(void)
{
    {
        pw_s32 final = s_items.score;
        s_played = PW_FALSE;
        pw_festive_new_game(Platform_Seed() + (pw_u32)s_total_ticks);
        pw_items_new_game(&s_items);        /* clears door/warp state: before start_level */
        s_items.difficulty = s_difficulty;
        s_best_level = 0;
        start_level(0);                     /* (also closes any modal) */
        s_msp = 0;
        from_menu(ASK_MAIN);
        s_items.score = final;
        high_scores(PW_TRUE);               /* takes the score */
        s_items.score = 0;
    }
}

static void next_cine(void)
{
    while (s_cq_pos < s_cq_len) {
        s_cq_pos++;
        if (s_cq_pos == 1 && s_world.ok &&
            (s_cq_after == AFTER_LEVEL || s_cq_after == AFTER_GAME_END ||
             s_cq_after == AFTER_TRY_AGAIN)) {
            pw_cine_seed(s_fb, s_world.palette);    /* the game screen stays up */
        }
        if (s_cq[s_cq_pos - 1] == CQ_WIPE) {
            pw_cine_start_wipe();
            s_in_cine = PW_TRUE;
            return;
        }
        if (pw_cine_start(s_cqe[s_cq_pos - 1], s_cq[s_cq_pos - 1])) {
            s_in_cine = PW_TRUE;
            return;
        }
    }
    cines_done();
}

/* queue: intro (C0, C1), story (C1..), or the one after a level */
static void start_cines(int what)
{
    int i;
    int n;

    s_cq_len = 0;
    s_cq_pos = 0;
    s_cq_episode = s_world.episode > 0 ? s_world.episode : 1;
    pw_music_stop();
    for (i = 0; i < 12; i++) s_cqe[i] = (signed char)s_cq_episode;
    if (what == 0) {
        s_cq[s_cq_len++] = 0;
        s_cq[s_cq_len++] = 1;
        s_cq_after = AFTER_MENU;
    } else if (what == 1) {
        /* the table is the same in all three EXEs and is indexed by the
         * best level reached in this episode */
        n = s_best_level - (s_level - s_world.number);
        n = k_story[n < 0 ? 0 : (n > 12 ? 12 : n)];
        for (i = 1; i < n; i++) s_cq[s_cq_len++] = (signed char)i;
        s_cq_after = AFTER_STORY;
    } else {
        s_cq[s_cq_len++] = CQ_WIPE;                 /* f_03640, every level end */
        n = s_world.number + 1;
        if (n >= 0 && n < 16 && s_cq_episode >= 1 && s_cq_episode <= 3 &&
            k_level_cine[s_cq_episode - 1][n] >= 0) {
            s_cq[s_cq_len++] = k_level_cine[s_cq_episode - 1][n];
        }
        /* continuous game: entering the next episode plays its story intro (C1) */
        {
            const char *nm = strchr(pw_world_level_name(s_next_level), '/');
            int ep = (nm != NULL && nm[1] == 'P' && nm[3] >= '1' && nm[3] <= '3') ? nm[3] - '0' : s_cq_episode;
            if (ep != s_cq_episode && s_next_level != 0) {
                s_cqe[s_cq_len] = (signed char)ep;
                s_cq[s_cq_len++] = 1;
            }
        }
        s_cq_after = s_next_level == 0 ? AFTER_GAME_END : AFTER_LEVEL;
    }
    next_cine();
}

/* one cinematic of the current episode, then `after` */
static void start_one_cine(int n, int after)
{
    s_cq_len = 0;
    s_cq_pos = 0;
    s_cq_episode = s_world.episode > 0 ? s_world.episode : 1;
    pw_music_stop();
    s_cqe[0] = (signed char)s_cq_episode;
    s_cq[s_cq_len++] = (signed char)n;
    s_cq_after = after;
    next_cine();
}

/* ---- PW3 level 13 (episode 3, number 12), the Doomsday Machine ---------- */

static pw_bool is_final_level(void)
{
    return (pw_bool)(s_world.ok && s_world.episode == 3 && s_world.number == 12 && !s_demo);
}

/* PW3 0xB2B9: one of the two red buttons was pressed: C6 or C5, then the
 * original quits (0x52B:0x78A: high-score check, "thanks"); here the
 * continuous game ends the same way the last level does. */
static void play_ending(int cine)
{
    s_plat.ending = 0;
    start_one_cine(cine, AFTER_GAME_END);
}

/* PW3 0xC5B6: dying here plays C7 and asks "Want to try again?" */
static void play_try_again(void)
{
    start_one_cine(7, AFTER_TRY_AGAIN);
}

/* PW3 0xD9C8: the machine's sphere broke. The player drops straight to row
 * 28 (frame 12), one frame is drawn with frame 10 and three with frame 1,
 * then C8 plays and the game goes to level 14 (number 13) without the
 * usual level end. */
static void boss_fall_step(void)
{
    if (s_boss_fall == 1) {
        s_player.frame = 0xC;
        while (s_player.cell_y < 0x1C) {
            s_player.scr_y += 8;
            s_player.cell_y++;
        }
        s_player.frame = 0xA;
    } else if (s_boss_fall <= 4) {
        s_player.frame = 1;
    } else {
        s_boss_fall = 0;
        s_next_level = s_level + 1;
        start_one_cine(8, AFTER_LEVEL);
        return;
    }
    s_boss_fall++;
}

#define ENTER_SKIP_TICKS 60                 /* 0.5 s of the 120 Hz timer */
static int s_enter_hold;
static int s_debug_sheet;            /* test: 1 object tiles + player frames, 2 the BACK sheet */

static void cine_tick(pw_u32 buttons)
{
    pw_u32 pressed = buttons & ~s_prev_buttons;
    int r;

    s_prev_buttons = buttons;
    if (s_modal != MODAL_NONE) {                    /* the quit box over a cinematic */
        modal_tick(pressed);
        return;
    }
    if (s_attract >= 0 && pressed != 0) s_attract_key = PW_TRUE;    /* DS:3E5C */
    /* not in the original: holding Enter for half a second skips the
     * cinematic, and keeps skipping the next ones while it stays down
     * (a short press still just answers the script's "wait for a key") */
    if (buttons & PW_BTN_ENTER) {
        if (s_enter_hold < ENTER_SKIP_TICKS) s_enter_hold++;
    } else {
        s_enter_hold = 0;
    }
    if (s_enter_hold >= ENTER_SKIP_TICKS) pressed |= PW_BTN_ESCAPE;
    r = pw_cine_tick(buttons, pressed, (pw_bool)(pressed != 0));
    if (r == PW_CINE_QUIT) {
        open_quit_box();
        next_cine();
    } else if (r != PW_CINE_RUNNING) {
        next_cine();
    }
}

/* one 120 Hz tick while a modal is up */
static void modal_tick(pw_u32 pressed)
{
    switch (s_modal) {
    case MODAL_MSGBOX:
        if (s_modal_phase < PW_MSGBOX_STEPS - 1) {            /* grows, delay(1) a step */
            s_modal_phase++;
            pw_ui_msgbox_step(s_modal_phase, &s_box_x, &s_box_y, &s_box_w, &s_box_h);
        } else if (s_modal_phase == PW_MSGBOX_STEPS - 1) {    /* delay(150) */
            if (++s_modal_timer >= 150) {
                s_modal_phase++;
            }
        } else if (s_demo) {                                  /* demo: delay(200) */
            if (++s_modal_timer >= 150 + 200) next_modal();
        } else if (pressed != 0) {                            /* wait for a key */
            next_modal();
        }
        break;
    case MODAL_BUBBLE:                                        /* until Enter is down */
        if (s_demo) {                                         /* demo: delay(100) */
            if (++s_modal_timer >= 100) next_modal();
        } else if (s_buttons & PW_BTN_ENTER) {
            next_modal();
        }
        break;
    case MODAL_TEXTWIN:
        if (pressed & PW_BTN_ENTER) {
            s_modal_phase = 1;
        } else if (s_modal_phase == 1) {
            if ((s_buttons & PW_BTN_ENTER) == 0) next_modal(); /* 0x7401: until released */
        } else if (pressed & PW_BTN_DOWN) {
            if (s_textwin.top < s_textwin.n - PW_TEXTWIN_VISIBLE) s_textwin.top++;
        } else if (pressed & PW_BTN_UP) {
            if (s_textwin.top > 0) s_textwin.top--;
        } else if (pressed & PW_BTN_LOOK_DOWN) {
            s_textwin.top += PW_TEXTWIN_VISIBLE;
            if (s_textwin.top > s_textwin.n - PW_TEXTWIN_VISIBLE) {
                s_textwin.top = s_textwin.n - PW_TEXTWIN_VISIBLE;
            }
            if (s_textwin.top < 0) s_textwin.top = 0;
        } else if (pressed & PW_BTN_LOOK_UP) {
            s_textwin.top -= PW_TEXTWIN_VISIBLE;
            if (s_textwin.top < 0) s_textwin.top = 0;
        }
        break;
    case MODAL_MENU:                                          /* 0x8230 */
        if (pressed & PW_BTN_UP) {
            if (--s_menu.sel < 0) s_menu.sel = 0;
        } else if (pressed & PW_BTN_DOWN) {
            if (++s_menu.sel >= s_menu.n) s_menu.sel = s_menu.n - 1;
        } else if (pressed & PW_BTN_ESCAPE) {
            menu_done(-1);
        } else if (pressed & PW_BTN_ENTER) {
            menu_done(s_menu.sel);
        }
        break;
    case MODAL_INPUT: {
        int c;
        size_t n;
        while ((c = Platform_GetChar()) != 0) {
            n = strlen(s_edit);
            if (c == 13) {
                menu_done(0);
                break;
            } else if (c == 27) {
                menu_done(-1);
                break;
            } else if (c == 8) {
                if (n > 0) s_edit[n - 1] = '\0';
            } else if ((int)n < s_edit_max) {
                s_edit[n] = (char)c;
                s_edit[n + 1] = '\0';
            }
        }
        break;
    }
    case MODAL_REDEFINE:
        redefine_tick(pressed);
        break;
    case MODAL_CHEAT:
        cheat_arc_tick();
        break;
    case MODAL_SCORES:                                        /* 0x4CDB: any key */
    case MODAL_NOTE:
        if (pressed != 0) {
            s_modal = MODAL_NONE;
            next_modal();
        }
        break;
    case MODAL_YESNO:                                         /* 0x7A07 */
        if (pressed & PW_BTN_YES) {
            menu_done(1);
        } else if (pressed & (PW_BTN_NO | PW_BTN_ENTER)) {
            menu_done(0);
        }
        break;
    default:
        break;
    }
}

static void draw_modal(void)
{
    const char *l1;
    const char *l2;
    const char *l3;

    switch (s_modal) {
    case MODAL_MENU:
        pw_ui_draw_menu(s_fb, &s_world.font, &s_menu);
        break;
    case MODAL_YESNO:
        pw_ui_draw_yesno(s_fb, &s_world.font, s_yesno_prompt);
        break;
    case MODAL_INPUT:
        if (s_ask == ASK_SAVE_NAME) {
            static char row[24];
            strcpy(row, s_edit);
            strcat(row, "_");
            s_menu.items[s_menu.sel] = row;
            pw_ui_draw_menu(s_fb, &s_world.font, &s_menu);
        } else {
            pw_ui_draw_input(s_fb, &s_world.font, "What is your name?", s_edit);   /* DS:0D7C */
        }
        break;
    case MODAL_REDEFINE: {
        const char *names[5];
        int i;
        for (i = 0; i < 5; i++) names[i] = i < s_redef_step ? pw_key_name(s_redef_keys[i]) : "";
        pw_ui_draw_redefine(s_fb, &s_world.font, names, s_redef_step);
        break;
    }
    case MODAL_CHEAT:
        if (s_cheat_note[0] != '\0') {
            const char *one[1];
            pw_textwin tw;
            one[0] = s_cheat_note;
            pw_ui_textwin_layout(&tw, &s_world.font, one, 1, -1, -1);
            pw_ui_draw_textwin(s_fb, &s_world.font, &tw, one);
        }
        break;
    case MODAL_SCORES:
        pw_ui_draw_scores(s_fb, &s_world.font, s_hs_score, (const char (*)[11])s_hs_name);
        break;
    case MODAL_NOTE: {
        const char *one[1];
        pw_textwin tw;
        one[0] = s_note;
        pw_ui_textwin_layout(&tw, &s_world.font, one, 1, -1, -1);
        pw_ui_draw_textwin(s_fb, &s_world.font, &tw, one);
        break;
    }
    case MODAL_MSGBOX:
        pw_ui_draw_msgbox(s_fb, &s_world.font, s_box_x, s_box_y, s_box_w, s_box_h,
                          s_box_lines, s_modal_phase >= PW_MSGBOX_STEPS - 1 ? s_box_n : 0);
        break;
    case MODAL_TEXTWIN:
        pw_ui_draw_textwin(s_fb, &s_world.font, &s_textwin, s_textwin_src);
        break;
    case MODAL_BUBBLE:
        l1 = NULL; l2 = NULL; l3 = NULL;
        switch (s_modal_msg) {
        case PW_MSG_NO_AMMO:      l1 = "     RATS"; l2 = "     NO SALAD"; break;
        case PW_MSG_OOPS_MACHINE: l1 = "    OOPS"; l2 = "  I HIT A MAIL"; l3 = "  MACHINE"; break;
        case PW_MSG_OOPS_MAIL:    l1 = "    OOPS"; l2 = " I DESTROYED MY"; l3 = "    MAIL"; break;
        case PW_MSG_OUCH:         l2 = "        OUCH"; break;
        case PW_MSG_YIKES:        l2 = "        YIKES"; break;
        default: break;
        }
        pw_ui_draw_bubble(s_fb, s_world.hud, s_player.scr_x, s_player.scr_y, l1, l2, l3);
        break;
    default:
        break;
    }
}

/* f_037FA: the next recorded frame; PW_FALSE ends the demo (a key, the end
 * marker or the end of the file) */
static void end_demo(void);

static pw_bool demo_input(pw_u32 pressed, pw_player_input *in)
{
    pw_u8 b;

    if (pressed != 0 || s_demo_pos >= s_demo_len || (s_demo_buf[s_demo_pos] & 0x20)) {
        if (pressed != 0) s_attract_key = PW_TRUE;
        end_demo();
        return PW_FALSE;
    }
    b = s_demo_buf[s_demo_pos++];               /* DS:929C counts the frames */
    memset(in, 0, sizeof(*in));
    in->jump = (b & 0x01) != 0;
    in->down = (b & 0x02) != 0;
    in->right = (b & 0x04) != 0;
    in->left = (b & 0x08) != 0;
    s_fire_flag = (b & 0x10) != 0;
    s_enter_flag = (b & 0x40) != 0;
    in->enter = s_enter_flag;
    return PW_TRUE;
}

/* index of the first level of an episode in the continuous level list */
static int episode_first(int ep)
{
    int i;
    const char *nm;

    for (i = 0; i < pw_world_level_count(); i++) {
        nm = strchr(pw_world_level_name(i), '/');
        if (nm != NULL && nm[1] == 'P' && nm[3] - '0' == ep) return i;
    }
    return -1;
}

/* f_04CE4(n): play PW1.R<n> (PW2.R<n>, PW3.R<n>) on level n of that episode
 * with 20 carrots, 10 vegetables, hard */
static pw_bool start_demo(int ep, int n)
{
    char a[24];
    int idx;
    int first = episode_first(ep);

    if (first < 0) return PW_FALSE;
    a[0] = '\0';
    if (ep == 1) {
        pw_strcat(a, "PW1.MIS/PW1.R", sizeof(a));
    } else {
        pw_strcat(a, "PW.MIS/PW", sizeof(a));
        pw_strcat_int(a, ep, sizeof(a));
        pw_strcat(a, ".R", sizeof(a));
    }
    pw_strcat_int(a, n, sizeof(a));
    idx = Platform_AssetFind(a);
    if (idx < 0 || Platform_AssetSize(idx) > sizeof(s_demo_buf)) return PW_FALSE;
    s_demo_len = Platform_LoadAsset(idx, s_demo_buf, sizeof(s_demo_buf));
    s_demo_pos = 0;
    s_demo_save.score = s_items.score;
    s_demo_save.health = s_items.health;
    s_demo_save.ammo = s_items.ammo;
    s_demo_save.level = s_level;
    s_demo_save.mail = s_mail_index;
    s_demo_save.difficulty = s_items.difficulty;
    s_demo = PW_TRUE;
    s_items.health = 20;
    s_items.difficulty = 2;
    start_level(first + n);
    s_items.ammo = 10;
    s_saved_health = 20;
    s_saved_ammo = 10;
    return PW_TRUE;
}

static void end_demo(void)
{
    s_demo = PW_FALSE;
    s_items.difficulty = s_demo_save.difficulty;
    s_items.score = s_demo_save.score;
    s_items.health = s_demo_save.health;
    s_items.ammo = s_demo_save.ammo;
    start_level(s_demo_save.level);
    s_mail_index = s_demo_save.mail;
    s_saved_score = s_items.score;
    s_saved_health = s_items.health;
    s_saved_ammo = s_items.ammo;
    attract_next();
}

/* f_04E03, the "Demo" menu item: demo R0, cinematic C0, demo R10, C1, again,
 * until a key is pressed */
static void attract_next(void)
{
    if (s_attract < 0) return;
    if (s_attract_key) {
        s_attract = -1;
        s_attract_key = PW_FALSE;
        next_modal();                       /* back to the main menu */
        return;
    }
    switch (s_attract++ & 3) {
    case 0:
        if (!start_demo(s_attract_ep, 0)) attract_next();
        break;
    case 1:
        s_cq_len = 0;
        s_cq_pos = 0;
        s_cq[s_cq_len++] = 0;
        s_cq_episode = s_attract_ep;
        s_cqe[0] = (signed char)s_attract_ep;
        s_cq_after = AFTER_ATTRACT;
        pw_music_stop();
        next_cine();
        break;
    case 2:
        if (!start_demo(s_attract_ep, 10)) attract_next();
        break;
    default:
        s_cq_len = 0;
        s_cq_pos = 0;
        s_cq[s_cq_len++] = 1;
        s_cq_episode = s_attract_ep;
        s_cqe[0] = (signed char)s_attract_ep;
        s_cq_after = AFTER_ATTRACT;
        pw_music_stop();
        next_cine();
        break;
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

    if (s_demo) {
        if (!demo_input(pressed, &in)) return;
    } else {
        if (!s_world.ok) {
            if (pressed & PW_BTN_ESCAPE) s_quit = PW_TRUE;
            return;
        }
        /* main loop keys (0xBCA2..0xBD29) */
        if ((pressed & PW_BTN_FASTER) && s_speed > 0) {
            s_speed--;
        }
        if (pressed & PW_BTN_SLOWER) {
            s_speed++;
        }
        if (pressed & PW_BTN_HELP) {
            open_help();
            return;
        }
        if (pressed & PW_BTN_SOUND) {
            open_sound_menu();
            return;
        }
        if (pressed & PW_BTN_ESCAPE) {                 /* DS:3E4E: main menu */
            open_main_menu();
            return;
        }
        if (pressed & PW_BTN_QUIT) {                   /* DS:3E4C: quit box */
            open_quit_box();
            return;
        }
        /* 0xBCED: E, L and M held together (once until they are let go) */
        if (Platform_KeyHeld(PW_SC_E) && Platform_KeyHeld(PW_SC_L) && Platform_KeyHeld(PW_SC_M)) {
            if (!s_elm_held) cheat_elm();
            s_elm_held = PW_TRUE;
        } else {
            s_elm_held = PW_FALSE;
        }
        /* 0xBD29: A held, then R, then C within the next timer ticks */
        if (Platform_KeyHeld(PW_SC_A) && Platform_KeyHeld(PW_SC_R) && Platform_KeyHeld(PW_SC_C)) {
            while (Platform_GetChar() != 0) {}
            s_cheat_len = 0;
            s_cheat_buf[0] = '\0';
            s_cheat_note[0] = '\0';
            s_modal = MODAL_CHEAT;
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
    }

    /* image 0xBE00: move platforms (every 2nd frame), then the player */
    pw_platforms_move(&s_plat, &s_world.lv, &s_player);
    pw_player_update(&s_player, &s_world.lv, &in, &ev);
    for (i = 0; i < ev.num_sfx; i++) {
        play_sfx(ev.sfx[i]);
    }

    if (ev.fell_off) {
        /* image 0xC4FA: "YIKES", then the same as dying (DS:06E0) */
        pw_items_post(&s_items, PW_MSG_YIKES);
        s_restart = PW_TRUE;
        return;
    }
    if (ev.at_exit) {
        /* image 0xC4A1: the exit needs every SaladShooter of the level */
        if (s_items.shooters >= s_items.shooters_needed) {
            finish_level();
            return;
        }
        pw_items_post(&s_items, PW_MSG_NEED_SHOOTERS);
    }

    /* image 0xC4CD: touch_cells() */
    pw_items_touch(&s_items, &s_world.lv, &s_player, &s_enter_flag, &s_plat, s_anim_ctr);
    for (i = 0; i < s_items.num_sfx; i++) {
        play_sfx(s_items.sfx[i]);
    }
    if (s_plat.ending != 0) {
        /* PW3 0xB2B9: button of platform 0 -> C6, platform 1 -> C5, then the
         * game is over (the original quits through f_05A36) */
        play_ending(s_plat.ending == 1 ? 6 : 5);
        return;
    }
    /* image 0xC4D2: monsters, thrown vegetables, drips, breakable spheres */
    n0 = s_items.num_sfx;
    pw_monsters_update(&s_mon, &s_world.lv, &s_player, &s_items, &s_fire_flag, s_anim_ctr);
    for (i = n0; i < s_items.num_sfx; i++) {
        play_sfx(s_items.sfx[i]);
    }
    if (s_mon.broke_sphere) {
        s_mon.broke_sphere = PW_FALSE;
        if (is_final_level()) {
            /* PW3 0xD9C8: the machine is gone: the player drops to row 28,
             * then cinematic C8 and level 14 */
            s_boss_fall = 1;
            return;
        }
    }
    if (s_items.dead) {
        s_restart = PW_TRUE;
        return;
    }

    pw_player_camera(&s_player, &s_world.lv);
    pw_world_animate(&s_world, &s_anim_ctr);
    end_of_frame();
}

/* image 0x1EEE: the warp flash, colours 1..39 */
static const pw_u8 *flash_palette(void)
{
    static pw_u8 pal[PW_PALETTE_BYTES];
    int step;

    memcpy(pal, s_world.palette, sizeof(pal));
    step = s_items.warp_ticks / PW_WARP_FLASH_TICKS;
    if (step % 2 == 0) {
        /* buffer filled with 0x3F from its 2nd byte, sent from its 1st */
        memset(pal + 4, 0x3F, 39 * 3 - 1);
        pal[3] = s_world.palette[0];
    } else {
        /* the copy lands one colour too high */
        memcpy(pal + 3, s_world.palette, 39 * 3);
    }
    return pal;
}

static void warp_tick(void)
{
    if (++s_items.warp_ticks < PW_WARP_FLASH_STEPS * PW_WARP_FLASH_TICKS) {
        return;
    }
    /* 0x1F4A: the restore sets colours 0..38 only, so colour 39 keeps the
     * value of colour 38 from the last (odd) step until the palette is reloaded */
    memcpy(s_world.palette + 39 * 3, s_world.palette + 38 * 3, 3);
    pw_items_finish_warp(&s_items, &s_world.lv, &s_player);
}

static void restart_level(void)
{
    /* level start (0x36CE): dying restores what you had when the level began
     * and restarts the level. No death animation in the original. */
    s_restart = PW_FALSE;
    if (is_final_level() && !s_try_again) {
        /* PW3 0xC5B6: cinematic C7, then "Want to try again?" */
        play_try_again();
        return;
    }
    s_try_again = PW_FALSE;
    s_items.score = s_saved_score;
    s_items.health = s_saved_health;
    s_items.ammo = s_saved_ammo;
    start_level(s_level);
}

void pw_play_tick(pw_u32 buttons)
{
    pw_u32 pressed;

    s_total_ticks++;
    buttons |= extra_buttons();
    s_buttons = buttons;
    pw_music_tick();
    if (s_in_cine) {
        cine_tick(buttons);
        return;
    }
    if (s_modal == MODAL_NONE && s_items.num_msgs > 0) {
        next_modal();
    }
    if (s_modal != MODAL_NONE) {
        pressed = buttons & ~s_prev_buttons;
        s_prev_buttons = buttons;
        modal_tick(pressed);
        return;
    }
    if (s_items.warp_pending >= 0) {
        warp_tick();
        return;
    }
    if (s_items.door_step >= 0) {
        /* 0xE0AF: delay(20) + redraw between the door's steps; nothing else runs */
        if (++s_door_ticks >= PW_DOOR_STEP_TICKS) {
            s_door_ticks = 0;
            pw_items_door_step(&s_items, &s_world.lv);
        }
        return;
    }
    if (s_restart) {
        restart_level();
        return;
    }
    if (s_boss_fall > 0) {
        if (++s_ticks >= s_speed) {
            s_ticks = 0;
            boss_fall_step();
        }
        return;
    }
    s_ticks++;
    if (s_ticks >= s_speed) {
        s_ticks = 0;
        game_frame();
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

/* HUD keys. With the first key of a level the original pastes an 88 x 24 box
 * (captured from STATIC.SPR at x 40, rows 96..119, init 0x4133) over the
 * "Pickle Wars (c)1993" title at x 156, rows 158..181 (0xDE95; the graphics
 * library counts rows from the bottom), then draws each colour's icon at
 * x = 0xA0 + 20*colour, y = 0xA2 (0xDEBA). A colour used up is cleared to
 * black (0xDF83). The box stays until the level starts again. */
#define KEYBOX_SRC_X 40
#define KEYBOX_SRC_Y 96
#define KEYBOX_X     156
#define KEYBOX_Y     158
#define KEYBOX_W     88
#define KEYBOX_H     24

static void draw_hud(void)
{
    pw_rect all;
    int c;
    int r;
    all.x = 0; all.y = 0; all.w = PW_SCREEN_W; all.h = PW_SCREEN_H;
    if (!s_items.key_panel || s_world.hud == NULL) return;
    for (r = 0; r < KEYBOX_H; r++) {
        memcpy(s_fb + (KEYBOX_Y + r) * PW_SCREEN_W + KEYBOX_X,
               s_world.hud + (KEYBOX_SRC_Y + r) * PW_SCREEN_W + KEYBOX_SRC_X, KEYBOX_W);
    }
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

    if (s_in_cine) {
        memcpy(s_fb, pw_cine_frame(), PW_SCREEN_W * PW_SCREEN_H);
        draw_modal();
        Platform_Present(s_fb, pw_cine_palette());
        return;
    }

    if (s_need_caption) {
        caption[0] = '\0';
        pw_strcat(caption, "Pickle Wars - ", sizeof(caption));
        pw_strcat(caption, pw_world_level_name(s_level), sizeof(caption));
        if (!s_world.ok) {
            pw_strcat(caption, " (failed to load)", sizeof(caption));
        }
        pw_strcat(caption, pw_festive_text("   carrots "), sizeof(caption));
        pw_strcat_int(caption, s_items.health, sizeof(caption));
        pw_strcat(caption, "  score ", sizeof(caption));
        pw_strcat_int(caption, (int)s_items.score, sizeof(caption));
        pw_strcat(caption, pw_festive_text("  SaladShooters "), sizeof(caption));
        pw_strcat_int(caption, s_items.shooters, sizeof(caption));
        pw_strcat(caption, "/", sizeof(caption));
        pw_strcat_int(caption, s_items.shooters_needed, sizeof(caption));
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
            pw_draw_ctile(s_fb, &view, &s_world.player.tile[spr],
                          s_player.scr_x + pw_festive_frame_dx(spr), s_player.scr_y - 44);
            pw_festive_draw_hat(s_fb, &view, spr, s_player.scr_x, s_player.scr_y - 44);
        }
        pw_world_draw_front(&s_world, s_fb, s_player.cam_x, s_player.cam_y);
        draw_popup(&view);
        draw_hud();
        pw_ui_draw_hud(s_fb, &s_world.font, &s_items, s_world.number);
        draw_modal();
        if (s_items.hud_dirty) {
            s_items.hud_dirty = PW_FALSE;
            s_need_caption = PW_TRUE;
        }
    }
    if (s_items.warp_pending >= 0) {
        Platform_Present(s_fb, flash_palette());
    } else {
    if (s_debug_sheet == 2 && s_world.back != NULL) {
        memcpy(s_fb, s_world.back, PW_SCREEN_W * PW_SCREEN_H);
    } else if (s_debug_sheet) {
        pw_rect all;
        int i;
        all.x = 0; all.y = 0; all.w = PW_SCREEN_W; all.h = PW_SCREEN_H;
        memset(s_fb, 0, PW_SCREEN_W * PW_SCREEN_H);
        for (i = 0; i < s_world.objects.count; i++) {
            pw_draw_ctile(s_fb, &all, &s_world.objects.tile[i], (i % 20) * 16, (i / 20) * 17);
        }
        for (i = 0; i < s_world.player.count; i++) {
            pw_draw_ctile(s_fb, &all, &s_world.player.tile[i], (i % 13) * 24 + pw_festive_frame_dx(i), 100 + (i / 13) * 50);
            pw_festive_draw_hat(s_fb, &all, i, (i % 13) * 24, 100 + (i / 13) * 50);
        }
    }
        Platform_Present(s_fb, s_world.palette);
    }
}

pw_bool pw_play_wants_quit(void)
{
    return s_quit;
}

void pw_play_debug_post(int msg)
{
    if (msg <= -500 && msg > -600) {        /* cinematic: -500 - (episode * 20 + n) */
        s_cq_len = 0;
        s_cq_pos = 0;
        s_cq_episode = (-msg - 500) / 20;
        s_cqe[0] = (signed char)s_cq_episode;
        s_cq[s_cq_len++] = (signed char)((-msg - 500) % 20);
        s_cq_after = AFTER_MENU;
        next_cine();
        return;
    }
    if (msg <= -300 && msg > -400) {        /* demo: -300 - (episode * 20 + n) */
        start_demo((-msg - 300) / 20, (-msg - 300) % 20);
        return;
    }
    if (msg <= -200) {                      /* go to level -msg - 200 */
        start_level(-msg - 200);
        return;
    }
    if (msg == -98) {                       /* finish the level */
        finish_level();
        return;
    }
    if (msg == -97 || msg == -96) {         /* PW3 finale: red button 0 / 1 */
        if (is_final_level()) play_ending(msg == -97 ? 6 : 5);
        return;
    }
    if (msg == -95) {                       /* PW3 finale: the machine breaks */
        if (is_final_level()) s_boss_fall = 1;
        return;
    }
    if (msg == -92) {                       /* test: tile sheet over the screen */
        s_debug_sheet = (s_debug_sheet + 1) % 3;
        return;
    }
    if (msg == -93) {                       /* test: one key of each colour */
        int c;
        for (c = 0; c < 4; c++) s_items.keys[c]++;
        s_items.key_panel = PW_TRUE;
        return;
    }
    if (msg == -94) {                       /* die */
        s_restart = PW_TRUE;
        return;
    }
    if (msg == -99) {                       /* warp 0 */
        s_items.warp_pending = 0;
        s_items.warp_ticks = 0;
        return;
    }
    if (msg == PW_MSG_TALK) {
        s_items.talk_x = (pw_s16)(s_player.cell_x + 4);
        s_items.talk_y = s_player.cell_y;
    }
    pw_items_post(&s_items, msg);
}

/* one line of state for traces (headless --trace) */
void pw_play_debug_state(char *buf, int max)
{
    buf[0] = '\0';
    pw_strcat_int(buf, s_level, max);           pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_demo ? (int)s_demo_pos : -1, max); pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.cell_x, max);   pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.cell_y, max);   pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.scr_x, max);    pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.scr_y, max);    pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.cam_x, max);    pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.cam_y, max);    pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_player.frame, max);    pw_strcat(buf, " ", max);
    pw_strcat_int(buf, (int)s_items.score, max); pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_items.health, max);    pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_items.ammo, max);      pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_items.shooters, max);  pw_strcat(buf, " ", max);
    pw_strcat_int(buf, s_mon.count, max);
}
