// pw_play_cine.c - cinematics, demos and the attract loop.
#include "pw_play_internal.h"

static void cines_done(void);
static int episode_first(int ep);
static void end_demo(void);

// ------------------------------------------------------------ cinematics
// the cinematic after level L, by L + 1, for each episode (-1: none); the
// original has one jump table per episode
static const signed char k_level_cine[3][16] = {
    { -1, -1, 2, -1, 3, -1, 4, 5, -1, 6, -1, 7, 8, -1, -1, -1 },
    { -1, -1, -1, 2, -1, 3, -1, -1, 4, -1, -1, 5, -1, 6, -1, 7 },
    { -1, -1, -1, 2, -1, -1, 3, -1, 4, -1, -1, -1, -1, -1, -1, 9 }
};
// "Story" plays C1 up to (not including) this, by best level
static const signed char k_story[13] = { 2, 2, 2, 3, 3, 4, 5, 5, 6, 6, 7, 8, 8 };


static void cines_done(void)
{
    game.in_cine = false;
    game.music_level = -1;
    switch (game.cq_after) {
    case AFTER_MENU:                    // startup: the main menu over level 1
        game_start_level(game.level);
        game_open_main_menu();
        break;
    case AFTER_LEVEL:
        game_start_level(game.next_level);
        break;
    case AFTER_ATTRACT:
        game_start_level_music();
        game_attract_next();
        break;
    case AFTER_TRY_AGAIN:
        game_start_level_music();
        game.yesno_prompt = "Want to try again?";       // PW3
        game.ask = ASK_TRY_AGAIN;
        game.modal = MODAL_YESNO;
        break;
    case AFTER_GAME_END:
        game_over();
        break;
    default:                            // back to the menu it came from
        game_start_level_music();
        game_next_modal();
        break;
    }
}

// all three episodes done (or a PW3 ending): high scores, then a new game from
// the main menu ("Play new game")
void game_over(void)
{
    {
        int32_t final = game.items.score;
        game.played = false;
        pw_festive_new_game(Platform_Seed() + (uint32_t)game.total_ticks);
        pw_items_new_game(&game.items);        // clears door/warp state: before game_start_level
        game.items.difficulty = game.difficulty;
        game.best_level = 0;
        game_start_level(0);                     // (also closes any modal)
        game.msp = 0;
        game_from_menu(ASK_MAIN);
        game.items.score = final;
        game_high_scores(true);               // takes the score
        game.items.score = 0;
    }
}

void game_next_cine(void)
{
    while (game.cq_pos < game.cq_len) {
        game.cq_pos++;
        if (game.cq_pos == 1 && game.world.ok &&
            (game.cq_after == AFTER_LEVEL || game.cq_after == AFTER_GAME_END ||
             game.cq_after == AFTER_TRY_AGAIN)) {
            pw_cine_seed(game.fb, game.world.palette);    // the game screen stays up
        }
        if (game.cq[game.cq_pos - 1] == CQ_WIPE) {
            pw_cine_start_wipe();
            game.in_cine = true;
            return;
        }
        if (pw_cine_start(game.cqe[game.cq_pos - 1], game.cq[game.cq_pos - 1])) {
            game.in_cine = true;
            return;
        }
    }
    cines_done();
}

// queue: intro (C0, C1), story (C1..), or the one after a level
void game_start_cines(int what)
{
    int i;
    int n;

    game.cq_len = 0;
    game.cq_pos = 0;
    game.cq_episode = game.world.episode > 0 ? game.world.episode : 1;
    pw_music_stop();
    for (i = 0; i < 12; i++) game.cqe[i] = (signed char)game.cq_episode;
    if (what == 0) {
        game.cq[game.cq_len++] = 0;
        game.cq[game.cq_len++] = 1;
        game.cq_after = AFTER_MENU;
    } else if (what == 1) {
        // the table is the same in all three EXEs and is indexed by the best
        // level reached in this episode
        n = game.best_level - (game.level - game.world.number);
        n = k_story[n < 0 ? 0 : (n > 12 ? 12 : n)];
        for (i = 1; i < n; i++) game.cq[game.cq_len++] = (signed char)i;
        game.cq_after = AFTER_STORY;
    } else {
        game.cq[game.cq_len++] = CQ_WIPE;                 // every level end
        n = game.world.number + 1;
        if (n >= 0 && n < 16 && game.cq_episode >= 1 && game.cq_episode <= 3 &&
            k_level_cine[game.cq_episode - 1][n] >= 0) {
            game.cq[game.cq_len++] = k_level_cine[game.cq_episode - 1][n];
        }
        // continuous game: entering the next episode plays its story intro (C1)
        {
            const char *nm = strchr(pw_world_level_name(game.next_level), '/');
            int ep = (nm != NULL && nm[1] == 'P' && nm[3] >= '1' && nm[3] <= '3') ? nm[3] - '0' : game.cq_episode;
            if (ep != game.cq_episode && game.next_level != 0) {
                game.cqe[game.cq_len] = (signed char)ep;
                game.cq[game.cq_len++] = 1;
            }
        }
        game.cq_after = game.next_level == 0 ? AFTER_GAME_END : AFTER_LEVEL;
    }
    game_next_cine();
}

// one cinematic of the current episode, then `after`
void game_start_one_cine(int n, int after)
{
    game.cq_len = 0;
    game.cq_pos = 0;
    game.cq_episode = game.world.episode > 0 ? game.world.episode : 1;
    pw_music_stop();
    game.cqe[0] = (signed char)game.cq_episode;
    game.cq[game.cq_len++] = (signed char)n;
    game.cq_after = after;
    game_next_cine();
}

// one of the two red buttons was pressed: C6 or C5, then the original quits
// (high-score check, "thanks"); here the continuous game ends the same way the
// last level does.
void game_play_ending(int cine)
{
    game.plat.ending = 0;
    game_start_one_cine(cine, AFTER_GAME_END);
}

// dying here plays C7 and asks "Want to try again?"
void game_play_try_again(void)
{
    game_start_one_cine(7, AFTER_TRY_AGAIN);
}

#define ENTER_SKIP_TICKS 60                 // 0.5 s of the 120 Hz timer

void game_cine_tick(uint32_t buttons)
{
    uint32_t pressed = buttons & ~game.prev_buttons;
    int r;

    game.prev_buttons = buttons;
    if (game.modal != MODAL_NONE) {                    // the quit box over a cinematic
        game_modal_tick(pressed);
        return;
    }
    if (game.attract >= 0 && pressed != 0) game.attract_key = true;
    // not in the original: holding Enter for half a second skips the cinematic,
    // and keeps skipping the next ones while it stays down (a short press still
    // just answers the script's "wait for a key")
    if (buttons & PW_BTN_ENTER) {
        if (game.enter_hold < ENTER_SKIP_TICKS) game.enter_hold++;
    } else {
        game.enter_hold = 0;
    }
    if (game.enter_hold >= ENTER_SKIP_TICKS) pressed |= PW_BTN_ESCAPE;
    r = pw_cine_tick(buttons, pressed, (bool)(pressed != 0));
    if (r == PW_CINE_QUIT) {
        game_open_quit_box();
        game_next_cine();
    } else if (r != PW_CINE_RUNNING) {
        game_next_cine();
    }
}

// Demo playback: PW1.R<n> holds one input byte per game frame.
enum {
    DEMO_JUMP  = 0x01,
    DEMO_DOWN  = 0x02,
    DEMO_RIGHT = 0x04,
    DEMO_LEFT  = 0x08,
    DEMO_FIRE  = 0x10,
    DEMO_END   = 0x20,
    DEMO_ENTER = 0x40,
};

// the next recorded frame; false ends the demo (a key, the end marker or the
// end of the file)
bool game_demo_input(uint32_t pressed, pw_player_input *in)
{
    uint8_t b;

    if (pressed != 0 || game.demo_pos >= game.demo_len || (game.demo_buf[game.demo_pos] & DEMO_END)) {
        if (pressed != 0) game.attract_key = true;
        end_demo();
        return false;
    }
    b = game.demo_buf[game.demo_pos++];               // demo_pos counts the frames
    memset(in, 0, sizeof(*in));
    in->jump = (b & DEMO_JUMP) != 0;
    in->down = (b & DEMO_DOWN) != 0;
    in->right = (b & DEMO_RIGHT) != 0;
    in->left = (b & DEMO_LEFT) != 0;
    game.fire_flag = (b & DEMO_FIRE) != 0;
    game.enter_flag = (b & DEMO_ENTER) != 0;
    in->enter = game.enter_flag;
    return true;
}

// index of the first level of an episode in the continuous level list
static int episode_first(int ep)
{
    int i;
    const char *nm;

    for (i = 0; i < pw_world_level_count(); i++) {
        nm = strchr(pw_world_level_name(i), '/');
        if (nm != NULL && nm[1] == 'P' && nm[3] - '0' == ep) return i;
    }
    return -1;
}

// play PW1.R<n> (PW2.R<n>, PW3.R<n>) on level n of that episode with 20
// carrots, 10 vegetables, hard
bool game_start_demo(int ep, int n)
{
    char a[24];
    int idx;
    int first = episode_first(ep);

    if (first < 0) return false;
    a[0] = '\0';
    if (ep == 1) {
        pw_str_append(a, "PW1.MIS/PW1.R", sizeof(a));
    } else {
        pw_str_append(a, "PW.MIS/PW", sizeof(a));
        pw_str_append_int(a, ep, sizeof(a));
        pw_str_append(a, ".R", sizeof(a));
    }
    pw_str_append_int(a, n, sizeof(a));
    idx = Platform_AssetFind(a);
    if (idx < 0 || Platform_AssetSize(idx) > sizeof(game.demo_buf)) return false;
    game.demo_len = Platform_LoadAsset(idx, game.demo_buf, sizeof(game.demo_buf));
    game.demo_pos = 0;
    game.demo_save.score = game.items.score;
    game.demo_save.health = game.items.health;
    game.demo_save.ammo = game.items.ammo;
    game.demo_save.level = game.level;
    game.demo_save.mail = game.mail_index;
    game.demo_save.difficulty = game.items.difficulty;
    game.demo = true;
    game.items.health = 20;
    game.items.difficulty = 2;
    game_start_level(first + n);
    game.items.ammo = 10;
    game.saved_health = 20;
    game.saved_ammo = 10;
    return true;
}

static void end_demo(void)
{
    game.demo = false;
    game.items.difficulty = game.demo_save.difficulty;
    game.items.score = game.demo_save.score;
    game.items.health = game.demo_save.health;
    game.items.ammo = game.demo_save.ammo;
    game_start_level(game.demo_save.level);
    game.mail_index = game.demo_save.mail;
    game.saved_score = game.items.score;
    game.saved_health = game.items.health;
    game.saved_ammo = game.items.ammo;
    game_attract_next();
}

// the "Demo" menu item: demo R0, cinematic C0, demo R10, C1, again, until a key
// is pressed
void game_attract_next(void)
{
    if (game.attract < 0) return;
    if (game.attract_key) {
        game.attract = -1;
        game.attract_key = false;
        game_next_modal();                       // back to the main menu
        return;
    }
    switch (game.attract++ & 3) {
    case 0:
        if (!game_start_demo(game.attract_ep, 0)) game_attract_next();
        break;
    case 1:
        game.cq_len = 0;
        game.cq_pos = 0;
        game.cq[game.cq_len++] = 0;
        game.cq_episode = game.attract_ep;
        game.cqe[0] = (signed char)game.attract_ep;
        game.cq_after = AFTER_ATTRACT;
        pw_music_stop();
        game_next_cine();
        break;
    case 2:
        if (!game_start_demo(game.attract_ep, 10)) game_attract_next();
        break;
    default:
        game.cq_len = 0;
        game.cq_pos = 0;
        game.cq[game.cq_len++] = 1;
        game.cq_episode = game.attract_ep;
        game.cqe[0] = (signed char)game.attract_ep;
        game.cq_after = AFTER_ATTRACT;
        pw_music_stop();
        game_next_cine();
        break;
    }
}
