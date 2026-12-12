// save_image.h - every file the game saves, packed into one 2 KB block for the
// N64's cartridge EEPROM (16 Kbit). No Controller Pak.
//
// The game saves through Platform_FileWrite / Platform_FileRead with DOS file
// names. On the N64 those calls use this module instead: each name the game
// uses has a fixed place in the image, and the platform copies the image to
// and from the EEPROM. The PC test runner can use it too (pickle_headless
// --eeprom), so the layout is tested without a console.
//
// Layout (EEPROM blocks are 8 bytes; every slot starts on a block):
//   bytes 0..15     header: "PWSV", version (16 bits), checksum (32 bits) of
//                   bytes 16..2047, then zeros
//   then one slot per file, in this order:
//     CONFIG.PW1      up to 13 bytes
//     SAVE0..SAVE10   37 bytes each (SAVE0 "Last game played", SAVE10 the
//                     level-start save, 1..9 the player's)
//     HIGH.PW1        140 bytes
//   each slot: length (16 bits, 0 = no file), then the data
// All 16-bit and 32-bit numbers are little-endian, like the game's own files.
// A header that is wrong (a new cartridge, an old version, a damaged write)
// makes the whole image blank: every file reads as missing.
#ifndef PW_SAVE_IMAGE_H
#define PW_SAVE_IMAGE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    SAVE_IMAGE_BYTES   = 2048,   // the 16 Kbit EEPROM
    SAVE_IMAGE_BLOCK   = 8,      // EEPROM block size
    SAVE_IMAGE_VERSION = 1,
};

// After reading the EEPROM into img: true if it holds a valid image. If not,
// img is made blank (and should be written back whole).
bool save_image_check(uint8_t img[SAVE_IMAGE_BYTES]);

// Makes a blank image: valid header, no files.
void save_image_blank(uint8_t img[SAVE_IMAGE_BYTES]);

// Stores a file in the image and updates the header. False if the name is
// not one the game uses or the data is too long. The blocks to write back to
// the EEPROM are block 0..1 (the header) and first_block .. first_block +
// num_blocks - 1 (either pointer may be NULL).
bool save_image_write(uint8_t img[SAVE_IMAGE_BYTES], const char *name,
                      const void *buf, uint32_t len, int *first_block, int *num_blocks);

// Reads a file from the image: the number of bytes copied (at most max_len),
// 0 if there is no such file.
uint32_t save_image_read(const uint8_t img[SAVE_IMAGE_BYTES], const char *name,
                         void *buf, uint32_t max_len);

// Bytes of the image in use (for the size check in the tests).
int save_image_used(void);

#endif // PW_SAVE_IMAGE_H
