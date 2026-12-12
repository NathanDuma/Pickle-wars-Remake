/*
 * pw_viewer.h - asset viewer (levels and screens).
 */
#ifndef PW_VIEWER_H
#define PW_VIEWER_H

#include "pw_types.h"

bool pw_viewer_init(void);
void    pw_viewer_tick(uint32_t buttons);
void    pw_viewer_draw(void);
bool pw_viewer_wants_quit(void);

#endif /* PW_VIEWER_H */
