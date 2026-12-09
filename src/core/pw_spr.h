/*
 * pw_spr.h - decoder for the original .SPR screens.
 *
 * Format (see JOURNAL.md 2026-12-09): (colour, run_length) byte pairs that
 * add up to 320x200 pixels, rows stored bottom-up.
 */
#ifndef PW_SPR_H
#define PW_SPR_H

#include "pw_types.h"

/* Decode into dst (PW_SCREEN_W * PW_SCREEN_H bytes, top-down).
 * Returns the number of pixels the file described (64000 for a full screen).
 * Pixels the file doesn't cover are set to 0. */
pw_u32 pw_spr_decode(const pw_u8 *src, pw_u32 src_len, pw_u8 *dst);

#endif /* PW_SPR_H */
