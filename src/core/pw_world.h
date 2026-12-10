/*
 * pw_world.h - a loaded level plus everything needed to draw it.
 * Shared by the game (pw_play.c) and the viewer (pw_viewer.c).
 */
#ifndef PW_WORLD_H
#define PW_WORLD_H

#include "pw_types.h"
#include "pw_level.h"
#include "pw_gfx.h"
#include "pw_font.h"

#define PW_MAX_LEVELS 64
#define PW_MAIL_LINES 84
#define PW_MAIL_LINE_LEN 40

/* Where the original draws the map: tile origin (12,20); the visible
 * playfield window inside STATIC.SPR is x 12..307, y 21..155. */
#define PW_VIEW_X 12
#define PW_VIEW_Y 21
#define PW_VIEW_W 296
#define PW_VIEW_H 135
#define PW_MAP_ORIGIN_X 12
#define PW_MAP_ORIGIN_Y 20

typedef struct {
    pw_level    lv;
    int         episode;          /* 1..3 */
    int         number;           /* level number within the episode */
    pw_u8      *hud;              /* STATIC.SPR decoded */
    pw_u8      *back;             /* BACK<n>.SPR decoded */
    pw_u8      *drop;             /* DROP<n>.SPR decoded */
    pw_ctileset objects;          /* T<n> compiled object tiles */
    pw_ctileset player;           /* PW1.10 / PW.10 player frames */
    pw_ctileset sprites;          /* PW1.12 / PW.12 monster sprites */
    pw_u8       palette[PW_PALETTE_BYTES];
    int         player_set;       /* 0 = .10, 1 = .11 (pw_world_player_set) */
    pw_font     font;             /* PW1.FT0 / PW.FT0 */
    /* this level's mail messages (PW1.15, PW2.15, PW3.15): 6 x 14 lines,
     * picked by f_028BD at level load */
    char        mail[PW_MAIL_LINES][PW_MAIL_LINE_LEN];
    pw_bool     ok;
} pw_world;

/* Builds the ordered level list (PW1.S0 .. PW3.S14). Returns the count. */
int  pw_world_list_levels(void);

/* episode differences (see JOURNAL 2026-12-10 "episodes 2 and 3") */
int  pw_world_player_set(int episode, int number);
int  pw_world_mails_per_level(int episode);
void pw_world_reload_mail(pw_world *w);
int  pw_world_level_count(void);
const char *pw_world_level_name(int index);

/* Resets the arena and loads level `index` with all its assets. */
pw_bool pw_world_load(pw_world *w, int index);

/* Animated cells: the level's cell list cycles through 4 consecutive tiles.
 * Port of image 0xB690..0xB6E5 (counter DS:3D46). Call once per game frame. */
void pw_world_animate(pw_world *w, int *counter);

/* Draw the HUD frame and the background pass (backdrop + layer 0, per layer-2
 * low nibble) for a camera given in 8-px cells. Port of image 0xB3CE. */
void pw_world_draw(const pw_world *w, pw_u8 *fb, int cam_cell_x, int cam_cell_y);

/* Foreground pass: layer 1 per layer-2 high nibble, drawn AFTER the sprites
 * so it can hide the player. Port of image 0xAE9F. */
void pw_world_draw_front(const pw_world *w, pw_u8 *fb, int cam_cell_x, int cam_cell_y);

/* Asset helpers (also used by the viewer) */
int     pw_asset_find2(const char *entry, const char *arc_a, const char *arc_b);
pw_u8  *pw_asset_load(int idx, pw_u32 *len);
pw_u8  *pw_asset_load_page(int idx);

#endif /* PW_WORLD_H */
