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
 *     g = give one key of each colour
 *     {ABC} = hold keys A, B, C (scan codes) for one frame
 *     a/b = PW3 final red button 0/1   c = break the PW3 machine   k = die
 *   A frame is written after every script step: OUTDIR/frame_0000.ppm ...
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "pw_play.h"
#include "pak_mem.h"
#include "../core/pw_game.h"

static const char *s_outdir;
static int s_trace;                     /* --trace: print pw_play_debug_state each frame */
static int s_month;                     /* 0: no clock, as on the N64 */
static pw_u32 s_seed;

int Platform_GetMonth(void) { return s_month; }
pw_u32 Platform_Seed(void) { return s_seed; }
static int s_frame;
static pw_u32 s_buttons;

int Platform_TicksDue(void) { return 1; }

void Platform_Present(const pw_u8 *fb, const pw_u8 *palette)
{
    char path[512];
    FILE *f;
    int i;
    pw_u8 c;
    pw_u8 rgb[3];

    sprintf(path, "%s/frame_%04d.ppm", s_outdir, s_frame++);
    f = fopen(path, "wb");
    if (!f) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", PW_SCREEN_W, PW_SCREEN_H);
    for (i = 0; i < PW_SCREEN_W * PW_SCREEN_H; i++) {
        c = fb[i];
        rgb[0] = (pw_u8)(((palette[c * 3 + 0] & 63) << 2) | ((palette[c * 3 + 0] & 63) >> 4));
        rgb[1] = (pw_u8)(((palette[c * 3 + 1] & 63) << 2) | ((palette[c * 3 + 1] & 63) >> 4));
        rgb[2] = (pw_u8)(((palette[c * 3 + 2] & 63) << 2) | ((palette[c * 3 + 2] & 63) >> 4));
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

void Platform_SetCaption(const char *text) { printf("caption: %s\n", text); }
pw_u32 Platform_GetInput(void) { return s_buttons; }
pw_bool Platform_ShouldQuit(void) { return PW_FALSE; }

int Platform_AssetCount(void)                 { return pak_count(); }
const char *Platform_AssetName(int i)         { return pak_name(i); }
int Platform_AssetFind(const char *name)      { return pak_find(name); }
pw_u32 Platform_AssetSize(int i)              { return pak_size(i); }
pw_u32 Platform_LoadAsset(int i, void *dst, pw_u32 max) { return pak_load(i, dst, max); }

void Platform_AudioLock(pw_bool lock)          { (void)lock; }
void Platform_MidiOut(pw_u32 msg)              { (void)msg; }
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

pw_bool Platform_FileWrite(const char *name, const void *buf, pw_u32 len)
{
    char path[512];
    FILE *f;

    file_path(name, path, sizeof(path));
    f = fopen(path, "wb");
    if (f == NULL) return PW_FALSE;
    fwrite(buf, 1, len, f);
    fclose(f);
    return PW_TRUE;
}

pw_u32 Platform_FileRead(const char *name, void *buf, pw_u32 max_len)
{
    char path[512];
    FILE *f;
    size_t n;

    file_path(name, path, sizeof(path));
    f = fopen(path, "rb");
    if (f == NULL) return 0;
    n = fread(buf, 1, max_len, f);
    fclose(f);
    return (pw_u32)n;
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

pw_bool Platform_KeyHeld(int scan)
{
    int i;
    for (i = 0; i < s_nheld; i++) if (s_held[i] == scan) return PW_TRUE;
    return PW_FALSE;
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

pw_u32 Platform_Joystick(void) { return 0; }

static pw_u32 decode(char ch)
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

    a = 1;
    pw_play_set_intro(PW_FALSE);
    for (;;) {
        if (argc > a && strcmp(argv[a], "--viewer") == 0) {
            pw_game_set_mode(PW_MODE_VIEWER);
            a++;
        } else if (argc > a + 1 && strcmp(argv[a], "--festive") == 0) {
            s_month = 12;                       /* --festive SEED: 0 = hat, 1 = Santa */
            s_seed = (pw_u32)atoi(argv[a + 1]);
            a += 2;
        } else if (argc > a && strcmp(argv[a], "--trace") == 0) {
            s_trace = 1;
            a++;
        } else if (argc > a && strcmp(argv[a], "--intro") == 0) {
            pw_play_set_intro(PW_TRUE);
            a++;
        } else {
            break;
        }
    }
    if (argc < a + 3) {
        fprintf(stderr, "usage: pickle_headless [--viewer] [--intro] [--trace] [--festive 0|1] PAK OUTDIR SCRIPT\n");
        return 2;
    }
    if (!pak_open_file(argv[a])) {
        return 1;
    }
    s_outdir = argv[a + 1];
    s_out_dir = s_outdir;
    script = argv[a + 2];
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
        if (s_trace) {
            char line[160];
            pw_play_debug_state(line, sizeof(line));
            printf("T %s\n", line);
        }
    }
    pak_close();
    printf("%d frames written to %s\n", s_frame, s_outdir);
    return 0;
}
