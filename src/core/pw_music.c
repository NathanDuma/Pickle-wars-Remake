// pw_music.c - the music player (see pw_music.h).
#include <string.h>
#include "pw_music.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

enum {
    FILE_MAX  = 32 * 1024,
    MAX_NOTES = 128,                 // notes sounding at once
    MAX_LOOPS = 4,                   // loops inside loops
    MAX_EVENTS_PER_TICK = 4096,      // guards against a song that never waits
};

// XMIDI controllers that steer the player and are not sent on as MIDI.
enum {
    CC_FIRST_XMIDI = 110,
    CC_LOOP_START  = 116,
    CC_LOOP_END    = 117,
    CC_LAST_XMIDI  = 120,
};

static uint8_t s_file[FILE_MAX];
static const uint8_t *s_events;      // the song's EVNT data, inside s_file
static uint32_t s_events_len;
static uint32_t s_pos;               // next byte of s_events
static uint32_t s_wait;              // ticks until the next event
static bool s_playing;
static bool s_on = true;

typedef struct {
    uint8_t channel, note;
    uint32_t ticks_left;
} sounding_note;

static sounding_note s_notes[MAX_NOTES];
static int s_num_notes;

typedef struct {
    uint32_t start;                  // position just after the loop-start event
    int count;                       // times left; 0 = forever
} loop;

static loop s_loops[MAX_LOOPS];
static int s_num_loops;

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void send_midi(int status, int data1, int data2)
{
    Platform_MidiOut((uint32_t)(status & 0xFF) | ((uint32_t)(data1 & 0x7F) << 8) |
                     ((uint32_t)(data2 & 0x7F) << 16));
}

static void send_note_off(int channel, int note)
{
    send_midi(0x80 | channel, note, 0);
}

static void silence_all(void)
{
    for (int i = 0; i < s_num_notes; i++) {
        send_note_off(s_notes[i].channel, s_notes[i].note);
    }
    s_num_notes = 0;
    for (int channel = 0; channel < 16; channel++) {
        send_midi(0xB0 | channel, 123, 0);         // all notes off
        send_midi(0xB0 | channel, 121, 0);         // reset controllers
    }
}

// ---- finding a song in the file ---------------------------------------------
//
// An XMIDI file is a tree of IFF chunks: 4-byte name, 4-byte big-endian size,
// then the data (padded to an even size). The songs are "FORM XMID" chunks,
// usually inside a "CAT XMID"; each holds an "EVNT" chunk with the events.

static bool chunk_is(const uint8_t *chunk, const char *name)
{
    return memcmp(chunk, name, 4) == 0;
}

// Finds the EVNT chunk inside one FORM XMID (form points to its "FORM").
static bool find_events(const uint8_t *form, uint32_t form_size, uint32_t room)
{
    const uint8_t *inside = form + 12;
    uint32_t inside_size = form_size - 4;        // the size counts the "XMID" name too

    for (uint32_t j = 0; j + 8 <= inside_size && 12 + j + 8 <= room; ) {
        uint32_t size = read_be32(inside + j + 4);
        if (chunk_is(inside + j, "EVNT")) {
            s_events = inside + j + 8;
            s_events_len = size;
            if (12 + j + 8 + size > room) {      // cut short: use what is there
                s_events_len = room - (12 + j + 8);
            }
            return true;
        }
        j += 8 + size + (size & 1);
    }
    return false;
}

// Looks for song number *seq in [p, p + len), counting *seq down as it passes songs.
static bool find_song(const uint8_t *p, uint32_t len, int *seq)
{
    for (uint32_t i = 0; i + 12 <= len; ) {
        uint32_t size = read_be32(p + i + 4);
        bool is_form = chunk_is(p + i, "FORM");
        if (is_form && chunk_is(p + i + 8, "XMID")) {
            if (*seq == 0) {
                return find_events(p + i, size, len - i);
            }
            (*seq)--;
        } else if ((chunk_is(p + i, "CAT ") || is_form) && !chunk_is(p + i + 8, "XDIR")) {
            uint32_t room = len - i - 12;
            if (find_song(p + i + 12, size - 4 <= room ? size - 4 : room, seq)) {
                return true;
            }
        }
        i += 8 + size + (size & 1);
    }
    return false;
}

// The song playing, for a platform that plays songs itself (Platform_MusicSong).
static char s_song_name[32];
static int  s_song_seq;

// Tells the platform which song should be heard now (none: music off or stopped).
static void tell_platform(void)
{
    Platform_MusicSong(s_playing && s_on ? s_song_name : NULL, s_song_seq);
}

bool pw_music_play(const char *mis, int num, int seq)
{
    char name[32] = "";
    int first_seq = seq;

    pw_music_stop();
    pw_str_append(name, mis, sizeof(name));
    pw_str_append(name, "/M", sizeof(name));
    pw_str_append_int(name, num, sizeof(name));
    int idx = Platform_AssetFind(name);
    if (idx < 0 || Platform_AssetSize(idx) > FILE_MAX) {
        return false;
    }
    uint32_t len = Platform_LoadAsset(idx, s_file, FILE_MAX);
    s_events = NULL;
    if (!find_song(s_file, len, &seq) || s_events == NULL) {
        return false;
    }
    s_pos = 0;
    s_wait = 0;
    s_num_loops = 0;
    s_playing = true;
    s_song_name[0] = '\0';
    pw_str_append(s_song_name, name, sizeof(s_song_name));
    s_song_seq = first_seq;
    tell_platform();
    return true;
}

void pw_music_stop(void)
{
    if (s_playing) {
        silence_all();
        s_playing = false;
        tell_platform();
    }
}

bool pw_music_playing(void)
{
    return s_playing;
}

void pw_music_enable(bool on)
{
    if (!on && s_on) {
        silence_all();
    }
    bool changed = on != s_on;
    s_on = on;
    if (changed) {
        tell_platform();
    }
}

// ---- playing ---------------------------------------------------------------

static uint8_t next_byte(void)
{
    return s_pos < s_events_len ? s_events[s_pos++] : 0;
}

// A MIDI variable-length number: 7 bits per byte, top bit set on all but the last.
static uint32_t next_varlen(void)
{
    uint32_t v = 0;
    uint8_t b;

    do {
        if (s_pos >= s_events_len) {
            return v;
        }
        b = s_events[s_pos++];
        v = (v << 7) | (b & 0x7F);
    } while (b & 0x80);
    return v;
}

static void note_on(int status)
{
    uint8_t note = next_byte();
    uint8_t velocity = next_byte();
    uint32_t length = next_varlen();

    if (velocity == 0) {
        return;
    }
    if (s_on) {
        send_midi(status, note, velocity);
    }
    if (s_num_notes < MAX_NOTES) {
        s_notes[s_num_notes++] = (sounding_note){ .channel = (uint8_t)(status & 0x0F),
                                                  .note = note, .ticks_left = length };
    } else if (s_on) {
        send_note_off(status & 0x0F, note);      // no room to remember it: stop it now
    }
}

static void controller(int status)
{
    uint8_t number = next_byte();
    uint8_t value = next_byte();

    if (number == CC_LOOP_START) {
        if (s_num_loops < MAX_LOOPS) {
            s_loops[s_num_loops++] = (loop){ .start = s_pos, .count = value };
        }
    } else if (number == CC_LOOP_END) {
        if (s_num_loops > 0) {
            loop *l = &s_loops[s_num_loops - 1];
            if (l->count == 0 || --l->count > 0) {
                s_pos = l->start;            // round again
            } else {
                s_num_loops--;
            }
        }
    } else if (number < CC_FIRST_XMIDI || number > CC_LAST_XMIDI) {
        if (s_on) {
            send_midi(status, number, value);
        }
    }
}

// Runs events until the song waits. Returns false at the end of the song.
static bool run_events(void)
{
    for (int guard = 0; guard < MAX_EVENTS_PER_TICK; guard++) {
        if (s_pos >= s_events_len) {
            return false;
        }
        uint8_t status = s_events[s_pos];
        if (status < 0x80) {
            // a wait: bytes below 0x80 in a row add up
            uint32_t ticks = 0;
            while (s_pos < s_events_len && s_events[s_pos] < 0x80) {
                ticks += s_events[s_pos++];
            }
            if (ticks > 0) {
                s_wait = ticks;
                return true;
            }
            continue;
        }
        s_pos++;
        switch (status & 0xF0) {
        case 0x90:
            note_on(status);
            break;
        case 0x80:                           // note off, key pressure, pitch bend
        case 0xA0:
        case 0xE0: {
            uint8_t a = next_byte();
            uint8_t b = next_byte();
            if (s_on) {
                send_midi(status, a, b);
            }
            break;
        }
        case 0xB0:
            controller(status);
            break;
        case 0xC0:                           // program change, channel pressure
        case 0xD0: {
            uint8_t a = next_byte();
            if (s_on) {
                send_midi(status, a, 0);
            }
            break;
        }
        default:                             // 0xF0: meta event or system exclusive
            if (status == 0xFF) {
                uint8_t type = next_byte();
                uint32_t length = next_varlen();
                if (type == 0x2F) {          // end of track
                    return false;
                }
                s_pos += length;
            } else {
                s_pos += next_varlen();
            }
            break;
        }
    }
    return true;                             // too many events at once: go on next tick
}

void pw_music_tick(void)
{
    if (!s_playing) {
        return;
    }
    for (int i = 0; i < s_num_notes; ) {      // stop the notes whose time is up
        if (s_notes[i].ticks_left <= 1) {
            if (s_on) {
                send_note_off(s_notes[i].channel, s_notes[i].note);
            }
            s_notes[i] = s_notes[--s_num_notes];
        } else {
            s_notes[i].ticks_left--;
            i++;
        }
    }
    if (s_wait > 0 && --s_wait > 0) {
        return;
    }
    if (!run_events()) {                      // end of the song: start again
        s_pos = 0;
        s_num_loops = 0;
        s_wait = 0;
    }
}
