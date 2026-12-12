// pw_spr.h - decoding the original full-screen pictures (.SPR files).
//
// An .SPR file is a list of (colour, count) byte pairs: "count pixels of this
// colour". The pixels fill a 320x200 screen row by row, starting with the
// BOTTOM row.
#ifndef PW_SPR_H
#define PW_SPR_H

#include <stdint.h>

// Decode src (src_len bytes) into dst, a 320x200 screen stored top row first.
// Pixels the file does not reach are set to colour 0.
// Returns how many pixels the file describes (64000 for a full screen).
int pw_spr_decode(const uint8_t *src, int src_len, uint8_t *dst);

#endif // PW_SPR_H
