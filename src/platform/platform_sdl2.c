/*
 * platform_sdl2.c - Windows / macOS / Linux platform layer (SDL2).
 *
 * Usage: pickle [--viewer] [path/to/pw.pak]
 * Default pack locations tried: data/pw.pak, then next to / above the exe.
 */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <string.h>

#include "platform.h"
#include "pak_mem.h"
#include "../core/pw_game.h"

static SDL_Window   *s_window;
static SDL_Renderer *s_renderer;
static SDL_Texture  *s_texture;
static pw_bool       s_quit;
static Uint64        s_last_counter;
static double        s_tick_accum;

/* ---------------------------------------------------------------- timing */

int Platform_TicksDue(void)
{
    Uint64 now;
    double dt;
    int n;

    now = SDL_GetPerformanceCounter();
    dt = (double)(now - s_last_counter) / (double)SDL_GetPerformanceFrequency();
    s_last_counter = now;
    s_tick_accum += dt * PW_TICK_HZ;
    n = (int)s_tick_accum;
    s_tick_accum -= n;
    if (n > 60) {         /* don't spiral after a stall (window drag, breakpoint) */
        n = 60;
    }
    return n;
}

/* ----------------------------------------------------------------- video */

void Platform_Present(const pw_u8 *fb, const pw_u8 *palette)
{
    Uint32 lut[256];
    void *pixels;
    int pitch;
    int i;
    int y;
    int x;
    Uint32 *row;
    pw_u8 r;
    pw_u8 g;
    pw_u8 b;

    /* 6-bit VGA DAC values -> 8-bit, the way VGA hardware scales them */
    for (i = 0; i < 256; i++) {
        r = (pw_u8)(palette[i * 3 + 0] & 63);
        g = (pw_u8)(palette[i * 3 + 1] & 63);
        b = (pw_u8)(palette[i * 3 + 2] & 63);
        lut[i] = 0xFF000000u |
                 ((Uint32)((r << 2) | (r >> 4)) << 16) |
                 ((Uint32)((g << 2) | (g >> 4)) << 8) |
                 (Uint32)((b << 2) | (b >> 4));
    }

    if (SDL_LockTexture(s_texture, NULL, &pixels, &pitch) == 0) {
        for (y = 0; y < PW_SCREEN_H; y++) {
            row = (Uint32 *)((Uint8 *)pixels + y * pitch);
            for (x = 0; x < PW_SCREEN_W; x++) {
                row[x] = lut[fb[y * PW_SCREEN_W + x]];
            }
        }
        SDL_UnlockTexture(s_texture);
    }
    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    /* 320x200 shown at 4:3 like on a CRT (logical size 320x240) */
    SDL_RenderCopy(s_renderer, s_texture, NULL, NULL);
    SDL_RenderPresent(s_renderer);
}

void Platform_SetCaption(const char *text)
{
    SDL_SetWindowTitle(s_window, text);
}

/* ----------------------------------------------------------------- input */

static void pump_events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            s_quit = PW_TRUE;
        }
    }
}

pw_u32 Platform_GetInput(void)
{
    const Uint8 *k;
    pw_u32 b;

    pump_events();
    k = SDL_GetKeyboardState(NULL);
    b = 0;
    if (k[SDL_SCANCODE_LEFT])     b |= PW_BTN_LEFT;
    if (k[SDL_SCANCODE_RIGHT])    b |= PW_BTN_RIGHT;
    if (k[SDL_SCANCODE_UP])       b |= PW_BTN_UP;
    if (k[SDL_SCANCODE_DOWN])     b |= PW_BTN_DOWN;
    if (k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL]) b |= PW_BTN_JUMP;
    if (k[SDL_SCANCODE_LALT] || k[SDL_SCANCODE_RALT] || k[SDL_SCANCODE_SPACE]) b |= PW_BTN_FIRE;
    if (k[SDL_SCANCODE_PAGEUP])   b |= PW_BTN_LOOK_UP;
    if (k[SDL_SCANCODE_PAGEDOWN]) b |= PW_BTN_LOOK_DOWN;
    if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER]) b |= PW_BTN_ENTER;
    if (k[SDL_SCANCODE_ESCAPE])   b |= PW_BTN_ESCAPE;
    if (k[SDL_SCANCODE_S])        b |= PW_BTN_SOUND;
    return b;
}

pw_bool Platform_ShouldQuit(void)
{
    return s_quit;
}

/* ---------------------------------------------------------------- assets */

int Platform_AssetCount(void)                 { return pak_count(); }
const char *Platform_AssetName(int i)         { return pak_name(i); }
int Platform_AssetFind(const char *name)      { return pak_find(name); }
pw_u32 Platform_AssetSize(int i)              { return pak_size(i); }
pw_u32 Platform_LoadAsset(int i, void *dst, pw_u32 max) { return pak_load(i, dst, max); }

/* ------------------------------------------------------- audio / saves (TODO) */

void Platform_PlaySFX(int id)                 { (void)id; }
void Platform_PlayMusic(int id, pw_bool loop) { (void)id; (void)loop; }
void Platform_StopMusic(void)                 { }

pw_bool Platform_SaveWrite(int slot, const void *buf, pw_u32 len)
{
    (void)slot; (void)buf; (void)len;
    return PW_FALSE;
}

pw_u32 Platform_SaveRead(int slot, void *buf, pw_u32 max_len)
{
    (void)slot; (void)buf; (void)max_len;
    return 0;
}

/* ------------------------------------------------------------------ main */

static pw_bool open_pak(const char *given)
{
    char path[1024];
    char *base;
    const char *tries[3];
    int i;

    if (given != NULL) {
        return pak_open_file(given);
    }
    tries[0] = "data/pw.pak";
    tries[1] = "../data/pw.pak";
    tries[2] = "../../data/pw.pak";
    for (i = 0; i < 3; i++) {
        FILE *f = fopen(tries[i], "rb");
        if (f) {
            fclose(f);
            return pak_open_file(tries[i]);
        }
    }
    base = SDL_GetBasePath();
    if (base) {
        for (i = 0; i < 3; i++) {
            SDL_snprintf(path, sizeof(path), "%s%s", base, tries[i]);
            {
                FILE *f = fopen(path, "rb");
                if (f) {
                    fclose(f);
                    SDL_free(base);
                    return pak_open_file(path);
                }
            }
        }
        SDL_free(base);
    }
    return pak_open_file("data/pw.pak");   /* prints the help message */
}

int main(int argc, char **argv)
{
    int ticks;
    int i;
    const char *pak;

    SDL_SetMainReady();
    pak = NULL;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--viewer") == 0) {
            pw_game_set_mode(PW_MODE_VIEWER);
        } else {
            pak = argv[i];
        }
    }
    if (!open_pak(pak)) {
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");   /* sharp pixels */
    s_window = SDL_CreateWindow("Pickle Wars", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                960, 720, SDL_WINDOW_RESIZABLE);
    s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!s_window || !s_renderer) {
        fprintf(stderr, "SDL window/renderer failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_RenderSetLogicalSize(s_renderer, 320, 240);
    s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, PW_SCREEN_W, PW_SCREEN_H);

    if (!pw_game_init()) {
        fprintf(stderr, "Game init failed (pack has no screens or palettes?)\n");
        return 1;
    }

    s_last_counter = SDL_GetPerformanceCounter();
    while (!s_quit && !pw_game_wants_quit()) {
        pw_u32 buttons = Platform_GetInput();
        ticks = Platform_TicksDue();
        while (ticks-- > 0) {
            pw_game_tick(buttons);
        }
        pw_game_draw();
        if (!(SDL_GetWindowFlags(s_window) & SDL_WINDOW_SHOWN)) {
            SDL_Delay(10);
        }
    }

    SDL_DestroyTexture(s_texture);
    SDL_DestroyRenderer(s_renderer);
    SDL_DestroyWindow(s_window);
    SDL_Quit();
    pak_close();
    return 0;
}
