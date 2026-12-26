/*
 * platform_sdl2.c - Windows / macOS / Linux platform layer (SDL2).
 *
 * Usage: pickle [--viewer] [--debug] [--festive | --no-festive] [--midi] [path/to/pw.pak]
 *   --debug: F9 / F10 jump to the level before / after (instead of help)
 *   --midi: music through Windows' MIDI synth, not the SoundFont
 * Default pack locations tried: data/pw.pak, then next to / above the exe.
 */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "platform.h"
#include "pak_mem.h"
#include "../core/pw_game.h"
#include "../core/pw_audio.h"

/* SoundFont music (TinySoundFont, MIT licence, src/platform/third_party) */
#define TSF_IMPLEMENTATION
#include "third_party/tsf.h"

static SDL_Window   *s_window;
static SDL_Renderer *s_renderer;
static SDL_Texture  *s_texture;
static bool       s_quit;
static bool       s_debug;        /* --debug: F9 / F10 skip levels */
static Uint64        s_last_counter;
static double        s_tick_accum;
static SDL_AudioDeviceID s_audio;
static tsf          *s_sf;          /* the SoundFont synth, NULL: Windows' MIDI synth */
static bool          s_no_soundfont;    /* --midi */
static int           s_audio_rate;
static int           s_music_volume = 100;  /* percent */
static const float   k_sf_gain = 0.70795f;  /* the SoundFont at 100%: -3 dB */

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

void Platform_Present(const uint8_t *fb, const uint8_t *palette)
{
    Uint32 lut[256];
    void *pixels;
    int pitch;
    int i;
    int y;
    int x;
    Uint32 *row;
    uint8_t r;
    uint8_t g;
    uint8_t b;

    /* 6-bit VGA DAC values -> 8-bit, the way VGA hardware scales them */
    for (i = 0; i < 256; i++) {
        r = (uint8_t)(palette[i * 3 + 0] & 63);
        g = (uint8_t)(palette[i * 3 + 1] & 63);
        b = (uint8_t)(palette[i * 3 + 2] & 63);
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

/* typed characters for name entry */
static int s_chars[32];
static int s_nchars;
static int s_scans[16];                 /* key-down scan codes (PC set 1) */
static int s_nscans;
static SDL_GameController *s_pad;
static SDL_Joystick *s_joy;             /* a joystick SDL doesn't know as a controller */

/* SDL (USB HID) scancode -> PC set-1 scan code, the codes the original's key
 * table uses; 0 for keys the PC keyboard of 1993 doesn't have. */
static int pc_scan(SDL_Scancode sc)
{
    static const unsigned char k_letters[26] = {      /* A..Z */
        0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
        0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C
    };
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return k_letters[sc - SDL_SCANCODE_A];
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0) return 0x02 + (sc - SDL_SCANCODE_1);
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F10) return 0x3B + (sc - SDL_SCANCODE_F1);
    switch (sc) {
    case SDL_SCANCODE_ESCAPE:       return 0x01;
    case SDL_SCANCODE_MINUS:        return 0x0C;
    case SDL_SCANCODE_EQUALS:       return 0x0D;
    case SDL_SCANCODE_BACKSPACE:    return 0x0E;
    case SDL_SCANCODE_TAB:          return 0x0F;
    case SDL_SCANCODE_LEFTBRACKET:  return 0x1A;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1B;
    case SDL_SCANCODE_RETURN:       return 0x1C;
    case SDL_SCANCODE_KP_ENTER:     return 0x1C;
    case SDL_SCANCODE_LCTRL:        return 0x1D;
    case SDL_SCANCODE_RCTRL:        return 0x1D;
    case SDL_SCANCODE_SEMICOLON:    return 0x27;
    case SDL_SCANCODE_APOSTROPHE:   return 0x28;
    case SDL_SCANCODE_GRAVE:        return 0x29;
    case SDL_SCANCODE_LSHIFT:       return 0x2A;
    case SDL_SCANCODE_BACKSLASH:    return 0x2B;
    case SDL_SCANCODE_COMMA:        return 0x33;
    case SDL_SCANCODE_PERIOD:       return 0x34;
    case SDL_SCANCODE_SLASH:        return 0x35;
    case SDL_SCANCODE_RSHIFT:       return 0x36;
    case SDL_SCANCODE_KP_MULTIPLY:  return 0x37;
    case SDL_SCANCODE_LALT:         return 0x38;
    case SDL_SCANCODE_RALT:         return 0x38;
    case SDL_SCANCODE_SPACE:        return 0x39;
    case SDL_SCANCODE_CAPSLOCK:     return 0x3A;
    case SDL_SCANCODE_NUMLOCKCLEAR: return 0x45;
    case SDL_SCANCODE_SCROLLLOCK:   return 0x46;
    case SDL_SCANCODE_HOME:         return 0x47;
    case SDL_SCANCODE_KP_7:         return 0x47;
    case SDL_SCANCODE_UP:           return 0x48;
    case SDL_SCANCODE_KP_8:         return 0x48;
    case SDL_SCANCODE_PAGEUP:       return 0x49;
    case SDL_SCANCODE_KP_9:         return 0x49;
    case SDL_SCANCODE_KP_MINUS:     return 0x4A;
    case SDL_SCANCODE_LEFT:         return 0x4B;
    case SDL_SCANCODE_KP_4:         return 0x4B;
    case SDL_SCANCODE_KP_5:         return 0x4C;
    case SDL_SCANCODE_RIGHT:        return 0x4D;
    case SDL_SCANCODE_KP_6:         return 0x4D;
    case SDL_SCANCODE_KP_PLUS:      return 0x4E;
    case SDL_SCANCODE_END:          return 0x4F;
    case SDL_SCANCODE_KP_1:         return 0x4F;
    case SDL_SCANCODE_DOWN:         return 0x50;
    case SDL_SCANCODE_KP_2:         return 0x50;
    case SDL_SCANCODE_PAGEDOWN:     return 0x51;
    case SDL_SCANCODE_KP_3:         return 0x51;
    case SDL_SCANCODE_INSERT:       return 0x52;
    case SDL_SCANCODE_KP_0:         return 0x52;
    case SDL_SCANCODE_DELETE:       return 0x53;
    case SDL_SCANCODE_KP_PERIOD:    return 0x53;
    case SDL_SCANCODE_F11:          return 0x57;
    case SDL_SCANCODE_F12:          return 0x58;
    default:                        return 0;
    }
}

static void open_pad(int index)
{
    if (s_pad != NULL || s_joy != NULL) return;
    if (SDL_IsGameController(index)) {
        s_pad = SDL_GameControllerOpen(index);
    } else {
        s_joy = SDL_JoystickOpen(index);
    }
}

static void push_char(int c)
{
    if (s_nchars < 32) s_chars[s_nchars++] = c;
}

static void pump_events(void)
{
    SDL_Event e;
    const char *t;

    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            s_quit = true;
        } else if (e.type == SDL_TEXTINPUT) {
            for (t = e.text.text; *t != '\0'; t++) {
                if ((unsigned char)*t >= 32 && (unsigned char)*t < 127) push_char(*t);
            }
        } else if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_JOYDEVICEADDED) {
            open_pad(e.cdevice.which);
        } else if (e.type == SDL_CONTROLLERDEVICEREMOVED) {
            if (s_pad != NULL &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pad)) == e.cdevice.which) {
                SDL_GameControllerClose(s_pad);
                s_pad = NULL;
            }
        } else if (e.type == SDL_JOYDEVICEREMOVED) {
            if (s_joy != NULL && SDL_JoystickInstanceID(s_joy) == e.jdevice.which) {
                SDL_JoystickClose(s_joy);
                s_joy = NULL;
            }
        } else if (e.type == SDL_KEYDOWN) {
            if (!e.key.repeat && s_nscans < 16) {
                int pc = pc_scan(e.key.keysym.scancode);
                if (pc != 0) s_scans[s_nscans++] = pc;
            }
            if (e.key.keysym.sym == SDLK_BACKSPACE) push_char(8);
            else if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) push_char(13);
            else if (e.key.keysym.sym == SDLK_ESCAPE) push_char(27);
        }
    }
}

int Platform_GetChar(void)
{
    int c;
    int i;

    if (s_nchars == 0) return 0;
    c = s_chars[0];
    for (i = 1; i < s_nchars; i++) s_chars[i - 1] = s_chars[i];
    s_nchars--;
    return c;
}

int Platform_GetScan(void)
{
    int c;
    int i;

    if (s_nscans == 0) return 0;
    c = s_scans[0];
    for (i = 1; i < s_nscans; i++) s_scans[i - 1] = s_scans[i];
    s_nscans--;
    return c;
}

bool Platform_KeyHeld(int scan)
{
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    int i;

    for (i = 0; i < SDL_NUM_SCANCODES; i++) {
        if (k[i] && pc_scan((SDL_Scancode)i) == scan) return true;
    }
    return false;
}

/* the original: 50 % of the centre value either way is the dead zone */
#define AXIS_DEAD 16384

uint32_t Platform_Joystick(void)
{
    uint32_t b = 0;
    int x;
    int y;

    if (s_pad != NULL) {
        x = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTX);
        y = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTY);
        if (x < -AXIS_DEAD || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= PW_BTN_LEFT;
        if (x > AXIS_DEAD || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= PW_BTN_RIGHT;
        if (y < -AXIS_DEAD || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_UP)) b |= PW_BTN_UP;
        if (y > AXIS_DEAD || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= PW_BTN_DOWN;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_A)) b |= PW_BTN_JUMP;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_B) ||
            SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_X)) b |= PW_BTN_FIRE;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_START)) b |= PW_BTN_ENTER;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_BACK)) b |= PW_BTN_ESCAPE;
    } else if (s_joy != NULL) {
        x = SDL_JoystickNumAxes(s_joy) > 0 ? SDL_JoystickGetAxis(s_joy, 0) : 0;
        y = SDL_JoystickNumAxes(s_joy) > 1 ? SDL_JoystickGetAxis(s_joy, 1) : 0;
        if (x < -AXIS_DEAD) b |= PW_BTN_LEFT;
        if (x > AXIS_DEAD) b |= PW_BTN_RIGHT;
        if (y < -AXIS_DEAD) b |= PW_BTN_UP;
        if (y > AXIS_DEAD) b |= PW_BTN_DOWN;
        if (SDL_JoystickGetButton(s_joy, 0)) b |= PW_BTN_JUMP;     /* port 0x201 bit 0x10 */
        if (SDL_JoystickGetButton(s_joy, 1)) b |= PW_BTN_FIRE;     /* bit 0x20 */
    }
    return b;
}

uint32_t Platform_GetInput(void)
{
    const Uint8 *k;
    uint32_t b;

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
    if (k[SDL_SCANCODE_Y])        b |= PW_BTN_YES;
    if (k[SDL_SCANCODE_N])        b |= PW_BTN_NO;
    if (k[SDL_SCANCODE_EQUALS] || k[SDL_SCANCODE_KP_PLUS])  b |= PW_BTN_FASTER;
    if (k[SDL_SCANCODE_MINUS] || k[SDL_SCANCODE_KP_MINUS])  b |= PW_BTN_SLOWER;
    if (k[SDL_SCANCODE_Q])        b |= PW_BTN_QUIT;
    /* the original: H or any of F1..F10 open the help */
    if (k[SDL_SCANCODE_H] || k[SDL_SCANCODE_F1] || k[SDL_SCANCODE_F2] || k[SDL_SCANCODE_F3] ||
        k[SDL_SCANCODE_F4] || k[SDL_SCANCODE_F5] || k[SDL_SCANCODE_F6] || k[SDL_SCANCODE_F7] ||
        k[SDL_SCANCODE_F8]) b |= PW_BTN_HELP;
    if (s_debug) {
        if (k[SDL_SCANCODE_F9])  b |= PW_BTN_DEBUG_PREV;    /* level skip, see --debug */
        if (k[SDL_SCANCODE_F10]) b |= PW_BTN_DEBUG_NEXT;
    } else if (k[SDL_SCANCODE_F9] || k[SDL_SCANCODE_F10]) {
        b |= PW_BTN_HELP;
    }
    return b;
}

bool Platform_ShouldQuit(void)
{
    return s_quit;
}

/* ---------------------------------------------------------------- assets */

int Platform_AssetCount(void)                 { return pak_count(); }
const char *Platform_AssetName(int i)         { return pak_name(i); }
int Platform_AssetFind(const char *name)      { return pak_find(name); }
uint32_t Platform_AssetSize(int i)              { return pak_size(i); }
uint32_t Platform_LoadAsset(int i, void *dst, uint32_t max) { return pak_load(i, dst, max); }

/* ----------------------------------------------------------------- audio */

static void SDLCALL audio_callback(void *user, Uint8 *stream, int len)
{
    (void)user;
    pw_audio_render((int16_t *)stream, len / 2, s_audio_rate);
    if (s_sf != NULL) {
        tsf_render_short(s_sf, (short *)stream, len / 2, 1);   /* the music, mixed in */
    }
}

/* The music through a General MIDI SoundFont (data/GeneralUser-GS.sf2, or
 * PW_SOUNDFONT=file) instead of Windows' own MIDI synth, if one is found. */
static void open_soundfont(void)
{
    static const char *const k_names[] = {
        "data/GeneralUser-GS.sf2", "../data/GeneralUser-GS.sf2", "../../data/GeneralUser-GS.sf2"
    };
    char path[1024];
    char *base;
    int i, ch;

    if (s_audio == 0 || s_no_soundfont) return;
    if (getenv("PW_SOUNDFONT") != NULL) {
        s_sf = tsf_load_filename(getenv("PW_SOUNDFONT"));
    }
    base = SDL_GetBasePath();
    for (i = 0; s_sf == NULL && i < 3; i++) {
        s_sf = tsf_load_filename(k_names[i]);
        if (s_sf == NULL && base != NULL) {
            SDL_snprintf(path, sizeof(path), "%s%s", base, k_names[i]);
            s_sf = tsf_load_filename(path);
        }
    }
    SDL_free(base);
    if (s_sf == NULL) return;
    tsf_set_output(s_sf, TSF_MONO, s_audio_rate, -3.0f);
    tsf_set_max_voices(s_sf, 64);
    for (ch = 0; ch < 16; ch++) {
        tsf_channel_set_presetnumber(s_sf, ch, 0, ch == 9);    /* channel 10: drums */
    }
}

static void open_audio(void)
{
    SDL_AudioSpec want;
    SDL_AudioSpec have;

    SDL_zero(want);
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_callback;
    s_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (s_audio == 0) {
        fprintf(stderr, "no audio: %s\n", SDL_GetError());
        return;
    }
    s_audio_rate = have.freq;
    SDL_PauseAudioDevice(s_audio, 0);
}

void Platform_AudioLock(bool lock)
{
    if (s_audio == 0) {
        return;
    }
    if (lock) {
        SDL_LockAudioDevice(s_audio);
    } else {
        SDL_UnlockAudioDevice(s_audio);
    }
}

/* ----------------------------------------------------------------- music */
/* Windows: the built-in General MIDI synth through winmm. Elsewhere: silent
 * for now (a soft synth can come later). */
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
static HMIDIOUT s_midi;
static bool  s_midi_tried;

static bool soundfont_midi(uint32_t msg);
static void midi_volume(int percent);

void Platform_MidiOut(uint32_t msg)
{
    if (soundfont_midi(msg)) {
        return;
    }
    if (!s_midi_tried) {
        s_midi_tried = true;
        if (midiOutOpen(&s_midi, MIDI_MAPPER, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            s_midi = NULL;
        }
        midi_volume(s_music_volume);
    }
    if (s_midi != NULL) {
        midiOutShortMsg(s_midi, (DWORD)msg);
    }
}

/* Windows' synth: the volume of this program's MIDI output (both sides). */
static void midi_volume(int percent)
{
    if (s_midi != NULL) {
        DWORD v = (DWORD)(percent * 0xFFFF / 100);
        midiOutSetVolume(s_midi, v | (v << 16));
    }
}

static void close_midi(void)
{
    if (s_midi != NULL) {
        midiOutReset(s_midi);
        midiOutClose(s_midi);
        s_midi = NULL;
    }
}
#else
static bool soundfont_midi(uint32_t msg);
void Platform_MidiOut(uint32_t msg) { soundfont_midi(msg); }
static void close_midi(void) { }
static void midi_volume(int percent) { (void)percent; }
#endif

void Platform_StretchScreen(bool on) { (void)on; }      /* the window can be any size */

void Platform_MusicVolume(int percent)
{
    s_music_volume = percent;
    if (s_sf != NULL) {
        SDL_LockAudioDevice(s_audio);
        tsf_set_volume(s_sf, k_sf_gain * (float)percent / 100.0f);
        SDL_UnlockAudioDevice(s_audio);
    }
    midi_volume(percent);
}

/* A MIDI message to the SoundFont synth; false if there is none. */
static bool soundfont_midi(uint32_t msg)
{
    int status = (int)(msg & 0xFF), ch = status & 0x0F;
    int d1 = (int)((msg >> 8) & 0x7F), d2 = (int)((msg >> 16) & 0x7F);

    if (s_sf == NULL) return false;
    SDL_LockAudioDevice(s_audio);
    switch (status & 0xF0) {
    case 0x80:
        tsf_channel_note_off(s_sf, ch, d1);
        break;
    case 0x90:
        if (d2 == 0) tsf_channel_note_off(s_sf, ch, d1);
        else tsf_channel_note_on(s_sf, ch, d1, d2 / 127.0f);
        break;
    case 0xB0:
        tsf_channel_midi_control(s_sf, ch, d1, d2);
        break;
    case 0xC0:
        tsf_channel_set_presetnumber(s_sf, ch, d1, ch == 9);
        break;
    case 0xE0:
        tsf_channel_set_pitchwheel(s_sf, ch, d1 | (d2 << 7));
        break;
    default:
        break;
    }
    SDL_UnlockAudioDevice(s_audio);
    return true;
}

/* ----------------------------------------------------------------- saves (TODO) */


/* files live in the per-user folder SDL picks (on Windows
 * %APPDATA%\\Redwood\\PickleWars\\) */
static void file_path(const char *name, char *out, size_t max)
{
    static char *base;

    if (base == NULL) {
        base = SDL_GetPrefPath("Redwood", "PickleWars");
    }
    out[0] = '\0';
    if (base != NULL) {
        SDL_strlcpy(out, base, max);
    }
    SDL_strlcat(out, name, max);
}

bool Platform_FileWrite(const char *name, const void *buf, uint32_t len)
{
    char path[512];
    FILE *f;
    bool ok;

    file_path(name, path, sizeof(path));
    f = fopen(path, "wb");
    if (f == NULL) return false;
    ok = (fwrite(buf, 1, len, f) == len);
    fclose(f);
    return ok;
}

uint32_t Platform_FileRead(const char *name, void *buf, uint32_t max_len)
{
    char path[512];
    FILE *f;
    size_t n;

    file_path(name, path, sizeof(path));
    f = fopen(path, "rb");
    if (f == NULL) return 0;
    n = fread(buf, 1, max_len, f);
    fclose(f);
    return (uint32_t)n;
}

/* ------------------------------------------------------------------ main */

static bool open_pak(const char *given)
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

/* --festive / --no-festive override the date (for trying it out) */
static int s_month_override = -1;

void Platform_MusicSong(const char *name, int seq)
{
    (void)name;
    (void)seq;
}

bool Platform_HasKeyboard(void)
{
    return true;
}

int Platform_GetMonth(void)
{
    time_t now;
    struct tm *lt;

    if (s_month_override >= 0) return s_month_override;
    now = time(NULL);
    lt = localtime(&now);
    return lt != NULL ? lt->tm_mon + 1 : 0;
}

uint32_t Platform_Seed(void)
{
    return (uint32_t)time(NULL) ^ (uint32_t)SDL_GetPerformanceCounter();
}

/* The window icon: "ICON" in the pak (uint16_t w, uint16_t h, RGBA), the game's own
 * pickle, made by tools/build_pak.py. */
static void set_window_icon(void)
{
    static unsigned char buf[4 + 64 * 64 * 4];
    SDL_Surface *surf;
    int idx = Platform_AssetFind("ICON");
    int w, h;

    if (idx < 0 || Platform_AssetSize(idx) > sizeof(buf)) return;
    Platform_LoadAsset(idx, buf, sizeof(buf));
    w = buf[0] | (buf[1] << 8);
    h = buf[2] | (buf[3] << 8);
    if (w <= 0 || h <= 0 || w > 64 || h > 64) return;
    surf = SDL_CreateRGBSurfaceWithFormatFrom(buf + 4, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
    if (surf == NULL) return;
    SDL_SetWindowIcon(s_window, surf);
    SDL_FreeSurface(surf);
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
        } else if (strcmp(argv[i], "--midi") == 0) {
            s_no_soundfont = true;                       /* Windows' MIDI synth, not the SoundFont */
        } else if (strcmp(argv[i], "--debug") == 0) {
            s_debug = true;
        } else if (strcmp(argv[i], "--festive") == 0) {
            s_month_override = 12;
        } else if (strcmp(argv[i], "--no-festive") == 0) {
            s_month_override = 6;
        } else {
            pak = argv[i];
        }
    }
    if (!open_pak(pak)) {
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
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
    set_window_icon();
    SDL_RenderSetLogicalSize(s_renderer, 320, 240);
    s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, PW_SCREEN_W, PW_SCREEN_H);

    SDL_StartTextInput();
    open_audio();
    open_soundfont();
    if (!pw_game_init()) {
        fprintf(stderr, "Game init failed (pack has no screens or palettes?)\n");
        return 1;
    }

    s_last_counter = SDL_GetPerformanceCounter();
    while (!s_quit && !pw_game_wants_quit()) {
        uint32_t buttons = Platform_GetInput();
        ticks = Platform_TicksDue();
        while (ticks-- > 0) {
            pw_game_tick(buttons);
        }
        pw_game_draw();
        if (!(SDL_GetWindowFlags(s_window) & SDL_WINDOW_SHOWN)) {
            SDL_Delay(10);
        }
    }

    close_midi();
    if (s_sf != NULL) {
        SDL_LockAudioDevice(s_audio);
        tsf_close(s_sf);
        s_sf = NULL;
        SDL_UnlockAudioDevice(s_audio);
    }
    if (s_audio != 0) {
        SDL_CloseAudioDevice(s_audio);
    }
    SDL_DestroyTexture(s_texture);
    SDL_DestroyRenderer(s_renderer);
    SDL_DestroyWindow(s_window);
    SDL_Quit();
    pak_close();
    return 0;
}
