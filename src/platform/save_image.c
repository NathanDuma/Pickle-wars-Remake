// save_image.c - the game's saves in one EEPROM-sized block (see save_image.h).
#include <string.h>
#include "save_image.h"

enum {
    HEADER_BYTES = 16,
    LEN_BYTES    = 2,
    SAVE_SLOTS   = 11,           // SAVE0 .. SAVE10
    SLOT_COUNT   = 1 + SAVE_SLOTS + 1,
};

// The files, in image order, and the most each can hold.
static const struct {
    const char *name;
    int max;
} k_files[SLOT_COUNT] = {
    { "CONFIG.PW1", 13 },
    { "SAVE0.PW1", 37 }, { "SAVE1.PW1", 37 }, { "SAVE2.PW1", 37 }, { "SAVE3.PW1", 37 },
    { "SAVE4.PW1", 37 }, { "SAVE5.PW1", 37 }, { "SAVE6.PW1", 37 }, { "SAVE7.PW1", 37 },
    { "SAVE8.PW1", 37 }, { "SAVE9.PW1", 37 }, { "SAVE10.PW1", 37 },
    { "HIGH.PW1", 140 },
};

static int slot_bytes(int i)
{
    int n = LEN_BYTES + k_files[i].max;
    return (n + SAVE_IMAGE_BLOCK - 1) / SAVE_IMAGE_BLOCK * SAVE_IMAGE_BLOCK;
}

// Where slot i starts in the image.
static int slot_offset(int i)
{
    int off = HEADER_BYTES;
    for (int k = 0; k < i; k++) {
        off += slot_bytes(k);
    }
    return off;
}

static int find(const char *name)
{
    for (int i = 0; i < SLOT_COUNT; i++) {
        if (strcmp(k_files[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static uint32_t checksum(const uint8_t *img)
{
    uint32_t h = 2166136261u;                  // FNV-1a
    for (int i = HEADER_BYTES; i < SAVE_IMAGE_BYTES; i++) {
        h = (h ^ img[i]) * 16777619u;
    }
    return h;
}

static void put_header(uint8_t *img)
{
    uint32_t sum = checksum(img);
    memset(img, 0, HEADER_BYTES);
    memcpy(img, "PWSV", 4);
    img[4] = (uint8_t)SAVE_IMAGE_VERSION;
    img[5] = (uint8_t)(SAVE_IMAGE_VERSION >> 8);
    for (int k = 0; k < 4; k++) {
        img[6 + k] = (uint8_t)(sum >> (8 * k));
    }
}

void save_image_blank(uint8_t img[SAVE_IMAGE_BYTES])
{
    memset(img, 0, SAVE_IMAGE_BYTES);
    put_header(img);
}

bool save_image_check(uint8_t img[SAVE_IMAGE_BYTES])
{
    uint32_t sum = 0;
    for (int k = 0; k < 4; k++) {
        sum |= (uint32_t)img[6 + k] << (8 * k);
    }
    bool ok = memcmp(img, "PWSV", 4) == 0 &&
              (img[4] | (img[5] << 8)) == SAVE_IMAGE_VERSION &&
              sum == checksum(img);
    for (int i = 0; ok && i < SLOT_COUNT; i++) {     // every length must make sense
        const uint8_t *s = img + slot_offset(i);
        ok = (s[0] | (s[1] << 8)) <= k_files[i].max;
    }
    if (!ok) {
        save_image_blank(img);
    }
    return ok;
}

bool save_image_write(uint8_t img[SAVE_IMAGE_BYTES], const char *name,
                      const void *buf, uint32_t len, int *first_block, int *num_blocks)
{
    int i = find(name);
    if (i < 0 || len > (uint32_t)k_files[i].max) {
        return false;
    }
    uint8_t *s = img + slot_offset(i);
    memset(s, 0, (size_t)slot_bytes(i));
    s[0] = (uint8_t)len;
    s[1] = (uint8_t)(len >> 8);
    memcpy(s + LEN_BYTES, buf, len);
    put_header(img);
    if (first_block != NULL) *first_block = slot_offset(i) / SAVE_IMAGE_BLOCK;
    if (num_blocks != NULL) *num_blocks = slot_bytes(i) / SAVE_IMAGE_BLOCK;
    return true;
}

uint32_t save_image_read(const uint8_t img[SAVE_IMAGE_BYTES], const char *name,
                         void *buf, uint32_t max_len)
{
    int i = find(name);
    if (i < 0) {
        return 0;
    }
    const uint8_t *s = img + slot_offset(i);
    uint32_t len = (uint32_t)(s[0] | (s[1] << 8));
    if (len > (uint32_t)k_files[i].max) {
        return 0;
    }
    if (len > max_len) {
        len = max_len;
    }
    memcpy(buf, s + LEN_BYTES, len);
    return len;
}

int save_image_used(void)
{
    return slot_offset(SLOT_COUNT);
}
