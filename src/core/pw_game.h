/*
 * pw_game.h - entry points the platform layer calls.
 *
 * For now the "game" is an asset viewer (PLAN.md Phase 2 milestone).
 * The real game loop replaces it in Phase 3/4 behind the same interface.
 */
#ifndef PW_GAME_H
#define PW_GAME_H

#include "pw_types.h"

pw_bool pw_game_init(void);
void    pw_game_tick(pw_u32 buttons);      /* one fixed tick */
void    pw_game_draw(void);                /* draw and present */
pw_bool pw_game_wants_quit(void);

#endif /* PW_GAME_H */
