// pw_spr.c - .SPR decoder (see pw_spr.h).
#include <string.h>
#include "pw_spr.h"
#include "pw_types.h"

int pw_spr_decode(const uint8_t *src, int src_len, uint8_t *dst)
{
    const int screen_pixels = PW_SCREEN_W * PW_SCREEN_H;
    int pos = 0;                             // pixels so far, in file order

    memset(dst, 0, screen_pixels);
    for (int i = 0; i + 1 < src_len; i += 2) {
        uint8_t colour = src[i];
        int count = src[i + 1];

        for (; count > 0 && pos < screen_pixels; count--, pos++) {
            int y = (PW_SCREEN_H - 1) - pos / PW_SCREEN_W;   // file starts at the bottom row
            int x = pos % PW_SCREEN_W;
            dst[y * PW_SCREEN_W + x] = colour;
        }
        pos += count;                        // pixels past the screen still count
    }
    return pos;
}
