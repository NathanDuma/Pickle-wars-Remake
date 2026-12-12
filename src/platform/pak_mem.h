/*
 * pak_mem.h - read a pw.pak that is fully loaded in memory.
 * Shared by the PC platform layers (SDL2, headless). The N64 layer will read
 * the table of contents from ROM instead.
 */
#ifndef PW_PAK_MEM_H
#define PW_PAK_MEM_H

#include "../core/pw_types.h"

/* Loads the whole file with stdio. Returns false (and prints why) on error. */
bool pak_open_file(const char *path);
void    pak_close(void);

/* These back the Platform_Asset* functions */
int         pak_count(void);
const char *pak_name(int index);
int         pak_find(const char *name);
uint32_t      pak_size(int index);
uint32_t      pak_load(int index, void *dst, uint32_t max_size);

#endif /* PW_PAK_MEM_H */
