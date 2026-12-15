// pw_play_cheat.c - the ELM and ARC cheats.
#include "pw_play_internal.h"

// E+L+M held: score back to 0, 20 carrots, 20 more vegetables
void game_cheat_elm(void)
{
    game.items.score = 0;
    game.items.health = 20;
    game.items.ammo = (int16_t)(game.items.ammo + 20);
    if (game.items.ammo > 9999) game.items.ammo = 9999;
    game.need_caption = true;
}

// The level chooser's box: "Level n".
void game_cheat_pick_note(void)
{
    game.cheat_note[0] = '\0';
    pw_str_append(game.cheat_note, "Level ", sizeof(game.cheat_note));
    pw_str_append_int(game.cheat_note, game.cheat_pick, sizeof(game.cheat_note));
}

// Goes to level n (1..) of this episode, if there is one, and closes the box.
static void cheat_go(int n)
{
    int count = game.world.episode == 1 ? 12 : 15;

    game.modal = MODAL_NONE;
    if (n >= 1 && n <= count) {
        int target = game.level - game.world.number + n - 1;
        if (target > game.best_level) game.best_level = target;
        game_play_sfx(10);
        game_start_level(target);
    }
    game_next_modal();
}

// A, R and C with no keyboard (the N64): a level chooser instead of typing
// blind. Up / down (or right / left) pick the level, Enter goes there, Yes
// finishes this level (the F key), Escape closes the box. Nothing happens
// until the cheat's buttons have all been let go, so letting go of them
// doesn't count as a choice.
static void cheat_pick_tick(uint32_t pressed)
{
    int count = game.world.episode == 1 ? 12 : 15;

    if (!game.cheat_ready) {
        game.cheat_ready = game.buttons == 0;
        return;
    }
    if (pressed & PW_BTN_YES) {
        game.modal = MODAL_NONE;
        game_finish_level();
        return;
    }
    if (pressed & PW_BTN_ESCAPE) {
        cheat_go(0);
        return;
    }
    if (pressed & PW_BTN_ENTER) {
        cheat_go(game.cheat_pick);
        return;
    }
    if (pressed & (PW_BTN_UP | PW_BTN_RIGHT)) {
        game.cheat_pick = game.cheat_pick % count + 1;
    } else if (pressed & (PW_BTN_DOWN | PW_BTN_LEFT)) {
        game.cheat_pick = game.cheat_pick > 1 ? game.cheat_pick - 1 : count;
    }
    game_cheat_pick_note();
}

// A, R and C: keys typed blind; F = finish the level, L = show "Level n",
// digits + Enter = go to that level of this episode
void game_cheat_arc_tick(uint32_t pressed)
{
    int c;
    int n;
    int i;

    if (!Platform_HasKeyboard()) {
        cheat_pick_tick(pressed);
        return;
    }
    while ((c = Platform_GetChar()) != 0) {
        game.cheat_note[0] = '\0';
        if (c == 'F' || c == 'f') {
            game.modal = MODAL_NONE;
            game_finish_level();
            return;
        }
        if (c == 'L' || c == 'l') {
            game.cheat_note[0] = '\0';
            pw_str_append(game.cheat_note, "Level ", sizeof(game.cheat_note));
            pw_str_append_int(game.cheat_note, game.world.number + 1, sizeof(game.cheat_note));
            continue;
        }
        if (c >= '0' && c <= '9' && game.cheat_len < 8) {
            game.cheat_buf[game.cheat_len++] = (char)c;
            game.cheat_buf[game.cheat_len] = '\0';
            if (game.cheat_len < 8) continue;
        } else if (c != 13 && c != 27) {
            continue;
        }
        // Enter (or 8 digits): atoi, then 1..levels jumps
        n = 0;
        for (i = 0; i < game.cheat_len; i++) n = n * 10 + (game.cheat_buf[i] - '0');
        cheat_go(n);
        return;
    }
}
