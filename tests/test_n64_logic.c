// test_n64_logic.c - checks of the N64 platform's portable parts on the PC:
// the ROM pak reader against the PC one (every asset, byte for byte), the
// picture conversion, the controller mapping and the tick timing; and that
// both font file layouts (pw_font.h) draw the same letters.
// Usage: test_n64_logic PAK. Prints "PASS ..." or the first failure.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pak_mem.h"
#include "pak_rom.h"
#include "n64/n64_logic.h"
#include "../core/pw_types.h"
#include "../core/pw_audio.h"
#include "../core/pw_font.h"
#include "platform.h"

static int s_failed;
static uint8_t *s_file;
static uint32_t s_file_len;

static void expect(int ok, const char *what)
{
    if (!ok && s_failed == 0) printf("FAIL  n64_logic: %s\n", what);
    if (!ok) s_failed++;
}

// a "cartridge": the pak plus padding, read only in aligned 8-byte steps
static bool rom_read(uint32_t offset, void *dst, uint32_t len)
{
    if ((offset & 7) || (len & 7) || ((uintptr_t)dst & 7)) {
        expect(0, "a ROM read is not 8-byte aligned");
        return false;
    }
    if (offset + len > s_file_len + 16) {
        expect(0, "a ROM read goes past the pak and its padding");
        return false;
    }
    memcpy(dst, s_file + offset, len);
    return true;
}

// The core's sounds read the pak the way the N64 does.
static const char *s_hidden;                   // an asset to act as missing
int Platform_AssetFind(const char *name)
{
    return s_hidden != NULL && strcmp(name, s_hidden) == 0 ? -1 : pak_rom_find(name);
}
uint32_t Platform_AssetSize(int i)            { return pak_rom_size(i); }
uint32_t Platform_LoadAsset(int i, void *dst, uint32_t max) { return pak_rom_load(i, dst, max); }
int Platform_GetMonth(void)                   { return 0; }

// The font as the release with 8 bytes per character has it must draw every
// character, the added Romanian ones too, exactly like the usual file.
static void test_small_font(void)
{
    enum { CHARS = 96, HEAD = 194 };
    static uint8_t usual[2048], small[HEAD + CHARS * 8], want[PW_SCREEN_W * PW_SCREEN_H], got[sizeof(want)];
    static pw_font f, g;
    int i = pak_find("PW1.MIS/PW1.FT0");
    if (i < 0 || pak_size(i) != HEAD + CHARS * 16) {
        return;                                 // this pak has the small one itself
    }
    pak_load(i, usual, sizeof(usual));
    memcpy(small, usual, HEAD);
    for (int c = 0; c < CHARS; c++) {
        int width = usual[2 + c], from = width / 8 + 1, to = (width + 7) / 8;
        for (int row = 0; row < 8 && (row + 1) * to <= 8; row++) {
            memcpy(small + HEAD + c * 8 + row * to, usual + HEAD + c * 16 + row * from, (size_t)to);
        }
    }
    expect(pw_font_parse(&f, usual, HEAD + CHARS * 16) && pw_font_parse(&g, small, sizeof(small)),
           "a font file is refused");
    pw_rect all = { 0, 0, PW_SCREEN_W, PW_SCREEN_H };
    int ink = 0;
    for (int c = 0x20; c < 0x80 + PW_FONT_EXTRA; c++) {
        char text[2] = { (char)c, 0 };
        memset(want, 0, sizeof(want));
        memset(got, 0, sizeof(got));
        int x1 = pw_font_draw(want, &all, &f, text, 20, 40, 1);
        int x2 = pw_font_draw(got, &all, &g, text, 20, 40, 1);
        expect(x1 == x2 && memcmp(want, got, sizeof(want)) == 0, "the small font draws a character differently");
        ink += memchr(got, 1, sizeof(got)) != NULL;
    }
    expect(ink > 90, "the small font draws too few characters");
}

// An episode whose own font is missing or unusable gets another copy.
static void test_font_fallback(void)
{
    static const char *const k_own[] = { "PW1.MIS/PW1.FT0", "PW.MIS/PW.FT0", "PW.MIS/PW.FT0" };
    static uint8_t file[PW_FONT_FILE_MAX];
    static pw_font f;
    for (int episode = 1; episode <= 3; episode++) {
        s_hidden = NULL;
        expect(pw_font_load(&f, episode, file), "an episode has no font");
        s_hidden = k_own[episode - 1];
        expect(pw_font_load(&f, episode, file) && pw_font_width(&f, "MAIN MENU") > 0,
               "no text when an episode's own font is missing");
    }
    s_hidden = NULL;
    memset(file, 0, sizeof(file));
    expect(!pw_font_parse(&f, file, sizeof(file)), "an empty font is accepted");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: test_n64_logic PAK\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) {
        printf("FAIL  n64_logic: cannot open %s\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    s_file_len = (uint32_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    s_file = calloc(1, s_file_len + 16);     // + the padding pak.s adds
    if (fread(s_file, 1, s_file_len, f) != s_file_len) return 1;
    fclose(f);

    // ---- the pak from "ROM" matches the PC reader, asset by asset
    expect(pak_open_file(argv[1]), "pak_mem can't open the pak");
    expect(pak_rom_open(rom_read, s_file_len), "pak_rom can't open the pak");
    expect(pak_rom_count() == pak_count(), "different asset counts");
    static uint8_t a[1 << 20], b[1 << 20];
    for (int i = 0; i < pak_count(); i++) {
        expect(strcmp(pak_rom_name(i), pak_name(i)) == 0, "an asset name differs");
        expect(pak_rom_find(pak_name(i)) == pak_find(pak_name(i)), "find gives another index");
        expect(pak_rom_size(i) == pak_size(i), "an asset size differs");
        uint32_t n = pak_size(i) < sizeof(a) ? pak_size(i) : sizeof(a);
        // odd destinations and lengths too, as the game's buffers can be
        memset(a, 0xAA, n + 8);
        memset(b, 0xAA, n + 8);
        uint32_t got = pak_rom_load(i, a + 3, n);
        pak_load(i, b + 3, n);
        expect(got == n && memcmp(a, b, n + 8) == 0, "an asset's bytes differ");
        if (n > 5) {
            expect(pak_rom_load(i, a + 1, n - 5) == n - 5, "a short load is not cut");
        }
    }
    expect(pak_rom_find("NO SUCH ASSET") == -1, "a missing asset is found");

    test_small_font();
    test_font_fallback();

    // ---- picture: palette to RGBA5551, black bars, pixels in place
    uint8_t pal[768];
    for (int i = 0; i < 768; i++) pal[i] = (uint8_t)(i % 64);
    pal[0] = pal[1] = pal[2] = 0;
    uint16_t lut[256];
    n64_make_lut(pal, lut);
    expect(lut[0] == 1, "black is not 0x0001");
    expect(lut[1] == ((1u << 11) | (2u << 6) | (2u << 1) | 1u), "colour 1 (3,4,5) is wrong");
    pal[21 * 3] = 63; pal[21 * 3 + 1] = 63; pal[21 * 3 + 2] = 63;
    n64_make_lut(pal, lut);
    expect(lut[21] == 0xFFFF, "white is not 0xFFFF");
    static uint8_t fb[320 * 200];
    static uint16_t out[320 * 240];
    for (int i = 0; i < 320 * 200; i++) fb[i] = (uint8_t)(i * 7);
    memset(out, 0x55, sizeof(out));
    n64_clear(out);
    memset(out + 20 * 320, 0x55, 200 * 320 * 2);   // the game area, dirty again
    n64_blit(fb, lut, out);
    int bars_black = 1, pixels_ok = 1;
    for (int y = 0; y < 240; y++) {
        for (int x = 0; x < 320; x++) {
            uint16_t v = out[y * 320 + x];
            if (y < 20 || y >= 220) bars_black &= v == 0;
            else pixels_ok &= v == lut[fb[(y - 20) * 320 + x]];
        }
    }
    expect(bars_black, "the bars above and below are not black");
    expect(pixels_ok, "a pixel is in the wrong place or colour");

    // ---- controller
    expect(n64_buttons(0, 0, 0) == 0, "nothing pressed gives a button");
    expect(n64_buttons(N64_A, 0, 0) == PW_BTN_JUMP, "A is not jump");
    expect(n64_buttons(N64_B, 0, 0) == PW_BTN_FIRE, "B is not throw");
    expect(n64_buttons(N64_START, 0, 0) == PW_BTN_ESCAPE, "Start is not Esc (the menu)");
    expect(n64_buttons(N64_Z, 0, 0) == PW_BTN_ENTER, "Z is not Enter (doors)");
    expect(n64_buttons(0, 80, 0) == PW_BTN_RIGHT && n64_buttons(0, -80, 0) == PW_BTN_LEFT,
           "the stick doesn't move left / right");
    expect(n64_buttons(0, 0, 80) == PW_BTN_UP && n64_buttons(0, 0, -80) == PW_BTN_DOWN,
           "the stick doesn't move up / down");
    expect(n64_buttons(0, 20, -20) == 0, "a resting stick moves");
    expect(n64_buttons(N64_DLEFT | N64_CUP, 0, 0) == (PW_BTN_LEFT | PW_BTN_LOOK_UP),
           "D-pad left + C-up");
    expect(n64_buttons(N64_L, 0, 0) == PW_BTN_NO && n64_buttons(N64_R, 0, 0) == PW_BTN_YES,
           "L / R alone aren't No / Yes");
    expect(n64_buttons(N64_L | N64_R | N64_Z, 0, 0) == PW_BTN_CHEAT_ELM, "L+R+Z isn't the refill");
    expect(n64_buttons(N64_L | N64_R | N64_CDOWN, 0, 0) == PW_BTN_CHEAT_ARC,
           "L+R+C-down isn't the level chooser");
    expect(n64_buttons(N64_L | N64_R | N64_CUP | N64_A, 40, 0) == 0,
           "buttons count while L+R are held");

    // ---- timing: 120 ticks a second at 60 Hz (always 2) and at 50 Hz
    for (int hz = 50; hz <= 60; hz += 10) {
        uint32_t acc = 0;
        int total = 0, most = 0;
        for (int r = 0; r < hz * 100; r++) {          // 100 seconds
            int n = n64_ticks_due(&acc, (uint32_t)hz * 1000u);
            total += n;
            if (n > most) most = n;
        }
        expect(total == 12000, "not 120 ticks a second");
        expect(most <= 3, "uneven ticks");
        if (hz == 60) expect(most == 2, "not exactly 2 ticks per refresh at 60 Hz");
    }

    // ---- speaker tones as MIDI notes
    int note, bend;
    expect(!n64_tone_to_midi(0, &note, &bend), "silence gives a note");
    expect(n64_tone_to_midi(2712, &note, &bend) && note == 69 && bend > 8100 && bend < 8300,
           "440 Hz is not A4 (note 69)");                       // 1193182 / 2712 = 439.97 Hz
    expect(n64_tone_to_midi(4560, &note, &bend) && note == 60, "261.7 Hz is not C4 (60)");
    expect(n64_tone_to_midi(1, &note, &bend) && note == 127, "the highest tone is not note 127");
    expect(n64_tone_to_midi(65535, &note, &bend) && note >= 0 && note < 20, "the lowest tone");
    int worst = 0;
    for (int d = 60; d < 65536; d++) {          // every tone from 18 Hz to 20 kHz
        n64_tone_to_midi(d, &note, &bend);
        if (bend < 8192 - 2100 || bend > 8192 + 2100) worst = 1;
    }
    expect(!worst, "a bend of more than half a semitone");

    // ---- typing a name: up, up, right, down, left, Start -> "B" + "Z" ... 
    n64_picker pk;
    n64_picker_reset(&pk);
    char typed[32] = "";
    int len = 0;
    const uint16_t presses[] = { N64_DUP, N64_DUP, N64_DRIGHT, N64_DDOWN, N64_DDOWN, N64_DRIGHT,
                                 N64_DLEFT, N64_START };
    for (size_t i = 0; i < sizeof(presses) / sizeof(presses[0]); i++) {
        n64_picker_press(&pk, presses[i]);
        int c;
        while ((c = n64_picker_next(&pk)) != 0) {
            if (c == 8) { if (len > 0) len--; }
            else if (c == 13) typed[len++] = '|';
            else typed[len++] = (char)c;
            typed[len] = '\0';
        }
    }
    // A, B; then a new A, down to space, down to 9; a new A, deleted; Enter
    expect(strcmp(typed, "B9|") == 0, "the letter picker types the wrong name");

    // ---- the cartridge's clock
    static const uint8_t k_xmas[8] = { 0x59, 0x07, 0x80 + 0x21, 0x25, 5, 0x12, 0x26, 1 };
    static const uint8_t k_july[8] = { 0x00, 0x00, 0x80, 0x01, 3, 0x07, 0x26, 1 };
    static const uint8_t k_none[8] = { 0 };
    static const uint8_t k_open[8] = { 255, 255, 255, 255, 255, 255, 255, 255 };
    static const uint8_t k_hex[8]  = { 0x00, 0x00, 0x80, 0x01, 3, 0x0C, 0x26, 1 };
    expect(n64_rtc_month(k_xmas) == 12, "25 December isn't month 12");
    expect(n64_rtc_month(k_july) == 7, "1 July isn't month 7");
    expect(n64_rtc_month(k_none) == 0 && n64_rtc_month(k_open) == 0 && n64_rtc_month(k_hex) == 0,
           "a clock that isn't there gives a month");

    // ---- recorded sounds played by the platform (pw_audio_sample_step)
    int bank = -1;
    pw_audio_external_samples(true);
    pw_audio_load(1);
    expect(pw_audio_sample_step(&bank) == -1 && bank == 0, "loading doesn't stop the sample");
    expect(pw_audio_sample_step(NULL) == 0, "a second step repeats the event");
    pw_audio_play(1);                           // X1 of PW1.MIS: 4157 samples, 0.52 s
    expect(pw_audio_sample_step(&bank) == 1 && bank == 0, "sound 1 doesn't start sample 1");
    int16_t pcm[256];
    pw_audio_render(pcm, 256, 22050);
    int loud = 0;
    for (int i = 0; i < 256; i++) loud |= pcm[i];
    expect(loud == 0, "the core mixes a sample the platform plays");
    pw_audio_play(-1);
    expect(pw_audio_sample_step(NULL) == -1, "stopping doesn't stop the sample");
    pw_audio_play(-1);
    expect(pw_audio_sample_step(NULL) == 0, "stopping twice stops twice");
    pw_audio_play(1);
    expect(pw_audio_sample_step(NULL) == 1, "sound 1 doesn't start again");
    for (int t = 0; t < 70; t++) pw_audio_sample_step(NULL);   // 0.58 s: it's over
    pw_audio_play(-1);
    expect(pw_audio_sample_step(NULL) == 0, "a sample doesn't end on its own");
    pw_audio_play(1);
    pw_audio_sample_step(NULL);
    pw_audio_enable(false);
    expect(pw_audio_sample_step(NULL) == -1, "sound off doesn't stop the sample");
    pw_audio_enable(true);
    pw_audio_load(2);
    pw_audio_sample_step(NULL);
    pw_audio_play(1);
    expect(pw_audio_sample_step(&bank) == 1 && bank == 1, "episode 2 doesn't use its samples");
    pw_audio_play(30);                          // no such sound: nothing
    expect(pw_audio_sample_step(NULL) == 0, "a sound with no sample starts one");

    if (s_failed == 0) printf("PASS  n64_logic: all checks (%d assets read as from ROM)\n", pak_count());
    return s_failed == 0 ? 0 : 1;
}
