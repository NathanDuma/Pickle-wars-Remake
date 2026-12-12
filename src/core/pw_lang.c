// pw_lang.c - languages (see pw_lang.h).
#include <stdint.h>
#include <string.h>
#include "pw_lang.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

enum {
    STRINGS_MAX_BYTES = 64 * 1024,
    STRINGS_MAX       = 2048,
    HASH_DIGITS       = 8,
};

typedef struct {
    uint32_t hash;                 // of the English text
    int offset;                    // of the Romanian text in s_text
} entry;

static char  s_text[STRINGS_MAX_BYTES];   // the whole file, each line ended with '\0'
static entry s_entries[STRINGS_MAX];      // sorted by hash
static int   s_count;
static int   s_setting = PW_LANG_AUTO;

static uint32_t fnv1a(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s != '\0'; s++) {
        h ^= (uint8_t)*s;
        h *= 16777619u;
    }
    return h;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Reads "XXXXXXXX<tab>" at line; false if the line does not start that way.
static bool parse_hash(const char *line, uint32_t *hash)
{
    uint32_t h = 0;
    for (int k = 0; k < HASH_DIGITS; k++) {
        int d = hex_digit(line[k]);
        if (d < 0) {
            return false;
        }
        h = (h << 4) | (uint32_t)d;
    }
    *hash = h;
    return line[HASH_DIGITS] == '\t';
}

static void sort_by_hash(void)
{
    // Insertion sort: about a thousand entries, sorted once at start-up.
    for (int k = 1; k < s_count; k++) {
        entry e = s_entries[k];
        int d = k - 1;
        for (; d >= 0 && s_entries[d].hash > e.hash; d--) {
            s_entries[d + 1] = s_entries[d];
        }
        s_entries[d + 1] = e;
    }
}

void pw_lang_init(void)
{
    s_count = 0;
    int idx = Platform_AssetFind("LANG/RO/STRINGS");
    if (idx < 0 || Platform_AssetSize(idx) >= STRINGS_MAX_BYTES) {
        return;
    }
    int len = (int)Platform_LoadAsset(idx, s_text, STRINGS_MAX_BYTES - 1);
    s_text[len] = '\0';

    for (int i = 0; i < len && s_count < STRINGS_MAX; ) {
        int start = i;
        while (i < len && s_text[i] != '\n') {
            i++;
        }
        if (i < len) {
            s_text[i++] = '\0';               // end the line
        }
        if (i > start && s_text[i - 2] == '\r') {
            s_text[i - 2] = '\0';             // Windows line ending
        }
        uint32_t hash;
        if (!parse_hash(s_text + start, &hash) || start + HASH_DIGITS + 1 >= STRINGS_MAX_BYTES) {
            continue;
        }
        s_entries[s_count++] = (entry){ .hash = hash, .offset = start + HASH_DIGITS + 1 };
    }
    sort_by_hash();
}

void pw_lang_set(int setting)
{
    if (setting >= PW_LANG_AUTO && setting <= PW_LANG_ROMANIAN) {
        s_setting = setting;
    }
}

int pw_lang_setting(void)
{
    return s_setting;
}

bool pw_lang_romanian(void)
{
    return s_setting == PW_LANG_ROMANIAN;
}

const char *pw_tr(const char *s)
{
    if (s == NULL || *s == '\0' || s_count == 0 || !pw_lang_romanian()) {
        return s;
    }
    uint32_t h = fnv1a(s);
    int lo = 0, hi = s_count - 1;
    while (lo <= hi) {                         // binary search
        int mid = (lo + hi) / 2;
        if (s_entries[mid].hash == h) {
            return s_text + s_entries[mid].offset;
        }
        if (s_entries[mid].hash < h) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return s;
}

int pw_lang_asset(const char *name)
{
    if (!pw_lang_romanian() || name == NULL) {
        return -1;
    }
    const char *slash = strrchr(name, '/');
    const char *base = slash != NULL ? slash + 1 : name;
    char asset[48] = "";
    pw_str_append(asset, "LANG/RO/", sizeof(asset));
    pw_str_append(asset, base, sizeof(asset));
    return Platform_AssetFind(asset);
}
