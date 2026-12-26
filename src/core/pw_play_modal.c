// pw_play_modal.c - message boxes and other windows over the game.
#include "pw_play_internal.h"

static void start_modal(int msg);

// ------------------------------------------------------------------ modals
// message-box texts, 12 lines each (index -id-1)
static const char *const k_messages[3][12] = {
    { "", "", "", "You must collect", "all the            ", "SaladShooters     ",
      "before you can", "pass through this", "door.", "", "", "" },
    { "", "You need a color-", "coded key to get", "through this door.",
      "", "", "", "", "", "", "", "" },
    { "Congratulations!", "", "You have found", "all the Salad-", "Shooters!", "",
      "Now find the exit", "and press Enter", "to activate it.", "", "", "" }
};

// the bonus text window
static const char *const k_bonus[4] = {
    "Aha! That was the last", "of those pesky junk mail",
    "machines!  You get a", "Bonus of 5,000 points!"
};

static void start_modal(int msg)
{
    int i;

    game.modal_msg = msg;
    game.modal_phase = 0;
    game.modal_timer = 0;
    switch (msg) {
    case PW_MSG_NEED_SHOOTERS:
    case PW_MSG_NEED_KEY:
    case PW_MSG_ALL_SHOOTERS:
        game.modal = MODAL_MSGBOX;
        game.box_x = game.player.scr_x;
        game.box_y = game.player.scr_y;
        game.box_n = 12;
        for (i = 0; i < 12; i++) game.box_lines[i] = k_messages[-msg - 1][i];
        if (msg == PW_MSG_NEED_SHOOTERS) {
            // lines 4 and 5 depend on the episode and level (the episode's own wording)
            int n = game.world.number;
            if (game.world.episode == 1) {
                game.box_lines[4] = n < 4 ? "all the" : "all Ancient Weapons";
                game.box_lines[5] = n < 4 ? "SaladShooters" : "and SaladShooters";
            } else if (game.world.episode == 2) {
                game.box_lines[4] = (n == 5 || n == 6) ? "all credits and" : "all the";
            } else {
                game.box_lines[4] = n <= 2 ? "all fuel and" : "all the";
            }
        }
        break;
    case PW_MSG_TALK:
        game.modal = MODAL_MSGBOX;
        game.box_x = (game.items.talk_x - game.player.cam_x) * 8 + 12;
        game.box_y = (game.items.talk_y - game.player.cam_y - 3) * 8 + 20;
        game.box_n = PW_MSGBOX_LINES;
        for (i = 0; i < PW_MSGBOX_LINES; i++) {
            game.box_lines[i] = game.world.mail[game.mail_index * PW_MSGBOX_LINES + i];
        }
        if (++game.mail_index >= pw_world_mails_per_level(game.world.episode)) {
            game.mail_index = pw_world_mails_per_level(game.world.episode) - 1;
        }
        break;
    case PW_MSG_ALL_SPAWNERS:
        for (i = 0; i < 4; i++) game.textwin_lines[i] = k_bonus[i];
        game.textwin_src = game.textwin_lines;
        pw_ui_textwin_layout(&game.textwin, &game.world.font, game.textwin_lines, 4, -1, -1);
        game.modal = game.textwin.ok ? MODAL_TEXTWIN : MODAL_NONE;
        break;
    default:
        game.modal = MODAL_BUBBLE;
        break;
    }
    if (game.modal == MODAL_MSGBOX) {
        pw_ui_msgbox_step(0, &game.box_x, &game.box_y, &game.box_w, &game.box_h);
    }
}

void game_next_modal(void)
{
    int i;

    game.modal = MODAL_NONE;
    while (game.modal == MODAL_NONE && game.items.num_msgs > 0) {
        i = game.items.msgs[0];
        game.items.num_msgs--;
        memmove(game.items.msgs, game.items.msgs + 1, (size_t)game.items.num_msgs * sizeof(int));
        start_modal(i);
    }
    if (game.modal == MODAL_NONE && game.msp > 0 && !game.demo && !game.in_cine && game.attract < 0) {
        // back to the menu this came from (the original's menu loops)
        game_open_menu_id(game.mstack[--game.msp]);
    }
    if (game.modal == MODAL_NONE) {
        // the fire and Enter flags are cleared afterwards
        game.fire_flag = false;
        game.enter_flag = false;
    }
}

// With no keyboard (the N64): A (jump) chooses and B (throw) goes back in every
// window, as the keys that window understands. Names are typed with the
// platform's letter picker (Platform_GetChar).
static uint32_t controller_keys(uint32_t pressed)
{
    bool a = (pressed & PW_BTN_JUMP) != 0;
    bool back = (pressed & (PW_BTN_FIRE | PW_BTN_ESCAPE)) != 0;

    if (game.modal == MODAL_BUBBLE || game.modal == MODAL_TEXTWIN) {
        back = back || (pressed & (PW_BTN_YES | PW_BTN_NO)) != 0;     // R and L, like Z
    }
    game.swallow |= game.buttons & (PW_BTN_JUMP | PW_BTN_FIRE | PW_BTN_YES | PW_BTN_NO);
    switch (game.modal) {
    case MODAL_YESNO:                                         // Enter would mean No
        if (a) return PW_BTN_YES;
        return back ? PW_BTN_NO : pressed;
    case MODAL_BUBBLE:
        if (a || back) game.buttons |= PW_BTN_ENTER;
        return pressed;
    case MODAL_TEXTWIN:
        return a || back ? PW_BTN_ENTER : pressed;
    case MODAL_MENU:
    case MODAL_CHEAT:
        if (a) return PW_BTN_ENTER;
        return back ? PW_BTN_ESCAPE : pressed;
    default:                                                  // any key, or typing
        return pressed;
    }
}

// one 120 Hz tick while a modal is up
void game_modal_tick(uint32_t pressed)
{
    if (!Platform_HasKeyboard()) {
        pressed = controller_keys(pressed);
    }
    switch (game.modal) {
    case MODAL_MSGBOX:
        if (game.modal_phase < PW_MSGBOX_STEPS - 1) {            // grows, delay(1) a step
            game.modal_phase++;
            pw_ui_msgbox_step(game.modal_phase, &game.box_x, &game.box_y, &game.box_w, &game.box_h);
        } else if (game.modal_phase == PW_MSGBOX_STEPS - 1) {    // delay(150)
            if (++game.modal_timer >= 150) {
                game.modal_phase++;
            }
        } else if (game.demo) {                                  // demo: delay(200)
            if (++game.modal_timer >= 150 + 200) game_next_modal();
        } else if (pressed != 0) {                            // wait for a key
            game_next_modal();
        }
        break;
    case MODAL_BUBBLE:                                        // until Enter is down
        if (game.demo) {                                         // demo: delay(100)
            if (++game.modal_timer >= 100) game_next_modal();
        } else if (game.buttons & PW_BTN_ENTER) {
            game_next_modal();
        }
        break;
    case MODAL_TEXTWIN:
        if (pressed & PW_BTN_ENTER) {
            game.modal_phase = 1;
        } else if (game.modal_phase == 1) {
            if ((game.buttons & PW_BTN_ENTER) == 0) game_next_modal(); // until released
        } else if (pressed & PW_BTN_DOWN) {
            if (game.textwin.top < game.textwin.n - PW_TEXTWIN_VISIBLE) game.textwin.top++;
        } else if (pressed & PW_BTN_UP) {
            if (game.textwin.top > 0) game.textwin.top--;
        } else if (pressed & PW_BTN_LOOK_DOWN) {
            game.textwin.top += PW_TEXTWIN_VISIBLE;
            if (game.textwin.top > game.textwin.n - PW_TEXTWIN_VISIBLE) {
                game.textwin.top = game.textwin.n - PW_TEXTWIN_VISIBLE;
            }
            if (game.textwin.top < 0) game.textwin.top = 0;
        } else if (pressed & PW_BTN_LOOK_UP) {
            game.textwin.top -= PW_TEXTWIN_VISIBLE;
            if (game.textwin.top < 0) game.textwin.top = 0;
        }
        break;
    case MODAL_MENU:
        if (pressed & PW_BTN_UP) {
            if (--game.menu.sel < 0) game.menu.sel = 0;
        } else if (pressed & PW_BTN_DOWN) {
            if (++game.menu.sel >= game.menu.n) game.menu.sel = game.menu.n - 1;
        } else if (pressed & PW_BTN_ESCAPE) {
            game_menu_done(-1);
        } else if (pressed & PW_BTN_ENTER) {
            game_menu_done(game.menu_mapped ? game.menu_ids[game.menu.sel] : game.menu.sel);
        }
        break;
    case MODAL_INPUT: {
        int c;
        size_t n;
        while ((c = Platform_GetChar()) != 0) {
            n = strlen(game.edit);
            if (c == 13) {
                game_menu_done(0);
                break;
            } else if (c == 27) {
                game_menu_done(-1);
                break;
            } else if (c == 8) {
                if (n > 0) game.edit[n - 1] = '\0';
            } else if ((int)n < game.edit_max) {
                game.edit[n] = (char)c;
                game.edit[n + 1] = '\0';
            }
        }
        break;
    }
    case MODAL_REDEFINE:
        game_redefine_tick(pressed);
        break;
    case MODAL_CHEAT:
        game_cheat_arc_tick(pressed);
        break;
    case MODAL_SCORES:                                        // any key
    case MODAL_NOTE:
        if (pressed != 0) {
            game.modal = MODAL_NONE;
            game_next_modal();
        }
        break;
    case MODAL_YESNO:
        if (pressed & PW_BTN_YES) {
            game_menu_done(1);
        } else if (pressed & (PW_BTN_NO | PW_BTN_ENTER)) {
            game_menu_done(0);
        }
        break;
    default:
        break;
    }
}

void game_draw_modal(void)
{
    const char *l1;
    const char *l2;
    const char *l3;

    switch (game.modal) {
    case MODAL_MENU:
        pw_ui_draw_menu(game.fb, &game.world.font, &game.menu);
        break;
    case MODAL_YESNO:
        pw_ui_draw_yesno(game.fb, &game.world.font, game.yesno_prompt);
        break;
    case MODAL_INPUT:
        if (game.ask == ASK_SAVE_NAME) {
            static char row[24];
            strcpy(row, game.edit);
            strcat(row, "_");
            game.menu.items[game.menu.sel] = row;
            pw_ui_draw_menu(game.fb, &game.world.font, &game.menu);
        } else {
            pw_ui_draw_input(game.fb, &game.world.font, "What is your name?", game.edit);
        }
        break;
    case MODAL_REDEFINE: {
        const char *names[5];
        int i;
        for (i = 0; i < 5; i++) names[i] = i < game.redef_step ? pw_key_name(game.redef_keys[i]) : "";
        pw_ui_draw_redefine(game.fb, &game.world.font, names, game.redef_step);
        break;
    }
    case MODAL_CHEAT:
        if (game.cheat_note[0] != '\0') {
            const char *one[1];
            pw_textwin tw;
            one[0] = game.cheat_note;
            pw_ui_textwin_layout(&tw, &game.world.font, one, 1, -1, -1);
            pw_ui_draw_textwin(game.fb, &game.world.font, &tw, one);
        }
        break;
    case MODAL_SCORES:
        pw_ui_draw_scores(game.fb, &game.world.font, game.hs_score, (const char (*)[11])game.hs_name);
        break;
    case MODAL_NOTE: {
        const char *one[1];
        pw_textwin tw;
        one[0] = game.note;
        pw_ui_textwin_layout(&tw, &game.world.font, one, 1, -1, -1);
        pw_ui_draw_textwin(game.fb, &game.world.font, &tw, one);
        break;
    }
    case MODAL_MSGBOX:
        pw_ui_draw_msgbox(game.fb, &game.world.font, game.box_x, game.box_y, game.box_w, game.box_h,
                          game.box_lines, game.modal_phase >= PW_MSGBOX_STEPS - 1 ? game.box_n : 0);
        break;
    case MODAL_TEXTWIN:
        pw_ui_draw_textwin(game.fb, &game.world.font, &game.textwin, game.textwin_src);
        break;
    case MODAL_BUBBLE:
        l1 = NULL; l2 = NULL; l3 = NULL;
        switch (game.modal_msg) {
        case PW_MSG_NO_AMMO:      l1 = "     RATS"; l2 = "     NO SALAD"; break;
        case PW_MSG_OOPS_MACHINE: l1 = "    OOPS"; l2 = "  I HIT A MAIL"; l3 = "  MACHINE"; break;
        case PW_MSG_OOPS_MAIL:    l1 = "    OOPS"; l2 = " I DESTROYED MY"; l3 = "    MAIL"; break;
        case PW_MSG_OUCH:         l2 = "        OUCH"; break;
        case PW_MSG_YIKES:        l2 = "        YIKES"; break;
        default: break;
        }
        pw_ui_draw_bubble(game.fb, game.world.hud, game.player.scr_x, game.player.scr_y, l1, l2, l3);
        break;
    default:
        break;
    }
}
