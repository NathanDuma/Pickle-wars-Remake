// pw_play_level.c - playing a level.
#include "pw_play_internal.h"

// M(30 + level % 4), sequence 0
void game_start_level_music(void)
{
    game.music_level = game.level;
    // PW1: M30..M33 by level % 4; PW2/PW3: M30..M37 by level % 8
    pw_music_play(game.world.episode == 1 ? "PW1.MIS" : "PW.MIS",
                  30 + game.world.number % (game.world.episode == 1 ? 4 : 8), 0);
}

void game_start_level(int index)
{
    game.level = index;
    pw_festive_init();                         // the player may have changed it
    if (!pw_world_load(&game.world, index)) {
        game.world.ok = false;
        game.need_caption = true;
        return;
    }
    pw_festive_apply(&game.world);             // December / January only
    if (game.audio_episode != (game.world.episode == 1 ? 1 : 2)) {
        game.audio_episode = game.world.episode == 1 ? 1 : 2;
        Platform_AudioLock(true);
        pw_audio_load(game.audio_episode);
        Platform_AudioLock(false);
    }
    if (game.music_level != index) {
        game_start_level_music();
    }
    if (index > game.best_level) game.best_level = index;
    pw_player_spawn(&game.player, &game.world.lv);
    pw_items_start_level(&game.items, &game.world.lv);
    pw_platforms_start_level(&game.plat, &game.world.lv);
    game.plat.final_buttons = game_is_final_level();
    game.boss_fall = 0;
    // the demo calls srand(200) before every (re)start
    pw_monsters_start_level(&game.mon, &game.world.lv, game.items.difficulty,
                            game.demo ? 200u : game.total_ticks + 1);
    game.mail_index = 0;
    game.modal = MODAL_NONE;
    game.restart = false;
    // level start: remember score/carrots/ammo for when the player dies
    game.saved_score = game.items.score;
    game.saved_health = game.items.health;
    game.saved_ammo = game.items.ammo;
    game.anim_ctr = 0;
    game.need_caption = true;
    // ours: with no keyboard (the N64), no Quit to save "Last game played",
    // so it is saved here, at every level start of a game being played
    if (!Platform_HasKeyboard() && game.played && !game.demo) {
        game_write_save(0, "Last game played");
    }
}

// the custom keys (they are checked before the fixed ones, which keep working)
// and the joystick as extra buttons
uint32_t game_extra_buttons(void)
{
    static const uint32_t k_bit[5] = { PW_BTN_RIGHT, PW_BTN_LEFT, PW_BTN_UP, PW_BTN_DOWN, PW_BTN_FIRE };
    uint32_t b = 0;
    int i;

    if (game.custom_keys) {
        for (i = 0; i < 5; i++) {
            if (game.keys[i] != 0 && Platform_KeyHeld(game.keys[i])) b |= k_bit[i];
        }
    }
    if (game.joystick) b |= Platform_Joystick();
    return b;
}

// level-end sound (13 on the first level, else 6), the wipe, then the cinematic
// for this level, if it has one
void game_finish_level(void)
{
    game_play_sfx(game.world.number == 0 ? 13 : 6);
    game.next_level = (game.level + 1) % pw_world_level_count();  // continuous: PW1 -> PW2 -> PW3
    game_write_save(10, "");                     // the original saves at every level start
    game_start_cines(2);
}

void game_play_sfx(int id)
{
    Platform_AudioLock(true);
    pw_audio_play(id);
    Platform_AudioLock(false);
}

// ---- PW3 level 13 (episode 3, number 12), the Doomsday Machine ----------

bool game_is_final_level(void)
{
    return (bool)(game.world.ok && game.world.episode == 3 && game.world.number == 12 && !game.demo);
}

// the machine's sphere broke. The player drops straight to row 28 (falling),
// one frame is drawn landing and three standing (frame 1), then C8 plays and
// the game goes to level 14 (number 13) without the usual level end.
void game_boss_fall_step(void)
{
    if (game.boss_fall == 1) {
        game.player.frame = FRAME_FALL;
        while (game.player.cell_y < 28) {
            game.player.scr_y += 8;
            game.player.cell_y++;
        }
        game.player.frame = FRAME_LAND;
    } else if (game.boss_fall <= 4) {
        game.player.frame = 1;
    } else {
        game.boss_fall = 0;
        game.next_level = game.level + 1;
        game_start_one_cine(8, AFTER_LEVEL);
        return;
    }
    game.boss_fall++;
}

void game_frame(void)
{
    pw_player_input in;
    pw_player_events ev;
    uint32_t pressed;
    int i;
    int n0;

    pressed = game.buttons & ~game.prev_buttons;
    game.prev_buttons = game.buttons;

    if (game.demo) {
        if (!game_demo_input(pressed, &in)) return;
    } else {
        if (!game.world.ok) {
            if (pressed & PW_BTN_ESCAPE) game.quit = true;
            return;
        }
        // main loop keys
        if ((pressed & PW_BTN_FASTER) && game.speed > 0) {
            game.speed--;
        }
        if (pressed & PW_BTN_SLOWER) {
            game.speed++;
        }
        if (pressed & PW_BTN_HELP) {
            game_open_help();
            return;
        }
        if (pressed & PW_BTN_SOUND) {
            game_open_sound_menu();
            return;
        }
        if (pressed & PW_BTN_ESCAPE) {                 // main menu
            game_open_main_menu();
            return;
        }
        if (pressed & PW_BTN_QUIT) {                   // quit box
            game_open_quit_box();
            return;
        }
        // E, L and M held together (once until they are let go)
        if ((Platform_KeyHeld(PW_SC_E) && Platform_KeyHeld(PW_SC_L) && Platform_KeyHeld(PW_SC_M)) ||
            (game.buttons & PW_BTN_CHEAT_ELM)) {
            if (!game.elm_held) game_cheat_elm();
            game.elm_held = true;
        } else {
            game.elm_held = false;
        }
        // A held, then R, then C within the next timer ticks
        if ((Platform_KeyHeld(PW_SC_A) && Platform_KeyHeld(PW_SC_R) && Platform_KeyHeld(PW_SC_C)) ||
            (game.buttons & PW_BTN_CHEAT_ARC)) {
            while (Platform_GetChar() != 0) {}
            game.cheat_len = 0;
            game.cheat_buf[0] = '\0';
            game.cheat_note[0] = '\0';
            game.cheat_pick = game.world.number + 1;
            game.cheat_ready = false;
            if (!Platform_HasKeyboard()) {
                game_cheat_pick_note();
            }
            game.modal = MODAL_CHEAT;
            return;
        }

        in.jump = (game.buttons & (PW_BTN_JUMP | PW_BTN_UP)) != 0;
        in.left = (game.buttons & PW_BTN_LEFT) != 0;
        in.right = (game.buttons & PW_BTN_RIGHT) != 0;
        in.down = (game.buttons & PW_BTN_DOWN) != 0;
        // Enter: the original's key table entry is set on key-down, cleared
        // when a warp or switch uses it, and set again by keyboard auto-repeat
        // while held.
        if (game.buttons & PW_BTN_ENTER) {
            if (game.enter_held == 0 || (game.enter_held >= 4 && (game.enter_held & 1) == 0)) {
                game.enter_flag = true;
            }
            game.enter_held++;
        } else {
            game.enter_flag = false;
            game.enter_held = 0;
        }
        in.enter = game.enter_flag;
        // fire (Alt/Space): same key-table behaviour as Enter
        if (game.buttons & PW_BTN_FIRE) {
            if (game.fire_held == 0 || (game.fire_held >= 4 && (game.fire_held & 1) == 0)) {
                game.fire_flag = true;
            }
            game.fire_held++;
        } else {
            game.fire_flag = false;
            game.fire_held = 0;
        }
        in.look_up = (game.buttons & PW_BTN_LOOK_UP) != 0;
        in.look_down = (game.buttons & PW_BTN_LOOK_DOWN) != 0;
    }

    // move platforms (every 2nd frame), then the player
    pw_platforms_move(&game.plat, &game.world.lv, &game.player);
    pw_player_update(&game.player, &game.world.lv, &in, &ev);
    for (i = 0; i < ev.num_sfx; i++) {
        game_play_sfx(ev.sfx[i]);
    }

    if (ev.fell_off) {
        // "YIKES", then the same as dying
        pw_items_post(&game.items, PW_MSG_YIKES);
        game.restart = true;
        return;
    }
    if (ev.at_exit) {
        // the exit needs every SaladShooter of the level
        if (game.items.shooters >= game.items.shooters_needed) {
            game_finish_level();
            return;
        }
        pw_items_post(&game.items, PW_MSG_NEED_SHOOTERS);
    }

    // what the player touches: pickups, hazards, doors, buttons
    pw_items_touch(&game.items, &game.world.lv, &game.player, &game.enter_flag, &game.plat, game.anim_ctr);
    for (i = 0; i < game.items.num_sfx; i++) {
        game_play_sfx(game.items.sfx[i]);
    }
    if (game.plat.ending != 0) {
        // button of platform 0 -> C6, platform 1 -> C5, then the game is over
        // (the original checks the high scores and quits)
        game_play_ending(game.plat.ending == 1 ? 6 : 5);
        return;
    }
    // monsters, thrown vegetables, drips, breakable spheres
    n0 = game.items.num_sfx;
    pw_monsters_update(&game.mon, &game.world.lv, &game.player, &game.items, &game.fire_flag, game.anim_ctr);
    for (i = n0; i < game.items.num_sfx; i++) {
        game_play_sfx(game.items.sfx[i]);
    }
    if (game.mon.broke_sphere) {
        game.mon.broke_sphere = false;
        if (game_is_final_level()) {
            // the machine is gone: the player drops to row 28, then cinematic
            // C8 and level 14
            game.boss_fall = 1;
            return;
        }
    }
    if (game.items.dead) {
        game.restart = true;
        return;
    }

    pw_player_camera(&game.player, &game.world.lv);
    pw_world_animate(&game.world, &game.anim_ctr);
    game_end_of_frame();
}

// the warp flash, colours 1..39
const uint8_t *game_flash_palette(void)
{
    static uint8_t pal[PW_PALETTE_BYTES];
    int step;

    memcpy(pal, game.world.palette, sizeof(pal));
    step = game.items.warp_ticks / PW_WARP_FLASH_TICKS;
    if (step % 2 == 0) {
        // buffer filled with 0x3F from its 2nd byte, sent from its 1st
        memset(pal + 4, 0x3F, 39 * 3 - 1);
        pal[3] = game.world.palette[0];
    } else {
        // the copy lands one colour too high
        memcpy(pal + 3, game.world.palette, 39 * 3);
    }
    return pal;
}

void game_warp_tick(void)
{
    if (++game.items.warp_ticks < PW_WARP_FLASH_STEPS * PW_WARP_FLASH_TICKS) {
        return;
    }
    // the restore sets colours 0..38 only, so colour 39 keeps the value of
    // colour 38 from the last (odd) step until the palette is reloaded
    memcpy(game.world.palette + 39 * 3, game.world.palette + 38 * 3, 3);
    pw_items_finish_warp(&game.items, &game.world.lv, &game.player);
}

void game_restart_level(void)
{
    // level start: dying restores what you had when the level began and
    // restarts the level. No death animation in the original.
    game.restart = false;
    if (game_is_final_level() && !game.try_again) {
        // cinematic C7, then "Want to try again?"
        game_play_try_again();
        return;
    }
    game.try_again = false;
    game.items.score = game.saved_score;
    game.items.health = game.saved_health;
    game.items.ammo = game.saved_ammo;
    game_start_level(game.level);
}
