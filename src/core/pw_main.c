/*
 * pw_main.c - pw_game.h entry points: run the game, or the viewer.
 */
#include "pw_game.h"
#include "pw_play.h"
#include "pw_viewer.h"

static int s_mode = PW_MODE_GAME;

void pw_game_set_mode(int mode)
{
    s_mode = mode;
}

pw_bool pw_game_init(void)
{
    return s_mode == PW_MODE_VIEWER ? pw_viewer_init() : pw_play_init();
}

void pw_game_tick(pw_u32 buttons)
{
    if (s_mode == PW_MODE_VIEWER) {
        pw_viewer_tick(buttons);
    } else {
        pw_play_tick(buttons);
    }
}

void pw_game_draw(void)
{
    if (s_mode == PW_MODE_VIEWER) {
        pw_viewer_draw();
    } else {
        pw_play_draw();
    }
}

pw_bool pw_game_wants_quit(void)
{
    return s_mode == PW_MODE_VIEWER ? pw_viewer_wants_quit() : pw_play_wants_quit();
}
