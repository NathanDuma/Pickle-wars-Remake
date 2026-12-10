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

/* Play the intro cinematics (C0, C1) and the main menu at start (default on). */
void    pw_play_set_intro(pw_bool on);

/* testing aid (headless script digits): queue a PW_MSG_* as if the game had */
void    pw_play_debug_post(int msg);

/* one line: level demo_frame cell_x cell_y scr_x scr_y cam_x cam_y frame
 * score carrots ammo shooters monsters (headless --trace) */
void    pw_play_debug_state(char *buf, int max);

#endif /* PW_PLAY_H */
