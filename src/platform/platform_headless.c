/*
 * platform_headless.c - test platform: no window, no sound.
 * Feeds a scripted sequence of button states and writes every presented frame
 * as a PPM image, so the core can be tested on any machine (or in CI).
 *
 * Usage: pickle_headless [--viewer] PAK OUTDIR SCRIPT
 *   SCRIPT is a string of characters, one per GAME FRAME (8 timer ticks):
 *     . = nothing   L/R/U/D = arrows   J = jump   F = fire   E = enter   X = escape
 *     P = PgUp      N = PgDn
 *   A frame is written after every script step: OUTDIR/frame_0000.ppm ...
 */
#include <stdio.h>
#include <string.h>

#include "platform.h"
#include "pak_mem.h"
#include "../core/pw_game.h"

static const char *s_outdir;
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

void Platform_PlaySFX(int id)                 { (void)id; }
void Platform_PlayMusic(int id, pw_bool loop) { (void)id; (void)loop; }
void Platform_StopMusic(void)                 { }
pw_bool Platform_SaveWrite(int s, const void *b, pw_u32 l) { (void)s; (void)b; (void)l; return PW_FALSE; }
pw_u32  Platform_SaveRead(int s, void *b, pw_u32 m)        { (void)s; (void)b; (void)m; return 0; }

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
    case 'P': return PW_BTN_LOOK_UP;
    case 'N': return PW_BTN_LOOK_DOWN;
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
    if (argc > 1 && strcmp(argv[1], "--viewer") == 0) {
        pw_game_set_mode(PW_MODE_VIEWER);
        a = 2;
    }
    if (argc < a + 3) {
        fprintf(stderr, "usage: pickle_headless [--viewer] PAK OUTDIR SCRIPT\n");
        return 2;
    }
    if (!pak_open_file(argv[a])) {
        return 1;
    }
    s_outdir = argv[a + 1];
    script = argv[a + 2];
    if (!pw_game_init()) {
        fprintf(stderr, "game init failed\n");
        return 1;
    }
    n = (int)strlen(script);
    for (i = 0; i < n && !pw_game_wants_quit(); i++) {
        s_buttons = decode(script[i]);
        for (t = 0; t < 8; t++) {           /* 8 ticks = one game frame at speed 8 */
            pw_game_tick(Platform_GetInput());
        }
        pw_game_draw();
    }
    pak_close();
    printf("%d frames written to %s\n", s_frame, s_outdir);
    return 0;
}
