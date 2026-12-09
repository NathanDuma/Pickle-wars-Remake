/*
 * pw_spr.c - .SPR run-length decoder.
 */
#include <string.h>
#include "pw_spr.h"

pw_u32 pw_spr_decode(const pw_u8 *src, pw_u32 src_len, pw_u8 *dst)
{
    pw_u32 i;
    pw_u32 pos;       /* linear position in file order (bottom row first) */
    pw_u32 total;
    pw_u8  colour;
    pw_u32 run;
    pw_u32 x;
    pw_u32 y;

    total = (pw_u32)PW_SCREEN_W * PW_SCREEN_H;
    memset(dst, 0, total);
    pos = 0;

    for (i = 0; i + 1 < src_len; i += 2) {
        colour = src[i];
        run = src[i + 1];
        while (run > 0 && pos < total) {
            /* file row 0 is the bottom of the screen */
            y = (PW_SCREEN_H - 1) - pos / PW_SCREEN_W;
            x = pos % PW_SCREEN_W;
            dst[y * PW_SCREEN_W + x] = colour;
            pos++;
            run--;
        }
        pos += run;   /* anything past the screen is ignored, but counted */
    }
    return pos;
}
