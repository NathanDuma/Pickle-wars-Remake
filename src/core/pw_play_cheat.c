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

// A, R and C: keys typed blind; F = finish the level, L = show "Level n",
// digits + Enter = go to that level of this episode
void game_cheat_arc_tick(void)
{
    int c;
    int n;
    int i;
    int count;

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
        game.modal = MODAL_NONE;
        count = game.world.episode == 1 ? 12 : 15;
        if (n >= 1 && n <= count) {
            int target = game.level - game.world.number + n - 1;
            if (target > game.best_level) game.best_level = target;
            game_play_sfx(10);
            game_start_level(target);
        }
        game_next_modal();
        return;
    }
}
