// pak_rom.c - the pw.pak in ROM (see pak_rom.h). Same format as pak_mem.c:
// "PWPK", version 1, count, then count entries of name[32], offset, size
// (little-endian), then the data.
#include <string.h>
#include "pak_rom.h"
#include "../core/pw_bytes.h"

enum {
    NAME_LEN   = 32,
    ENTRY_LEN  = NAME_LEN + 8,
    MAX_ASSETS = 1024,
    CHUNK      = 4096,         // bounce buffer for unaligned reads
};

static pak_rom_read_fn s_read;
static uint32_t s_pak_size;
static int s_count;
static char s_names[MAX_ASSETS][NAME_LEN];
static uint32_t s_offset[MAX_ASSETS];
static uint32_t s_size[MAX_ASSETS];
static uint8_t s_bounce[CHUNK] __attribute__((aligned(16)));

// Copies len bytes at any offset into any dst, through aligned reads.
static bool read_any(uint32_t offset, uint8_t *dst, uint32_t len)
{
    while (len > 0) {
        uint32_t start = offset & ~7u;
        uint32_t skip = offset - start;
        uint32_t n = CHUNK - skip;
        if (n > len) n = len;
        uint32_t want = (skip + n + 7) & ~7u;
        if (!s_read(start, s_bounce, want)) {
            return false;
        }
        memcpy(dst, s_bounce + skip, n);
        dst += n;
        offset += n;
        len -= n;
    }
    return true;
}

bool pak_rom_open(pak_rom_read_fn read, uint32_t size)
{
    uint8_t head[12];
    uint8_t e[ENTRY_LEN];

    s_read = read;
    s_pak_size = size;
    s_count = 0;
    if (size < 12 || !read_any(0, head, 12) || memcmp(head, "PWPK", 4) != 0 ||
        pw_read_u32_le(head + 4) != 1) {
        return false;
    }
    uint32_t count = pw_read_u32_le(head + 8);
    if (count > MAX_ASSETS || 12u + count * ENTRY_LEN > size) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (!read_any(12 + i * ENTRY_LEN, e, ENTRY_LEN)) {
            return false;
        }
        memcpy(s_names[i], e, NAME_LEN);
        s_names[i][NAME_LEN - 1] = '\0';
        s_offset[i] = pw_read_u32_le(e + NAME_LEN);
        s_size[i] = pw_read_u32_le(e + NAME_LEN + 4);
        if (s_offset[i] > size || s_size[i] > size - s_offset[i]) {
            return false;
        }
    }
    s_count = (int)count;
    return true;
}

int pak_rom_count(void)
{
    return s_count;
}

const char *pak_rom_name(int index)
{
    return (index >= 0 && index < s_count) ? s_names[index] : "";
}

int pak_rom_find(const char *name)
{
    for (int i = 0; i < s_count; i++) {
        if (pw_str_equal(s_names[i], name)) {
            return i;
        }
    }
    return -1;
}

uint32_t pak_rom_size(int index)
{
    return (index >= 0 && index < s_count) ? s_size[index] : 0;
}

uint32_t pak_rom_load(int index, void *dst, uint32_t max_size)
{
    if (index < 0 || index >= s_count) {
        return 0;
    }
    uint32_t n = s_size[index] < max_size ? s_size[index] : max_size;
    return read_any(s_offset[index], (uint8_t *)dst, n) ? n : 0;
}
