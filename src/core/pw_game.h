/*
 * pw_game.h - entry points the platform layer calls.
 */
#ifndef PW_GAME_H
#define PW_GAME_H

#include "pw_types.h"

#define PW_MODE_GAME   0
#define PW_MODE_VIEWER 1

void    pw_game_set_mode(int mode);        /* before pw_game_init */
pw_bool pw_game_init(void);
void    pw_game_tick(pw_u32 buttons);      /* one 120 Hz tick (PW_TICK_HZ) */
void    pw_game_draw(void);                /* draw and present */
pw_bool pw_game_wants_quit(void);

#endif /* PW_GAME_H */
