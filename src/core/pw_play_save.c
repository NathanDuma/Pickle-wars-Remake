// pw_play_save.c - config, saved games, high scores.
#include "pw_play_internal.h"

// CONFIG.PW1: uint16_t sound card, uint16_t custom keys, then if custom:
// right, left, up, down, zap scan codes, then uint16_t joystick. Ours stores
// the sound mode first, and uses three high bytes that are 0 in the original's
// files: the first for the screen stretch, the joystick's for the Christmas setting (PW_FESTIVE_BY_DATE = 0), the
// language's for the volumes (steps below the loudest: music, effects << 4).

static void save_name(int n, char *out);

void game_save_config(void)
{
    uint8_t b[13];
    int n = 0;
    int i;

    b[n++] = (uint8_t)game.sound_mode; b[n++] = (uint8_t)(game.stretch ? 1 : 0);
    b[n++] = (uint8_t)(game.custom_keys ? 1 : 0); b[n++] = 0;
    if (game.custom_keys) {
        for (i = 0; i < 5; i++) b[n++] = game.keys[i];
    }
    b[n++] = (uint8_t)(game.joystick ? 1 : 0); b[n++] = (uint8_t)pw_festive_mode();
    b[n++] = (uint8_t)pw_lang_setting();                      // ours: language
    b[n++] = (uint8_t)((GAME_VOLUME_MAX - game.music_volume) | (GAME_VOLUME_MAX - game.sfx_volume) << 4);
    Platform_FileWrite("CONFIG.PW1", b, (uint32_t)n);
}

void game_load_config(void)
{
    uint8_t b[13];
    uint32_t len = Platform_FileRead("CONFIG.PW1", b, sizeof(b));
    int n = 4;
    int i;

    if (len < 6) return;
    if (b[0] <= 2) game.sound_mode = b[0];
    game.stretch = b[1] == 1;
    game.custom_keys = (bool)(b[2] != 0);
    if (game.custom_keys) {
        if (len < 11) { game.custom_keys = false; return; }
        for (i = 0; i < 5; i++) game.keys[i] = b[n++];
    }
    game.joystick = (bool)(b[n] != 0);
    pw_festive_set_mode(b[n + 1]);
    if (len >= (uint32_t)n + 4) {                                // ours: language, volumes
        pw_lang_set(b[n + 2]);
        int music = b[n + 3] & 15, sfx = b[n + 3] >> 4;
        if (music <= GAME_VOLUME_MAX && sfx <= GAME_VOLUME_MAX) {
            game.music_volume = GAME_VOLUME_MAX - music;
            game.sfx_volume = GAME_VOLUME_MAX - sfx;
        }
    }
}

// ---------------------------------------------------------- saves
// SAVEn.PW1, 37 bytes: char name[21] (DOS: 20 chars + NUL), then uint16_t
// level, uint16_t best level, uint16_t mail index, uint32_t score, uint16_t
// difficulty, uint16_t ammo, uint16_t carrots. SAVE0 = "Last game played"
// (written on quit), SAVE10 = written at every level start, 1..9 are the
// player's slots.
#define SAVE_BYTES 37


static void save_name(int n, char *out)
{
    out[0] = '\0';
    pw_str_append(out, "SAVE", 12);
    pw_str_append_int(out, n, 12);
    pw_str_append(out, ".PW1", 12);
}

bool game_write_save(int n, const char *name)
{
    uint8_t b[SAVE_BYTES];
    char fn[16];
    int i;

    memset(b, 0, sizeof(b));
    for (i = 0; i < 20 && name[i] != '\0'; i++) b[i] = (uint8_t)name[i];
    pw_write_u16_le(b + 21, (uint16_t)game.level);
    pw_write_u16_le(b + 23, (uint16_t)game.best_level);
    pw_write_u16_le(b + 25, (uint16_t)game.mail_index);
    pw_write_u32_le(b + 27, (uint32_t)game.items.score);
    pw_write_u16_le(b + 31, (uint16_t)game.difficulty);
    pw_write_u16_le(b + 33, (uint16_t)game.items.ammo);
    pw_write_u16_le(b + 35, (uint16_t)game.items.health);
    save_name(n, fn);
    return Platform_FileWrite(fn, b, SAVE_BYTES);
}

// load save n and restart its level
bool game_read_save(int n)
{
    uint8_t b[SAVE_BYTES];
    char fn[16];

    save_name(n, fn);
    if (Platform_FileRead(fn, b, SAVE_BYTES) != SAVE_BYTES) return false;
    game.best_level = pw_read_u16_le(b + 23);
    game.difficulty = pw_read_u16_le(b + 31);
    if (game.difficulty < 0 || game.difficulty > 2) game.difficulty = 1;
    game.items.difficulty = game.difficulty;
    game.items.score = (int32_t)pw_read_u32_le(b + 27);
    game.items.ammo = pw_read_u16_le(b + 33);
    game.items.health = pw_read_u16_le(b + 35);
    game_start_level(pw_read_u16_le(b + 21));
    game.mail_index = pw_read_u16_le(b + 25);
    game.saved_score = game.items.score;
    game.saved_health = game.items.health;
    game.saved_ammo = game.items.ammo;
    return true;
}

// reads the names of SAVE0..SAVE9; returns true for those present
bool game_peek_save(int n, char *name)
{
    uint8_t b[SAVE_BYTES];
    char fn[16];
    int i;

    save_name(n, fn);
    if (Platform_FileRead(fn, b, SAVE_BYTES) < 21) {
        strcpy(name, "Unused");
        return false;
    }
    for (i = 0; i < 20 && b[i] != 0; i++) name[i] = (char)b[i];
    name[i] = '\0';
    return true;
}

// ------------------------------------------------------------ high scores
// HIGH.PW1: 10 x { uint32_t score; char name[10]; } = 140 bytes, best first

void game_load_scores(void)
{
    uint8_t b[140];
    int i;
    int k;

    memset(b, 0, sizeof(b));
    Platform_FileRead("HIGH.PW1", b, sizeof(b));
    for (i = 0; i < 10; i++) {
        game.hs_score[i] = (int32_t)pw_read_u32_le(b + i * 14);
        for (k = 0; k < 10; k++) game.hs_name[i][k] = (char)b[i * 14 + 4 + k];
        game.hs_name[i][10] = '\0';
        if (game.hs_name[i][0] == '\0') game.hs_score[i] = 0;
    }
}

void game_store_score(const char *name)
{
    uint8_t b[140];
    int i;
    int k;
    int at;

    for (at = 0; at < 10 && game.hs_score[at] >= game.hs_value; at++) { }
    if (at >= 10) return;
    for (i = 9; i > at; i--) {
        game.hs_score[i] = game.hs_score[i - 1];
        memcpy(game.hs_name[i], game.hs_name[i - 1], 11);
    }
    game.hs_score[at] = game.hs_value;
    memset(game.hs_name[at], 0, 11);
    for (k = 0; k < 9 && name[k] != '\0'; k++) game.hs_name[at][k] = name[k];
    memset(b, 0, sizeof(b));
    for (i = 0; i < 10; i++) {
        pw_write_u32_le(b + i * 14, (uint32_t)game.hs_score[i]);
        for (k = 0; k < 10; k++) b[i * 14 + 4 + k] = (uint8_t)game.hs_name[i][k];
    }
    Platform_FileWrite("HIGH.PW1", b, sizeof(b));
}

// a score that beats the 10th asks for a name; show = also display the table
void game_high_scores(bool show)
{
    game_load_scores();
    game.hs_value = game.items.score;
    if (game.hs_value > game.hs_score[9]) {
        game.edit[0] = '\0';
        game.edit_max = 9;
        game.ask = ASK_HIGH_NAME;
        game.modal = MODAL_INPUT;
        while (Platform_GetChar() != 0) { }     // drop keys typed while playing
        if (show) {
            game.mstack[game.msp < 4 ? game.msp++ : 3] = -2;     // -2: the table afterwards
        }
        return;
    }
    if (show) game.modal = MODAL_SCORES;
}
