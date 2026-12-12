// pw_level.h - one level, as stored in the original .S files.
//
// A level file holds, in this order: a header (size, graphics sets, start
// position), tables of monsters, platforms and other objects, the
// "replacement" tables that say what a map cell turns into when an item there
// is taken, and four maps, each run-length compressed:
//   layer 0  background tile of each 16x16 cell
//   layer 1  object tile drawn in front
//   layer 2  attributes of each cell (low 4 bits: how to draw it)
//   grid     what is in each 8x8 collision cell (wall, ladder, item, ...)
// Format details: tools/level.py. Addresses in the original: re/NOTES.md.
#ifndef PW_LEVEL_H
#define PW_LEVEL_H

#include <stdbool.h>
#include <stdint.h>

#define PW_TILE       16           // map tiles are 16x16 pixels
#define PW_CELL       8            // positions and collisions use 8x8 cells (2 per tile)
#define PW_TILE_EMPTY 255          // layer 0/1 value meaning "no tile"

// How a map cell's background is drawn: the low 4 bits of layer 2.
enum {
    CELL_EMPTY    = 0,             // nothing
    CELL_BACKDROP = 1,             // the far background shows through
    CELL_SHEET    = 2,             // layer 0 is a cell of the BACK sheet (opaque)
    CELL_OBJECT   = 3,             // backdrop, then layer 0 is an object tile on top
};

// What a collision grid cell holds (only the values the code checks).
enum {
    GRID_EMPTY       = 0,
    GRID_LADDER      = 1,          // can be climbed and stood on (platforms use it as their floor)
    GRID_WALL        = 2,
    GRID_RAMP_LEFT   = 3,          // a slope that rises to the left
    GRID_RAMP_RIGHT  = 4,          // a slope that rises to the right
    GRID_FIRST_AIR   = 5,          // from here on the player cannot stand on it
    GRID_HAZARD      = 6,          // costs a carrot
    GRID_BUTTON      = 9,          // a moving platform's red button (with Enter)
    GRID_LAST_PLAIN  = 9,          // values up to here are walls, ladders and the like
    GRID_WARP        = 0x10,       // 0x10 + warp number (with Enter)
    GRID_KEY_DOOR    = 0x20,       // 0x20 + 2 * colour: a door; + 1: its key
    GRID_SHOOTER     = 0x30,       // 0x30 + n: SaladShooter n (replacement group 0)
    GRID_PICKUP      = 0x60,       // 0x60 + n: pickup n (replacement group 3)
};

// The original game's limits; a level over them is refused.
#define PW_MAX_MONSTERS 60
#define PW_MAX_SMALL    10         // drips, platforms, trucks, warps
#define PW_MAX_SWITCHES 160
#define PW_MAX_BREAKS   50
#define PW_MAX_GRID_W   222        // in 8x8 cells
#define PW_MAX_GRID_H   138

// Positions in these tables are in 8x8 cells.
typedef struct {
    int x, y;
    int type;                      // 0..8, see pw_monsters.h
} pw_level_monster;

typedef struct {                   // a drop that falls between two heights (no level uses them)
    int x;
    int top, bottom;
} pw_level_drip;

typedef struct {                   // a moving platform and the button that starts or stops it
    int x, y;                      // where it starts
    int end;                       // how far it goes: x for a horizontal one, y for a vertical one
    int button_x, button_y;
    int active;                    // moving from the start (non-zero) or waiting for the button
} pw_level_platform;

typedef struct {                   // drives back and forth between x_min and x_max
    int x_min, y, x_max;
} pw_level_truck;

typedef struct {                   // two-way: Enter at one end takes you to the other
    int x1, y1;
    int x2, y2;
} pw_level_warp;

typedef struct {
    int width, height;             // in 16x16 tiles
    int unknown_2;                 // read but never used by the game
    int back_set;                  // background tile picture: BACK<n>.SPR
    int tile_set;                  // object tile set: T<n>
    int backdrop;                  // far background picture: DROP<n>.SPR
    int palette;                   // P<n> (always 5)
    int start_x, start_y;          // player start, in 8x8 cells
    int exit_x, exit_y;            // the exit door, in 8x8 cells

    int num_monsters;
    pw_level_monster monsters[PW_MAX_MONSTERS];
    int monster_anim[PW_MAX_MONSTERS];   // window aliens (type 7): their entry in switches[], else -1
    int num_drips;
    pw_level_drip drips[PW_MAX_SMALL];
    int num_hplats;
    pw_level_platform hplats[PW_MAX_SMALL];
    int num_vplats;
    pw_level_platform vplats[PW_MAX_SMALL];
    int num_trucks;
    pw_level_truck trucks[PW_MAX_SMALL];
    int num_warps;
    pw_level_warp warps[PW_MAX_SMALL];

    // Map cells that are redrawn every frame because they change: switches
    // from the file, then one per window alien (added while loading).
    int num_switches;
    uint16_t switches[PW_MAX_SWITCHES];

    // Map cells with a breakable sphere in front.
    int num_breaks;
    uint16_t breaks[PW_MAX_BREAKS];

    // Replacement groups: when item n of group g is taken, its map cell gets
    // layer 0 = repl_tile[g][n] and layer 2 = repl_mode[g][n].
    // Group 0: SaladShooters (grid value 0x30 + n); its count is also how many
    // the level needs. Group 3: pickups (grid value 0x60 + n).
    int repl_count[4];
    uint8_t repl_tile[4][160];
    uint8_t repl_mode[4][160];

    // The maps, taken from the arena (pw_arena.h).
    uint8_t *layer[3];             // width * height, row by row
    uint8_t *grid;                 // (2 * width) columns of (2 * height) cells, column by column
} pw_level;

// Reads a level file into lv, taking the maps from the arena.
// Returns false if the file is cut short or breaks one of the original's limits.
bool pw_level_parse(pw_level *lv, const uint8_t *src, int len);

#endif // PW_LEVEL_H
