// pw_play.c - the game loop: start-up and the 120 Hz tick.
//
// Timing, as in the original: a 120 Hz timer counts ticks, and a game frame
// runs whenever the count reaches the speed setting (8 by default, changed
// with + and -), so the game runs at about 15 frames per second. The platform
// calls pw_play_tick() 120 times a second (PW_TICK_HZ).
//
// Each tick does the first of these that applies: a cinematic, a window over
// the game (message, menu,...), a warp flash, a door opening, restarting the
// level after dying, the PW3 finale's fall, or a game frame. The rest of the
// game loop is split by topic into the other pw_play_*.c files; they share
// the state in pw_play_internal.h.
#include "pw_play_internal.h"

pw_game game = {
    .difficulty = 1,
    .intro = true,
    .yesno_prompt = "Are you sure you want to quit?",
    .attract = -1,
    .attract_ep = 1,
    .textwin_src = game.textwin_lines,
    .sound_mode = 2,
    .music_volume = GAME_VOLUME_MAX,
    .sfx_volume = GAME_VOLUME_MAX,
    .music_level = -1,
};

bool pw_play_init(void)
{
    if (pw_world_list_levels() == 0) {
        return false;
    }
    game.speed = DEFAULT_SPEED;
    pw_lang_init();
    game_load_config();
    game_apply_volumes();
    Platform_StretchScreen(game.stretch);
    pw_festive_init();
    pw_festive_new_game(Platform_Seed());
    game.ticks = 0;
    game.quit = false;
    game.prev_buttons = 0;
    pw_items_new_game(&game.items);
    game.items.difficulty = game.difficulty;
    game_start_level(0);
    if (game.intro) {
        game_start_cines(0);                 // C0, C1, then the main menu
    }
    return true;
}

void pw_play_set_intro(bool on)
{
    game.intro = on;
}

// Per-frame bookkeeping the original does inside its draw routine.
void game_end_of_frame(void)
{
    int cx;
    int cy;

    pw_monsters_end_frame(&game.mon, game.player.cam_x, game.player.cam_y);
    game.page ^= 1;                                   // page flip

    // invulnerability blink
    if (game.items.invuln > 0) {
        game.items.invuln--;
    }
    game.player_hidden = (game.items.invuln > 0 && game.page);

    // popup visible only while inside the view, rises 1 px per frame
    game.popup_draw = 0;
    if (game.items.popup_timer > 0) {
        cx = game.player.cam_x * 8;
        cy = game.player.cam_y * 8;
        if (game.items.popup_x < cx || game.items.popup_x > cx + 37 * 8 - 16 ||
            game.items.popup_y < cy || game.items.popup_y > cy + 17 * 8 - 24) {
            game.items.popup_timer = 0;
        } else {
            game.popup_draw = game.items.popup_timer;
            game.items.popup_timer--;
        }
    }
}

void pw_play_tick(uint32_t buttons)
{
    uint32_t pressed;

    game.total_ticks++;
    buttons |= game_extra_buttons();
    // with a controller A and B also answer windows (game_modal_tick): the
    // press that did must not go on to jump or throw
    game.swallow &= buttons;
    buttons &= ~game.swallow;
    // the N64's R and L (Yes and No) open doors too, like Z, while playing
    if (!Platform_HasKeyboard() && game.modal == MODAL_NONE && !game.in_cine &&
        (buttons & (PW_BTN_YES | PW_BTN_NO))) {
        buttons |= PW_BTN_ENTER;
    }
    game.buttons = buttons;
    pw_music_tick();
    if (buttons & (PW_BTN_DEBUG_PREV | PW_BTN_DEBUG_NEXT) || game.debug_prev) {
        game_debug_keys(buttons);
    }
    if (game.in_cine) {
        game_cine_tick(buttons);
        return;
    }
    if (game.modal == MODAL_NONE && game.items.num_msgs > 0) {
        game_next_modal();
    }
    if (game.modal != MODAL_NONE) {
        pressed = buttons & ~game.prev_buttons;
        game.prev_buttons = buttons;
        game_modal_tick(pressed);
        return;
    }
    if (game.items.warp_pending >= 0) {
        game_warp_tick();
        return;
    }
    if (game.items.door_step >= 0) {
        // delay(20) + redraw between the door's steps; nothing else runs
        if (++game.door_ticks >= PW_DOOR_STEP_TICKS) {
            game.door_ticks = 0;
            pw_items_door_step(&game.items, &game.world.lv);
        }
        return;
    }
    if (game.restart) {
        game_restart_level();
        return;
    }
    if (game.boss_fall > 0) {
        if (++game.ticks >= game.speed) {
            game.ticks = 0;
            game_boss_fall_step();
        }
        return;
    }
    game.ticks++;
    if (game.ticks >= game.speed) {
        game.ticks = 0;
        game_frame();
    }
}

bool pw_play_wants_quit(void)
{
    return game.quit;
}
