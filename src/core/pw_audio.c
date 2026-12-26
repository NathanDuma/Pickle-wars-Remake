// pw_audio.c - sound effects (see pw_audio.h).
#include <string.h>
#include "pw_audio.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

enum {
    BANK_MAX        = 8192,
    SAMPLES_MAX     = 64 * 1024,     // all samples of an episode together
    SAMPLE_MAX      = 0x7D00,        // the original skips samples this big or bigger
    SAMPLE_RATE     = 8000,
    FIRST_SPEAKER   = 19,            // sounds 1..18 can be samples; above that, speaker only
    BANK_SOUNDS_MAX = 23,            // the original reads at most 23 bank entries
    SPEAKER_VOLUME  = 5000,
    SAMPLE_VOLUME   = 160,           // (sample - 128) * this
    JUMP_SOUND      = 3,             // its recording is half as loud as the others...
    JUMP_GAIN       = 2,             // ...so ours plays it louder (it peaks at 62 of 128)
};

#define PC_TIMER_HZ 1193182u         // the PC's programmable timer
#define TICK_DIVISOR 9941u           // the game's timer tick: 1193182 / 9941 = 120 Hz

// The speaker bank: "SND" header (16 bytes, sound count at byte 8), then 16
// bytes per sound: offset of its tone list (16 bits), priority (byte 2), ...
enum { BANK_HEADER = 16, BANK_ENTRY = 16 };
#define TONE_HOLD 0xFFFE
#define TONE_END  0xFFFF

static uint8_t  s_bank[BANK_MAX];
static int      s_bank_len;
static int      s_bank_count;
static uint8_t  s_samples[SAMPLES_MAX];
static int      s_sample_start[PW_AUDIO_MAX_SFX];
static int      s_sample_len[PW_AUDIO_MAX_SFX];   // 0: no sample for this sound
static uint8_t  s_priority[PW_AUDIO_MAX_SFX];
static bool     s_on = true;
static int      s_volume = 100;                  // percent
static bool     s_external;                      // the platform plays the samples (pw_audio_sample_step)

// The digitized sound playing now.
static int      s_sample_id;                      // 0 = none
static uint32_t s_sample_pos;                     // position in samples, 16.16 fixed point
static int      s_playing_priority;
static int      s_sample_bank;                    // 0: episode 1's samples, 1: episodes 2 and 3
static int      s_sample_event;                   // for pw_audio_sample_step: id to start, -1 stop, 0 none

// The speaker sound playing now.
static int      s_tone_offset;                    // next tone in the bank; 0 = none
static uint32_t s_tick_pos;                       // output samples into the current tick, 16.16
static uint16_t s_divisor;                        // the current tone
static uint32_t s_wave_phase;                     // square wave position, 16.16

static void asset_name(char *out, int size, const char *prefix, const char *kind, int number)
{
    out[0] = '\0';
    pw_str_append(out, prefix, size);
    pw_str_append(out, kind, size);
    if (number > 0) {
        pw_str_append_int(out, number, size);
    }
}

static void load_bank(const char *prefix)
{
    char name[32];

    asset_name(name, sizeof(name), prefix, "8", 0);
    int idx = Platform_AssetFind(name);
    if (idx < 0 || Platform_AssetSize(idx) > BANK_MAX) {
        return;
    }
    s_bank_len = (int)Platform_LoadAsset(idx, s_bank, BANK_MAX);
    if (s_bank_len < BANK_HEADER || memcmp(s_bank, "SND", 4) != 0) {
        s_bank_len = 0;
        return;
    }
    s_bank_count = pw_read_u16_le(s_bank + 8);
    if (s_bank_count > BANK_SOUNDS_MAX) {
        s_bank_count = BANK_SOUNDS_MAX;
    }
    for (int i = 0; i < s_bank_count; i++) {
        s_priority[i + 1] = s_bank[BANK_HEADER + BANK_ENTRY * i + 2];
    }
}

static void load_samples(const char *prefix)
{
    char name[32];
    int used = 0;

    for (int id = 1; id < FIRST_SPEAKER; id++) {
        s_sample_len[id] = 0;
        asset_name(name, sizeof(name), prefix, "X", id);
        int idx = Platform_AssetFind(name);
        if (idx < 0) {
            continue;
        }
        int len = (int)Platform_AssetSize(idx);
        if (len >= SAMPLE_MAX || used + len > SAMPLES_MAX) {
            continue;
        }
        s_sample_start[id] = used;
        if (s_external) {            // only its length: the platform has the data
            s_sample_len[id] = len;
        } else {
            s_sample_len[id] = (int)Platform_LoadAsset(idx, s_samples + used, len);
        }
        used += s_sample_len[id];
    }
}

void pw_audio_load(int episode)
{
    const char *prefix = episode == 1 ? "PW1.MIS/PW1." : "PW.MIS/PW.";

    s_sample_id = 0;
    s_sample_event = s_external ? -1 : 0;
    s_sample_bank = episode == 1 ? 0 : 1;
    s_tone_offset = 0;
    s_bank_len = 0;
    s_bank_count = 0;
    memset(s_priority, 0, sizeof(s_priority));

    load_bank(prefix);
    s_priority[1] = 5;
    memset(s_sample_len, 0, sizeof(s_sample_len));
    load_samples(prefix);
}

void pw_audio_external_samples(bool on)
{
    s_external = on;
}

// One game tick of a digitized sound: 8000 / (1193182 / 9941) samples, 16.16.
#define SAMPLES_PER_TICK ((uint32_t)((uint64_t)SAMPLE_RATE * TICK_DIVISOR * 65536u / PC_TIMER_HZ))

int pw_audio_sample_step(int *bank)
{
    int event = s_sample_event;

    s_sample_event = 0;
    if (bank != NULL) {
        *bank = s_sample_bank;
    }
    if (s_sample_id != 0) {          // the sound ends on its own: free its priority
        s_sample_pos += SAMPLES_PER_TICK;
        if ((s_sample_pos >> 16) >= (uint32_t)s_sample_len[s_sample_id]) {
            s_sample_id = 0;
        }
    }
    return event;
}

int pw_audio_speaker_step(void)
{
    if (s_tone_offset == 0) {
        return 0;
    }
    if (s_tone_offset + 1 >= s_bank_len) {
        s_tone_offset = 0;
        return 0;
    }
    uint16_t tone = pw_read_u16_le(s_bank + s_tone_offset);
    if (tone == TONE_END) {
        s_tone_offset = 0;
        return 0;
    }
    if (tone != TONE_HOLD) {
        s_divisor = tone;
    }
    s_tone_offset += 2;
    return s_divisor;
}

void pw_audio_enable(bool on)
{
    s_on = on;
    if (!on) {
        if (s_sample_id != 0) {
            s_sample_event = -1;
        }
        s_sample_id = 0;
        s_tone_offset = 0;
    }
}

bool pw_audio_enabled(void)
{
    return s_on;
}

void pw_audio_set_volume(int percent)
{
    s_volume = percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

int pw_audio_volume(void)
{
    return s_volume;
}

void pw_audio_play(int id)
{
    if (!s_on) {
        return;
    }
    if (id == -1) {
        if (s_sample_id != 0 || s_sample_event > 0) {
            s_sample_event = -1;
        }
        s_sample_id = 0;
        s_playing_priority = 0;
        return;
    }
    if (id <= 0 || id >= PW_AUDIO_MAX_SFX) {
        return;
    }
    if (id < FIRST_SPEAKER && s_sample_len[id] != 0) {
        if (s_sample_id != 0 && s_priority[id] < s_playing_priority) {
            return;                  // a more important sound is playing
        }
        s_sample_id = id;
        s_sample_pos = 0;
        s_playing_priority = s_priority[id];
        s_sample_event = id;
        return;
    }
    if (id - 1 < s_bank_count) {     // no sample: the speaker version
        s_playing_priority = s_priority[id];
        s_tone_offset = pw_read_u16_le(s_bank + BANK_HEADER + BANK_ENTRY * (id - 1)) & ~1;
        s_tick_pos = 0;
        s_divisor = 0;
    }
}

// Next output sample of the speaker sound: a square wave at the current tone.
static int speaker_sample(int rate)
{
    if (s_tone_offset == 0) {
        return 0;
    }
    // one timer tick in output samples, in 1/65536ths (whole numbers only; the
    // same as the floating-point sum for every common rate)
    uint32_t tick_len = (uint32_t)((uint64_t)rate * TICK_DIVISOR * 65536u / PC_TIMER_HZ);
    if (s_tick_pos == 0) {           // start of a tick: read its tone
        if (s_tone_offset + 1 >= s_bank_len) {
            s_tone_offset = 0;
            return 0;
        }
        uint16_t tone = pw_read_u16_le(s_bank + s_tone_offset);
        if (tone == TONE_END) {
            s_tone_offset = 0;
            return 0;
        }
        if (tone != TONE_HOLD) {
            s_divisor = tone;
        }
    }
    s_tick_pos += 65536u;
    if (s_tick_pos >= tick_len) {
        s_tick_pos = 0;
        s_tone_offset += 2;
    }
    if (s_divisor == 0) {
        return 0;
    }
    uint32_t freq = PC_TIMER_HZ / s_divisor;
    s_wave_phase += (uint32_t)((uint64_t)freq * 65536u / (uint32_t)rate);
    return (s_wave_phase & 0x8000u) ? SPEAKER_VOLUME : -SPEAKER_VOLUME;
}

// Next output sample of the digitized sound, resampled from 8000 Hz.
static int digital_sample(int rate)
{
    if (s_sample_id == 0 || s_external) {
        return 0;
    }
    uint32_t i = s_sample_pos >> 16;
    if (i >= (uint32_t)s_sample_len[s_sample_id]) {
        s_sample_id = 0;
        return 0;
    }
    int v = ((int)s_samples[s_sample_start[s_sample_id] + i] - 128) * SAMPLE_VOLUME;
    if (s_sample_id == JUMP_SOUND) {
        v *= JUMP_GAIN;
    }
    s_sample_pos += (uint32_t)((uint64_t)SAMPLE_RATE * 65536u / (uint32_t)rate);
    return v;
}

void pw_audio_render(int16_t *out, int n, int rate)
{
    for (int i = 0; i < n; i++) {
        long v = ((long)speaker_sample(rate) + digital_sample(rate)) * s_volume / 100;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        out[i] = (int16_t)v;
    }
}
