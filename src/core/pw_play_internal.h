// pw_play_internal.h - shared by the pw_play*.c files (the game loop, split
// by topic): the game state and the functions the files call in each other.
// Nothing outside pw_play*.c includes this.
#ifndef PW_PLAY_INTERNAL_H
#define PW_PLAY_INTERNAL_H

#include <string.h>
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

// modal message box / bubble / text window
enum { MODAL_NONE, MODAL_MSGBOX, MODAL_BUBBLE, MODAL_TEXTWIN, MODAL_MENU, MODAL_YESNO,
       MODAL_INPUT, MODAL_SCORES, MODAL_NOTE, MODAL_REDEFINE, MODAL_CHEAT };
// what a menu / yes-no box / input is for
enum { ASK_QUIT, ASK_SOUND, ASK_MAIN, ASK_OPTIONS, ASK_DIFFICULTY, ASK_SAVE, ASK_RESTORE,
       ASK_SAVE_NAME, ASK_HIGH_NAME, ASK_TRY_AGAIN, ASK_JOYSTICK, ASK_LANGUAGE,
       ASK_CONTINUE,     // ours: continue the autosave or start a new game (no keyboard)
       ASK_MUSIC_VOLUME, ASK_SFX_VOLUME, ASK_FESTIVE, ASK_SCREEN };   // ours
#define GAME_VOLUME_MAX 4                 // volumes: 0 = off .. 4 = 100%
enum { AFTER_MENU, AFTER_LEVEL, AFTER_STORY, AFTER_ATTRACT, AFTER_GAME_END, AFTER_TRY_AGAIN };
#define CQ_WIPE (-2)                        // queue item: the level-end wipe

#define DEFAULT_SPEED 8
#define HELP_LINES 301                    // 0x4B4 bytes of far pointers
#define HELP_LINE_LEN 48

// All the state of the game loop.
typedef struct {
    // 8-byte aligned: the N64 draws it with the RDP, which needs that
#if defined(__GNUC__)
    __attribute__((aligned(8)))
#endif
    uint8_t fb[PW_SCREEN_W * PW_SCREEN_H];
    pw_world world;
    pw_player player;
    pw_items items;
    pw_platforms plat;
    pw_monsters mon;
    bool fire_flag;  // with typematic repeat
    int fire_held;
    int32_t saved_score;  // restored when you die
    int16_t saved_health;
    int16_t saved_ammo;
    int enter_held;  // frames Enter has been held
    bool try_again;  // restart the final level without asking
    bool quit_after;  // quit once the high score name is in
    int best_level;
    int difficulty;
    int next_level;
    bool intro;
    int boss_fall;  // steps of the fall after the machine broke
    const char *yesno_prompt;
    bool demo;
    bool in_cine;
    uint8_t demo_buf[8192];
    uint32_t demo_len;
    uint32_t demo_pos;
    struct { int32_t score; int health, ammo, level, mail, difficulty; } demo_save;
    int attract;  // step of the attract loop, -1 = off
    bool attract_key;
    int attract_ep;  // the attract loop shows the current episode
    int mstack[4];  // menus to come back to
    int msp;
    int ask;
    pw_menu menu;
    const char *textwin_lines[8];
    char help[HELP_LINES][HELP_LINE_LEN];
    const char *help_lines[HELP_LINES];
    int help_n;
    const char *const *textwin_src;
    int sound_mode;  // 0 off, 1 sound, 2 sound + music
    int music_volume, sfx_volume;   // ours: 0..GAME_VOLUME_MAX
    bool stretch;               // ours: fill the N64's screen (Platform_StretchScreen)
    bool custom_keys;
    uint8_t keys[5];  // right, left, up, down, zap
    bool joystick;
    int redef_step;  // keyboard redefine: 0..4 keys, 5 = "Save this?"
    uint8_t redef_keys[5];
    char cheat_buf[10];  // A-R-C cheat: typed digits
    int cheat_len;
    char cheat_note[16];  // "Level n"
    int cheat_pick;       // A-R-C with no keyboard: the level chosen, 1..
    bool cheat_ready;     // ... and the cheat's buttons have been let go
    bool elm_held;
    uint32_t swallow;           // controller: buttons used in a window, ignored until let go
    int modal;
    int modal_msg;
    int modal_phase;  // msgbox: 0..5 growing, 6 hold, 7 wait key, 8 settle
    int modal_timer;
    int box_x;
    int box_y;
    int box_w;
    int box_h;
    pw_textwin textwin;
    const char *box_lines[PW_MSGBOX_LINES];
    int box_n;
    int mail_index;  // which of the level's 6 mail texts is next
    int door_ticks;
    int audio_episode;
    int music_level;
    bool restart;  // death or fall: restart once the modals are closed
    bool player_hidden;  // hit blink: player not drawn this frame
    int level;
    int ticks;
    int speed;
    int anim_ctr;
    uint32_t buttons;
    uint32_t prev_buttons;
    bool quit;
    bool need_caption;
    char save_names[10][24];  // "Unused" or the stored name
    char edit[24];  // the line being typed
    int edit_max;
    int edit_slot;
    int restore_slot[10];  // restore menu row -> save number
    int32_t hs_score[10];
    int32_t hs_value;  // the score being entered
    char hs_name[10][11];
    const char *note;
    bool played;  // main menu item 0 says "Back to game"
    signed char cq[12];
    signed char cqe[12];  // episode of each queued cinematic
    int cq_len;
    int cq_pos;
    int cq_episode;
    int cq_after;
    int enter_hold;
    int debug_sheet;  // test: 1 object tiles + player frames, 2 the BACK sheet
    uint32_t total_ticks;  // seeds the monsters' random numbers, like the original's time-based randomize()
    int page;  // flips every frame (popup flash, hit blink, vegetable picture)
    bool enter_flag;  // Enter, with typematic repeat
    int popup_draw;  // the popup timer for this frame's drawing (0: hidden)
    uint32_t debug_prev;  // the debug buttons held last tick
    int menu_ids[PW_MENU_MAX];  // a menu with rows hidden: the full menu's row of each shown row
    bool menu_mapped;  // menu_ids is in use
} pw_game;

extern pw_game game;

// pw_play_level.c
void game_boss_fall_step(void);
uint32_t game_extra_buttons(void);
void game_finish_level(void);
const uint8_t *game_flash_palette(void);
void game_frame(void);
bool game_is_final_level(void);
void game_play_sfx(int id);
void game_restart_level(void);
void game_start_level(int index);
void game_start_level_music(void);
void game_warp_tick(void);

// pw_play_modal.c
void game_draw_modal(void);
void game_modal_tick(uint32_t pressed);
void game_next_modal(void);

// pw_play_menu.c
void game_from_menu(int back);
void game_menu_done(int r);
void game_open_help(void);
void game_open_main_menu(void);
void game_open_menu_id(int ask);
void game_open_quit_box(void);
void game_open_sound_menu(void);
void game_redefine_tick(uint32_t pressed);

// pw_play_save.c
void game_high_scores(bool show);
void game_load_config(void);
void game_load_scores(void);
bool game_peek_save(int n, char *name);
bool game_read_save(int n);
void game_save_config(void);
void game_apply_volumes(void);         // and the sound mode
void game_store_score(const char *name);
bool game_write_save(int n, const char *name);

// pw_play_cheat.c
void game_cheat_arc_tick(uint32_t pressed);
void game_cheat_elm(void);
void game_cheat_pick_note(void);

// pw_play_cine.c
void game_attract_next(void);
void game_cine_tick(uint32_t buttons);
bool game_demo_input(uint32_t pressed, pw_player_input *in);
void game_over(void);
void game_next_cine(void);
void game_play_ending(int cine);
void game_play_try_again(void);
void game_start_cines(int what);
bool game_start_demo(int ep, int n);
void game_start_one_cine(int n, int after);

// pw_play_debug.c
void game_debug_keys(uint32_t buttons);

// pw_play.c
void game_end_of_frame(void);

#endif
