// test_save_image.c - checks of the EEPROM save image (src/platform/save_image.c).
// Prints "PASS save_image ..." or the first failure; exit code 0 / 1.
#include <stdio.h>
#include <string.h>
#include "save_image.h"

static int s_failed;

static void expect(int ok, const char *what)
{
    if (!ok && s_failed == 0) {
        printf("FAIL  save_image: %s\n", what);
    }
    if (!ok) s_failed++;
}

int main(void)
{
    static uint8_t img[SAVE_IMAGE_BYTES];
    uint8_t buf[256];
    uint8_t data[140];
    char name[16];
    int first;
    int count;

    for (int i = 0; i < (int)sizeof(data); i++) data[i] = (uint8_t)(i * 7 + 3);

    // a new cartridge (all 0xFF or all 0) is not valid, and becomes blank
    memset(img, 0xFF, sizeof(img));
    expect(!save_image_check(img), "an erased EEPROM counts as valid");
    expect(save_image_check(img), "the blank image made from it is not valid");
    expect(save_image_read(img, "SAVE1.PW1", buf, sizeof(buf)) == 0, "a blank image has a file");

    // every file the game uses goes in and comes back out
    expect(save_image_write(img, "CONFIG.PW1", data, 13, NULL, NULL), "CONFIG.PW1 (13 bytes) refused");
    for (int n = 0; n <= 10; n++) {
        snprintf(name, sizeof(name), "SAVE%d.PW1", n);
        data[0] = (uint8_t)n;
        expect(save_image_write(img, name, data, 37, &first, &count), "a SAVEn.PW1 refused");
        expect(first >= 2 && count >= 1 && (first + count) * SAVE_IMAGE_BLOCK <= SAVE_IMAGE_BYTES,
               "the blocks to write are outside the image");
    }
    data[0] = 3;
    expect(save_image_write(img, "HIGH.PW1", data, 140, NULL, NULL), "HIGH.PW1 (140 bytes) refused");
    expect(save_image_check(img), "the image is not valid after writing");
    for (int n = 0; n <= 10; n++) {
        snprintf(name, sizeof(name), "SAVE%d.PW1", n);
        expect(save_image_read(img, name, buf, sizeof(buf)) == 37 && buf[0] == n &&
               memcmp(buf + 1, data + 1, 36) == 0, "a SAVEn.PW1 reads back wrong");
    }
    expect(save_image_read(img, "HIGH.PW1", buf, sizeof(buf)) == 140 && memcmp(buf, data, 140) == 0,
           "HIGH.PW1 reads back wrong");
    expect(save_image_read(img, "CONFIG.PW1", buf, 4) == 4, "a short read is not cut to its buffer");

    // a shorter file replaces a longer one completely
    expect(save_image_write(img, "CONFIG.PW1", data, 8, NULL, NULL), "CONFIG.PW1 (8 bytes) refused");
    expect(save_image_read(img, "CONFIG.PW1", buf, sizeof(buf)) == 8, "CONFIG.PW1 keeps its old length");

    // names the game doesn't use, and files too long, are refused
    expect(!save_image_write(img, "SAVE11.PW1", data, 37, NULL, NULL), "SAVE11.PW1 accepted");
    expect(!save_image_write(img, "save1.pw1", data, 37, NULL, NULL), "a lower-case name accepted");
    expect(!save_image_write(img, "SAVE1.PW1", data, 38, NULL, NULL), "a 38-byte save accepted");
    expect(save_image_read(img, "OTHER.PW1", buf, sizeof(buf)) == 0, "an unknown file reads");

    // a damaged byte anywhere, or another version, resets everything
    static uint8_t copy[SAVE_IMAGE_BYTES];
    memcpy(copy, img, sizeof(img));
    copy[700] ^= 0x10;
    expect(!save_image_check(copy), "a damaged image counts as valid");
    expect(save_image_read(copy, "SAVE1.PW1", buf, sizeof(buf)) == 0, "a damaged image keeps its files");
    memcpy(copy, img, sizeof(img));
    copy[4] = (uint8_t)(SAVE_IMAGE_VERSION + 1);
    expect(!save_image_check(copy), "another version counts as valid");

    // the 4 Kbit EEPROM (512 bytes) is too small; the 16 Kbit one (2 KB) fits
    expect(save_image_used() <= SAVE_IMAGE_BYTES, "the files don't fit in 2 KB");

    if (s_failed == 0) {
        printf("PASS  save_image: all checks (%d of %d bytes used)\n", save_image_used(), SAVE_IMAGE_BYTES);
    }
    return s_failed == 0 ? 0 : 1;
}
