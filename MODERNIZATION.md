# Modernization plan: readable C11, then Nintendo 64

This plan turns the faithful port into code that reads well, without changing how the game plays, and then brings it to the Nintendo 64.

**Order:** Windows first. Every step is checked on Windows (and in the headless test runner) before the next one starts. The N64 work begins only after the cleanup is done and Windows still plays exactly like the original.

**Who does what**
- **Claude:** the code changes, the headless tests, the Windows build checks, the N64 platform code.
- **You:** playing the Windows build after each phase, and testing the N64 ROM in an emulator and on real hardware (EverDrive 64), with notes or screenshots of anything wrong.

---

## Ground rules

1. **No change in behaviour.** Every cleanup step must leave the game playing the same, frame for frame. The recordings from Phase 0 prove this after each step.
2. **Small steps.** One module (or one kind of change) per step, tested, then committed. If a recording changes, that step is undone or fixed before moving on.
3. **Keep the reverse-engineering trail.** The EXE addresses (`0x266:0x13C6`, `DS:030A`) move out of the code into a notes file, `re/NOTES.md`, with a table from each function and variable name to its address in the original. Nothing is lost; the code just stops being cluttered.
4. **Core stays portable.** `src/core` keeps no OS calls, no file I/O, no `malloc` during play, and reads data byte by byte (the N64 is big-endian, the PC little-endian).
5. **Original data stays out of the repo**, as now.

---

## Phase 0: the safety net (before touching any code) - DONE

The headless runner and `tools/compare_trace.py` already exist. This phase makes them a single, repeatable test.

- Add a `--hash` option to the headless runner: print one checksum of the screen per frame (plus the trace line), instead of writing image files.
- Record the "golden" results with the current code:
  - all six demos (`%100`, `%110`, `%200`, ...), which play the game by themselves
  - every level of the three episodes, started and left idle for a few seconds
  - every cinematic
  - the menus, help, ordering, high scores, mail, the cheats, the language switch and the festive mode
- Add `tools/check.py`: runs everything above and compares it with the golden results; prints PASS, or the first frame that differs and in which test.
- Add `check.bat` so it runs on Windows with a double-click.

**Done when:** `check.bat` passes on Windows and here, and fails if one line of game logic is changed on purpose.

**Status:** done. 99 tests, about 60,000 frames, under 10 seconds. Changing the points for a common pickup (100 to 99) fails 31 tests. Known gap: the 1000-point pickup is never collected by any test, so a change to its value alone would pass; tests are added as such gaps turn up.

---

## Phase 1: switch to C11 - DONE

- Compile the core as C11 (`-std=c11`) with the same strict warnings, on MSYS2 GCC (Windows), GCC and Clang (here).
- Replace `pw_types.h` with:
  - standard types: plain `int` for ordinary numbers, and `<stdint.h>` (`uint8_t`, `int16_t`, ...) only where the size matters; no home-made type names
  - `<stdbool.h>` `bool` instead of `pw_bool` / `PW_TRUE`
- Rule for types: exact widths only where the size matters (file formats, data that mirrors the original's structs, hardware). Plain `int` for counters, indexes and maths.

**Done when:** it builds with no warnings on all three compilers and `check.bat` passes.

**Status:** done. The core builds as C11 with `-Wall -Wextra -pedantic -Wshadow -Wstrict-prototypes`, no warnings on GCC and Clang. As a first step the types became `u8`/`s16`/`u32`... and `bool`/`true`/`false` (from `pw_u8`, `pw_bool`, `PW_TRUE`): 1,244 renames, no other change. You then asked for no short type names, so phase 2 replaces them module by module with `int` and `<stdint.h>` types; `pw_types.h` drops them once the last module is done. `check.bat` passes, also under AddressSanitizer and UBSan (`PW_HEADLESS=<sanitizer build> python tools/check.py`). Choosing `int` over exact widths for counters is left to phase 2, module by module.

---

## Phase 2: make sense of each module - DONE

Module by module, smallest and most independent first. For each one:

1. **Name things.** Magic numbers become named constants or enums (`TILE_CAN`, `GRID_PICKUP_FIRST`, `MONSTER_TRUCK`), functions get names that say what they do (`touch_cells` → `player_touch_map_cells`), and variables lose their address-style names.
2. **Group state.** Loose `static` globals move into a struct for that module (`Player`, `Level`, `Hud`, ...), passed by pointer.
3. **Modern patterns.** Declarations where they are used, `//` comments, designated initialisers for tables, `static inline` helpers instead of macros, `switch` over enums, early returns instead of deep nesting, `const` wherever data is read-only.
4. **Explain.** A short comment at the top of each file says what it does and how it fits; comments in the code explain why, not where it was in the EXE.
5. **Move the addresses** to `re/NOTES.md`.
6. Run `check.bat`, then commit.

Order (lines today):

| # | Module | Lines | What it is |
|---|--------|------:|------------|
| 1 | `pw_bytes`, `pw_arena`, `pw_spr`, `pw_keys` | ~180 | byte reading, memory, sprite files, key codes |
| 2 | `pw_level` | 154 | level file parsing |
| 3 | `pw_gfx`, `pw_font` | 450 | drawing, tiles, text |
| 4 | `pw_audio`, `pw_music` | 485 | sound effects, music |
| 5 | `pw_lang`, `pw_festive` | 800 | translation, Christmas version |
| 6 | `pw_platforms` | 284 | moving platforms |
| 7 | `pw_items` | 382 | pickups, keys, doors, hazards, warps |
| 8 | `pw_player` | 355 | player movement and animation |
| 9 | `pw_monsters` | 781 | monsters and trucks |
| 10 | `pw_world` | 509 | loading a level and drawing the map |
| 11 | `pw_ui` | 374 | menus, message boxes, text windows |
| 12 | `pw_cine` | 897 | the cinematic script player |

After each module you get a short summary of what changed. Play the Windows build after modules 8, 9 and 12, the ones that change how the game feels if something slips.

**Done when:** all of the above read cleanly, have no EXE addresses in the code, and `check.bat` passes.

**Status:** done. All twelve groups are cleaned up, and no code uses the short type names any more (`pw_types.h` now holds only the screen size, palette size and button bits). Along the way:
- The tests grew from 99 to 185 and now also check sound and music (a checksum of each frame's samples and MIDI messages). New tests: every level with all moving platforms started (a test hook, `p`), every level in a combat run (ammo from the cheat, rapid fire both ways, a long wait), and the level viewer. Each new set was recorded with the old code of the module it covers, then the new code was checked against it.
- Level tables have named fields (`monsters[i].x`, `width`/`height`, `exit_x`/`exit_y`, which the old code called `unknown_9/10`).
- `pw_tiles.h` names object tiles and sheet cells; `pw_level.h` names grid values and cell draw modes; monster types and states, opcodes of the cinematic player and button bits are enums.
- Values that wrap in the original keep their exact width: a monster's move counter (16 bits) and the vegetables' positions (bytes).
- The Santa suit, switched off and so outside the tests, was checked separately by forcing it on in the old and new code: identical frames.
- Addresses from the original are in `re/NOTES.md`.

Known gaps in the tests, found by breaking rules on purpose (the test still passed), and what became of them:
- Now tested (each rule broken on purpose again, and a test fails): the hurt blink on Easy (`easy`), riding a platform to the right (`ride_NN`, a hook `o` that puts the player on the first platform), the exit's reach at its near and far corners and "all SaladShooters" meaning exactly all (`exit_NN`, hooks `x`, `v`, `w`), an Easy pickle getting up after 600 moves, about 5,400 frames (`easy`), the 5,000-point bonus for the last mail machine (`hit_all_NN`, hook `m`), every pickup (`pickups_NN`, hook `t`), and the best level and mail count in a save (`save_restore_2`).
- Can't happen with the game's data, so no test can reach them: a warp whose two ends are the same place (checked: no level has one), an animation that repeats forever in a cinematic (code 0x9B; no cinematic uses it), and the 1000-point score (it is in the table, but nothing in the game awards it, here or, as far as found, in the original).
- Still open: a rare drift case of the mail machines.

---

## Phase 3: split `pw_play.c` - DONE (playtest pending)

`pw_play.c` (2,050 lines) held most of the game flow. It is now:

| File | Lines | Contents |
|------|------:|----------|
| `pw_play.c` | ~140 | start-up and the 120 Hz tick: picks a cinematic, a window, a warp, a door, a restart, the finale fall, or a game frame |
| `pw_play_level.c` | ~310 | starting a level, one frame of play, finishing, the warp flash, dying, the PW3 finale |
| `pw_play_modal.c` | ~280 | message boxes, bubbles, text windows, yes/no, name entry |
| `pw_play_menu.c` | ~430 | main menu, Game options, language, redefine keys, help and the long texts |
| `pw_play_save.c` | ~180 | `CONFIG.PW1`, saved games, high scores (all through `Platform_FileRead`/`FileWrite`, which the N64 maps to EEPROM) |
| `pw_play_cheat.c` | ~60 | E-L-M and A-R-C |
| `pw_play_cine.c` | ~330 | cinematics, demos, the attract loop |
| `pw_play_draw.c` | ~130 | the score popup, the HUD keys, drawing the screen |
| `pw_play_debug.c` | ~110 | the `--debug` level-skip keys (F9 back, F10 on) and the test hooks |
| `pw_play_internal.h` | ~200 | the shared state (`pw_game game`, one struct instead of 91 file-level variables) and the functions the files call in each other (`game_` names) |

How it was done: first all the file-level variables went into the `pw_game` struct with nothing moved (tests pass), then the functions moved out by topic with a script (tests pass, and the old single-file build gives the same results on every test). Comments are `//`; the original addresses went to `re/NOTES.md`.

Not done, on purpose: turning the tick's checks into one state `enum`. The checks are already one ordered list at the top of `pw_play_tick()`, and most of the flags belong to other modules (a door opening or a warp is `pw_items` state), so an enum would duplicate them.

New tests: `debug_skip` (the level-skip keys) and `save_restore` (two runs of the game sharing a folder: save, restore, quit with a high score, then restore and add a second score). `check.py` can now run a test as several runs of the game. Known gaps: no test reads mail from a restored game or checks the restored best level.

**Done when:** no file over ~600 lines (yes), `check.bat` passes (yes), and you have played a full episode on Windows (your turn).

----------|----------|
| `game_flow.c` | the main state machine: title, menus, playing, cinematics, game over |
| `level_play.c` | one frame of play: input, update, collisions, finishing a level |
| `hud.c` | the status bar: score, carrots, keys, Fruit/SaladShooter |
| `menus.c` | main menu, options, language, redefine keys, joystick setup |
| `cheats.c` | E-L-M and A-R-C |
| `save.c` | saved games, high scores and `CONFIG.PW1` (behind a small interface the N64 implements with EEPROM) |
| `debug.c` | debug hooks, plus the level-skip keys (F9/F10, only with `--debug`) |

Each state becomes an `enum` with one function per state, rather than flags spread across the file.

**Done when:** no file over ~600 lines, `check.bat` passes, and you have played a full episode on Windows.

---

## Phase 4: ready the core for the N64 - DONE except the big-endian run

Results (measured with the headless runner, which now has `--mem`):

- **Memory.** The level arena never holds more than 386 KB (level 28, and the Language menu), over every test, so it shrank from 2 MB to 512 KB. All the core's fixed memory (arena, cinematic pages, sounds, music, texts, game state) is now 1.57 MB, and its code about 100 KB on the PC. With two 320x240 16-bit frame buffers (300 KB) and the N64 libraries and audio heap, that fits the 4 MB console with room to spare: no Expansion Pak needed. The level viewer (85 KB) can stay out of the N64 build.
- **Data access.** The core reaches the pak only through the `Platform_Asset*` / `Platform_LoadAsset` calls, which copy into the core's own buffers, so the N64 can DMA each asset from ROM. Saves, high scores and settings go through `Platform_FileRead` / `Platform_FileWrite` only.
- **Screen, timing, input.** Already as planned: a 320x200 8-bit frame plus palette, `Platform_TicksDue()` for the 120 Hz tick, and `PW_BTN_*` buttons.
- **Floating point.** None anywhere in the core now: the `double` sums in `pw_audio.c` (sound timing, and the sample rate step, which was missed at first) became whole-number sums, checked to give the same result for every tone at every common sample rate.
- **Byte order.** Every multi-byte read and write of game data goes through the `pw_read_*_le` / `pw_write_*_le` helpers (checked: no pointer casts, unions or `memcpy` into wider types). The test runner's sound checksum now reads samples as little-endian bytes, so a big-endian machine gives the same checksums. **Not yet run:** this workspace has no MIPS compiler or QEMU and can't install one, so the big-endian test run waits for the N64 toolchain.

**Done when:** `check.bat` passes (yes), peak memory fits the budget (yes), and the big-endian test run matches (waiting for a MIPS toolchain).

---

## Phase 5: the N64 port

Same repo; a new platform folder and build:

```
src/platform/n64/      platform_n64.c, gfx, audio, input, save, rtc
n64/pickle.mk           builds pickle.z64
n64/spec               ROM layout (code, then pw.pak as raw data)
```

- **Toolchain (decided):** the Modern SDK (CrashOveride's n64sdkmod): Nintendo's libultra 2.0L and NuSystem, as in Bow and Arrow 64, but with GCC 12 (mips64-elf) instead of the 1990s KMC compiler. Bow and Arrow 64 was built with the original Windows SDK (`c:\ultra`, KMC GCC, `mild`); that compiler is too old for this project's C11, so it is not used. The Modern SDK runs in **WSL2 with Ubuntu 22.04** on the Windows laptop (it is only for Debian/Ubuntu). Docker would also work but is heavier; GitHub Actions could compile-check the code, but the playable ROM needs the game data, which stays out of GitHub, so ROMs are built on the laptop.
  - **Status: the toolchain works** (12 Dec): `setup_n64.bat` installed it and built the NuSystem demo `nu0` (`build/n64/reference/demo_nu0.z64`). On the laptop, `wsl --install` made a distribution called plain "Ubuntu", which is Ubuntu 26.04 rather than 22.04; the SDK works there anyway (it also needed the `cpp` package). The SDK includes General MIDI instrument banks (`/usr/lib/n64/soundbanks/GenMidiBank.ctl`/`.tbl`) and the sequence tools, so the music can play through the N64's own sequence player.
  - `setup_n64.bat` (runs `tools/setup_n64.sh` as root in Ubuntu, once): installs the SDK packages, sets `ROOT` and the compiler path for every shell, builds a NuSystem demo to prove the toolchain, and copies the demo's makefile and linker script to `build/n64/reference/` as the model for ours. Log: `build/n64/setup_log.txt`.
  - `build_n64.bat`: builds the ROM in Ubuntu (`n64/pickle.mk`), log in `build/n64/build_log.txt`, ROM `build/n64/pickle.z64`. Claude starts it from File Explorer and reads the log, like `check.bat`.
- **Testing:** the **ares** emulator first (accurate, so "full speed in ares" means something), then the EverDrive 64 with your existing USB upload script when the cart is connected.
- **Memory (decided): no Expansion Pak.** The game needs about 1.6 MB of the 4 MB plus about 0.3 MB of frame buffers. The ROM declares that it does not use the Expansion Pak.
- **Frame rate (decided): a steady 60 Hz picture, never dropping a frame.** The game itself keeps its original pace: the 120 Hz tick and about 15 game steps a second at the default speed, with the pickle moving 8 pixels at a time, as on DOS. (The 60 fps work on Super Mario 64 is a different problem: there the 3D drawing is too slow, and some mods also guess in-between positions.) A "smooth motion" option that draws scrolling and moving things between game steps can come later, as an extra; it changes how the game looks, so it is off by default.
- **Graphics:** convert the 8-bit frame to 16-bit through the palette each frame, into NuSystem's frame buffers.
- **Sound:** sound effects through the N64 audio library; the XMIDI music converted to MIDI at build time for the sequence player. The converter is ready: `tools/xmi2mid.py` plays each of the 57 songs the way the game's player does and writes standard MIDI files (to `build/music`, not committed). Every message of every song matches the game's own player; `check.py` keeps checking three of them. No song loops forever inside itself, so the files need no loop markers (the tool would add controllers 102/103, to be checked against the N64 SDK).
- **Controller:** stick and D-pad move, A jumps, B throws, Start is the menu, C-up/C-down look up/down, Z, L and R are Enter (doors and the exit); in menus A chooses and B goes back.
- **Screen:** the 320x200 picture in the middle of the 320x240 screen, with black bars above and below; nothing stretched.
- **Typing names** (saves, high scores): a letter picker, D-pad up/down changes the letter, left/right moves, A accepts.
- **PC-only menus** ("Redefine keys", the sound card choice) are hidden on the N64, and help pages that name PC keys (F1, Esc, ...) name controller buttons instead.
- **Romanian and Christmas mode** stay as menu options.
- **Saves:** everything in the cartridge EEPROM, no Controller Pak. Ready: `src/platform/save_image.c` packs every file the game saves into one 2 KB image: the settings (13 bytes), 11 saves of 37 bytes (the player's 9, "Last game played" and the level-start save) and the high scores (140 bytes), each with its length and starting on an 8-byte EEPROM block, after a 16-byte header ("PWSV", version, checksum). 616 bytes in all: too big for the 4 Kbit EEPROM (512 bytes), so the ROM uses the 16 Kbit one (2 KB), which the EverDrive 64 and emulators support. A blank, damaged or older image reads as "no saves". The N64 platform only has to read the EEPROM into the image at start-up and write back the header blocks and the file's blocks after each save. Tested here: `tests/test_save_image.c` (run by `check.py`), and `pickle_headless --eeprom`, which runs the save, settings and language tests through the image and must give exactly the same results as with files.
- **Christmas mode:** a menu switch (by the date, on, off); "by the date" needs a cartridge clock the game can read.
- **Music on the N64:** the SDK comes with a General MIDI instrument bank (`GenMidiBank`), so the songs from `tools/xmi2mid.py` can play through the sequence player with it. Sound effects (the PC speaker tones and the digitized sounds) can be mixed in software into the audio library's output.
- **ROM:** the pak is placed in the ROM after the code and read by DMA, one asset at a time.

**Status (15 Dec): the ROM runs in an emulator at a steady 60 frames a second** (`build/n64/pickle.z64`, about 9.7 MB; the speed meter shows no missed refreshes): picture, controller, music and sound effects work. On a real N64 it crashed at start in the sound thread (25 Dec); a start-up race was the cause; with it fixed the user reports it runs perfectly on the console (JOURNAL.md). What is in it:

| Part | How | Checked how |
|------|-----|-------------|
| Start-up, threads | NuSystem, from the sample `nu0` (`n64/asm`, `n64/pickle.ld`, `n64/pickle.mk`); the game runs inside NuSystem's refresh callback; a fault thread keeps a crash box on screen | runs in the emulator |
| Game data | `data/pw.pak` in its own ROM segment, read one asset at a time by DMA (`src/platform/pak_rom.c`) | `test_n64_logic` reads all 299 assets through 8-byte-aligned "cartridge" reads and compares them with the PC reader |
| Picture | the RDP draws the 8-bit picture into the 16-bit frame buffer, 6 rows at a time from texture memory, with the palette as its colour lookup table (copy mode); the CPU only makes the 256-colour table (`n64_make_lut`). Black bars cleared once. The CPU conversion (`n64_blit`) remains for after a crash | `test_n64_logic` (colours, bars, every pixel of the CPU path); the RDP path by eye in the emulator; 60 fps with no missed refreshes |
| Timing | game ticks by refresh count: exactly 2 per refresh at 60 Hz (120 Hz, the original's 120.03 rounded), 2.4 at 50 Hz; missed refreshes caught up | `test_n64_logic` (always 2 at 60 Hz; 120 a second at both rates) |
| Controller | stick or D-pad move, A jump, B throw, Start = Esc (menu), Z, L and R = Enter (doors), in menus A chooses and B goes back, C-up/C-down look, R = Yes, L = No, C-left sound on/off, C-right help | `test_n64_logic`; buttons checked against libultra's numbers when compiling |
| Names | a letter picker: up/down change the letter, right adds one, left deletes, Start | `test_n64_logic` types "B9" |
| Menus | no "Quit", "Keyboard redefine", "Joystick" or sound card choice when there is no keyboard (`Platform_HasKeyboard`) | the `no_keyboard_menus` test (headless `--no-keyboard`) |
| Help | with no keyboard, our own page naming the controller's buttons (`assets/n64/N64HELP.txt` → `N64/N64HELP` in the pak, Romanian in `assets/lang/ro`); the original's pages are about keys, joysticks and sound cards | seen in the headless runner |
| Cheats | L + R held, then Z = E+L+M, C-down = A+R+C. New buttons `PW_BTN_CHEAT_ELM` / `PW_BTN_CHEAT_ARC`; with no keyboard A+R+C is a level chooser (up/down, Start, R finishes the level, Z closes) instead of digits typed blind. L + R + C-up shows the speed meter (hidden at start) | `test_n64_logic` (combos, nothing else counts while L+R are held); the `no_keyboard_cheats` test (refill, choose level 3, close, finish a level) |
| Saves | the 2 KB EEPROM image (`save_image.c`); only the changed blocks are written. Autosave: the original writes "Last game played" only on Quit, which the N64 doesn't have, so with no keyboard it is written at every level start of a game being played, and Play game then offers "Continue last game" / "New game" | `test_save_image`, the `eeprom_*` tests, and `no_keyboard_autosave` (three power-ons sharing the saves: play and finish a level; continue; new game) |
| Music | the songs converted at build time (`tools/n64_music.sh`: `xmi2mid.py`, `midicomp`, `sbc`) into one sequence bank, played on sequence player 0 with the SDK's General MIDI bank; the game says which song (`Platform_MusicSong`). (Sending the game's MIDI live froze the N64.) | the converter against the game's own player; plays in the emulator |
| Sound effects | as with a sound card: the recorded ones (X1..X18, like "OOPS") from a 16-bit copy in the ROM (`tools/n64_samples.py`) on NuSystem's sound player, the core still choosing which plays (`pw_audio_external_samples`, `pw_audio_sample_step`); the rest as PC speaker tones, notes of a square-wave instrument over a silent song on sequence player 1 | `test_n64_logic` (start, stop, end, sound off, episode banks); speaker notes heard in the emulator, recordings not yet |
| Memory | code and data end at 0x8021F0C0 (about 2 MB); the audio heap starts at 0x8033F800 and the frame buffers at 0x8038F800 | from the link map |

Not done yet: trying it on a real N64 (EverDrive), and anything that shows.

Order:

0. The toolchain works: `setup_n64.bat` builds a NuSystem demo, then the core compiles with the N64 compiler.
1. Boots and shows the title screen.
2. Menus work with the controller.
3. Level 1 plays (graphics, controls, collisions).
4. Sound effects, then music.
5. All levels and cinematics.
6. Saving and loading.
7. Festive mode and the RTC.

---

## Phase 6: N64 testing (with you)

For each step of Phase 5 you get a ROM and a short checklist. Test in this order:

1. **Ares** (an accurate N64 emulator).
2. **Real hardware** through the EverDrive 64.

The checklist for each ROM covers:
- does it boot, and how long it takes
- are the colours, picture and centring right (NTSC and PAL if you have both)
- does it run at full speed, with no slowdown in busy levels
- do the controls feel right
- sound and music
- saving and loading to EEPROM, after switching the console off
- without the Expansion Pak (it must also run with one plugged in)

Report what you see (photos of the TV are fine). Fixes go back through Windows first when they touch the core, so `check.bat` keeps passing.

**Done when:** all three episodes are finished on real hardware with no differences from the Windows version except the controls and saving.

---

## Risks

| Risk | What we do |
|------|-----------|
| A cleanup step changes gameplay without anyone noticing | Phase 0 recordings checked after every step |
| The N64 runs out of memory | Phase 4 budget (1.6 MB of 4 MB); level-at-a-time loading; no Expansion Pak |
| Slow on the N64 (palette conversion every frame) | Only redraw changed parts, or use the RDP to do the conversion |
| Byte-order bugs only on the N64 | Big-endian test runs in Phase 4 |
| Music sounds different | Compare against the Windows build track by track |
