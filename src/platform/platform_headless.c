/*
 * platform_headless.c - test platform: no window, no sound.
 * Feeds a scripted sequence of button states and writes every presented frame
 * as a PPM image, so the core can be tested on any machine (or in CI).
 *
 * Usage: pickle_headless [--viewer] PAK OUTDIR SCRIPT
 *   SCRIPT is a string of characters, one per GAME FRAME (8 timer ticks):
 *     . = nothing   L/R/U/D = arrows   J = jump   F = fire   E = enter   X = escape
 *     P = PgUp      N = PgDn
 *     #ENN = play cinematic PWe.CNN   %ENN = play demo PWe.RNN   --trace prints the game state every frame
 *     g = give one key of each colour       p = start every moving platform
 *     {ABC} = hold keys A, B, C (scan codes) for one frame
 *     a/b = PW3 final red button 0/1   c = break the PW3 machine   k = die
 *     [ / ] = the --debug level-skip keys (F9 / F10)   "text" = type text
 *     o = stand on a moving platform   m = hit every monster   t = take every pickup
 *     x / v = go to the exit (near / far corner)   w = every SaladShooter
 *   A frame is written after every script step: OUTDIR/frame_0000.ppm ...
 *   --hash: instead of images, print "H <frame> <checksum>" for every frame,
 *   "A <checksum>" of the sound and music made during it, and
 *   "C <checksum>" for every window caption (tools/check.py compares these with
 *   a recording, so nothing from the game itself ends up in the test files).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "pw_play.h"
#include "pak_mem.h"
#include "../core/pw_game.h"
#include "../core/pw_audio.h"
#include "../core/pw_arena.h"
#include "../core/pw_music.h"
#include "save_image.h"

static const char *s_outdir;
static int s_trace;                     /* --trace: print pw_play_debug_state each frame */
static int s_hash;                      /* --hash: print frame checksums, write no images */
static int s_no_keyboard;
static int s_mem;                       /* --mem: print the arena's peak use */
static int s_month;                     /* 0: no clock, as on the N64 */
static uint32_t s_seed;

void Platform_MusicSong(const char *name, int seq)
{
    (void)name;
    (void)seq;
}

void Platform_MusicVolume(int percent) { (void)percent; }
void Platform_StretchScreen(bool on) { (void)on; }

bool Platform_HasKeyboard(void)
{
    return !s_no_keyboard;
}

int Platform_GetMonth(void) { return s_month; }
uint32_t Platform_Seed(void) { return s_seed; }
static int s_frame;
static uint32_t s_buttons;

int Platform_TicksDue(void) { return 1; }

/* FNV-1a, 32 bit */
static uint32_t fnv(uint32_t h, const uint8_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

void Platform_Present(const uint8_t *fb, const uint8_t *palette)
{
    char path[512];
    FILE *f;
    int i;
    uint8_t c;
    uint8_t rgb[3];

    if (s_hash) {
        uint32_t h = fnv(2166136261u, fb, PW_SCREEN_W * PW_SCREEN_H);
        h = fnv(h, palette, PW_PALETTE_BYTES);
        printf("H %d %08lx\n", s_frame++, (unsigned long)h);
        return;
    }
    sprintf(path, "%s/frame_%04d.ppm", s_outdir, s_frame++);
    f = fopen(path, "wb");
    if (!f) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", PW_SCREEN_W, PW_SCREEN_H);
    for (i = 0; i < PW_SCREEN_W * PW_SCREEN_H; i++) {
        c = fb[i];
        rgb[0] = (uint8_t)(((palette[c * 3 + 0] & 63) << 2) | ((palette[c * 3 + 0] & 63) >> 4));
        rgb[1] = (uint8_t)(((palette[c * 3 + 1] & 63) << 2) | ((palette[c * 3 + 1] & 63) >> 4));
        rgb[2] = (uint8_t)(((palette[c * 3 + 2] & 63) << 2) | ((palette[c * 3 + 2] & 63) >> 4));
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

void Platform_SetCaption(const char *text)
{
    if (s_hash) {
        printf("C %08lx\n", (unsigned long)fnv(2166136261u, (const uint8_t *)text, (uint32_t)strlen(text)));
    } else {
        printf("caption: %s\n", text);
    }
}
uint32_t Platform_GetInput(void) { return s_buttons; }
bool Platform_ShouldQuit(void) { return false; }

int Platform_AssetCount(void)                 { return pak_count(); }
const char *Platform_AssetName(int i)         { return pak_name(i); }
int Platform_AssetFind(const char *name)      { return pak_find(name); }
uint32_t Platform_AssetSize(int i)              { return pak_size(i); }
uint32_t Platform_LoadAsset(int i, void *dst, uint32_t max) { return pak_load(i, dst, max); }

static uint32_t s_sound_hash = 2166136261u;              /* --hash: sound samples and MIDI messages this frame */

void Platform_AudioLock(bool lock)          { (void)lock; }
static int s_midi_log = -1;                 /* --music: print every MIDI message with its tick */
void Platform_MidiOut(uint32_t msg)
{
    if (s_midi_log >= 0) {
        printf("%d %02lx%02lx%02lx\n", s_midi_log, (unsigned long)(msg & 0xFF),
               (unsigned long)((msg >> 8) & 0xFF), (unsigned long)((msg >> 16) & 0xFF));
        return;
    }
    uint8_t b[4] = { (uint8_t)msg, (uint8_t)(msg >> 8), (uint8_t)(msg >> 16), 0xAA };
    s_sound_hash = fnv(s_sound_hash, b, 4);
}
/* files go to the frame output folder, so tests stay self-contained */
static const char *s_out_dir = ".";
static char s_typed[64];
static int  s_typed_pos;

static void file_path(const char *name, char *out, size_t max)
{
    out[0] = '\0';
    strncat(out, s_out_dir, max - 1);
    strncat(out, "/", max - strlen(out) - 1);
    strncat(out, name, max - strlen(out) - 1);
}

/* --eeprom: saves go into one 2 KB image (as on the N64), kept in OUTDIR/EEPROM.BIN */
static int s_eeprom;
static uint8_t s_image[SAVE_IMAGE_BYTES];

static void eeprom_open(void)
{
    char path[512];
    FILE *f;

    file_path("EEPROM.BIN", path, sizeof(path));
    f = fopen(path, "rb");
    if (f == NULL || fread(s_image, 1, sizeof(s_image), f) != sizeof(s_image)) {
        save_image_blank(s_image);           /* a new cartridge */
    } else {
        save_image_check(s_image);
    }
    if (f != NULL) fclose(f);
}

bool Platform_FileWrite(const char *name, const void *buf, uint32_t len)
{
    char path[512];
    FILE *f;

    if (s_eeprom) {
        if (!save_image_write(s_image, name, buf, len, NULL, NULL)) return false;
        file_path("EEPROM.BIN", path, sizeof(path));
        f = fopen(path, "wb");
        if (f == NULL) return false;
        fwrite(s_image, 1, sizeof(s_image), f);
        fclose(f);
        return true;
    }

    file_path(name, path, sizeof(path));
    f = fopen(path, "wb");
    if (f == NULL) return false;
    fwrite(buf, 1, len, f);
    fclose(f);
    return true;
}

uint32_t Platform_FileRead(const char *name, void *buf, uint32_t max_len)
{
    char path[512];
    FILE *f;
    size_t n;

    if (s_eeprom) return save_image_read(s_image, name, buf, max_len);

    file_path(name, path, sizeof(path));
    f = fopen(path, "rb");
    if (f == NULL) return 0;
    n = fread(buf, 1, max_len, f);
    fclose(f);
    return (uint32_t)n;
}

/* script character '~' types the next char of PW_TYPE (env), then Enter */
int Platform_GetChar(void)
{
    int c = s_typed[s_typed_pos];

    if (c != 0) s_typed_pos++;
    return c;
}

/* raw keys: {ABC} in the script holds these keys for one frame and queues
 * them as key presses (letters, digits, '<' '>' '^' 'v' = arrows, '_' = Space) */
static int s_held[16];
static int s_nheld;
static int s_scanq[16];
static int s_nscanq;

static int scan_of(char ch)
{
    static const unsigned char k_letters[26] = {
        0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
        0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C
    };
    if (ch >= 'A' && ch <= 'Z') return k_letters[ch - 'A'];
    if (ch >= 'a' && ch <= 'z') return k_letters[ch - 'a'];
    if (ch >= '1' && ch <= '9') return 0x02 + (ch - '1');
    if (ch == '0') return 0x0B;
    if (ch == '<') return 0x4B;
    if (ch == '>') return 0x4D;
    if (ch == '^') return 0x48;
    if (ch == 'v') return 0x50;
    if (ch == '_') return 0x39;
    return 0;
}

bool Platform_KeyHeld(int scan)
{
    int i;
    for (i = 0; i < s_nheld; i++) if (s_held[i] == scan) return true;
    return false;
}

int Platform_GetScan(void)
{
    int c;
    int i;

    if (s_nscanq == 0) return 0;
    c = s_scanq[0];
    for (i = 1; i < s_nscanq; i++) s_scanq[i - 1] = s_scanq[i];
    s_nscanq--;
    return c;
}

uint32_t Platform_Joystick(void) { return 0; }

static uint32_t decode(char ch)
{
    switch (ch) {
    case 'L': return PW_BTN_LEFT;
    case 'R': return PW_BTN_RIGHT;
    case 'U': return PW_BTN_UP;
    case 'D': return PW_BTN_DOWN;
    case 'J': return PW_BTN_JUMP;
    case 'F': return PW_BTN_FIRE;
    case 'E': return PW_BTN_ENTER;
    case 'X': return PW_BTN_ESCAPE;
    case 'Q': return PW_BTN_QUIT;
    case 'P': return PW_BTN_LOOK_UP;
    case 'N': return PW_BTN_LOOK_DOWN;
    case 'y': return PW_BTN_YES;
    case 'n': return PW_BTN_NO;
    case 's': return PW_BTN_SOUND;
    case 'h': return PW_BTN_HELP;
    case '+': return PW_BTN_FASTER;
    case '-': return PW_BTN_SLOWER;
    case '[': return PW_BTN_DEBUG_PREV;
    case ']': return PW_BTN_DEBUG_NEXT;
    case 'G': return PW_BTN_CHEAT_ELM;
    case 'C': return PW_BTN_CHEAT_ARC;
    default:  return 0;
    }
}

int main(int argc, char **argv)
{
    const char *script;
    int i;
    int t;
    int n;
    int a;

    if (argc == 6 && strcmp(argv[1], "--music") == 0) {
        /* --music PAK NAME SEQ TICKS: play one song and print its MIDI messages
         * (tools/check.py compares them with tools/xmi2mid.py) */
        char mis[32] = "";
        const char *slash = strchr(argv[3], '/');
        int ticks = atoi(argv[5]);
        if (!pak_open_file(argv[2]) || slash == NULL || slash - argv[3] >= (long)sizeof(mis) || slash[1] != 'M') return 1;
        memcpy(mis, argv[3], (size_t)(slash - argv[3]));
        if (!pw_music_play(mis, atoi(slash + 2), atoi(argv[4]))) return 1;
        for (s_midi_log = 0; s_midi_log < ticks; s_midi_log++) pw_music_tick();
        return 0;
    }
    a = 1;
    pw_play_set_intro(false);
    for (;;) {
        if (argc > a && strcmp(argv[a], "--viewer") == 0) {
            pw_game_set_mode(PW_MODE_VIEWER);
            a++;
        } else if (argc > a + 1 && strcmp(argv[a], "--festive") == 0) {
            s_month = 12;                       /* --festive SEED: 0 = hat, 1 = Santa */
            s_seed = (uint32_t)atoi(argv[a + 1]);
            a += 2;
        } else if (argc > a && strcmp(argv[a], "--trace") == 0) {
            s_trace = 1;
            a++;
        } else if (argc > a && strcmp(argv[a], "--hash") == 0) {
            s_hash = 1;
            a++;
        } else if (argc > a && strcmp(argv[a], "--mem") == 0) {
            s_mem = 1;                          /* print the arena's peak use at the end (stderr) */
            a++;
        } else if (argc > a && strcmp(argv[a], "--no-keyboard") == 0) {
            s_no_keyboard = 1;                  /* like the N64: menus without the keyboard rows */
            a++;
        } else if (argc > a && strcmp(argv[a], "--eeprom") == 0) {
            s_eeprom = 1;                       /* saves in one 2 KB image, as on the N64 */
            a++;
        } else if (argc > a && strcmp(argv[a], "--intro") == 0) {
            pw_play_set_intro(true);
            a++;
        } else {
            break;
        }
    }
    if (argc < a + 3) {
        fprintf(stderr, "usage: pickle_headless [--viewer] [--intro] [--trace] [--hash] [--mem] [--eeprom] [--festive 0|1] PAK OUTDIR SCRIPT\n");
        return 2;
    }
    if (!pak_open_file(argv[a])) {
        return 1;
    }
    s_outdir = argv[a + 1];
    s_out_dir = s_outdir;
    script = argv[a + 2];
    if (s_eeprom) eeprom_open();
    if (!pw_game_init()) {
        fprintf(stderr, "game init failed\n");
        return 1;
    }
    n = (int)strlen(script);
    for (i = 0; i < n && !pw_game_wants_quit(); i++) {
        s_nheld = 0;
        if (script[i] == '{') {
            for (i++; i < n && script[i] != '}'; i++) {
                int sc = scan_of(script[i]);
                if (sc != 0 && s_nheld < 16) s_held[s_nheld++] = sc;
                if (sc != 0 && s_nscanq < 16) s_scanq[s_nscanq++] = sc;
            }
            s_buttons = 0;
        } else if (script[i] == '"') {
            /* "text" = type these characters, then Enter */
            int k = 0;
            for (i++; i < n && script[i] != '"' && k < 60; i++) s_typed[k++] = script[i];
            s_typed[k++] = 13;
            s_typed[k] = 0;
            s_typed_pos = 0;
            s_buttons = 0;
        } else if (script[i] == '#') {
            /* #ENN = play cinematic C<NN> of episode E */
            int ep = 1;
            int cn = 0;
            if (i + 3 < n) {
                ep = script[i + 1] - '0';
                cn = (script[i + 2] - '0') * 10 + (script[i + 3] - '0');
                i += 3;
            }
            pw_play_debug_post(-500 - (ep * 20 + cn));
            s_buttons = 0;
        } else if (script[i] == '%') {
            /* %ENN = play demo PWe.RNN (episode digit, two-digit number) */
            int ep = 1;
            int dn = 0;
            if (i + 3 < n) {
                ep = script[i + 1] - '0';
                dn = (script[i + 2] - '0') * 10 + (script[i + 3] - '0');
                i += 3;
            }
            pw_play_debug_post(-300 - (ep * 20 + dn));
            s_buttons = 0;
        } else if (script[i] == '@') {
            /* @NN = jump to level NN (two digits) */
            int lv = 0;
            if (i + 2 < n) { lv = (script[i + 1] - '0') * 10 + (script[i + 2] - '0'); i += 2; }
            pw_play_debug_post(-200 - lv);
            s_buttons = 0;
        } else if (script[i] == 'z') {           /* z = tile sheet on/off */
            pw_play_debug_post(-92);
            s_buttons = 0;
        } else if (script[i] == 'p') {           /* p = start every moving platform */
            pw_play_debug_post(-91);
            s_buttons = 0;
        } else if (strchr("omtxvw", script[i]) != NULL) {
            /* o = stand on a moving platform, m = hit every monster, t = take every
             * pickup, x / v = the exit's near / far corner, w = every SaladShooter */
            static const char k_ch[] = "omtxvw";
            static const int k_msg[] = { -90, -89, -88, -87, -86, -85 };
            pw_play_debug_post(k_msg[strchr(k_ch, script[i]) - k_ch]);
            s_buttons = 0;
        } else if (script[i] == 'g') {           /* g = one key of each colour */
            pw_play_debug_post(-93);
            s_buttons = 0;
        } else if (script[i] == 'a' || script[i] == 'b' || script[i] == 'c' || script[i] == 'k') {
            /* a/b = PW3 final red button 0/1, c = break the machine, k = die */
            pw_play_debug_post(script[i] == 'a' ? -97 : script[i] == 'b' ? -96 :
                               script[i] == 'c' ? -95 : -94);
            s_buttons = 0;
        } else if (script[i] >= '1' && script[i] <= '9') {
            static const int k_dbg[9] = { -1, -2, -3, -10, -11, -13, -16, -99, -98 };
            pw_play_debug_post(k_dbg[script[i] - '1']);
            s_buttons = 0;
        } else {
            s_buttons = decode(script[i]);
        }
        for (t = 0; t < 8; t++) {           /* 8 ticks = one game frame at speed 8 */
            pw_game_tick(Platform_GetInput());
        }
        pw_game_draw();
        if (s_hash) {
            /* one game frame of sound: 8 ticks of 120 Hz at 22050 samples a second */
            static int16_t samples[1470];
            static uint8_t le[1470 * 2];        /* little-endian, so any machine gives the same hash */
            int k;
            pw_audio_render(samples, 1470, 22050);
            for (k = 0; k < 1470; k++) {
                le[k * 2] = (uint8_t)((uint16_t)samples[k] & 0xFF);
                le[k * 2 + 1] = (uint8_t)((uint16_t)samples[k] >> 8);
            }
            s_sound_hash = fnv(s_sound_hash, le, sizeof(le));
            printf("A %08lx\n", (unsigned long)s_sound_hash);
            s_sound_hash = 2166136261u;
        }
        if (s_trace) {
            char line[160];
            pw_play_debug_state(line, sizeof(line));
            printf("T %s\n", line);
        }
    }
    pak_close();
    if (s_mem) {
        fprintf(stderr, "arena peak %lu of %lu bytes\n", (unsigned long)pw_arena_peak(),
                (unsigned long)PW_ARENA_SIZE);
    }
    if (s_hash) {
        printf("END %d frames\n", s_frame);
    } else {
        printf("%d frames written to %s\n", s_frame, s_outdir);
    }
    return 0;
}
