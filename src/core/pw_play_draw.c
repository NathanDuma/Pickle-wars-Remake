// pw_play_draw.c - drawing the game screen.
#include "pw_play_internal.h"

static void draw_popup(const pw_rect *view);
static void draw_hud(void);

// score popup, flashes between two tiles
static void draw_popup(const pw_rect *view)
{
    int t;

    if (game.popup_draw == 0) {
        return;
    }
    t = game.items.popup_tile + game.page;
    if (t < game.world.objects.count) {
        pw_draw_ctile(game.fb, view, &game.world.objects.tile[t],
                      game.items.popup_x - game.player.cam_x * 8 + 12,
                      game.items.popup_y - game.player.cam_y * 8 + game.popup_draw + 20);
    }
}

// HUD keys. With the first key of a level the original pastes an 88 x 24 box
// (taken from STATIC.SPR at x 40, rows 96..119) over the "Pickle Wars (c)1993"
// title at x 156, rows 158..181 (the graphics library counts rows from the
// bottom), then draws each colour's icon at x = 160 + 20 * colour, y = 162.
// A colour used up is cleared to black. The box stays until the level starts
// again.
#define KEYBOX_SRC_X 40
#define KEYBOX_SRC_Y 96
#define KEYBOX_X     156
#define KEYBOX_Y     158
#define KEYBOX_W     88
#define KEYBOX_H     24

static void draw_hud(void)
{
    pw_rect all;
    int c;
    int r;
    all.x = 0; all.y = 0; all.w = PW_SCREEN_W; all.h = PW_SCREEN_H;
    if (!game.items.key_panel || game.world.hud == NULL) return;
    for (r = 0; r < KEYBOX_H; r++) {
        memcpy(game.fb + (KEYBOX_Y + r) * PW_SCREEN_W + KEYBOX_X,
               game.world.hud + (KEYBOX_SRC_Y + r) * PW_SCREEN_W + KEYBOX_SRC_X, KEYBOX_W);
    }
    for (c = 0; c < 4; c++) {
        if (game.items.keys[c] && game.items.key_tile[c] < game.world.objects.count) {
            pw_draw_ctile(game.fb, &all, &game.world.objects.tile[game.items.key_tile[c]], 160 + 20 * c, 162);
        }
    }
}

void pw_play_draw(void)
{
    pw_rect view;
    int spr;
    char caption[192];

    if (game.in_cine) {
        memcpy(game.fb, pw_cine_frame(), PW_SCREEN_W * PW_SCREEN_H);
        game_draw_modal();
        Platform_Present(game.fb, pw_cine_palette());
        return;
    }

    if (game.need_caption) {
        caption[0] = '\0';
        pw_str_append(caption, "Pickle Wars - ", sizeof(caption));
        pw_str_append(caption, pw_world_level_name(game.level), sizeof(caption));
        if (!game.world.ok) {
            pw_str_append(caption, " (failed to load)", sizeof(caption));
        }
        pw_str_append(caption, pw_festive_text("   carrots "), sizeof(caption));
        pw_str_append_int(caption, game.items.health, sizeof(caption));
        pw_str_append(caption, "  score ", sizeof(caption));
        pw_str_append_int(caption, (int)game.items.score, sizeof(caption));
        pw_str_append(caption, pw_festive_text("  SaladShooters "), sizeof(caption));
        pw_str_append_int(caption, game.items.shooters, sizeof(caption));
        pw_str_append(caption, "/", sizeof(caption));
        pw_str_append_int(caption, game.items.shooters_needed, sizeof(caption));
        Platform_SetCaption(caption);
        game.need_caption = false;
    }

    pw_world_draw(&game.world, game.fb, game.player.cam_x, game.player.cam_y);
    if (game.world.ok) {
        view.x = PW_VIEW_X; view.y = PW_VIEW_Y; view.w = PW_VIEW_W; view.h = PW_VIEW_H;
        pw_monsters_draw(&game.mon, game.fb, &view, &game.world.objects, &game.world.sprites,
                         game.player.cam_x, game.player.cam_y, game.page);
        spr = pw_player_sprite(&game.player);
        if (spr >= 0 && spr < game.world.player.count && !game.player_hidden) {
            // drawn at (screen x, screen y - 44)
            pw_draw_ctile(game.fb, &view, &game.world.player.tile[spr],
                          game.player.scr_x + pw_festive_frame_dx(spr), game.player.scr_y - 44);
            pw_festive_draw_hat(game.fb, &view, spr, game.player.scr_x, game.player.scr_y - 44);
        }
        pw_world_draw_front(&game.world, game.fb, game.player.cam_x, game.player.cam_y);
        draw_popup(&view);
        draw_hud();
        pw_ui_draw_hud(game.fb, &game.world.font, &game.items, game.world.number);
        game_draw_modal();
        if (game.items.hud_dirty) {
            game.items.hud_dirty = false;
            game.need_caption = true;
        }
    }
    if (game.items.warp_pending >= 0) {
        Platform_Present(game.fb, game_flash_palette());
    } else {
    if (game.debug_sheet == 2 && game.world.back != NULL) {
        memcpy(game.fb, game.world.back, PW_SCREEN_W * PW_SCREEN_H);
    } else if (game.debug_sheet) {
        pw_rect all;
        int i;
        all.x = 0; all.y = 0; all.w = PW_SCREEN_W; all.h = PW_SCREEN_H;
        memset(game.fb, 0, PW_SCREEN_W * PW_SCREEN_H);
        for (i = 0; i < game.world.objects.count; i++) {
            pw_draw_ctile(game.fb, &all, &game.world.objects.tile[i], (i % 20) * 16, (i / 20) * 17);
        }
        for (i = 0; i < game.world.player.count; i++) {
            pw_draw_ctile(game.fb, &all, &game.world.player.tile[i], (i % 13) * 24 + pw_festive_frame_dx(i), 100 + (i / 13) * 50);
            pw_festive_draw_hat(game.fb, &all, i, (i % 13) * 24, 100 + (i / 13) * 50);
        }
    }
        Platform_Present(game.fb, game.world.palette);
    }
}
