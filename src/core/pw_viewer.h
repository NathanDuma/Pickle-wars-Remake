/*
 * pw_viewer.h - asset viewer (levels and screens).
 */
#ifndef PW_VIEWER_H
#define PW_VIEWER_H

#include "pw_types.h"

pw_bool pw_viewer_init(void);
void    pw_viewer_tick(pw_u32 buttons);
void    pw_viewer_draw(void);
pw_bool pw_viewer_wants_quit(void);

#endif /* PW_VIEWER_H */
