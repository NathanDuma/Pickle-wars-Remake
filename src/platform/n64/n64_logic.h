// n64_logic.h - the parts of the N64 platform that need no N64 libraries:
// the picture conversion, the controller mapping and the tick timing. Kept
// apart from platform_n64.c so the PC tests can check them
// (tests/test_n64_logic.c).
#ifndef PW_N64_LOGIC_H
#define PW_N64_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

enum {
    N64_SCREEN_W = 320,
    N64_SCREEN_H = 240,
    N64_GAME_H   = 200,
    N64_TOP      = (N64_SCREEN_H - N64_GAME_H) / 2,   // black bar above the game
};

// The controller's buttons, as libultra numbers them (os_cont.h);
// platform_n64.c checks that they match.
enum {
    N64_A       = 0x8000,
    N64_B       = 0x4000,
    N64_Z       = 0x2000,
    N64_START   = 0x1000,
    N64_DUP     = 0x0800,
    N64_DDOWN   = 0x0400,
    N64_DLEFT   = 0x0200,
    N64_DRIGHT  = 0x0100,
    N64_L       = 0x0020,
    N64_R       = 0x0010,
    N64_CUP     = 0x0008,
    N64_CDOWN   = 0x0004,
    N64_CLEFT   = 0x0002,
    N64_CRIGHT  = 0x0001,
};

// The stick counts as pushed past this (its full range is about +-80).
enum { N64_STICK_DEAD = 30 };

// The 256-colour VGA palette (6-bit values) as N64 16-bit colours (RGBA5551).
void n64_make_lut(const uint8_t palette[768], uint16_t lut[256]);

// A whole 320x240 frame buffer black (once per buffer: n64_blit leaves the
// bars above and below the game alone).
void n64_clear(uint16_t *out);

// The game's 320x200 picture into the middle of a 320x240 frame buffer, two
// pixels per 32-bit store. out must be 4-byte aligned (frame buffers are).
void n64_blit(const uint8_t *fb, const uint16_t lut[256], uint16_t *out);

// The controller as the game's PW_BTN_* buttons:
//   stick or D-pad: move (up also jumps, as in the original)
//   A jump, B throw, Start = Esc (the menu), Z = Enter (doors, switches, warps)
//   In menus and messages A chooses and B goes back (the core: pw_play_modal.c)
//   C-up / C-down look up / down, R = Yes, L = No (while
//   playing both are Enter too: pw_play.c), C-left = sound on/off,
//   C-right = help
// Hold L + R, then press:
//   Z       the E+L+M cheat (20 carrots and 20 vegetables, score back to 0)
//   C-down  the A+R+C cheat (a level chooser: up / down, A go, R finish
//           this level, B close)
//   C-up    the speed meter on / off (the platform's own; no game button)
// While L and R are both held, no other button counts.
uint32_t n64_buttons(uint16_t buttons, int stick_x, int stick_y);

// A PC speaker tone (a PC timer divisor, frequency 1193182 / divisor) as the
// nearest MIDI note and a pitch bend (0..16383, 8192 = none, for a bend range
// of 2 semitones). False for silence (divisor 0).
bool n64_tone_to_midi(int divisor, int *note, int *bend);

// Typing a name with the controller (the game asks Platform_GetChar for
// keys): D-pad or stick up / down changes the last letter (or starts one),
// right adds a letter, left deletes one, A or Start is Enter, B is Esc. The name
// on screen shows the letter as it changes.
typedef struct {
    int letter;          // index in the letter list of the last letter
    bool editing;        // the last letter on screen is ours to change
    int queue[8];
    int count;
} n64_picker;

void n64_picker_reset(n64_picker *p);
// Buttons newly pressed this frame (N64_* bits) become typed keys.
void n64_picker_press(n64_picker *p, uint16_t pressed);
// The next typed key (as Platform_GetChar), 0 when none.
int n64_picker_next(n64_picker *p);

// How many 120 Hz game ticks are due after one more screen refresh.
// refresh_millihz: 60000 (NTSC/MPAL) or 50000 (PAL). *accum starts at 0.
// Counted at exactly 120 Hz (the original's timer is 120.03 Hz, 0.02% faster)
// so that at 60 Hz every refresh gets exactly 2 ticks: even motion, instead
// of a 3-tick jump every 38 seconds.
int n64_ticks_due(uint32_t *accum, uint32_t refresh_millihz);

// The month (1..12) in a cartridge clock's date block: 8 packed-decimal bytes,
// second, minute, hour + 0x80, day, weekday, month, year, century. 0 when it
// isn't a sensible date (no clock, or one that was never set).
int n64_rtc_month(const uint8_t block[8]);

#endif // PW_N64_LOGIC_H
