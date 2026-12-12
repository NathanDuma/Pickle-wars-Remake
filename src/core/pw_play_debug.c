// pw_play_debug.c - the --debug level-skip keys, and hooks for the headless
// test runner.
#include "pw_play_internal.h"

// The level-skip keys (F9 back, F10 on; only with --debug): jump straight to
// the level before or after this one, through all three episodes. Not during
// cinematics or the demo.
void game_debug_keys(uint32_t buttons)
{
    uint32_t pressed = buttons & ~game.debug_prev;
    int target;

    game.debug_prev = buttons & (PW_BTN_DEBUG_PREV | PW_BTN_DEBUG_NEXT);
    if (game.in_cine || game.demo) {
        return;
    }
    if (pressed & PW_BTN_DEBUG_NEXT) {
        target = (game.level + 1) % pw_world_level_count();
    } else if (pressed & PW_BTN_DEBUG_PREV) {
        target = game.level > 0 ? game.level - 1 : pw_world_level_count() - 1;
    } else {
        return;
    }
    game.items.num_msgs = 0;
    game.items.warp_pending = -1;
    game.items.door_step = -1;
    game_start_level(target);
}

void pw_play_debug_post(int msg)
{
    if (msg <= -500 && msg > -600) {        // cinematic: -500 - (episode * 20 + n)
        game.cq_len = 0;
        game.cq_pos = 0;
        game.cq_episode = (-msg - 500) / 20;
        game.cqe[0] = (signed char)game.cq_episode;
        game.cq[game.cq_len++] = (signed char)((-msg - 500) % 20);
        game.cq_after = AFTER_MENU;
        game_next_cine();
        return;
    }
    if (msg <= -300 && msg > -400) {        // demo: -300 - (episode * 20 + n)
        game_start_demo((-msg - 300) / 20, (-msg - 300) % 20);
        return;
    }
    if (msg <= -200) {                      // go to level -msg - 200
        game_start_level(-msg - 200);
        return;
    }
    if (msg == -98) {                       // finish the level
        game_finish_level();
        return;
    }
    if (msg == -97 || msg == -96) {         // PW3 finale: red button 0 / 1
        if (game_is_final_level()) game_play_ending(msg == -97 ? 6 : 5);
        return;
    }
    if (msg == -95) {                       // PW3 finale: the machine breaks
        if (game_is_final_level()) game.boss_fall = 1;
        return;
    }
    if (msg == -92) {                       // test: tile sheet over the screen
        game.debug_sheet = (game.debug_sheet + 1) % 3;
        return;
    }
    if (msg == -91) {                       // test: start every moving platform
        pw_platforms_start_all(&game.plat, &game.world.lv);
        return;
    }
    if (msg == -90) {                       // test: stand on the first moving platform
        const pw_platform *q = game.plat.num_h > 0 ? &game.plat.h[0] :
                               game.plat.num_v > 0 ? &game.plat.v[0] : NULL;
        if (q != NULL) pw_player_place(&game.player, &game.world.lv, q->x, q->y + 1);
        return;
    }
    if (msg == -89) {                       // test: hit every monster once
        pw_monsters_hit_all(&game.mon, &game.world.lv, &game.player, &game.items);
        return;
    }
    if (msg == -88) {                       // test: take every pickup
        pw_items_take_all_pickups(&game.items, &game.world.lv, &game.player);
        return;
    }
    if (msg == -87 || msg == -86) {         // test: the exit's near / far corner
        const pw_level *lv = &game.world.lv;
        if (msg == -87) pw_player_place(&game.player, lv, lv->exit_x - 2, lv->exit_y + 5);
        else            pw_player_place(&game.player, lv, lv->exit_x + 2, lv->exit_y + 7);
        return;
    }
    if (msg == -85) {                       // test: every SaladShooter
        game.items.shooters = game.items.shooters_needed;
        return;
    }
    if (msg == -93) {                       // test: one key of each colour
        int c;
        for (c = 0; c < 4; c++) game.items.keys[c]++;
        game.items.key_panel = true;
        return;
    }
    if (msg == -94) {                       // die
        game.restart = true;
        return;
    }
    if (msg == -99) {                       // warp 0
        game.items.warp_pending = 0;
        game.items.warp_ticks = 0;
        return;
    }
    if (msg == PW_MSG_TALK) {
        game.items.talk_x = (int16_t)(game.player.cell_x + 4);
        game.items.talk_y = game.player.cell_y;
    }
    pw_items_post(&game.items, msg);
}

// one line of state for traces (headless --trace)
void pw_play_debug_state(char *buf, int max)
{
    buf[0] = '\0';
    pw_str_append_int(buf, game.level, max);           pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.demo ? (int)game.demo_pos : -1, max); pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.cell_x, max);   pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.cell_y, max);   pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.scr_x, max);    pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.scr_y, max);    pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.cam_x, max);    pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.cam_y, max);    pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.player.frame, max);    pw_str_append(buf, " ", max);
    pw_str_append_int(buf, (int)game.items.score, max); pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.items.health, max);    pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.items.ammo, max);      pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.items.shooters, max);  pw_str_append(buf, " ", max);
    pw_str_append_int(buf, game.mon.count, max);
}
