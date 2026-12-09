/*
 * pw_level.h - level data, parsed from the original .S files.
 *
 * Mirrors load_level() in PW1.EXE (unpacked image offset 0x28BD) and its
 * RLE helper (0x2668). Format notes: JOURNAL.md and tools/level.py.
 */
#ifndef PW_LEVEL_H
#define PW_LEVEL_H

#include "pw_types.h"

#define PW_TILE 16                 /* map tiles are 16x16 pixels          */
#define PW_CELL 8                  /* positions/collision use 8-px cells   */
#define PW_TILE_EMPTY 255          /* layer 0/1 value meaning "no tile"    */

#define PW_MAX_MONSTERS 60
#define PW_MAX_SMALL    10         /* drips, platforms, trucks, warps      */
#define PW_MAX_SWITCHES 160
#define PW_MAX_BREAKS   50

typedef struct {
    pw_u16 maxx, maxy;             /* size in 16-px tiles                  */
    pw_u16 unknown_2;
    pw_u16 back_set;               /* BACK<n>.SPR background tile page     */
    pw_u16 tile_set;               /* T<n> compiled object tile set        */
    pw_u16 backdrop;               /* DROP<n>.SPR parallax backdrop        */
    pw_u16 palette;                /* P<n> gameplay palette (always 5)     */
    pw_u16 start_x, start_y;       /* player start, 8-px cells             */
    pw_u16 unknown_9, unknown_10;

    /* object tables, raw words as stored (field meanings still TBD) */
    pw_u16 num_monsters;  pw_u16 monsters[PW_MAX_MONSTERS][3];
    pw_s16 monster_anim[PW_MAX_MONSTERS];   /* type 7: index in the animated-cell list (DS:841A) */
    pw_u16 num_drips;     pw_u16 drips[PW_MAX_SMALL][3];
    pw_u16 num_hplats;    pw_u16 hplats[PW_MAX_SMALL][6];
    pw_u16 num_vplats;    pw_u16 vplats[PW_MAX_SMALL][6];
    pw_u16 num_trucks;    pw_u16 trucks[PW_MAX_SMALL][3];
    pw_u16 num_warps;     pw_u16 warps[PW_MAX_SMALL][4];
    pw_u16 num_switches;  pw_u16 switches[PW_MAX_SWITCHES];
    pw_u16 num_breaks;    pw_u16 breaks[PW_MAX_BREAKS];

    /* Replacement tables ("bonus" groups), image 0x30F4. When item n of a
     * group is taken, its map cell becomes layer0 = tile[n], layer2 = mode[n].
     * Group 0 = SaladShooters (grid 0x30+n), group 3 = pickups (grid 0x60+n).
     * Group counts live at DS:84CC+2*g (group 0 count = SaladShooters needed). */
    pw_u16 repl_count[4];
    pw_u8  repl_tile[4][160];       /* DS:84A2 + 4*g (far pointers) */
    pw_u8  repl_mode[4][160];       /* DS:86E6 + 4*g                */

    /* maps (allocated from the arena) */
    pw_u8 *layer[3];               /* maxx*maxy, row-major: 0 back, 1 objects, 2 attributes */
    pw_u8 *grid;                   /* (2*maxx) columns of (2*maxy) cells, column-major      */
} pw_level;

/* Parses src into lv. Allocates the maps from the arena.
 * Returns PW_FALSE if the data breaks one of the original's limits. */
pw_bool pw_level_parse(pw_level *lv, const pw_u8 *src, pw_u32 len);

#endif /* PW_LEVEL_H */
