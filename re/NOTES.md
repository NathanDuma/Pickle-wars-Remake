# Where things are in the original game

The cleaned-up code no longer carries addresses from the original DOS
program. They are kept here, so the reverse-engineering trail is not lost.

- **Image offsets** (`0x28BD`) are offsets in the unpacked `PW1.EXE` load
  image (after `tools/unlzexe91.py`), the way Ghidra and `ndisasm` show them.
- **Function names** like `f_0640E` are the same offsets, as named in the
  Ghidra project and `re/funcmap.txt`.
- **`DS:xxxx`** is an offset in the data segment (image offset `0x22390` in
  PW1.EXE).
- Library calls written as `seg:off` (`0x266:0x13C6`) are far addresses in the
  load image (segment * 16 + offset).

Unless a line says otherwise, addresses are for `PW1.EXE`. PW2 and PW3 have the
same code at other addresses.

## Level files (`pw_level.c`)

| What | Where |
|------|-------|
| `pw_level_parse`: load_level | image `0x28BD` |
| `read_rle`: the run-length reader | image `0x2668` |
| Window aliens (type 7) added to the animated-cell list | image `0x3090` |
| Replacement ("bonus") groups | image `0x30F4` |
| Group counts (group 0 = SaladShooters needed) | `DS:84CC + 2*g` |
| Replacement tile tables (far pointers) | `DS:84A2 + 4*g` |
| Replacement mode tables (far pointers) | `DS:86E6 + 4*g` |
| Animated-cell list (`switches`) | `DS:841A` |
| "Maxx or Maxy too big", "Bonus too big" and the other limit messages | strings in the data segment, used by load_level |

## Key names (`pw_keys.c`)

| What | Where |
|------|-------|
| Key name pointer table, by scan code | `DS:35D6` |
| Key name strings | from `DS:3BD3` |

## Drawing (`pw_gfx.c`)

These are Borland BGI-style library routines in the original.

| Ours | Original |
|------|----------|
| `pw_fill_box` | `f_1BCBE` (bar) |
| `pw_frame_box` | `f_164A5` (rectangle with a thick pen) |
| `pw_line_rel` | `f_19783` (linerel) |
| `pw_put_image` | `f_197A1` (putimage; the original's position is the bottom-left corner) |

## Text (`pw_font.c`)

| Ours | Original |
|------|----------|
| `pw_font_draw` | `f_0640E` (also the text code at image `0x161AA`) |
| `pw_font_width` | `f_163C0` |
| `pw_font_height` | `f_1615E` |

## Sound effects (`pw_audio.c`)

| What | Where |
|------|-------|
| Play a sound (`pw_audio_play`) | `f_0E0F3` |
| A higher-priority sample keeps playing | image `0xE15F` |
| No sample: play the speaker version | image `0xE197` |
| Timer interrupt that steps the speaker sounds (120 Hz) | image `0x1A39` |
| Load the speaker bank (`.8`, reads at most 0x17 entries) | `f_06100` |
| Load the samples X1..X18 | `f_04623` |
| Samples of 0x7D00 bytes or more are skipped | image `0x46D6` |
| Sound 1 gets priority 5 | image `0x47CC` |
| Priority of the sound playing | `DS:6B6A` |
| Sound setting (0 off, 1 sound, 2 sound + music; the S key) | `DS:009E` |

## Music (`pw_music.c`)

| What | Where |
|------|-------|
| Level start picks `M(30 + level % 4)` and starts song 0 when `DS:009E` = 2 | `f_028BD` |

## Moving platforms (`pw_platforms.c`)

| What | Where |
|------|-------|
| `pw_platforms_move`: move_platforms, every frame before the player | image `0x2062` |
| Its state switch: horizontal / vertical | jump tables `CS:066A` / `CS:0903` |
| Load horizontal / vertical platforms | image `0x2DB7` / `0x2E8D` |
| Red button handler (grid value 9 + Enter), inside touch_cells | image `0xB14E` |
| Episode 3 level 13: the two buttons choose the ending | PW3 image `0xB2B9` |
| Remove an entry from the animated-cell list | `f_0E1B8` |
| Move every second frame (counter) | `DS:6B6C` |
| Player on a horizontal / vertical platform (`squeeze` / `busy_anim`) | `DS:8F52` / `DS:8E84` |
| Horizontal: x, y | `DS:84DA`, `DS:84F2` |
| Horizontal: travel min / max | `DS:6BD0`, `DS:6BE4` |
| Horizontal: button x, y; active; state; button entry; row cell | `DS:8E5A`, `8E70`; `8E9C`; `8B1A`; `8C38`; `6DB4` |
| Vertical: x, y | `DS:86CA`, `DS:86FC` |
| Vertical: travel min / max | `DS:6C0E`, `DS:6CB0` |
| Vertical: button x, y; active; state; button entry | `DS:8E88`, `8F28`; `8F3E`; `8DB8`; `8E46` |
| Animated-cell counter (button picture) | `DS:3D46` |

## Items (`pw_items.c`)

| What | Where |
|------|-------|
| `pw_items_touch`: touch_cells | image `0xAFBD` |
| Warp check (cell above the head) | image `0xAFC3` |
| Keys and doors in the row above the head | image `0xB02C` |
| The body's cells | image `0xB090` |
| Hazard | image `0xB0FB` |
| Red button | image `0xB14E` |
| Score popup (`pw_items_score_popup`) | `f_0DB46` |
| SaladShooter | `f_0DBD6` |
| Pickup | `f_0DD2B` |
| Key or door | `f_0DE34`; the key box `0xDE89`/`0xDE95`; door opening `0xDFEF`..`0xE0EB`, last cell `0xE0C7` |
| Warp | `f_01E91`; the palette flash `0x1EEE` |
| Key icon tiles per tile set | load_level, image `0x2B4B`; stored at `DS:9298` |
| New game values | `f_05B6A` |
| Points per kind / their tile | `DS:03F0` / `DS:03C4` |
| Score (32-bit), carrots, vegetables | `DS:040E`, `DS:048E`, `DS:0416` |
| SaladShooters collected / needed; pickups collected | `DS:86DE` / `DS:84CC`; `DS:86E4` |
| Keys held; "need a key" shown | `DS:3D5C`; `DS:3D62` |
| Blink frames after a hit; difficulty | `DS:0490`; `DS:3288` |
| Score popup timer, x, y, tile | `DS:03EE`, `03EA`, `03EC`, `6E98` |
| Dead | `DS:06E0` |
| "OUCH" / "RATS NO SALAD" shown | `DS:03D6` / `DS:03D8` |
| Message box call | `0x1B3:0x0F` |

## The player (`pw_player.c`)

| What | Where |
|------|-------|
| Player update, inside main_loop (`f_0AE7C`) | image `0xBE00`..`0xC4C3` |
| What is underfoot | `0xBE11` |
| PgUp / PgDn look | `0xBEB2` |
| Jump / climb up; on a ladder; start a jump; in the air; rising; head hits a wall; jump used up | `0xBEF3`; `0xBF5D`; `0xBF86`; `0xBF9B`; `0xBFC1`; `0xC012`; `0xC03F` |
| No jump key: fall or climb down; ladder; don't fall into walls; move down | `0xC069`; `0xC0E0`; `0xC10A`; `0xC153` |
| Idle animation | `0xC17B` |
| Walk left / right | `0xC221` / `0xC305` |
| Squeeze out of walls (horizontal platform) | `0xC3EF` |
| Footsteps | `0xC455` |
| Exit door + Enter (level header words 9 and 10 are the exit cell) | `0xC46B` |
| Fell below the map | `0xC4C3` |
| Camera follow, at the start of the frame's drawing (`0xB57E`) | `0xB584`..`0xB5FC` |
| Spawn: camera from the start position; screen position; cell from the screen position | load_level `0x2BBE`..`0x2C35`; `0x2C38`..`0x2C5E`; `f_03693` `0x375A`..`0x377B` |
| Main loop prologue (walk cycle, idle counter) | `0xBC29`..`0xBC5D` |
| Sprite choice (frame 1 uses the idle facing) | `0xBAA3`..`0xBADA` |
| Walking cycle tables, left / right | `DS:0438` / `DS:044A` |
| cell x, y | `DS:6DA6`, `DS:6DA8` |
| screen x, y; last frame's | `DS:6B7C`, `DS:6BA6`; `DS:6F1C`, `DS:6F98` |
| camera x, y | `DS:6DB0`, `DS:6DB2` |
| frame; facing left; idle facing | `DS:0432`; `DS:84B2`; `DS:0436` |
| jump counter; jump buffer; look | `DS:0428`; `DS:6B6E`; `DS:0310` |
| Keys: jump, left, right, down | `DS:3E46`, `3E48`, `3E4A`, `3E50` |
| Key table (Enter +1Ch, PgUp +49h, PgDn +51h) | `DS:92E4` |
| Climb phase, idle counter, walk steps right / left | main_loop locals `[bp-02h]`, `[bp-06h]`, `[bp-08h]`, `[bp-0Ah]` |
| Land / fall frame numbers | `DS:045C` / `DS:0460` |

## Monsters (`pw_monsters.c`)

| What | Where |
|------|-------|
| `pw_monsters_update`: update_objects | image `0xC566` |
| Fire | `0xC56C`; "RATS NO SALAD" `0xC60D` |
| Drips | `0xC638` |
| The monster loop | `0xC70B`; a mail machine starts a drop `0xC760`; the timer `0xC7BC`; shots hit it `0xC9E1` |
| Hit: alien faints `0xCAFC`, pickle faints `0xCB49`, window aliens `0xCBD0` / `0xCC9A`, mail machine `0xCD4B`, letter `0xCD8C`, penalty `0xCDA3`, truck `0xCE1C` | |
| Movement | `0xCE72`; alien `0xCF82`; drift `0xD094`; pickle `0xD174`; fainted pickle recovers `0xD27E`; fainted drop `0xD2A2` |
| Gone? | `0xD337` |
| Touching the player | `0xD37C`; window alien `0xD3D3`/`0xD3DA`; ouch `0xD51A`, `0xD535`; read a letter `0x1B3F` |
| Window alien animation | `0xD58E` |
| Shots and spheres (update_shots) | `0xD775` (called at `0xD6FD`); PW3 hooks a broken sphere at `0xD9C8` |
| Remove a monster | `f_0DAA7`; the index steps back at `0xDB3F` |
| Remove an animated cell (renumbers window aliens) | `f_0E1B8` |
| Load monsters / trucks / window tiles | load_level `0x2CAA` / `0x2F62` / `0x2A84` |
| Level start fills the live table | `0x34D1`, `0x351E` |
| Drawing shots, the burst and monsters | `0xB723`..`0xBA7F`; burst step `0xB769` |
| Turbo C rand() | image `0x2156B`; state `DS:694C` |
| Width / height per type | `DS:0494` / `DS:04A6` |
| Sprite per type and step | `DS:04BE` (24 words per type) |
| Window alien frame per step (types 7, 8) | `DS:060E`, `DS:063E` |
| Window alien tiles per BACK set | `DS:06F0`..`0777`; in use `DS:92A0`, `92C0`; empty / low / hit `DS:9288`, `9296`, `929E` |
| Monster fields: type, x, y, timer, aux, fall, state | `DS:6C38`, `6EA4`, `6F20`, `8394`, `841A`, `8506`, `8EB0` |
| Count | `DS:04BC` |
| Per slot: move counter, flee, falling | `DS:9198`, `9210`, `9120` |
| Trucks: min x, max x, direction | `DS:6BF8`, `6C22`, `8DA2` |
| Drips: x, top, bottom, y, state | `DS:6B70`, `6B74`, `6B78`, `8414`, `84B8` |
| Shots: state, x, y | `DS:8F54`, `8712`, `8738` |
| Spheres | `DS:849E` |
| Fire cooldown; drops; mail machines left | `DS:3D5A`; `DS:030C`; `DS:030E` |
| Burst step, x, y | `DS:0426`, `8E44`, `8E6E` |
| Pace (random range / period) | `DS:04B8` / `DS:04BA` (set by `f_05B6A`) |
| Vegetable page (alternates) | `DS:911E` |

## The level and the map (`pw_world.c`)

| What | Where |
|------|-------|
| Which player set a level uses | `f_027F4`; `DS:0414` (PW1), `DS:040C` (PW2/PW3) |
| Letters per level (6 / 4) | `DS:02FA`, capped at 5 / 3 |
| Picking the level's letters from the .15 file | `f_028BD`, image `0x3297` |
| Animated cells | image `0xB690`..`0xB6E5`; counter `DS:3D46` |
| Background pass (layer 2 low nibble) | image `0xB3CE` |
| Backdrop cell (mode 1) | image `0xB44E` |
| Foreground pass (layer 2 high nibble) | image `0xAE9F` |

## The interface (`pw_ui.c`)

| What | Where |
|------|-------|
| Status bar redraw (hud_redraw) | image `0xD707`; carrots `0xDDEA`, vegetables `0xDCDE`, score `0xDB46` |
| "Level N" title at (130, 18) | image `0x3693`; the text `DS:09F0` |
| Message box (grows in 6 steps) | image `0x1B3F` |
| Speech bubble | image `0x5092`; the bubble and letters are taken from STATIC.SPR at `0x419E` |
| Text window | image `0x70C1` |
| Window frame | `f_064D2` |
| Menu | image `0x7EF8` (`f_07EF8`; the gap `0x8009`) |
| Yes/no box | image `0x7864` |
| High scores | `f_047DA`, `0x4BFA`; "High Scores" `DS:0DB6` |
| Name entry ("What is your name?") | image `0x1F16` |
| Keyboard redefine | `f_0ABFE`; prompts `DS:373A`.. -> `DS:3CB8`.. |
| Window colours: fill, frame, shade, text | `DS:32CA`, `32CC`, `32CE`, `32D0` |
| Menu margin / line height | `DS:3298` / `DS:329A` |
| Video mode (0x14, set by the first cinematic) | `DS:8FB4` |

## Cinematics (`pw_cine.c`)

| What | Where |
|------|-------|
| The interpreter | `f_08C10` |
| Opcodes: 1 load picture `0x92D3`, 2 show page `0x938B`, 3 clear page `0x93EF`, 4 wait for a key `0x9FBE`, 5 wait `0xA00B`, 6 caption `0xA070`, 7 animate `0x9C1E`, 11 music `0xA32F`, 16 wipe `0x9004`, 17 copy page `0x941B`, 18 grab `0x951F`, 19 clip `0x944B`, 20 move `0x9680`, 21 `0x946E`, 22 palette cycling `0x8F25`, 25 start music `0xA2F1`, 30 put `0x947D`, 31 frames `0x9A53`, 33 sound `0x8E78`, 43 text `0xA16C`, 56 load palette `0x8FC3`; unknown: "mistake in action" `0xA392` | |
| An animation ends with page 1 shown: copy to 0 | image `0xA665` |
| The rain wipe | `f_0A3DC`; the level-end wipe `f_03640` (from the hidden page to the visible one) |
| Palette cycling | `f_06BE1`; speed `DS:8F70`; the cycling flag and range are locals `[bp-0x32]`, `[bp-0x30]`, `[bp-0x2e]` |
| Palette loading | `f_06EB4`; the loaded palette `DS:8FB0` |
| Copy a rectangle between pages | `f_1E2B8` / `f_1D50E` |
| putimage (bottom-left corner) | `f_16547` |
| getimage | `f_1A0C7` |
| Text | `0x640E` |
| Clip rectangle x1, x2, y1, y2 | `DS:40E0`, `40DE`, `40E4`, `40E2` |
| Timer ticks | `DS:00A8`, `DS:00AA` |
| Any key down | `DS:3E5C` |

## The game loop (`pw_play*.c`)

The original addresses taken out of the game-loop comments, file by file (the files were one `pw_play.c` then). "image" addresses are offsets in the unpacked PW1.EXE; `PW3` ones are in PW3.EXE.

| File | What | Where |
|------|------|-------|
| `pw_play.c` | the game loop (main_loop); the timer set to 120 Hz (PIT divisor), its tick counter; the speed setting (default 8) and where it is set | `f_0AE7C`, `0x26D5`, `f_0198D`, `DS:00A8`, `DS:6E0A`, `f_04F40` |
| `pw_play.c` | C0, C1, then the main menu | `f_03B9B` |
| `pw_play.c` | Per-frame bookkeeping the original does inside its draw routine. | `0xB57E` |
| `pw_play.c` | `game.page ^= 1;` - page flip | `DS:6DA4` |
| `pw_play.c` | invulnerability blink | `image 0xBA8F` |
| `pw_play.c` | popup visible only while inside the view, rises 1 px per frame | `image 0xBAEE` |
| `pw_play.c` | delay(20) + redraw between the door's steps; nothing else runs | `0xE0AF` |
| `pw_play_level.c` | M(30 + level % 4), sequence 0 | `f_028BD` |
| `pw_play_level.c` | PW1: M30..M33 by level % 4; PW2/PW3: M30..M37 by level % 8 | `0x29D5` |
| `pw_play_level.c` | the demo calls srand(200) before every (re)start | `0xBDA7` |
| `pw_play_level.c` | level start: remember score/carrots/ammo for when the player dies | `0x34FE` |
| `pw_play_level.c` | the custom keys (they are checked before the fixed ones, which keep working) and the joystick as … | `0xE25E`, `f_07598` |
| `pw_play_level.c` | level-end sound (13 on the first level, else 6), the wipe, then the cinematic for this level, if … | `f_0388B` |
| `pw_play_level.c` | … saves at every level start | `f_03693` |
| `pw_play_level.c` | the machine's sphere broke. The player drops straight to row 28 (frame 12), one frame is drawn … | `PW3 0xD9C8` |
| `pw_play_level.c` | main loop keys | `0xBCA2..0xBD29` |
| `pw_play_level.c` | `if (pressed & PW_BTN_ESCAPE) {` - main menu | `DS:3E4E` |
| `pw_play_level.c` | `if (pressed & PW_BTN_QUIT) {` - quit box | `DS:3E4C` |
| `pw_play_level.c` | E, L and M held together (once until they are let go) | `0xBCED` |
| `pw_play_level.c` | A held, then R, then C within the next timer ticks | `0xBD29` |
| `pw_play_level.c` | move platforms (every 2nd frame), then the player | `image 0xBE00` |
| `pw_play_level.c` | "YIKES", then the same as dying | `image 0xC4FA`, `DS:06E0` |
| `pw_play_level.c` | the exit needs every SaladShooter of the level | `image 0xC4A1` |
| `pw_play_level.c` | touch_cells | `image 0xC4CD` |
| `pw_play_level.c` | button of platform 0 -> C6, platform 1 -> C5, then the game is over (the original quits through) | `PW3 0xB2B9`, `f_05A36` |
| `pw_play_level.c` | monsters, thrown vegetables, drips, breakable spheres | `image 0xC4D2` |
| `pw_play_level.c` | the machine is gone: the player drops to row 28, then cinematic C8 and level 14 | `PW3 0xD9C8` |
| `pw_play_level.c` | the warp flash, colours 1..39 | `image 0x1EEE` |
| `pw_play_level.c` | the restore sets colours 0..38 only, so colour 39 keeps the value of colour 38 from the last … | `0x1F4A` |
| `pw_play_level.c` | level start: dying restores what you had when the level began and restarts the level. No death … | `0x36CE` |
| `pw_play_level.c` | cinematic C7, then "Want to try again?" | `PW3 0xC5B6` |
| `pw_play_modal.c` | message-box texts, 12 lines each (index -id-1) | `DS:0322` |
| `pw_play_modal.c` | the bonus text window | `DS:3D4A` |
| `pw_play_modal.c` | lines 4 and 5 depend on the episode and level (PW1 …, PW2/PW3) | `f_028BD`, `DS:0312..031E`, `DS:030A/030E` |
| `pw_play_modal.c` | `if (++game.mail_index >= pw_world_mails_per_lev...` | `0x1E82` |
| `pw_play_modal.c` | the fire and Enter flags are cleared afterwards | `0x1DEA`, `0x529F` |
| `pw_play_modal.c` | `if ((game.buttons & PW_BTN_ENTER) == 0) game_ne...` - until released | `0x7401` |
| `pw_play_modal.c` | `case MODAL_MENU:` | `0x8230` |
| `pw_play_modal.c` | `case MODAL_SCORES:` - any key | `0x4CDB` |
| `pw_play_modal.c` | `case MODAL_YESNO:` | `0x7A07` |
| `pw_play_modal.c` | `pw_ui_draw_input(game.fb, &game.world.font, "Wh...` | `DS:0D7C` |
| `pw_play_menu.c` | Right, Left, Up, Down, Zap (takes scan codes below 0x59, not Left Shift), then "Save this? … | `f_0ABFE`, `f_0AB9F`, `DS:92E1` |
| `pw_play_menu.c` | "Choose new soundcard" | `DS:3101` |
| `pw_play_menu.c` | menu item texts | `DS:356C, DS:359C, DS:35C0, DS:2302` |
| `pw_play_menu.c` | `if (game.played) rows[0] = "Back to game";` | `DS:3B5B` |
| `pw_play_menu.c` | `case ASK_SAVE:` - slots 1..9 | `0x5762` |
| `pw_play_menu.c` | `case ASK_RESTORE: {` - existing SAVE0..SAVE9 | `0x5DC8` |
| `pw_play_menu.c` | `show_note("No saved games to restore");` | `DS:31C0` |
| `pw_play_menu.c` | `case ASK_QUIT:` | `0x288C` |
| `pw_play_menu.c` | high score check, save "Last game played", quit | `f_05A36` |
| `pw_play_menu.c` | `case ASK_SOUND:` | `f_05C09` |
| `pw_play_menu.c` | `case ASK_MAIN:` | `f_0A783` |
| `pw_play_menu.c` | `case 2:` - Ordering | `0xAE22` |
| `pw_play_menu.c` | `case 4:` - Demo | `f_04E03` |
| `pw_play_menu.c` | `case 5:` - Story | `f_04E6F` |
| `pw_play_menu.c` | `case 7:` - About | `DS:34E8` |
| `pw_play_menu.c` | `show_note("No mail yet!");` | `DS:3B73` |
| `pw_play_menu.c` | `case ASK_OPTIONS:` | `f_0A97E` |
| `pw_play_menu.c` | `case 4:` | `f_0ABFE` |
| `pw_play_menu.c` | `case 5:` | `f_0A924` |
| `pw_play_menu.c` | `game.yesno_prompt = "Use a Joystick? (Y/N)";` | `DS:3B9F` |
| `pw_play_menu.c` | `game.difficulty = r;` - used from the next level | `DS:3288` |
| `pw_play_menu.c` | edit the name in place, then write SAVE(r+1) | `0x588D` |
| `pw_play_menu.c` | `show_note("Problem writing save file");` | `DS:2FD0` |
| `pw_play_menu.c` | `if (game.joystick) show_note("Center Joystick a...` | `DS:3BB5` |
| `pw_play_menu.c` | `case ASK_TRY_AGAIN:` | `PW3 0xC5E7` |
| `pw_play_menu.c` | F1 / H: … loads "PW1.H0" as lines and shows them in the text window at y = 30, centred, scrolling | `0xBC88`, `f_06B85` |
| `pw_play_save.c` | CONFIG.PW1: uint16_t sound card, uint16_t custom keys, then if custom: right, left, up, down, … | `f_05329`, `f_053FC`, `DS:93E7, 93E6, 92E3, 93E5, 93E4`, `DS:329C` |
| `pw_play_save.c` | ---------------------------------------------------------- saves | `0x568D` |
| `pw_play_save.c` | SAVEn.PW1, 37 bytes: char name[21] (DOS: 20 chars + NUL), then uint16_t level, uint16_t best … | `DS:048A`, `DS:030A`, `DS:02FA`, `DS:3288` |
| `pw_play_save.c` | load save n and restart its level | `f_05560` |
| `pw_play_save.c` | `strcpy(name, "Unused");` | `DS:2FC9` |
| `pw_play_save.c` | a score that beats the 10th asks for a name; show = also display the table | `0x217A(show)` |
| `pw_play_cheat.c` | E+L+M held: score back to 0, 20 carrots, 20 more vegetables | `0x266:0x14B3` |
| `pw_play_cheat.c` | A, R and C: keys typed blind; F = finish the level, L = show "Level n", digits + Enter = go to … | `0x266:0x13C6` |
| `pw_play_cheat.c` | `pw_str_append(game.cheat_note, "Level ", sizeof...` | `DS:0A05` |
| `pw_play_cheat.c` | `if (target > game.best_level) game.best_level =...` | `DS:030A` |
| `pw_play_cine.c` | cinematic after level L, by L + 1. Jump tables at … (PW1), … (PW2), … (PW3) of segment 0x266. | `f_0388B`, `CS:12B1`, `CS:12BF`, `CS:12C2` |
| `pw_play_cine.c` | "Story" plays C1 up to (not including) this, by best level | `DS:0792` |
| `pw_play_cine.c` | `game.yesno_prompt = "Want to try again?";` - PW3 | `DS:3C7B` |
| `pw_play_cine.c` | all three episodes done (or a PW3 ending): high scores, then a new game from the main menu … | `0x217A(1)` |
| `pw_play_cine.c` | `game.cq[game.cq_len++] = CQ_WIPE;` - every level end | `f_03640` |
| `pw_play_cine.c` | one of the two red buttons was pressed: C6 or C5, then the original quits (high-score check, … | `PW3 0xB2B9`, `0x52B:0x78A` |
| `pw_play_cine.c` | dying here plays C7 and asks "Want to try again?" | `PW3 0xC5B6` |
| `pw_play_cine.c` | `if (game.attract >= 0 && pressed != 0) game.att...` | `DS:3E5C` |
| `pw_play_cine.c` | the next recorded frame; false ends the demo (a key, the end marker or the end of the file) | `f_037FA` |
| `pw_play_cine.c` | demo playback: PW1.R<n> holds one input byte per game frame: 1 jump, 2 down, 4 right, 8 left, … | `f_04CE4`, `f_037FA` |
| `pw_play_cine.c` | `b = game.demo_buf[game.demo_pos++];` - … counts the frames | `DS:929C` |
| `pw_play_cine.c` | play PW1.R<n> (PW2.R<n>, PW3.R<n>) on level n of that episode with 20 carrots, 10 vegetables, hard | `f_04CE4(n)` |
| `pw_play_cine.c` | the "Demo" menu item: demo R0, cinematic C0, demo R10, C1, again, until a key is pressed | `f_04E03` |
| `pw_play_draw.c` | score popup, flashes between two tiles | `image 0xBB24` |
| `pw_play_draw.c` | HUD keys. With the first key of a level the original pastes an 88 x 24 box (captured from … | `0x4133`, `0xDE95`, `0xDEBA`, `0xDF83` |
| `pw_play_draw.c` | drawn at (screen x, screen y - 44) | `image 0xBABD` |
