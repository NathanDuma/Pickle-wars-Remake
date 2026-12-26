// pw_play_menu.c - menus, help pages, redefining keys.
#include "pw_play_internal.h"

static void open_redefine(void);
static void apply_sound_mode(int mode);
static int load_lines(const char *a, const char *b, int first, int max);
static void show_lines(int n, int x, int y);
static void show_note(const char *text);
static void set_menu(const char *title, const char *const *items, int n);

static void open_redefine(void)
{
    while (Platform_GetScan() != 0) {}      // the Enter that chose the menu item
    game.redef_step = 0;
    memset(game.redef_keys, 0, sizeof(game.redef_keys));
    game.modal = MODAL_REDEFINE;
}

// Right, Left, Up, Down, Zap (any scan code below 0x59 except Left Shift),
// then "Save this? (Y/N)": Y turns the custom keys on
void game_redefine_tick(uint32_t pressed)
{
    int sc;

    while ((sc = Platform_GetScan()) != 0) {
        if (game.redef_step < 5) {
            if (sc == PW_SC_LSHIFT || sc >= PW_SC_COUNT) continue;
            game.redef_keys[game.redef_step++] = (uint8_t)sc;
            continue;
        }
        if (sc == 0x15) {                   // Y
            memcpy(game.keys, game.redef_keys, sizeof(game.keys));
            game.custom_keys = true;
        } else {
            game.custom_keys = false;
        }
        game_save_config();
        while (Platform_GetChar() != 0) {}
        game.modal = MODAL_NONE;
        game_next_modal();
        return;
    }
    (void)pressed;
}

// the "Choose new soundcard" message
static const char *const k_soundcard[5] = {
    "Your CONFIG.PW* file has been flagged", "so that next time you restart the",
    "game you will be prompted for sound", "card information.",
    "You need to Quit and restart now."
};

static void apply_sound_mode(int mode)
{
    game.sound_mode = mode;
    Platform_AudioLock(true);
    pw_audio_enable(mode != 0);
    Platform_AudioLock(false);
    pw_music_enable(mode == 2);
}

void game_apply_volumes(void)
{
    apply_sound_mode(game.sound_mode);
    Platform_AudioLock(true);
    pw_audio_set_volume(game.sfx_volume * 100 / GAME_VOLUME_MAX);
    Platform_AudioLock(false);
    Platform_MusicVolume(game.music_volume * 100 / GAME_VOLUME_MAX);
}

// ----------------------------------------------------------- text helpers
// load an asset as lines into game.help (shared buffer for every long text)
static int load_lines(const char *a, const char *b, int first, int max)
{
    static uint8_t buf[16384];
    uint32_t len;
    uint32_t i;
    int line;
    int col;
    int idx;

    idx = pw_lang_asset(a);                         // Romanian version, if in use
    if (idx < 0) idx = Platform_AssetFind(a);
    if (idx < 0 && b != NULL) idx = Platform_AssetFind(b);
    game.help_n = 0;
    if (idx < 0 || Platform_AssetSize(idx) > sizeof(buf)) return 0;
    len = Platform_LoadAsset(idx, buf, sizeof(buf));
    memset(game.help, 0, sizeof(game.help));
    line = 0;
    col = 0;
    for (i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            line++;
            col = 0;
            continue;
        }
        if (buf[i] == '\r' || buf[i] == 0x1A) continue;   // Ctrl+Z: the DOS end of file
        if (line >= first && line - first < max && line - first < HELP_LINES && col < HELP_LINE_LEN - 1) {
            game.help[line - first][col++] = (char)buf[i];
        }
    }
    if (len > 0 && buf[len - 1] != '\n') line++;
    game.help_n = line - first;
    if (game.help_n > max) game.help_n = max;
    if (game.help_n > HELP_LINES) game.help_n = HELP_LINES;
    if (game.help_n < 0) game.help_n = 0;
    for (i = 0; i < (uint32_t)game.help_n; i++) game.help_lines[i] = game.help[i];
    return game.help_n;
}

static void show_lines(int n, int x, int y)
{
    if (n <= 0) return;
    pw_ui_textwin_layout(&game.textwin, &game.world.font, game.help_lines, n, x, y);
    if (game.textwin.ok) {
        game.modal = MODAL_TEXTWIN;
        game.modal_msg = 0;
        game.modal_phase = 0;
        game.textwin_src = game.help_lines;
    }
}


static void show_note(const char *text)
{
    game.note = text;
    game.modal = MODAL_NOTE;
}

// ------------------------------------------------------------------ menus
static void set_menu(const char *title, const char *const *items, int n)
{
    int i;

    memset(&game.menu, 0, sizeof(game.menu));
    game.menu.title = title;
    for (i = 0; i < n && i < PW_MENU_MAX; i++) game.menu.items[i] = items[i];
    game.menu.n = n;
    game.menu_mapped = false;
    pw_ui_menu_layout(&game.menu, &game.world.font);
    game.modal = MODAL_MENU;
}

// A menu without the rows whose bits are set in `hidden` (when there is no
// keyboard); choices still come back as rows of the full menu.
static void set_menu_except(const char *title, const char *const *items, int n, uint32_t hidden)
{
    static const char *rows[PW_MENU_MAX];
    int ids[PW_MENU_MAX] = { 0 };
    int shown = 0;

    if (Platform_HasKeyboard()) {
        hidden = 0;
    }
    for (int i = 0; i < n && i < PW_MENU_MAX; i++) {
        if (!(hidden & (1u << i))) {
            ids[shown] = i;
            rows[shown++] = items[i];
        }
    }
    set_menu(title, rows, shown);
    memcpy(game.menu_ids, ids, sizeof(ids));
    game.menu_mapped = hidden != 0;
}


void game_open_menu_id(int ask)
{
    static const char *const k_main[10] = {
        "Play game      ", "Instructions", "Ordering", "Game options", "Demo",
        "Story", "High scores", "About", "Read mail", "Quit"
    };
    static const char *const k_opts[10] = {
        "Back to game", "Save game", "Restore game", "Difficulty",
        "Keyboard redefine", "Joystick", "Music & sound",
        "Language", "Christmas mode", "Screen size" // ours
    };
    static const char *const k_lang[2] = { "English", "Romanian" };
    static const char *const k_continue[2] = { "Continue last game", "New game" };
    static const char *const k_diff[3] = { "Easy", "Medium", "Hard" };
    static const char *const k_sound[6] = {
        "Sound & music on", "Music off", "All sound off", "Choose new soundcard",
        "Music volume", "Effects volume"            // ours
    };
    static const char *const k_volume[GAME_VOLUME_MAX + 1] = { "100%", "75%", "50%", "25%", "0%" };
    static const char *const k_screen[2] = { "Original", "Fill the screen" };
    static const char *const k_festive[3] = { "By the date", "On", "Off" };
    static const char *rows[10];
    int i;

    game.ask = ask;
    switch (ask) {
    case -2:
        game.modal = MODAL_SCORES;
        break;
    case ASK_MAIN:
        for (i = 0; i < 10; i++) rows[i] = k_main[i];
        if (game.played) rows[0] = "Back to game";
        set_menu_except("   MAIN MENU", rows, 10, 1u << 9);              // Quit
        break;
    case ASK_OPTIONS:
        set_menu_except("  OPTIONS", k_opts, Platform_HasKeyboard() ? 8 : 10,
                        (1u << 4) | (1u << 5));     // keyboard, joystick; the last two only here
        break;
    case ASK_CONTINUE:
        set_menu("  PLAY GAME", k_continue, 2);
        break;
    case ASK_LANGUAGE:
        set_menu("LANGUAGE", k_lang, 2);
        game.menu.sel = pw_lang_romanian() ? 1 : 0;
        break;
    case ASK_DIFFICULTY:
        set_menu("DIFFICULTY", k_diff, 3);
        game.menu.sel = game.difficulty;
        break;
    case ASK_SOUND:
        set_menu_except("Sound & Music", k_sound, 6, 1u << 3);           // sound card
        break;
    case ASK_MUSIC_VOLUME:
        set_menu("MUSIC VOLUME", k_volume, GAME_VOLUME_MAX + 1);
        game.menu.sel = GAME_VOLUME_MAX - game.music_volume;
        break;
    case ASK_SFX_VOLUME:
        set_menu("EFFECTS VOLUME", k_volume, GAME_VOLUME_MAX + 1);
        game.menu.sel = GAME_VOLUME_MAX - game.sfx_volume;
        break;
    case ASK_SCREEN:
        set_menu("SCREEN SIZE", k_screen, 2);
        game.menu.sel = game.stretch ? 1 : 0;
        break;
    case ASK_FESTIVE:
        set_menu("CHRISTMAS MODE", k_festive, 3);
        game.menu.sel = pw_festive_mode();
        break;
    case ASK_SAVE:                                  // slots 1..9
        for (i = 1; i < 10; i++) {
            game_peek_save(i, game.save_names[i]);
            rows[i - 1] = game.save_names[i];
        }
        set_menu("     Saved Games", rows, 9);
        break;
    case ASK_RESTORE: {                             // existing SAVE0..SAVE9
        int n = 0;
        for (i = 0; i < 10; i++) {
            if (game_peek_save(i, game.save_names[i])) {
                if (i == 0) strcpy(game.save_names[0], "Last game played");
                game.restore_slot[n] = i;
                rows[n++] = game.save_names[i];
            }
        }
        if (n == 0) {
            show_note("No saved games to restore");
            break;
        }
        set_menu("    Restore Game", rows, n);
        break;
    }
    default:
        break;
    }
}

// push the menu to come back to, then open the sub-thing
void game_from_menu(int back)
{
    if (game.msp < 4) game.mstack[game.msp++] = back;
}

// a menu or yes/no box closed with result r (-1 = Esc)
void game_menu_done(int r)
{
    int i;

    game.modal = MODAL_NONE;
    switch (game.ask) {
    case ASK_QUIT:
        if (r == 1) {
            // high score check, save "Last game played", quit
            game_write_save(0, "Last game played");
            game_load_scores();
            if (game.items.score > game.hs_score[9]) {
                game.quit_after = true;
                game_high_scores(false);
                return;
            }
            game.quit = true;
        }
        break;
    case ASK_SOUND:
        if (r == 0) apply_sound_mode(2);
        else if (r == 1) apply_sound_mode(1);
        else if (r == 2) apply_sound_mode(0);
        if (r >= 0 && r <= 2) game_save_config();
        if (r == 4 || r == 5) {                     // ours: the volumes
            game_from_menu(ASK_SOUND);
            game_open_menu_id(r == 4 ? ASK_MUSIC_VOLUME : ASK_SFX_VOLUME);
        } else if (r == 3) {
            for (i = 0; i < 5; i++) game.textwin_lines[i] = k_soundcard[i];
            game.textwin_src = game.textwin_lines;
            pw_ui_textwin_layout(&game.textwin, &game.world.font, game.textwin_lines, 5, -1, -1);
            if (game.textwin.ok) {
                game.modal = MODAL_TEXTWIN;
                game.modal_phase = 0;
            }
        }
        break;
    case ASK_MAIN:
        switch (r) {
        case -1:                                    // Esc: as Play game
        case 0: {
            // With no keyboard (the N64) there is no Quit, which is when the
            // original writes "Last game played"; the game saves it at every
            // level start instead (game_start_level), and Play game offers it.
            char name[24];
            if (!game.played && !Platform_HasKeyboard() && game_peek_save(0, name)) {
                game_from_menu(ASK_MAIN);
                game_open_menu_id(ASK_CONTINUE);
                break;
            }
            game.played = true;                     // back to the game
            break;
        }
        case 1:                                     // Instructions
            game_from_menu(ASK_MAIN);
            game_open_help();
            break;
        case 2:                                     // Ordering
            game_from_menu(ASK_MAIN);
            show_lines(load_lines("EXE/PW1.ORDER", NULL, 0, HELP_LINES), 32, 40);
            break;
        case 3:                                     // Game options
            game_from_menu(ASK_MAIN);
            game_open_menu_id(ASK_OPTIONS);
            break;
        case 4:                                     // Demo
            game_from_menu(ASK_MAIN);
            game.attract = 0;
            game.attract_ep = game.world.episode >= 1 ? game.world.episode : 1;
            game.attract_key = false;
            game_attract_next();
            break;
        case 5:                                     // Story
            game_from_menu(ASK_MAIN);
            game_start_cines(1);
            break;
        case 6:                                     // High scores
            game_from_menu(ASK_MAIN);
            game_high_scores(true);
            break;
        case 7:                                     // About
            game_from_menu(ASK_MAIN);
            show_lines(load_lines("EXE/PW1.ABOUT", NULL, 0, 18), 32, 40);
            break;
        case 8:                                     // Read mail
            game_from_menu(ASK_MAIN);
            if (game.mail_index > 0 || game.world.number > 0) {
                char a[24];
                a[0] = '\0';
                pw_str_append(a, game.world.episode == 1 ? "PW1.MIS/PW1.15" : "PW.MIS/PW", sizeof(a));
                if (game.world.episode != 1) {
                    pw_str_append_int(a, game.world.episode, sizeof(a));
                    pw_str_append(a, ".15", sizeof(a));
                }
                show_lines(load_lines(a, NULL, 0, game.world.number * pw_world_mails_per_level(game.world.episode) * PW_MSGBOX_LINES +
                                      game.mail_index * PW_MSGBOX_LINES), -1, 32);
            } else {
                show_note("No mail yet!");
            }
            break;
        case 9:                                     // Quit
            game_from_menu(ASK_MAIN);
            game.yesno_prompt = "Are you sure you want to quit?";
            game.ask = ASK_QUIT;
            game.modal = MODAL_YESNO;
            break;
        default:
            break;
        }
        break;
    case ASK_OPTIONS:
        switch (r) {
        case 1:
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_SAVE);
            break;
        case 2:
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_RESTORE);
            break;
        case 3:
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_DIFFICULTY);
            break;
        case 4:
            game_from_menu(ASK_OPTIONS);
            open_redefine();
            break;
        case 5:
            game_from_menu(ASK_OPTIONS);
            game.yesno_prompt = "Use a Joystick? (Y/N)";
            game.ask = ASK_JOYSTICK;
            game.modal = MODAL_YESNO;
            break;
        case 6:
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_SOUND);
            break;
        case 7:                                     // ours: Language
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_LANGUAGE);
            break;
        case 8:                                     // ours: Christmas mode
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_FESTIVE);
            break;
        case 9:                                     // ours: Screen size
            game_from_menu(ASK_OPTIONS);
            game_open_menu_id(ASK_SCREEN);
            break;
        default:                                    // Back / Esc
            break;
        }
        break;
    case ASK_MUSIC_VOLUME:
    case ASK_SFX_VOLUME:
        if (r >= 0) {
            if (game.ask == ASK_MUSIC_VOLUME) game.music_volume = GAME_VOLUME_MAX - r;
            else game.sfx_volume = GAME_VOLUME_MAX - r;
            game_apply_volumes();
            game_save_config();
            if (game.ask == ASK_SFX_VOLUME) game_play_sfx(PW_SFX_JUMP);   // to hear it
        }
        break;
    case ASK_SCREEN:
        if (r >= 0) {
            game.stretch = r == 1;
            Platform_StretchScreen(game.stretch);
            game_save_config();
        }
        break;
    case ASK_FESTIVE:
        if (r >= 0) {
            pw_festive_set_mode(r);
            game_save_config();
            if (game.played) {
                show_note("Changes at the next level");
            } else {
                game_start_level(game.level);           // the level behind the menu
            }
        }
        break;
    case ASK_LANGUAGE:
        if (r >= 0) {
            pw_lang_set(r == 1 ? PW_LANG_ROMANIAN : PW_LANG_ENGLISH);
            game_save_config();
            pw_world_reload_mail(&game.world);
        }
        break;
    case ASK_DIFFICULTY:
        if (r >= 0) {
            game.difficulty = r;                       // used from the next level
            game.items.difficulty = r;
        }
        break;
    case ASK_SAVE:
        if (r >= 0) {
            // edit the name in place, then write SAVE(r+1)
            game.edit_slot = r + 1;
            strcpy(game.edit, strcmp(game.save_names[r + 1], "Unused") == 0 ? "" : game.save_names[r + 1]);
            game.edit_max = 20;
            game.ask = ASK_SAVE_NAME;
            game.modal = MODAL_INPUT;
            while (Platform_GetChar() != 0) { }     // drop keys typed while playing
        }
        break;
    case ASK_RESTORE:
        if (r >= 0) {
            if (game_read_save(game.restore_slot[r])) {
                game_write_save(10, "");
                game.msp = 0;                          // straight back into the game
                game.played = true;
            }
        }
        break;
    case ASK_CONTINUE:
        if (r == 0 && game_read_save(0)) {          // as Restore game
            game_write_save(10, "");
        }
        if (r >= 0) {                               // either way, into the game
            game.msp = 0;
            game.played = true;
        }
        break;
    case ASK_SAVE_NAME:
        if (r >= 0 && !game_write_save(game.edit_slot, game.edit)) {
            show_note("Problem writing save file");
        }
        break;
    case ASK_JOYSTICK:
        game.joystick = (bool)(r == 1);
        game_save_config();
        if (game.joystick) show_note("Center Joystick and press 'J'");
        break;
    case ASK_TRY_AGAIN:
        if (r == 1) {
            game.try_again = true;
            game_restart_level();
        } else {
            game_over();
        }
        break;
    case ASK_HIGH_NAME:
        if (r >= 0) game_store_score(game.edit);
        if (game.quit_after) game.quit = true;
        break;
    default:
        break;
    }
    if (game.modal == MODAL_NONE && !game.quit) {
        game_next_modal();
    }
}

// F1 / H: load "PW1.H0" as lines and show them in the text window at y =
// 30, centred, scrolling. With no keyboard (the N64) our own page that names
// the controller's buttons (assets/n64/N64HELP.txt), if the pak has it: the
// original's pages are about keys, joysticks and sound cards.
void game_open_help(void)
{
    const char *h0 = game.world.episode == 1 ? "PW1.MIS/PW1.H0" : "PW.MIS/PW.H0";

    if (Platform_HasKeyboard()) {
        show_lines(load_lines(h0, NULL, 0, HELP_LINES), -1, 30);
    } else {
        show_lines(load_lines("N64/N64HELP", h0, 0, HELP_LINES), -1, 30);
    }
}

void game_open_quit_box(void)
{
    game.yesno_prompt = "Are you sure you want to quit?";
    game.ask = ASK_QUIT;
    game.modal = MODAL_YESNO;
}

void game_open_sound_menu(void)
{
    game_open_menu_id(ASK_SOUND);
}

void game_open_main_menu(void)
{
    game.msp = 0;
    game_open_menu_id(ASK_MAIN);
}
