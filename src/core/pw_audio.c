/*
 * pw_audio.c - see pw_audio.h.
 */
#include <string.h>
#include "pw_audio.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

#define BANK_MAX      8192
#define SAMPLES_MAX   (64u * 1024u)
#define SAMPLE_RATE   8000
#define PIT_HZ        1193182L
#define SPK_VOLUME    5000
#define PCM_VOLUME    160      /* (u8 - 128) * this */

static pw_u8  s_bank[BANK_MAX];
static pw_u32 s_bank_len;
static pw_u8  s_pcm[SAMPLES_MAX];
static pw_u32 s_pcm_off[PW_AUDIO_MAX_SFX];
static pw_u32 s_pcm_len[PW_AUDIO_MAX_SFX];
static pw_u8  s_prio[PW_AUDIO_MAX_SFX];
static int    s_bank_count;
static pw_bool s_on = PW_TRUE;

/* digitized voice */
static int    s_dig_id;           /* 0 = idle */
static pw_u32 s_dig_pos;          /* 16.16 position in samples */
static int    s_dig_prio;         /* DS:6B6A */

/* speaker voice */
static pw_u32 s_spk_off;          /* byte offset of the next tick in the bank; 0 = idle */
static pw_u32 s_spk_tick_pos;     /* 16.16 output samples into the current tick */
static pw_u16 s_spk_div;
static pw_u32 s_spk_phase;        /* 16.16 square-wave phase */

void pw_audio_load(int episode)
{
    char name[32];
    int idx;
    int i;
    pw_u32 used;
    pw_u32 len;
    const char *mis = episode == 1 ? "PW1.MIS/PW1." : "PW.MIS/PW.";

    s_dig_id = 0;
    s_spk_off = 0;
    s_bank_len = 0;
    s_bank_count = 0;
    memset(s_prio, 0, sizeof(s_prio));

    /* f_06100: the PC speaker bank (".8") */
    name[0] = '\0';
    pw_strcat(name, mis, sizeof(name));
    pw_strcat(name, "8", sizeof(name));
    idx = Platform_AssetFind(name);
    if (idx >= 0 && Platform_AssetSize(idx) <= BANK_MAX) {
        s_bank_len = Platform_LoadAsset(idx, s_bank, BANK_MAX);
        if (s_bank_len >= 16 && memcmp(s_bank, "SND", 4) == 0) {
            s_bank_count = pw_read_u16_le(s_bank + 8);
            if (s_bank_count > 23) s_bank_count = 23;          /* loader reads 0x17 */
            for (i = 0; i < s_bank_count; i++) {
                s_prio[i + 1] = s_bank[16 + 16 * i + 2];
            }
        } else {
            s_bank_len = 0;
        }
    }
    s_prio[1] = 5;                                             /* 0x47CC */

    /* f_04623: samples X1..X18 */
    used = 0;
    for (i = 1; i < 19; i++) {
        s_pcm_len[i] = 0;
        name[0] = '\0';
        pw_strcat(name, mis, sizeof(name));
        pw_strcat(name, "X", sizeof(name));
        pw_strcat_int(name, i, sizeof(name));
        idx = Platform_AssetFind(name);
        if (idx < 0) continue;
        len = Platform_AssetSize(idx);
        if (len >= 0x7D00 || used + len > SAMPLES_MAX) continue;  /* size limit as in 0x46D6 */
        s_pcm_off[i] = used;
        s_pcm_len[i] = Platform_LoadAsset(idx, s_pcm + used, len);
        used += s_pcm_len[i];
    }
}

void pw_audio_enable(pw_bool on)
{
    s_on = on;
    if (!on) {
        s_dig_id = 0;
        s_spk_off = 0;
    }
}

pw_bool pw_audio_enabled(void)
{
    return s_on;
}

void pw_audio_play(int id)
{
    if (!s_on) {
        return;
    }
    if (id == -1) {
        s_dig_id = 0;
        s_dig_prio = 0;
        return;
    }
    if (id <= 0 || id >= PW_AUDIO_MAX_SFX) {
        return;
    }
    if (s_pcm_len[id] != 0 && id < 19) {
        /* 0xE15F: a playing sound of higher priority wins */
        if (s_dig_id != 0 && s_prio[id] < s_dig_prio) {
            return;
        }
        s_dig_id = id;
        s_dig_pos = 0;
        s_dig_prio = s_prio[id];
        return;
    }
    /* 0xE197: PC speaker */
    if (id - 1 < s_bank_count) {
        s_dig_prio = s_prio[id];
        s_spk_off = (pw_u32)(pw_read_u16_le(s_bank + 16 + 16 * (id - 1)) & ~1u);
        s_spk_tick_pos = 0;
        s_spk_div = 0;
    }
}

static int speaker_sample(int rate)
{
    pw_u32 tick_len;
    pw_u16 v;
    pw_u32 freq;

    if (s_spk_off == 0) {
        return 0;
    }
    /* one bank word per timer tick (1193182 / 9941 Hz) */
    tick_len = (pw_u32)(((double)rate * 9941.0 / 1193182.0) * 65536.0);
    if (s_spk_tick_pos == 0) {
        if (s_spk_off + 1 >= s_bank_len) {
            s_spk_off = 0;
            return 0;
        }
        v = pw_read_u16_le(s_bank + s_spk_off);
        if (v == 0xFFFF) {
            s_spk_off = 0;
            return 0;
        }
        if (v != 0xFFFE) {
            s_spk_div = v;
        }
    }
    s_spk_tick_pos += 65536u;
    if (s_spk_tick_pos >= tick_len) {
        s_spk_tick_pos = 0;
        s_spk_off += 2;
    }
    if (s_spk_div == 0) {
        return 0;
    }
    freq = (pw_u32)(PIT_HZ / s_spk_div);
    s_spk_phase += (pw_u32)(((double)freq / rate) * 65536.0);
    return (s_spk_phase & 0x8000u) ? SPK_VOLUME : -SPK_VOLUME;
}

static int digital_sample(int rate)
{
    pw_u32 i;
    int v;

    if (s_dig_id == 0) {
        return 0;
    }
    i = s_dig_pos >> 16;
    if (i >= s_pcm_len[s_dig_id]) {
        s_dig_id = 0;
        return 0;
    }
    v = ((int)s_pcm[s_pcm_off[s_dig_id] + i] - 128) * PCM_VOLUME;
    s_dig_pos += (pw_u32)(SAMPLE_RATE * 65536.0 / rate);
    return v;
}

void pw_audio_render(pw_s16 *out, int n, int rate)
{
    int i;
    long v;

    for (i = 0; i < n; i++) {
        v = (long)speaker_sample(rate) + digital_sample(rate);
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        out[i] = (pw_s16)v;
    }
}
