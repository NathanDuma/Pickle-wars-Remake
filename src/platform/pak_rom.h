// pak_rom.h - read a pw.pak that stays where it is (the N64 cartridge ROM),
// through a read function: only the table of contents is kept in memory, and
// each asset is read when the game asks for it. Portable, so the PC tests
// check it against pak_mem.c (tests/test_n64_logic.c).
#ifndef PW_PAK_ROM_H
#define PW_PAK_ROM_H

#include <stdbool.h>
#include <stdint.h>

// Reads len bytes at offset in the pak into dst. dst is 8-byte aligned and
// offset and len are multiples of 8 (what the N64's cartridge DMA wants).
typedef bool (*pak_rom_read_fn)(uint32_t offset, void *dst, uint32_t len);

// Reads the table of contents. size: the pak's size in bytes.
bool pak_rom_open(pak_rom_read_fn read, uint32_t size);

int pak_rom_count(void);
const char *pak_rom_name(int index);
int pak_rom_find(const char *name);              // -1 if missing
uint32_t pak_rom_size(int index);
uint32_t pak_rom_load(int index, void *dst, uint32_t max_size);   // bytes copied

#endif // PW_PAK_ROM_H
