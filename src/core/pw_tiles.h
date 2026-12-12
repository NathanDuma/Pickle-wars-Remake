// pw_tiles.h - numbers of the object tiles and sheet cells the code refers to.
//
// Object tiles come from a level's tile set (T<n>); some numbers mean a
// different item in different tile sets. Sheet cells are 16x16 cells of a
// BACK<n>.SPR picture, numbered row by row, 20 to a row.
#ifndef PW_TILES_H
#define PW_TILES_H

enum {
    TILE_SHOT_RIGHT   = 35,        // a thrown vegetable, flying right
    TILE_SHOT_LEFT    = 36,        // ... and left
    TILE_SHOOTER      = 39,        // the SaladShooter pickup
    TILE_ITEM_56      = 56,        // hamburger in tile sets 3, 4, 10; purple gem in 5, 7, 8
    TILE_SODA         = 57,        // a can of soda
    TILE_ITEM_58      = 58,        // pickle in set 10; ice cream in 3, 4; orb in 5, 7, 8
    TILE_CARROT       = 59,        // the carrot (health)
    TILE_DOOR_SLIDE   = 0x5D,      // the piece of door that slides down as it opens
};

// The BACK sheets hold a second copy of the pickups, drawn over a background,
// for map cells that show an item as part of the background.
enum {
    SHEET_SHOOTER = 235,
    SHEET_ITEM_56 = 236,
    SHEET_SODA    = 237,
    SHEET_ITEM_58 = 238,
    SHEET_CARROT  = 239,
};

#endif // PW_TILES_H
