# PW1.EXE function and variable map

Addresses are **offsets into the unpacked load image** (`re/unpacked/PW1_unpacked.exe` minus its 512-byte header).
The data segment (DGROUP) is paragraph **0x2239**, so a DS variable `DS:xxxx` is at image offset `0x22390 + xxxx`.
Far calls in the disassembly are written `seg:off`; their image offset is `seg*16 + off`.

Regenerate the full list with `tools/funcmap.py` (359 functions found by `push bp; mov bp,sp` prologues;
functions that start with `enter` are inside their neighbour's listing).

## Functions

| Image offset | Name (ours) | What it does | Ported to |
|---|---|---|---|
| `0x01B3F` | `message_box(&id)` | id < 0: message by number; id ≥ 0: speech bubble next to monster id | — |
| `0x034D1` | `level_start_objects` | Saves score/carrots/ammo, fills the live monster table, clears shots/warps/counters | `pw_monsters_start_level` |
| `0x05B6A` | `apply_difficulty` | Monster pace (DS:04B8/04BA), minimum carrots/ammo | `pw_monsters_start_level` |
| `0x2155A`/`0x2156B` | `srand` / `rand` (Turbo C) | LCG ×0x015A4E35 +1, bits 16..30 | `rnd` |
| `0x0198D` | `timer_install(divisor)` | Hooks INT 8, programs PIT channel 0 (mode 2). Called with **0x26D5 → 120.03 Hz** | `PW_TICK_HZ` |
| `0x01A39` | `timer_isr` | INT 8 handler: `DS:00A8++` (frame tick counter), 32-bit tick count at `DS:00AC`, music sequencing | `pw_play_tick` |
| `0x01E91` | `do_warp` | Moves the player to a warp's destination (warp table DS:6B7E/6B92/6BA8/6BBC) | — |
| `0x02668` | `rle_read(src, dst, max)` | Level RLE block decoder | `pw_level.c rd_rle` |
| `0x028BD` | `load_level()` | Reads `pw1.S<n>`, parses all tables, layers, collision grid, sets camera & start | `pw_level.c`, `pw_player_spawn` |
| `0x02062` | `move_platforms()` | Every frame (works every 2nd): moves active H/V platforms, carries the rider, stamps tiles + collision | `pw_platforms_move` |
| `0x03693` | `level_start` | Player cell position from screen position, resets the tick counter | `pw_player_spawn` |
| `0x042A2` | `alloc_level_buffers` | Allocates every level buffer (sizes are a good guide to table sizes) | `pw_arena` |
| `0x04F40` | `init_defaults` | Sets speed `DS:6E0A = 8`, … | `DEFAULT_SPEED` |
| `0x07599` | `read_joystick` | Joystick → the same action flags as the keyboard | — |
| `0x0AE7C` | `main_loop()` (+ inner `enter` functions) | The game. Loop head `0xBC65`, player `0xBE00..0xC4C3`, back-jump `0xC55F` | `pw_play.c`, `pw_player.c` |
| `0x0B57E` | `frame_draw` (inside 0xAE7C) | Camera follow, page flip, **animated cells**, **wait for tick counter ≥ speed**, draws map, monsters, player | `pw_player_camera`, `pw_world_animate`, `pw_world_draw` |
| `0x0AE9F` | `draw_foreground` (inside 0xAE7C) | Layer 1 pass after the sprites; mode = layer-2 high nibble (0x20 BACK tile, 0x30 compiled tile) | `pw_world_draw_front` |
| `0x0AFBD` | `touch_cells` (inside 0xAE7C) | Grid specials around the player: warps, keys/doors, hazards (6), red buttons (9), SaladShooters (0x3n), pickups (≥0x60) | `pw_items_touch` |
| `0x0B3CE` | `draw_map` (inside 0xAE7C) | 19x9 cells; mode = layer-2 low nibble: 0 none, 1 backdrop (parallax), 2 BACK tile, 3 backdrop + compiled tile | `pw_world_draw` |
| `0x0C566` | `update_objects` (inside 0xAE7C) | Fire, drips, every monster: animation timer, spawns, hits, AI, removal, touching the player, window-alien frames | `pw_monsters_update` |
| `0x0D775` | `update_shots` | Thrown vegetables: breakable spheres, walls, leaving the view, movement | `update_shots` |
| `0x0DAA7` | `remove_monster(&i)` | Shifts 7 per-monster arrays, count−1, i−1 | `remove_mob` |
| `0x0DB46` | `score_popup(x,y,kind)` | +points[kind] (100/200/300/1000), 30-frame popup, redraw score box (x 76–143) | `score_popup` |
| `0x0DBD6` | `take_shooter(col,row)` | SaladShooter: count, +3 ammo on tile 0x27/0xEB, replacement group 0, all-found message | `take_shooter` |
| `0x0DCDE` | `draw_ammo` | HUD ammo number (box x 270–302, text at 272,173) | — |
| `0x0DD2B` | `take_pickup(col,row)` | Pickup: replacement group 3, +1 carrot on tile 0x3B/0xEF | `take_pickup` |
| `0x0DDEA` | `draw_carrots` | HUD carrot number (box x 30–62, text at 32,173) | — |
| `0x0DE34` | `key_or_door(col,row)` | Keys (odd) / doors (even) by colour, door opening animation | `key_or_door` |
| `0x0E0F3` | `play_sfx(id)` | Sound effect. Ids seen: 2 footstep, 3 jump, 15 head bump, 18 fall death | `Platform_PlaySFX` |
| `0x0E1B8` | `anim_remove(idx, limit)` | Removes an animated-cell entry, renumbers window-alien indices | `anim_remove` |
| `0x0E216` | `keyboard_isr` | INT 9: key table `DS:92E4[scancode]`, action flags (below) | `Platform_GetInput` |

## Variables

| DS address | Meaning |
|---|---|
| `03C4`, `03F0` | popup tile / points per kind (47,49,68,73 / 100,200,300,1000) |
| `03EA`,`03EC`,`03EE` | popup world x, y, timer |
| `040E` | score (32-bit) |
| `0416` | vegetables (ammo) |
| `048E` | carrots (health) |
| `0490` | invulnerability frames after a hit |
| `3288` | difficulty (2 = hazards kill instantly) |
| `3D5C[4]`, `3D62[4]` | keys held per colour, "need key" message shown |
| `84A2`/`86E6` + 4g | replacement tables (tile / mode) per group |
| `84CC` + 2g | replacement group counts (g0 = SaladShooters needed) |
| `86DE`, `86E4` | SaladShooters collected, pickups collected |
| `9298[4]` | key icon tiles |
| `030C`, `030E` | spawner drops started, type-1 monsters left |
| `0426`, `8E44`, `8E6E` | burst effect frame (1..4), x, y |
| `0494`, `04A6` | monster width / height per type |
| `04B8`, `04BA` | monster randomness / move period (difficulty) |
| `04BE` | monster sprite frame table (7 types × 24) |
| `060E`, `063E` | window-alien frame per phase |
| `06F0`..`0777` | window-alien 3x3 tile tables per BACK set |
| `3D5A` | fire cooldown |
| `6C38`,`6EA4`,`6F20`,`8394`,`841A`,`8506`,`8EB0` | monster type, x, y, timer, aux, fall, state (shifted on removal) |
| `9198`,`9210`,`9120` | monster move counter, flee timer, falling (not shifted) |
| `8F54`,`8712`,`8738` | shots: state (1 right, 2 left), x, y (bytes, 10 slots) |
| `849E`, `0404` | breakable sphere map cells / count |
| `858A` | far pointers to the monster sprites (PW1.12) |
| `9288`,`9296`,`929E` | window tiles: empty, lower, defeated |
| `00A8` | tick counter (timer ISR increments; frame waits for `>= 6E0A`) |
| `0310` (s8) | camera look offset: PgUp/PgDn ±8 (±32 max); jump 0, falling −16, down/fall +16 |
| `0428` | jump counter: 0..9 rising one cell per frame, ≥10 falling (capped at 16) |
| `0432` | player animation frame 0..12 (0 stand, 1 idle, 2–7 walk, 8 throw, 9 climb, 10 land, 11 jump, 12 fall) |
| `0436` | idle facing toggle (used when frame == 1) |
| `0438`, `044A` | walk-cycle tables (left/right): `2,3,4,5,6,7` |
| `045C`, `0460` | constants 10 (land frame), 12 (fall frame) |
| `048A` | current level number |
| `04BC` | number of monsters |
| `3D46` | animated-cell counter (0..3) |
| `3E46` `3E48` `3E4A` `3E50` `3E56` | action flags: jump, left, right, down, fire |
| `3E4C` `3E4E` `3E54` `3E5C` | quit (Q), Esc, help (H/F1–F10), any key |
| `6B6E` | forced-jump frames |
| `6B7C`, `6BA6` | player screen x, y (y = feet) |
| `6DA6`, `6DA8` | player cell x (left column), cell y (foot row) |
| `6DB0`, `6DB2` | camera position in 8-px cells |
| `6D2C` | far pointers to the 26 player sprite routines (`PW1.10`) |
| `6DEE`, `6DF2` | BACK tile source x / y tables (240 entries, built in f_042A2) |
| `8746` | far pointers to the compiled T-set routines (240 entries) |
| `6E0A` | game speed (ticks per frame, default 8; `+`/`-` keys change it) |
| `6EA2`, `6F1E` | 2·maxx, 2·maxy (collision grid size) |
| `6F1C`, `6F98` | player screen x, y of the previous frame |
| `8412`, `8418` | exit cell x, y (level header words 9, 10) |
| `84B2` | facing left |
| `84B4`, `871C`, `8580` | layer 0, 1, 2 buffers |
| `8498` | far pointers to the collision-grid columns |
| `8720` / `849C` | animated cell list / count (level "switches" table) |
| `86DE`, `84CC` | SaladShooters collected / needed to use the exit |
| `8E84` | frame lock (while throwing) |
| `8F52` | squeeze flag (push out of walls on both sides) |
| `92E4` + scancode | keyboard state table (1 = held). Used directly: Enter `+1C`, PgUp `+49`, PgDn `+51`, S `+1F`, `+`/`-` speed |
| `93E4`..`93E7`, `92E3` | redefinable key scancodes (fire, down, left, right, jump) |

## Collision grid values (8-px cells, column-major)
`0` empty · `1` ladder · `2` solid wall · `3`, `4` ramps (up/down depending on direction) · `≥5` not standable (special: doors/switch ids?)
