/*
 * pw_music.c - see pw_music.h.
 */
#include <string.h>
#include "pw_music.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

#define MUSIC_MAX   (32u * 1024u)
#define MAX_NOTES   128
#define MAX_LOOPS   4

static pw_u8   s_file[MUSIC_MAX];
static pw_u32  s_len;
static const pw_u8 *s_evnt;        /* EVNT data of the sequence */
static pw_u32  s_evnt_len;
static pw_u32  s_pos;
static pw_u32  s_wait;             /* ticks until the next event */
static pw_bool s_playing;
static pw_bool s_on = PW_TRUE;

static struct { pw_u8 chan, note; pw_u32 left; } s_notes[MAX_NOTES];
static int     s_num_notes;

static struct { pw_u32 pos; int count; } s_loops[MAX_LOOPS];
static int     s_num_loops;

static pw_u32 be32(const pw_u8 *p)
{
    return ((pw_u32)p[0] << 24) | ((pw_u32)p[1] << 16) | ((pw_u32)p[2] << 8) | p[3];
}

static void midi(int status, int d1, int d2)
{
    Platform_MidiOut((pw_u32)(status & 0xFF) | ((pw_u32)(d1 & 0x7F) << 8) | ((pw_u32)(d2 & 0x7F) << 16));
}

static void all_off(void)
{
    int c;

    for (c = 0; c < s_num_notes; c++) {
        midi(0x80 | s_notes[c].chan, s_notes[c].note, 0);
    }
    s_num_notes = 0;
    for (c = 0; c < 16; c++) {
        midi(0xB0 | c, 123, 0);           /* all notes off */
        midi(0xB0 | c, 121, 0);           /* reset controllers */
    }
}

/* Finds FORM XMID number `seq` and its EVNT chunk inside [p, p+len). */
static pw_bool find_seq(const pw_u8 *p, pw_u32 len, int *seq)
{
    pw_u32 i;
    pw_u32 sz;
    const pw_u8 *q;

    i = 0;
    while (i + 12 <= len) {
        sz = be32(p + i + 4);
        if (memcmp(p + i, "FORM", 4) == 0 && memcmp(p + i + 8, "XMID", 4) == 0) {
            if (*seq == 0) {
                /* chunks inside the form */
                q = p + i + 12;
                {
                    pw_u32 j = 0;
                    pw_u32 n = sz - 4;
                    while (j + 8 <= n && i + 12 + j + 8 <= len) {
                        pw_u32 csz = be32(q + j + 4);
                        if (memcmp(q + j, "EVNT", 4) == 0) {
                            s_evnt = q + j + 8;
                            s_evnt_len = csz;
                            if (i + 12 + j + 8 + csz > len) {
                                s_evnt_len = len - (i + 12 + j + 8);
                            }
                            return PW_TRUE;
                        }
                        j += 8 + csz + (csz & 1);
                    }
                }
                return PW_FALSE;
            }
            (*seq)--;
        } else if ((memcmp(p + i, "CAT ", 4) == 0 || memcmp(p + i, "FORM", 4) == 0)
                   && memcmp(p + i + 8, "XDIR", 4) != 0) {
            /* CAT XMID: descend */
            if (find_seq(p + i + 12, (sz - 4 <= len - i - 12) ? sz - 4 : len - i - 12, seq)) {
                return PW_TRUE;
            }
        }
        i += 8 + sz + (sz & 1);
    }
    return PW_FALSE;
}

pw_bool pw_music_play(const char *mis, int num, int seq)
{
    char name[32];
    int idx;

    pw_music_stop();
    name[0] = '\0';
    pw_strcat(name, mis, sizeof(name));
    pw_strcat(name, "/M", sizeof(name));
    pw_strcat_int(name, num, sizeof(name));
    idx = Platform_AssetFind(name);
    if (idx < 0 || Platform_AssetSize(idx) > MUSIC_MAX) {
        return PW_FALSE;
    }
    s_len = Platform_LoadAsset(idx, s_file, MUSIC_MAX);
    s_evnt = NULL;
    if (!find_seq(s_file, s_len, &seq) || s_evnt == NULL) {
        return PW_FALSE;
    }
    s_pos = 0;
    s_wait = 0;
    s_num_loops = 0;
    s_playing = PW_TRUE;
    return PW_TRUE;
}

void pw_music_stop(void)
{
    if (s_playing) {
        all_off();
    }
    s_playing = PW_FALSE;
}

pw_bool pw_music_playing(void)
{
    return s_playing;
}

void pw_music_enable(pw_bool on)
{
    if (!on && s_on) {
        all_off();
    }
    s_on = on;
}

static pw_u32 varlen(void)
{
    pw_u32 v = 0;
    pw_u8 b;

    do {
        if (s_pos >= s_evnt_len) return v;
        b = s_evnt[s_pos++];
        v = (v << 7) | (b & 0x7F);
    } while (b & 0x80);
    return v;
}

static pw_u8 next(void)
{
    return s_pos < s_evnt_len ? s_evnt[s_pos++] : 0;
}

/* runs events until a delay; returns PW_FALSE at the end of the track */
static pw_bool run_events(void)
{
    pw_u8 st;
    pw_u8 a;
    pw_u8 b;
    pw_u32 n;
    int guard;

    for (guard = 0; guard < 4096; guard++) {
        if (s_pos >= s_evnt_len) {
            return PW_FALSE;
        }
        st = s_evnt[s_pos];
        if (st < 0x80) {
            /* delay: consecutive bytes below 0x80 add up */
            n = 0;
            while (s_pos < s_evnt_len && s_evnt[s_pos] < 0x80) {
                n += s_evnt[s_pos++];
            }
            if (n > 0) {
                s_wait = n;
                return PW_TRUE;
            }
            continue;
        }
        s_pos++;
        switch (st & 0xF0) {
        case 0x90:
            a = next();
            b = next();
            n = varlen();
            if (b != 0) {
                if (s_on) midi(st, a, b);
                if (s_num_notes < MAX_NOTES) {
                    s_notes[s_num_notes].chan = (pw_u8)(st & 0x0F);
                    s_notes[s_num_notes].note = a;
                    s_notes[s_num_notes].left = n;
                    s_num_notes++;
                } else if (s_on) {
                    midi(0x80 | (st & 0x0F), a, 0);
                }
            }
            break;
        case 0x80:
        case 0xA0:
        case 0xE0:
            a = next();
            b = next();
            if (s_on) midi(st, a, b);
            break;
        case 0xB0:
            a = next();
            b = next();
            if (a == 116) {                         /* FOR */
                if (s_num_loops < MAX_LOOPS) {
                    s_loops[s_num_loops].pos = s_pos;
                    s_loops[s_num_loops].count = b;
                    s_num_loops++;
                }
            } else if (a == 117) {                  /* NEXT */
                if (s_num_loops > 0) {
                    int k = s_num_loops - 1;
                    if (s_loops[k].count == 0 || --s_loops[k].count > 0) {
                        s_pos = s_loops[k].pos;
                    } else {
                        s_num_loops--;
                    }
                }
            } else if (a < 110 || a > 120) {        /* 110..120: XMIDI control, not MIDI */
                if (s_on) midi(st, a, b);
            }
            break;
        case 0xC0:
        case 0xD0:
            a = next();
            if (s_on) midi(st, a, 0);
            break;
        default:                                    /* 0xF0 */
            if (st == 0xFF) {
                a = next();
                n = varlen();
                if (a == 0x2F) {
                    return PW_FALSE;
                }
                s_pos += n;
            } else {                                /* sysex */
                n = varlen();
                s_pos += n;
            }
            break;
        }
    }
    return PW_TRUE;                                 /* runaway loop: carry on next tick */
}

void pw_music_tick(void)
{
    int i;

    if (!s_playing) {
        return;
    }
    /* note-offs */
    for (i = 0; i < s_num_notes; ) {
        if (s_notes[i].left <= 1) {
            if (s_on) midi(0x80 | s_notes[i].chan, s_notes[i].note, 0);
            s_notes[i] = s_notes[--s_num_notes];
        } else {
            s_notes[i].left--;
            i++;
        }
    }
    if (s_wait > 0 && --s_wait > 0) {
        return;
    }
    if (!run_events()) {
        /* end of track: start over */
        s_pos = 0;
        s_num_loops = 0;
        s_wait = 0;
    }
}
