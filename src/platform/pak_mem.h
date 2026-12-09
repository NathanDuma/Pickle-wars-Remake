/*
 * pak_mem.h - read a pw.pak that is fully loaded in memory.
 * Shared by the PC platform layers (SDL2, headless). The N64 layer will read
 * the table of contents from ROM instead.
 */
#ifndef PW_PAK_MEM_H
#define PW_PAK_MEM_H

#include "../core/pw_types.h"

/* Loads the whole file with stdio. Returns PW_FALSE (and prints why) on error. */
pw_bool pak_open_file(const char *path);
void    pak_close(void);

/* These back the Platform_Asset* functions */
int         pak_count(void);
const char *pak_name(int index);
int         pak_find(const char *name);
pw_u32      pak_size(int index);
pw_u32      pak_load(int index, void *dst, pw_u32 max_size);

#endif /* PW_PAK_MEM_H */
