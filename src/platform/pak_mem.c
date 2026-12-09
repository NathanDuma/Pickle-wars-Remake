/*
 * pak_mem.c - pw.pak reader for PC builds (format: see tools/build_pak.py).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pak_mem.h"
#include "../core/pw_bytes.h"

#define PAK_NAME_LEN 32
#define PAK_ENTRY_LEN (PAK_NAME_LEN + 8)

static pw_u8 *s_data = NULL;
static pw_u32 s_len = 0;
static int    s_count = 0;
static char   s_names[1024][PAK_NAME_LEN];

pw_bool pak_open_file(const char *path)
{
    FILE *f;
    long len;
    int i;
    const pw_u8 *e;

    f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "Cannot open %s\n"
                        "Build it first:  python tools/build_pak.py <your Pickle Wars folder>\n", path);
        return PW_FALSE;
    }
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    s_data = (pw_u8 *)malloc((size_t)len);
    if (s_data == NULL || fread(s_data, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        fprintf(stderr, "Cannot read %s\n", path);
        return PW_FALSE;
    }
    fclose(f);
    s_len = (pw_u32)len;

    if (s_len < 12 || memcmp(s_data, "PWPK", 4) != 0 || pw_read_u32_le(s_data + 4) != 1) {
        fprintf(stderr, "%s is not a version 1 pw.pak\n", path);
        return PW_FALSE;
    }
    s_count = (int)pw_read_u32_le(s_data + 8);
    if (s_count > (int)(sizeof(s_names) / sizeof(s_names[0])) ||
        12u + (pw_u32)s_count * PAK_ENTRY_LEN > s_len) {
        fprintf(stderr, "%s: bad entry count\n", path);
        return PW_FALSE;
    }
    for (i = 0; i < s_count; i++) {
        e = s_data + 12 + i * PAK_ENTRY_LEN;
        memcpy(s_names[i], e, PAK_NAME_LEN);
        s_names[i][PAK_NAME_LEN - 1] = '\0';
        if (pw_read_u32_le(e + PAK_NAME_LEN) + pw_read_u32_le(e + PAK_NAME_LEN + 4) > s_len) {
            fprintf(stderr, "%s: entry %d out of range\n", path, i);
            return PW_FALSE;
        }
    }
    return PW_TRUE;
}

void pak_close(void)
{
    free(s_data);
    s_data = NULL;
    s_len = 0;
    s_count = 0;
}

int pak_count(void)
{
    return s_count;
}

const char *pak_name(int index)
{
    return (index >= 0 && index < s_count) ? s_names[index] : "";
}

int pak_find(const char *name)
{
    int i;
    for (i = 0; i < s_count; i++) {
        if (pw_strcmp(s_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

pw_u32 pak_size(int index)
{
    if (index < 0 || index >= s_count) {
        return 0;
    }
    return pw_read_u32_le(s_data + 12 + index * PAK_ENTRY_LEN + PAK_NAME_LEN + 4);
}

pw_u32 pak_load(int index, void *dst, pw_u32 max_size)
{
    const pw_u8 *e;
    pw_u32 size;
    if (index < 0 || index >= s_count) {
        return 0;
    }
    e = s_data + 12 + index * PAK_ENTRY_LEN;
    size = pw_read_u32_le(e + PAK_NAME_LEN + 4);
    if (size > max_size) {
        size = max_size;
    }
    memcpy(dst, s_data + pw_read_u32_le(e + PAK_NAME_LEN), size);
    return size;
}
