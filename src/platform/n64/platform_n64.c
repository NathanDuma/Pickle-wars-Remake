// platform_n64.c - the Nintendo 64 platform layer (libultra + NuSystem).
//
// The game runs in NuSystem's graphics thread, in the callback NuSystem calls
// on each screen refresh (60 Hz NTSC, 50 Hz PAL): it reads the controller,
// runs the 120 Hz game ticks that are due, and draws. (Graphics tasks must be
// started from that thread: starting them from the main thread raced with
// NuSystem and crashed after a few seconds.) If the game crashes anyway, a
// crash screen shows where (fault_thread). Drawing converts the game's 8-bit 320x200 picture into the
// next 16-bit 320x240 frame buffer on the CPU (black bars above and below)
// and hands it to NuSystem to show.
//
// The game data (pw.pak) is in the cartridge ROM after the code and is read
// one asset at a time (pak_rom.c). Saves go to the 16 Kbit EEPROM as one
// image (save_image.c). No Expansion Pak is used.
//
// Music and sound effects: see "sound" below.
//
// Names are typed with a letter picker (D-pad up / down / left / right).
//
// Not yet: cheats (they need a keyboard), the Christmas date (Christmas mode is a menu switch).
#include <nusys.h>
#include <nualsgi.h>
#include <string.h>
#include "../platform.h"
#include "../../core/pw_game.h"
#include "../../core/pw_audio.h"
#include "../pak_rom.h"
#include "../save_image.h"
#include "n64_logic.h"

_Static_assert(N64_A == A_BUTTON && N64_B == B_BUTTON && N64_Z == Z_TRIG &&
               N64_START == START_BUTTON && N64_DUP == U_JPAD && N64_DDOWN == D_JPAD &&
               N64_DLEFT == L_JPAD && N64_DRIGHT == R_JPAD && N64_L == L_TRIG &&
               N64_R == R_TRIG && N64_CUP == U_CBUTTONS && N64_CDOWN == D_CBUTTONS &&
               N64_CLEFT == L_CBUTTONS && N64_CRIGHT == R_CBUTTONS,
               "the controller buttons in n64_logic.h must match libultra's");

// ---- the pak in ROM (n64/asm/pak.s, its own ROM segment) -------------------

extern u8 _pakSegmentRomStart[];
extern u8 pw_pak_start[], pw_pak_end[];

static bool rom_read(uint32_t offset, void *dst, uint32_t len)
{
    nuPiReadRom((u32)_pakSegmentRomStart + offset, dst, len);
    return true;
}

int Platform_AssetCount(void)                 { return pak_rom_count(); }
const char *Platform_AssetName(int i)         { return pak_rom_name(i); }
int Platform_AssetFind(const char *name)      { return pak_rom_find(name); }
uint32_t Platform_AssetSize(int i)            { return pak_rom_size(i); }
uint32_t Platform_LoadAsset(int i, void *dst, uint32_t max) { return pak_rom_load(i, dst, max); }

// ---- timing ----------------------------------------------------------------

static uint32_t s_refresh_millihz;   // 60000 or 50000
static int s_ticks_due;

// The speed meter (status_line): the longest time in the last second spent on
// game ticks, on drawing the game's picture, and on turning it into the N64's
// (all in microseconds), and how many refreshes in that second showed no new
// picture. The values on screen are the last full second's.
enum { METER_TICK, METER_GAME, METER_PIC, METER_MISS, METERS };
static uint32_t s_meter[METERS], s_meter_shown[METERS];
static uint32_t s_meter_frames;
static uint32_t s_pic_us;          // PIC of this refresh
static bool s_meter_on;            // shown (L + R + C-up); off at start

int Platform_TicksDue(void)
{
    int n = s_ticks_due;
    s_ticks_due = 0;
    return n;
}

// ---- video -----------------------------------------------------------------

// The picture goes to the screen through the RDP: the game's 8-bit picture is
// loaded into texture memory a band of rows at a time and drawn with the
// palette as a colour lookup table, in copy mode (4 pixels a clock). The CPU
// only builds the 256-colour table. A band is as many 320-pixel rows as fit
// in the 2 KB of texture memory a palette leaves free.
enum {
    BAND_ROWS = 2048 / N64_SCREEN_W,                     // 6
    BANDS     = N64_GAME_H / 5,                          // 40, stretched (34 if not)
};
static Gfx s_glist[60 + BANDS * 16];        // a band: load 7, two rectangles 3 each
static uint16_t s_lut[256] __attribute__((aligned(8)));

static uint32_t s_crash[7];      // thread, pc, ra, badvaddr, cause, sp, fpcsr of the last fault
static uint32_t s_crashes;       // faults so far
static bool s_can_draw;      // no graphics task pending: this frame may draw
static bool s_drew;          // a new picture went out this refresh
static void status_line(uint16_t *fb);

static bool s_stretch;            // fill the screen (the player's choice)
static int s_bars_dirty;          // buffers whose bars still hold a stretched picture

void Platform_StretchScreen(bool on) { s_stretch = on; }

void Platform_Present(const uint8_t *fb, const uint8_t *palette)
{
    if (!s_can_draw) {
        return;                             // the RCP is still busy: skip a frame
    }
    s_can_draw = false;
    s_drew = true;
    OSTime t0 = osGetTime();
    n64_make_lut(palette, s_lut);
    Gfx *g = s_glist;
    if (s_crashes > 0 || ((uintptr_t)fb & 7) != 0) {
        // on the CPU: after a crash (the crash box goes over the game), or for
        // a picture the RDP can't read (its address must be a multiple of 8)
        n64_clear(nuGfxCfb_ptr);                // the bars, if it was stretched
        n64_blit(fb, s_lut, nuGfxCfb_ptr);
    } else {
        // stretched: 5 rows of the game become 6 on screen (200 -> 240), the
        // fifth drawn twice. The speed meter needs the bars, so not with it on
        bool stretch = s_stretch && !s_meter_on;
        int band = stretch ? 5 : BAND_ROWS;
        if (stretch) {
            s_bars_dirty = (int)nuGfxCfbNum;
        } else if (s_bars_dirty > 0) {          // each buffer's bars black again
            s_bars_dirty--;
            n64_clear(nuGfxCfb_ptr);
        }
        osWritebackDCache((void *)fb, N64_SCREEN_W * N64_GAME_H);
        osWritebackDCache(s_lut, sizeof(s_lut));
        gDPPipeSync(g++);
        gDPSetCycleType(g++, G_CYC_COPY);
        gDPSetRenderMode(g++, G_RM_NOOP, G_RM_NOOP2);
        gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, N64_SCREEN_W, nuGfxCfb_ptr);
        gDPSetScissor(g++, G_SC_NON_INTERLACE, 0, 0, N64_SCREEN_W, N64_SCREEN_H);
        gDPSetTexturePersp(g++, G_TP_NONE);
        gDPSetTextureFilter(g++, G_TF_POINT);
        gDPSetTextureLOD(g++, G_TL_TILE);
        gDPSetTextureDetail(g++, G_TD_CLAMP);
        gDPSetTextureConvert(g++, G_TC_FILT);
        gDPSetAlphaCompare(g++, G_AC_NONE);
        gDPSetTextureLUT(g++, G_TT_RGBA16);
        gDPLoadTLUT_pal256(g++, s_lut);
        for (int y = 0; y < N64_GAME_H; y += band) {
            int rows = N64_GAME_H - y < band ? N64_GAME_H - y : band;
            int top = stretch ? y / 5 * 6 : N64_TOP + y;
            gDPLoadTextureTile(g++, fb, G_IM_FMT_CI, G_IM_SIZ_8b, N64_SCREEN_W, N64_GAME_H,
                               0, y, N64_SCREEN_W - 1, y + rows - 1, 0,
                               G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
                               G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            // copy mode: the corners are inclusive and s steps 4 texels a clock
            gSPTextureRectangle(g++, 0 << 2, top << 2,
                                (N64_SCREEN_W - 1) << 2, (top + rows - 1) << 2,
                                G_TX_RENDERTILE, 0 << 5, y << 5, 4 << 10, 1 << 10);
            if (stretch) {
                gSPTextureRectangle(g++, 0 << 2, (top + 5) << 2, (N64_SCREEN_W - 1) << 2, (top + 5) << 2,
                                    G_TX_RENDERTILE, 0 << 5, (y + 4) << 5, 4 << 10, 1 << 10);
            }
        }
    }
    status_line(nuGfxCfb_ptr);
    osWritebackDCache(nuGfxCfb_ptr, N64_SCREEN_W * N64_SCREEN_H * 2);
    s_pic_us = (uint32_t)OS_CYCLES_TO_USEC(osGetTime() - t0);
    if (s_pic_us > s_meter[METER_PIC]) s_meter[METER_PIC] = s_pic_us;

    // NuSystem shows the buffer when the task ends
    gDPFullSync(g++);
    gSPEndDisplayList(g++);
    osWritebackDCache(s_glist, sizeof(s_glist));
    nuGfxTaskStart(s_glist, (s32)((g - s_glist) * sizeof(Gfx)), NU_GFX_UCODE_F3DEX,
                   NU_SC_SWAPBUFFER);
}

void Platform_SetCaption(const char *text)
{
    (void)text;
}

// ---- input -----------------------------------------------------------------

static NUContData s_cont[NU_CONT_MAXCONTROLLERS];
static uint16_t s_held;       // N64 buttons held now
static uint16_t s_pressed;    // pressed this frame
static uint32_t s_buttons;
static uint32_t s_frame;      // frames read so far
static uint8_t s_cont_errno;
static n64_picker s_picker;
static uint32_t s_picker_frame;   // the frame the picker last took presses from

static void read_controller(void)
{
    nuContDataGetEx(s_cont, 0);
    s_cont_errno = s_cont[0].errno;
    // only "no controller" (CONT_NO_RESPONSE_ERROR) counts; some emulators
    // report other bits with good data
    bool none = (s_cont_errno & CONT_NO_RESPONSE_ERROR) != 0;
    uint16_t now = none ? 0 : s_cont[0].button;
    s_pressed = (uint16_t)(now & ~s_held);
    s_held = now;
    s_frame++;
    s_buttons = none ? 0 : n64_buttons(now, s_cont[0].stick_x, s_cont[0].stick_y);
    // L + R + C-up: the speed meter on / off (n64_logic.h)
    if ((now & N64_L) && (now & N64_R) && (s_pressed & N64_CUP)) {
        s_meter_on = !s_meter_on;
    }
}

uint32_t Platform_GetInput(void) { return s_buttons; }
uint32_t Platform_Joystick(void) { return 0; }
bool Platform_ShouldQuit(void)   { return false; }

// Typing (names) with the letter picker (n64_logic.h). The game asks for
// keys only while a name is being typed, so a gap means a new name.
int Platform_GetChar(void)
{
    if (s_picker_frame != s_frame) {
        bool fresh = s_frame - s_picker_frame > 2;
        s_picker_frame = s_frame;
        if (fresh) {
            // a new name: the button that opened it (A) doesn't count
            n64_picker_reset(&s_picker);
            return 0;
        }
        n64_picker_press(&s_picker, s_pressed);
    }
    return n64_picker_next(&s_picker);
}

// No keyboard: no raw keys (cheats and key redefining need one).
bool Platform_KeyHeld(int scan) { (void)scan; return false; }
int Platform_GetScan(void)      { return 0; }

// ---- sound -----------------------------------------------------------------
//
// Music: the game's songs, converted at build time into one N64 sequence bank
// (tools/n64_music.sh), play on sequence player 0 with the SDK's General MIDI
// instruments; the game tells us which song (Platform_MusicSong). The game's
// own MIDI messages (Platform_MidiOut) are not used here. (Sending them live
// to a player with no song playing froze the N64.)
//
// Sound effects, as on a PC with a sound card: the recorded ones (X1..X18,
// "OOPS" and the like) from a 16-bit copy in the ROM (tools/n64_samples.py)
// on NuSystem's sound player; the core still picks which one plays
// (pw_audio_sample_step). The others are PC speaker tones, played as notes of a
// square-wave instrument sent to sequence player 1 while it plays a silent
// song (only then is sending notes safe).

#include "songs.h"
#include "samples.h"

extern u8 pw_midi_bank_start[], pw_midi_bank_end[], pw_midi_table_start[];
extern u8 pw_songs_start[];
extern u8 pw_samples_start[];

enum {
    SONG_BUFFER    = 0x10000,   // the biggest song (tools/n64_music.sh checks)
    SILENCE_BUFFER = 0x400,
    EFFECT_CHANNEL = 0,         // MIDI channel 1 of player 1 (the silent song
                                // keeps channel 16 at volume 0, so not that one)
};

static bool s_audio;            // the audio library is running
static int s_song = -1;         // the song the game wants (index in songs.h), -1 none
static bool s_song_pending;     // waiting for player 0 to stop before loading it
static uint32_t s_song_frame;   // the frame it was started (to tell its end)
static uint32_t s_silence_frame;
static uint32_t s_midi_count;   // the game's MIDI messages (not used; for the status line)

// The recorded sounds: two sound player handles per sample, used in turn, so
// a sound can start again while its last start is still stopping (the sound
// player ignores "play" on a sound that hasn't stopped yet).
enum {
    SAMPLE_COPIES   = 2,
    SAMPLE_VOLUME   = 0x7FFF,   // at 100%, the loudest there is
    SAMPLE_PRIORITY = 100,      // above the music's notes (they use 0..127; default 5)
};
static ALEnvelope  s_sample_env[PW_SAMPLE_BANKS][PW_SAMPLE_IDS];
static ALKeyMap    s_sample_keymap = { 0, 127, 0, 127, 60, 0 };
static ALWaveTable s_sample_wave[PW_SAMPLE_BANKS][PW_SAMPLE_IDS];
static ALSound     s_sample_sound[PW_SAMPLE_BANKS][PW_SAMPLE_IDS];
static ALSndId     s_sample_handle[PW_SAMPLE_BANKS][PW_SAMPLE_IDS][SAMPLE_COPIES];
static int         s_sample_copy[PW_SAMPLE_BANKS][PW_SAMPLE_IDS];
static ALSndId     s_sample_playing = -1;   // the handle playing now, -1 none

// Makes the sound player's description of every sample (pointing into the
// ROM: the audio library reads samples through its ROM DMA) and its handles.
static void samples_open(void)
{
    for (int b = 0; b < PW_SAMPLE_BANKS; b++) {
        for (int n = 0; n < PW_SAMPLE_IDS; n++) {
            s_sample_handle[b][n][0] = s_sample_handle[b][n][1] = -1;
            int size = pw_sample_size[b][n];
            if (size == 0) {
                continue;
            }
            ALEnvelope *env = &s_sample_env[b][n];
            env->attackTime = 1000;                        // microseconds
            // a sound player sound lasts its attack plus decay: the sample's length
            env->decayTime = (ALMicroTime)((size / 2) * 1000000LL / PW_SAMPLE_RATE);
            env->releaseTime = 10000;
            env->attackVolume = 127;
            env->decayVolume = 127;
            ALWaveTable *wave = &s_sample_wave[b][n];
            wave->base = pw_samples_start + pw_sample_offset[b][n];
            wave->len = size;
            wave->type = AL_RAW16_WAVE;
            wave->flags = 1;                               // addresses, not offsets
            wave->waveInfo.rawWave.loop = NULL;
            ALSound *sound = &s_sample_sound[b][n];
            sound->envelope = env;
            sound->keyMap = &s_sample_keymap;
            sound->wavetable = wave;
            sound->samplePan = AL_PAN_CENTER;
            sound->sampleVolume = 127;
            sound->flags = 1;
            for (int c = 0; c < SAMPLE_COPIES; c++) {
                ALSndId id = alSndpAllocate(&nuAuSndPlayer, sound);
                s_sample_handle[b][n][c] = id;
                if (id < 0) {
                    continue;                              // out of sounds: stays silent
                }
                alSndpSetSound(&nuAuSndPlayer, id);
                alSndpSetPitch(&nuAuSndPlayer, (f32)PW_SAMPLE_RATE / NU_AU_OUTPUT_RATE);
                alSndpSetVol(&nuAuSndPlayer, SAMPLE_VOLUME);
                alSndpSetPriority(&nuAuSndPlayer, id, SAMPLE_PRIORITY);
            }
        }
    }
}

static void audio_open(void)
{
    // nuAuInit(), but with a song buffer big enough for our longest song, and
    // more synthesizer updates: with the default 64, music plus the effect
    // notes ran out and the synthesizer crashed (alSynAllocVoice writing
    // through the NULL it got for "no free update")
    nuAuSynConfig.maxUpdates = 256;
    nuAuMgrInit((void *)NU_AU_HEAP_ADDR, NU_AU_HEAP_SIZE, &nuAuSynConfig);
    // nuAuMgrInit has started the audio thread, which runs before this one at
    // every refresh. Hold it until everything below is ready: alSndpNew gives
    // the synthesizer the sound player before queueing its first event, and a
    // refresh in between made the audio thread play a sound that isn't there
    // (a crash at address 0x1C in _sndpVoiceHandler). By now the thread is
    // waiting for its first refresh, so it is safe to stop.
    osStopThread(&nuAuMgrThread);
    nuAuSeqPlayerInit(&nuAuSeqpConfig, SONG_BUFFER, NU_AU_SEQ_PLAYER0);
    nuAuSeqPlayerInit(&nuAuSeqpConfig, SILENCE_BUFFER, NU_AU_SEQ_PLAYER1);
    nuAuSndpConfig.maxSounds = PW_SAMPLE_COUNT * SAMPLE_COPIES;
    nuAuSndpConfig.maxEvents = nuAuSndpConfig.maxSounds * 4;
    nuAuSndPlayerInit(&nuAuSndpConfig);
    nuAuMgrFuncSet(nuAuSeqPlayerControl);
    nuAuPreNMIFuncSet(nuAuPreNMIProc);

    nuAuSeqPlayerBankSet(pw_midi_bank_start, (u32)(pw_midi_bank_end - pw_midi_bank_start),
                         pw_midi_table_start);
    nuAuSeqPlayerSeqSet(pw_songs_start);
    nuAuSeqPlayerSetNo(1, PW_SONG_SILENCE);
    samples_open();
    osStartThread(&nuAuMgrThread);
    s_audio = true;
}

static int song_index(const char *name, int seq)
{
    for (int i = 0; i < PW_SONG_COUNT; i++) {
        if (k_songs[i].seq == seq && strcmp(k_songs[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void Platform_MusicSong(const char *name, int seq)
{
    int song = name != NULL ? song_index(name, seq) : -1;
    if (!s_audio || song == s_song) {
        return;
    }
    s_song = song;
    nuAuSeqPlayerStop(0);
    s_song_pending = song >= 0;
}

static int s_effects_volume = -1;       // the speaker channel's, in percent; -1 not set

static void effects_start(void)
{
    ALCSPlayer *p = &nuAuSeqPlayer[1].player;
    nuAuSeqPlayerPlay(1);
    // General MIDI 81, "Lead 1 (square)", for the PC speaker tones
    alCSPSendMidi(p, 0, 0xC0 | EFFECT_CHANNEL, 80, 0);
    s_effects_volume = -1;      // speaker_tick sets it
    s_silence_frame = s_frame;
}

// Once a refresh: start the wanted song when the player has stopped, play
// it again when it ends, and keep the silent song going.
static void audio_frame(void)
{
    if (!s_audio) {
        return;
    }
    if (nuAuSeqPlayerGetState(0) == AL_STOPPED && s_frame - s_song_frame > 30) {
        if (s_song_pending) {
            nuAuSeqPlayerSetNo(0, (u32)s_song);
            s_song_pending = false;
        }
        if (s_song >= 0) {
            nuAuSeqPlayerPlay(0);
            s_song_frame = s_frame;
        }
    }
    if (nuAuSeqPlayerGetState(1) == AL_STOPPED && s_frame - s_silence_frame > 30) {
        effects_start();
    }
}

void Platform_MusicVolume(int percent)
{
    if (s_audio) {
        nuAuSeqPlayerSetVol(0, (s16)(0x7FFF * percent / 100));
    }
}

void Platform_AudioLock(bool lock) { (void)lock; }

void Platform_MidiOut(uint32_t msg)
{
    (void)msg;
    s_midi_count++;
}

// The recorded sound to start or stop this tick (pw_audio_sample_step).
static void sample_tick(void)
{
    int bank;
    int event = pw_audio_sample_step(&bank);
    if (!s_audio || event == 0) {
        return;
    }
    if (s_sample_playing >= 0) {
        alSndpSetSound(&nuAuSndPlayer, s_sample_playing);
        alSndpStop(&nuAuSndPlayer);
        s_sample_playing = -1;
    }
    if (event < 0 || event >= PW_SAMPLE_IDS || bank < 0 || bank >= PW_SAMPLE_BANKS) {
        return;
    }
    int c = s_sample_copy[bank][event];
    s_sample_copy[bank][event] = (c + 1) % SAMPLE_COPIES;
    ALSndId id = s_sample_handle[bank][event][c];
    if (id < 0) {
        return;
    }
    alSndpSetSound(&nuAuSndPlayer, id);
    alSndpSetVol(&nuAuSndPlayer, (s16)(SAMPLE_VOLUME * pw_audio_volume() / 100));
    alSndpPlay(&nuAuSndPlayer);
    s_sample_playing = id;
}

// The speaker sound for this tick (pw_audio_speaker_step) as MIDI.
static int s_speaker_note = -1;
static int s_speaker_bend = 8192;

static void speaker_tick(void)
{
    int note, bend;
    ALCSPlayer *p = &nuAuSeqPlayer[1].player;
    bool on = n64_tone_to_midi(pw_audio_speaker_step(), &note, &bend);
    bend = 8192;            // nearest note only: bends cost the synthesizer updates
    if (!s_audio || nuAuSeqPlayerGetState(1) != AL_PLAYING ||
        (on && note == s_speaker_note && bend == s_speaker_bend)) {
        return;
    }
    if (s_effects_volume != pw_audio_volume()) {
        s_effects_volume = pw_audio_volume();
        alCSPSendMidi(p, 0, 0xB0 | EFFECT_CHANNEL, 7, (u8)(127 * s_effects_volume / 100));
    }
    if (s_speaker_note >= 0 && (!on || note != s_speaker_note)) {
        alCSPSendMidi(p, 0, 0x80 | EFFECT_CHANNEL, (u8)s_speaker_note, 0);
        s_speaker_note = -1;
    }
    if (on) {
        if (bend != s_speaker_bend) {
            alCSPSendMidi(p, 0, 0xE0 | EFFECT_CHANNEL, (u8)(bend & 0x7F), (u8)(bend >> 7));
            s_speaker_bend = bend;
        }
        if (s_speaker_note < 0) {
            alCSPSendMidi(p, 0, 0x90 | EFFECT_CHANNEL, (u8)note, 110);
            s_speaker_note = note;
        }
    }
}

// ---- saves: the cartridge's SRAM -------------------------------------------

// The save image (save_image.h) at the start of the 256 Kbit SRAM. It was in
// the EEPROM first, but an EverDrive 64 doesn't offer its clock to a game with
// EEPROM saves: both answer on the same serial line.

static uint8_t s_image[SAVE_IMAGE_BYTES] __attribute__((aligned(16)));   // whole cache lines: DMA
static uint8_t s_image_check[SAVE_IMAGE_BYTES] __attribute__((aligned(16)));
static bool s_sram;           // the SRAM is there
static OSPiHandle s_sram_handle;

// offset, dram and len must be multiples of 8
static void sram_dma(s32 direction, uint32_t offset, void *dram, uint32_t len)
{
    OSIoMesg io;
    OSMesgQueue queue;
    OSMesg msg;
    osCreateMesgQueue(&queue, &msg, 1);
    if (direction == OS_WRITE) osWritebackDCache(dram, (s32)len);
    else osInvalDCache(dram, (s32)len);
    io.hdr.pri = OS_MESG_PRI_NORMAL;
    io.hdr.retQueue = &queue;
    io.dramAddr = dram;
    io.devAddr = offset;
    io.size = len;
    osEPiStartDma(&s_sram_handle, &io, direction);
    osRecvMesg(&queue, NULL, OS_MESG_BLOCK);
}

static void sram_open(void)
{
    // the cartridge's second address space, with the SRAM timing of the N64 manual
    s_sram_handle.type = DEVICE_TYPE_SRAM;
    s_sram_handle.baseAddress = PHYS_TO_K1(PI_DOM2_ADDR2);
    s_sram_handle.latency = 5;
    s_sram_handle.pulse = 12;
    s_sram_handle.pageSize = 13;
    s_sram_handle.relDuration = 2;
    s_sram_handle.domain = PI_DOMAIN2;
    osEPiLinkHandle(&s_sram_handle);

    sram_dma(OS_READ, 0, s_image, SAVE_IMAGE_BYTES);
    if (save_image_check(s_image)) {
        s_sram = true;
        return;
    }
    // new or damaged (the check has made the image blank): write it, and see
    // that it stays. Without SRAM, saves only last until switched off
    sram_dma(OS_WRITE, 0, s_image, SAVE_IMAGE_BYTES);
    sram_dma(OS_READ, 0, s_image_check, SAVE_IMAGE_BYTES);
    s_sram = memcmp(s_image, s_image_check, SAVE_IMAGE_BYTES) == 0;
}

bool Platform_FileWrite(const char *name, const void *buf, uint32_t len)
{
    int first, count;
    if (!save_image_write(s_image, name, buf, len, &first, &count)) {
        return false;
    }
    if (s_sram) {
        sram_dma(OS_WRITE, (uint32_t)first * SAVE_IMAGE_BLOCK, s_image + first * SAVE_IMAGE_BLOCK,
                 (uint32_t)count * SAVE_IMAGE_BLOCK);
        sram_dma(OS_WRITE, 0, s_image, 16);     // the header (checksum) last
    }
    return true;
}

uint32_t Platform_FileRead(const char *name, void *buf, uint32_t max_len)
{
    return save_image_read(s_image, name, buf, max_len);
}

// ---- date and randomness ---------------------------------------------------

// ---- the clock in the cartridge (an EverDrive 64 with RTC) -----------------

// The clock answers on the serial line shared with the
// controllers, so it is read once at start, by a callback in NuSystem's serial
// thread. The EverDrive offers it when the ROM header asks (rom_header.s).
extern s32 __osSiRawStartDma(s32 direction, void *dram);
extern void __osSiGetAccess(void);
extern void __osSiRelAccess(void);
extern u8 __osContLastCmd;

enum { RTC_MAJOR = 0x0700, RTC_READ_MSG = RTC_MAJOR | 1 };

static uint8_t s_pif[64] __attribute__((aligned(16)));   // whole cache lines: DMA
static uint8_t s_rtc[9];      // the date block and the clock's status
static bool s_rtc_ok;         // the clock answered
static int s_month;           // 1..12, 0 not known

static s32 rtc_read(NUSiCommonMesg *mesg)
{
    (void)mesg;
    // skip 4 controllers; send 2 bytes (read block, block 2: the date), get 9
    static const uint8_t k_ask[8] = { 0, 0, 0, 0, 2, 9, 0x07, 2 };
    memset(s_pif, 0, sizeof(s_pif));
    memcpy(s_pif, k_ask, sizeof(k_ask));
    memset(s_pif + 8, 0xFF, 9);
    s_pif[17] = 0xFE;                       // end of commands
    s_pif[63] = 1;                          // run them
    __osSiGetAccess();
    __osContLastCmd = 0xFE;                 // the next controller read sets up its own
    __osSiRawStartDma(OS_WRITE, s_pif);
    osRecvMesg(&nuSiMesgQ, NULL, OS_MESG_BLOCK);
    __osSiRawStartDma(OS_READ, s_pif);
    osRecvMesg(&nuSiMesgQ, NULL, OS_MESG_BLOCK);
    __osSiRelAccess();
    s_rtc_ok = (s_pif[5] & 0xC0) == 0;      // error bits: nothing there
    memcpy(s_rtc, s_pif + 8, sizeof(s_rtc));
    return 0;
}

static void rtc_open(void)
{
    static s32 (*funcs[])(NUSiCommonMesg *) = { NULL, rtc_read, NULL };   // NuSystem counts up to the NULL
    static NUCallBackList list = { NULL, funcs, RTC_MAJOR, 2 };
    nuSiCallBackAdd(&list);
    for (int tries = 0; tries < 3 && s_month == 0; tries++) {
        nuSiSendMesg(RTC_READ_MSG, NULL);
        if (s_rtc_ok) s_month = n64_rtc_month(s_rtc);
    }
    nuSiCallBackRemove(&list);
}

bool Platform_HasKeyboard(void) { return false; }
int Platform_GetMonth(void) { return s_month; }
uint32_t Platform_Seed(void) { return osGetCount(); }

// ---- crash screen ----------------------------------------------------------

extern OSThread *__osGetCurrFaultedThread(void);

static OSThread s_fault_thread;
static u64 s_fault_stack[0x800 / 8];
static OSMesgQueue s_fault_queue;
static OSMesg s_fault_msg;

// a 3x5 font for the crash screen
static const char k_crash_chars[] = "-0123456789:ABCDEFGHIKLMNOPRSTUVWXY.";
static const uint16_t k_crash_font[] = { 0x01C0, 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7252, 0x7BEF, 0x7BCF, 0x0410, 0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x5D35, 0x4927, 0x5FED, 0x6B6D, 0x2B6A, 0x6BA4, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x0002 };

static void crash_text(uint16_t *fb, int x, int y, const char *text)
{
    for (; *text; text++, x += 8) {
        const char *c = strchr(k_crash_chars, *text);
        if (*text == ' ' || c == NULL) continue;
        uint16_t bits = k_crash_font[c - k_crash_chars];
        for (int row = 0; row < 5; row++) {
            for (int col = 0; col < 3; col++) {
                if (bits & (1u << (14 - row * 3 - col))) {
                    for (int dy = 0; dy < 2; dy++) {               // 2x size
                        fb[(y + row * 2 + dy) * N64_SCREEN_W + x + col * 2] = 0xFFFF;
                        fb[(y + row * 2 + dy) * N64_SCREEN_W + x + col * 2 + 1] = 0xFFFF;
                    }
                }
            }
        }
    }
}

static void crash_hex(char *out, const char *label, uint32_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    int n = 0;
    while (*label) out[n++] = *label++;
    out[n++] = ' ';
    for (int i = 7; i >= 0; i--) out[n++] = hex[(v >> (i * 4)) & 15];
    out[n] = '\0';
}

static void fault_main(void *arg)
{
    (void)arg;
    osCreateMesgQueue(&s_fault_queue, &s_fault_msg, 1);
    osSetEventMesg(OS_EVENT_FAULT, &s_fault_queue, (OSMesg)1);
    for (;;) {
        osRecvMesg(&s_fault_queue, NULL, OS_MESG_BLOCK);
        OSThread *t = __osGetCurrFaultedThread();
        if (t == NULL) continue;
        // kept for the top bar: the game may go on drawing over this screen
        s_crash[0] = (uint32_t)osGetThreadId(t);
        s_crash[1] = t->context.pc;
        s_crash[2] = (uint32_t)t->context.ra;
        s_crash[3] = t->context.badvaddr;
        s_crash[4] = t->context.cause;
        s_crash[5] = (uint32_t)t->context.sp;
        s_crash[6] = t->context.fpcsr;
        s_crashes++;
        char line[40];
        for (int b = 0; b < NU_GFX_FRAMEBUFFER_NUM; b++) {          // every frame buffer
            uint16_t *fb = (uint16_t *)(NU_GFX_FRAMEBUFFER_ADDR) + b * N64_SCREEN_W * N64_SCREEN_H;
            for (int i = 0; i < N64_SCREEN_W * N64_SCREEN_H; i++) fb[i] = 0x0001 | (8 << 1);   // dark blue
            crash_text(fb, 24, 24, "PICKLE WARS CRASHED");
            crash_hex(line, "THREAD", (uint32_t)osGetThreadId(t)); crash_text(fb, 24, 48, line);
            crash_hex(line, "PC", t->context.pc);                  crash_text(fb, 24, 64, line);
            crash_hex(line, "RA", (uint32_t)t->context.ra);        crash_text(fb, 24, 80, line);
            crash_hex(line, "SP", (uint32_t)t->context.sp);        crash_text(fb, 24, 96, line);
            crash_hex(line, "BADV", t->context.badvaddr);          crash_text(fb, 24, 112, line);
            crash_hex(line, "CAUSE", t->context.cause);            crash_text(fb, 24, 128, line);
            crash_hex(line, "FRAME", s_frame);                      crash_text(fb, 24, 144, line);
            crash_hex(line, "FPCSR", t->context.fpcsr);             crash_text(fb, 24, 160, line);
        }
        osWritebackDCacheAll();
    }
}

static void crash_screen_start(void)
{
    osCreateThread(&s_fault_thread, 99, fault_main, NULL,
                   s_fault_stack + sizeof(s_fault_stack) / 8, OS_PRIORITY_APPMAX);
    osStartThread(&s_fault_thread);
}

// ---- status line (for testing) ---------------------------------------------

// In the black bar under the game, when switched on with L + R + C-up: the
// speed meter (see s_meter), times in milliseconds: a refresh is 16.7 (NTSC)
// or 20.0 (PAL). And, over the game, the crash box if a thread crashed.
static void status_line(uint16_t *fb)
{
    char line[48] = "";
    static const char *const names[METERS] = { "TICK ", "  GAME ", "  PIC ", "  MISS " };
    for (int m = 0; m < METERS; m++) {
        char num[12];
        uint32_t v = s_meter_shown[m];
        int n = 0;
        if (m != METER_MISS) {          // microseconds as milliseconds, 1 decimal
            uint32_t tenths = (v + 50) / 100;
            num[n++] = (char)('0' + tenths % 10);
            num[n++] = '.';
            v = tenths / 10;
        }
        do { num[n++] = (char)('0' + v % 10); v /= 10; } while (v != 0 && n < 10);
        size_t len = strlen(line);
        strcpy(line + len, names[m]);
        len = strlen(line);
        while (n > 0) line[len++] = num[--n];
        line[len] = '\0';
    }
    if (s_crashes > 0) {        // a thread crashed: where, in a box over the game
        char e[24], f[24], g[24], h[24], i[24], j[24];
        for (int y = 96; y < 164; y++) {
            for (int x = 16; x < 304; x++) {
                fb[y * N64_SCREEN_W + x] = 0x0001 | (10 << 1);    // dark blue
            }
        }
        crash_hex(e, "PC", s_crash[1]);
        crash_hex(f, "RA", s_crash[2]);
        crash_hex(g, "BV", s_crash[3]);
        crash_hex(h, "C", (s_crash[0] << 24) | (s_crash[4] & 0xFFFFFF));
        crash_text(fb, 24, 100, "CRASHED");
        crash_text(fb, 24, 112, e);
        crash_text(fb, 160, 112, f);
        crash_text(fb, 24, 126, g);
        crash_text(fb, 160, 126, h);
        crash_hex(i, "SP", s_crash[5]);
        crash_hex(j, "FC", s_crash[6]);
        crash_text(fb, 24, 140, i);
        crash_text(fb, 160, 140, j);
    }
    memset(fb + 222 * N64_SCREEN_W, 0, 14 * N64_SCREEN_W * 2);   // the bars aren't cleared each frame
    memset(fb + 6 * N64_SCREEN_W, 0, 12 * N64_SCREEN_W * 2);
    if (s_meter_on) {
        crash_text(fb, 8, 224, line);
        // the cartridge's clock as read at start: day, month, year; status
        if (s_rtc_ok) {
            crash_hex(line, "CLOCK", (uint32_t)s_rtc[3] << 24 | (uint32_t)s_rtc[5] << 16 |
                                     (uint32_t)s_rtc[6] << 8 | s_rtc[8]);
        } else {
            strcpy(line, "NO CLOCK");
        }
        crash_text(fb, 24, 7, line);
    }
}

// ---- start -----------------------------------------------------------------

// Called by NuSystem's graphics thread on every screen refresh; pending: the
// graphics tasks not finished yet.
static uint32_t s_last_retrace;   // NuSystem's refresh count at the last callback
static uint32_t s_tick_accum;     // for n64_ticks_due

static void frame_callback(int pending)
{
    // Game ticks by refresh count (2 per refresh at 60 Hz, 2.4 at 50 Hz), so
    // motion is even; refreshes this callback missed (the game took too long)
    // are caught up so the game keeps its speed.
    uint32_t retraces = nuScRetraceCounter - s_last_retrace;
    s_last_retrace = nuScRetraceCounter;
    if (retraces > 4) retraces = 4;        // never try to catch up more than this
    int ticks = 0;
    for (uint32_t r = 0; r < retraces; r++) {
        ticks += n64_ticks_due(&s_tick_accum, s_refresh_millihz);
    }

    read_controller();
    audio_frame();
    OSTime t0 = osGetTime();
    while (ticks-- > 0) {
        pw_game_tick(s_buttons);
        speaker_tick();
        sample_tick();
    }
    OSTime t1 = osGetTime();
    // draw only when the picture can go out: drawing a frame that would be
    // thrown away only makes the next one late
    s_can_draw = pending < 1;
    s_drew = false;
    s_pic_us = 0;
    if (s_can_draw) {
        pw_game_draw();
    }
    OSTime t2 = osGetTime();

    uint32_t tick_us = (uint32_t)OS_CYCLES_TO_USEC(t1 - t0);
    uint32_t game_us = (uint32_t)OS_CYCLES_TO_USEC(t2 - t1);
    if (tick_us > s_meter[METER_TICK]) s_meter[METER_TICK] = tick_us;
    game_us = game_us > s_pic_us ? game_us - s_pic_us : 0;   // PIC is counted on its own
    if (game_us > s_meter[METER_GAME]) s_meter[METER_GAME] = game_us;
    // refreshes that passed without a new picture
    if (retraces > 0) s_meter[METER_MISS] += retraces - (s_drew ? 1 : 0);
    s_meter_frames += retraces;
    if (s_meter_frames >= s_refresh_millihz / 1000u) {
        memcpy(s_meter_shown, s_meter, sizeof(s_meter));
        memset(s_meter, 0, sizeof(s_meter));
        s_meter_frames = 0;
    }
}

void mainproc(void)
{
    crash_screen_start();
    nuGfxInit();
    nuContInit();
    audio_open();
    sram_open();
    rtc_open();
    pw_audio_external_samples(true);
    if (!pak_rom_open(rom_read, (uint32_t)(pw_pak_end - pw_pak_start)) || !pw_game_init()) {
        for (;;) {}                          // no game data: nothing to show
    }

    s_refresh_millihz = osTvType == OS_TV_PAL ? 50000u : 60000u;
    for (u32 i = 0; i < nuGfxCfbNum; i++) {   // black bars, once (n64_blit leaves them)
        n64_clear(nuGfxCfb[i]);
        osWritebackDCache(nuGfxCfb[i], N64_SCREEN_W * N64_SCREEN_H * 2);
    }
    s_last_retrace = nuScRetraceCounter;
    nuGfxFuncSet((NUGfxFunc)frame_callback);
    nuGfxDisplayOn();
    for (;;) {}
}
