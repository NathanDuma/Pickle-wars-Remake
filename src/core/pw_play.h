/*
 * pw_play.h - the game itself (Phase 4 in progress).
 */
#ifndef PW_PLAY_H
#define PW_PLAY_H

#include "pw_types.h"

pw_bool pw_play_init(void);
void    pw_play_tick(pw_u32 buttons);   /* one 120 Hz timer tick */
void    pw_play_draw(void);
pw_bool pw_play_wants_quit(void);

#endif /* PW_PLAY_H */
