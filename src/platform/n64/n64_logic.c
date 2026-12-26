// n64_logic.c - see n64_logic.h.
#include <string.h>
#include "n64_logic.h"
#include "../../core/pw_types.h"

void n64_make_lut(const uint8_t palette[768], uint16_t lut[256])
{
    for (int i = 0; i < 256; i++) {
        // 6-bit VGA levels to 5 bits
        unsigned r = (palette[i * 3] & 63u) >> 1;
        unsigned g = (palette[i * 3 + 1] & 63u) >> 1;
        unsigned b = (palette[i * 3 + 2] & 63u) >> 1;
        lut[i] = (uint16_t)((r << 11) | (g << 6) | (b << 1) | 1u);
    }
}

void n64_clear(uint16_t *out)
{
    memset(out, 0, (size_t)N64_SCREEN_W * N64_SCREEN_H * 2);
}

// Two 16-bit pixels as one 32-bit word, the left one first in memory.
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define PIXEL_PAIR(left, right) (((uint32_t)(left) << 16) | (right))
#else
#define PIXEL_PAIR(left, right) (((uint32_t)(right) << 16) | (left))
#endif

void n64_blit(const uint8_t *fb, const uint16_t lut[256], uint16_t *out)
{
    uint32_t *p = (uint32_t *)(void *)(out + N64_TOP * N64_SCREEN_W);
    const uint8_t *s = fb;
    const uint8_t *end = fb + N64_SCREEN_W * N64_GAME_H;
    while (s < end) {
        p[0] = PIXEL_PAIR(lut[s[0]], lut[s[1]]);
        p[1] = PIXEL_PAIR(lut[s[2]], lut[s[3]]);
        p[2] = PIXEL_PAIR(lut[s[4]], lut[s[5]]);
        p[3] = PIXEL_PAIR(lut[s[6]], lut[s[7]]);
        p += 4;
        s += 8;
    }
}

uint32_t n64_buttons(uint16_t buttons, int stick_x, int stick_y)
{
    uint32_t b = 0;
    // L + R held: the combos (n64_logic.h); nothing else, so pressing them
    // doesn't also mean Yes, No, Esc or look
    if ((buttons & N64_L) && (buttons & N64_R)) {
        if (buttons & N64_Z)     b |= PW_BTN_CHEAT_ELM;
        if (buttons & N64_CDOWN) b |= PW_BTN_CHEAT_ARC;
        return b;
    }
    if ((buttons & N64_DLEFT) || stick_x < -N64_STICK_DEAD)  b |= PW_BTN_LEFT;
    if ((buttons & N64_DRIGHT) || stick_x > N64_STICK_DEAD)  b |= PW_BTN_RIGHT;
    if ((buttons & N64_DUP) || stick_y > N64_STICK_DEAD)     b |= PW_BTN_UP;
    if ((buttons & N64_DDOWN) || stick_y < -N64_STICK_DEAD)  b |= PW_BTN_DOWN;
    if (buttons & N64_A)      b |= PW_BTN_JUMP;
    if (buttons & N64_B)      b |= PW_BTN_FIRE;
    if (buttons & N64_START)  b |= PW_BTN_ESCAPE;
    if (buttons & N64_Z)      b |= PW_BTN_ENTER;
    if (buttons & N64_CUP)    b |= PW_BTN_LOOK_UP;
    if (buttons & N64_CDOWN)  b |= PW_BTN_LOOK_DOWN;
    if (buttons & N64_R)      b |= PW_BTN_YES;
    if (buttons & N64_L)      b |= PW_BTN_NO;
    if (buttons & N64_CLEFT)  b |= PW_BTN_SOUND;
    if (buttons & N64_CRIGHT) b |= PW_BTN_HELP;
    return b;
}

// MIDI note n's frequency in millihertz (440 Hz = note 69)
static const uint32_t k_note_mhz[128] = {
    8176, 8662, 9177, 9723, 10301, 10913, 11562, 12250,
    12978, 13750, 14568, 15434, 16352, 17324, 18354, 19445,
    20602, 21827, 23125, 24500, 25957, 27500, 29135, 30868,
    32703, 34648, 36708, 38891, 41203, 43654, 46249, 48999,
    51913, 55000, 58270, 61735, 65406, 69296, 73416, 77782,
    82407, 87307, 92499, 97999, 103826, 110000, 116541, 123471,
    130813, 138591, 146832, 155563, 164814, 174614, 184997, 195998,
    207652, 220000, 233082, 246942, 261626, 277183, 293665, 311127,
    329628, 349228, 369994, 391995, 415305, 440000, 466164, 493883,
    523251, 554365, 587330, 622254, 659255, 698456, 739989, 783991,
    830609, 880000, 932328, 987767, 1046502, 1108731, 1174659, 1244508,
    1318510, 1396913, 1479978, 1567982, 1661219, 1760000, 1864655, 1975533,
    2093005, 2217461, 2349318, 2489016, 2637020, 2793826, 2959955, 3135963,
    3322438, 3520000, 3729310, 3951066, 4186009, 4434922, 4698636, 4978032,
    5274041, 5587652, 5919911, 6271927, 6644875, 7040000, 7458620, 7902133,
    8372018, 8869844, 9397273, 9956063, 10548082, 11175303, 11839822, 12543854,
};

bool n64_tone_to_midi(int divisor, int *note, int *bend)
{
    if (divisor <= 0) {
        return false;
    }
    uint32_t f = 1193182000u / (uint32_t)divisor;     // millihertz
    int n = 0;
    while (n < 127 && k_note_mhz[n + 1] <= f) {
        n++;
    }
    // to the nearer of n and n + 1, with the rest as cents (-50..50)
    int cents = 0;
    if (n < 127 && f > k_note_mhz[n]) {
        cents = (int)((uint64_t)(f - k_note_mhz[n]) * 100u / (k_note_mhz[n + 1] - k_note_mhz[n]));
        if (cents > 50) {
            n++;
            cents -= 100;
        }
    }
    *note = n;
    *bend = 8192 + cents * 8192 / 200;
    return true;
}

static const char k_letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
enum { LETTER_COUNT = sizeof(k_letters) - 1 };

void n64_picker_reset(n64_picker *p)
{
    memset(p, 0, sizeof(*p));
}

static void put(n64_picker *p, int c)
{
    if (p->count < (int)(sizeof(p->queue) / sizeof(p->queue[0]))) {
        p->queue[p->count++] = c;
    }
}

void n64_picker_press(n64_picker *p, uint16_t pressed)
{
    if (pressed & (N64_DUP | N64_DDOWN)) {
        if (p->editing) {
            put(p, 8);                          // replace the last letter
            p->letter = (p->letter + ((pressed & N64_DUP) ? 1 : LETTER_COUNT - 1)) % LETTER_COUNT;
        } else {
            p->letter = 0;                      // start a letter at A
        }
        put(p, k_letters[p->letter]);
        p->editing = true;
    } else if (pressed & N64_DRIGHT) {
        p->letter = 0;
        put(p, k_letters[0]);
        p->editing = true;
    } else if (pressed & N64_DLEFT) {
        put(p, 8);
        p->editing = false;
    }
    if (pressed & (N64_A | N64_START)) {
        put(p, 13);
        p->editing = false;
    } else if (pressed & N64_B) {
        put(p, 27);
        p->editing = false;
    }
}

int n64_picker_next(n64_picker *p)
{
    if (p->count == 0) {
        return 0;
    }
    int c = p->queue[0];
    memmove(p->queue, p->queue + 1, (size_t)(p->count - 1) * sizeof(p->queue[0]));
    p->count--;
    return c;
}

int n64_ticks_due(uint32_t *accum, uint32_t refresh_millihz)
{
    // the game's timer, in millihertz (see n64_logic.h)
    *accum += 120000u;
    int n = (int)(*accum / refresh_millihz);
    *accum %= refresh_millihz;
    return n;
}

// ---- the cartridge's clock --------------------------------------------------

static int bcd(uint8_t v)
{
    return (v >> 4) > 9 || (v & 15) > 9 ? 100 : (v >> 4) * 10 + (v & 15);
}

int n64_rtc_month(const uint8_t block[8])
{
    int day = bcd(block[3]), month = bcd(block[5]);
    if (bcd(block[0]) > 59 || bcd(block[1]) > 59 || bcd(block[2] & 0x7F) > 23 ||
        day < 1 || day > 31 || month < 1 || month > 12 || bcd(block[6]) > 99) {
        return 0;
    }
    return month;
}
