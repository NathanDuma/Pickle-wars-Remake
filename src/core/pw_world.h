// pw_world.h - a loaded level and everything needed to draw it.
//
// pw_world_load() reads a level file and the pictures it uses: the status
// bar (STATIC.SPR), the background tile sheet (BACK<n>.SPR), the far
// background (DROP<n>.SPR), the object tiles (T<n>), the player and monster
// sprites, the palette, the font and the level's mail. Everything goes into
// the arena, which is reset for each level.
//
// Drawing has two passes: pw_world_draw() (status bar, then each map cell's
// background) before the sprites, and pw_world_draw_front() (the parts of the
// map in front, which can hide the player) after them.
// Used by the game (pw_play.c) and the level viewer (pw_viewer.c).
#ifndef PW_WORLD_H
#define PW_WORLD_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_level.h"
#include "pw_gfx.h"
#include "pw_font.h"
#include "pw_types.h"

#define PW_MAX_LEVELS 64
#define PW_MAIL_LINES 84               // 6 letters of 14 lines (4 in episodes 2 and 3)
#define PW_MAIL_LINE_LEN 40

// The window in STATIC.SPR where the level shows, and where map cell (0, 0)
// of the view is drawn.
#define PW_VIEW_X 12
#define PW_VIEW_Y 21
#define PW_VIEW_W 296
#define PW_VIEW_H 135
#define PW_MAP_ORIGIN_X 12
#define PW_MAP_ORIGIN_Y 20

typedef struct {
    pw_level lv;
    int episode;                       // 1..3
    int number;                        // level number in the episode, from 0
    uint8_t *hud;                      // STATIC.SPR, 320x200
    uint8_t *back;                     // BACK<n>.SPR
    uint8_t *drop;                     // DROP<n>.SPR
    pw_ctileset objects;               // T<n>
    pw_ctileset player;                // player frames: .10 or .11
    pw_ctileset sprites;               // monster sprites: .12
    uint8_t palette[PW_PALETTE_BYTES];
    int player_set;                    // 0: .10 (Dave), 1: .11 (Linda)
    pw_font font;
    char mail[PW_MAIL_LINES][PW_MAIL_LINE_LEN];   // this level's letters
    bool ok;
} pw_world;

// Finds the level files in the pak and puts them in play order
// (PW1.S0 .. PW3.S14). Returns how many there are.
int pw_world_list_levels(void);
int pw_world_level_count(void);
const char *pw_world_level_name(int index);

// Which player a level uses (0: Dave, 1: Linda).
int pw_world_player_set(int episode, int number);

// Letters per level: 6 in episode 1, 4 in episodes 2 and 3.
int pw_world_mails_per_level(int episode);

// Loads the level's letters again, in the language now in use.
void pw_world_reload_mail(pw_world *w);

// Resets the arena and loads level `index` (in play order) with all its pictures.
bool pw_world_load(pw_world *w, int index);

// Animated map cells (the level's switches) cycle through 4 tiles in a row.
// Call once per frame; counter is the shared animation step (0..3).
void pw_world_animate(pw_world *w, int *counter);

// The two drawing passes, for a camera given in 8x8 cells.
void pw_world_draw(const pw_world *w, uint8_t *fb, int cam_cell_x, int cam_cell_y);
void pw_world_draw_front(const pw_world *w, uint8_t *fb, int cam_cell_x, int cam_cell_y);

// Finds "arc_a/entry", or else "arc_b/entry" (arc_b may be NULL).
int pw_asset_find2(const char *entry, const char *arc_a, const char *arc_b);
// Loads an asset into the arena; NULL if idx < 0 or there is no room.
uint8_t *pw_asset_load(int idx, uint32_t *len);
// Loads an .SPR picture as a 320x200 screen.
uint8_t *pw_asset_load_page(int idx);

#endif // PW_WORLD_H
