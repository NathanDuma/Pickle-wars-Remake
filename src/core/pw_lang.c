/*
 * pw_lang.c - see pw_lang.h.
 */
#include "pw_lang.h"
#include "pw_festive.h"
#include "pw_bytes.h"
#include "../platform/platform.h"

#include <string.h>

#define CAT_BYTES   (64u * 1024u)
#define CAT_MAX     2048

typedef struct {
    pw_u32 hash;
    pw_u16 off;
    pw_u16 pad;
} cat_entry;

static char      s_text[CAT_BYTES];         /* the catalog file, NULs put in */
static cat_entry s_cat[CAT_MAX];
static int       s_count;
static int       s_setting = PW_LANG_AUTO;

static pw_u32 fnv1a(const char *s)
{
    pw_u32 h = 2166136261UL;
    while (*s) {
        h ^= (pw_u8)*s++;
        h *= 16777619UL;
    }
    return h & 0xFFFFFFFFUL;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void pw_lang_init(void)
{
    int idx = Platform_AssetFind("LANG/RO/STRINGS");
    pw_u32 len, i, start;
    pw_u32 h;
    int k, d;
    cat_entry t;

    s_count = 0;
    if (idx < 0 || Platform_AssetSize(idx) >= CAT_BYTES) return;
    len = Platform_LoadAsset(idx, s_text, CAT_BYTES - 1);
    s_text[len] = '\0';
    i = 0;
    while (i < len && s_count < CAT_MAX) {
        start = i;
        while (i < len && s_text[i] != '\n') i++;
        if (i < len) s_text[i++] = '\0';
        if (i > start && s_text[i - 2] == '\r') s_text[i - 2] = '\0';
        /* XXXXXXXX<tab>text */
        h = 0;
        for (k = 0; k < 8; k++) {
            d = hexval(s_text[start + k]);
            if (d < 0) break;
            h = (h << 4) | (pw_u32)d;
        }
        if (k < 8 || s_text[start + 8] != '\t' || start + 9 >= CAT_BYTES) continue;
        s_cat[s_count].hash = h;
        s_cat[s_count].off = (pw_u16)(start + 9);
        s_count++;
    }
    /* sort by hash (insertion sort: a few hundred entries, once) */
    for (k = 1; k < s_count; k++) {
        t = s_cat[k];
        for (d = k - 1; d >= 0 && s_cat[d].hash > t.hash; d--) s_cat[d + 1] = s_cat[d];
        s_cat[d + 1] = t;
    }
}

void pw_lang_set(int setting)
{
    if (setting >= PW_LANG_AUTO && setting <= PW_LANG_ROMANIAN) s_setting = setting;
}

int pw_lang_setting(void) { return s_setting; }

pw_bool pw_lang_romanian(void)
{
    if (s_setting == PW_LANG_ROMANIAN) return PW_TRUE;
    if (s_setting == PW_LANG_ENGLISH) return PW_FALSE;
    return pw_festive_active();
}

const char *pw_tr(const char *s)
{
    pw_u32 h;
    int lo, hi, mid;

    if (s == NULL || s_count == 0 || !pw_lang_romanian() || *s == '\0') return s;
    h = fnv1a(s);
    lo = 0;
    hi = s_count - 1;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        if (s_cat[mid].hash == h) return s_text + s_cat[mid].off;
        if (s_cat[mid].hash < h) lo = mid + 1; else hi = mid - 1;
    }
    return s;
}

int pw_lang_asset(const char *name)
{
    char buf[48];
    const char *base;

    if (!pw_lang_romanian() || name == NULL) return -1;
    base = strrchr(name, '/');
    base = base != NULL ? base + 1 : name;
    buf[0] = '\0';
    pw_strcat(buf, "LANG/RO/", sizeof(buf));
    pw_strcat(buf, base, sizeof(buf));
    return Platform_AssetFind(buf);
}
