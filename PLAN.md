# OpenPickleWars: Project Plan

A faithful re-implementation of **Pickle Wars** (1993, MS-DOS, Karen Crowther / Redwood Games) in portable C.
It runs natively on Windows first (SDL2), with macOS and the Nintendo 64 (official SDK + NuSystem) later.

This document is the source of truth for scope, architecture and work order. Anyone working on the project,
human or agent, reads this first, then the newest entries in `JOURNAL.md`.

---

## 1. Goals and decisions

| # | Decision | Notes |
|---|----------|-------|
| D1 | **Faithful first.** The original's gameplay, physics, timing and quirks are reproduced exactly. | Improvements come later, behind options, and never in the base port. |
| D2 | **One continuous game.** Episodes 1 → 2 → 3 play as a single game in one executable. | The 3-EXE split only existed because of 1993 memory and disk limits. |
| D3 | **Episode 1 first**, but the engine treats an episode as *data* (a level list + asset set), so Episodes 2 and 3 slot in without code changes. | See §5. |
| D4 | **Windows native first** (SDL2), N64 second, macOS whenever convenient. | The SDL2 build is the main development and debugging target. |
| D5 | **N64 uses the official SDK + NuSystem**, using *Bow and Arrow 64* as the platform template (Makefile, spec, NuSystem init, Mus audio). | Ignore the libdragon files in that project. |
| D6 | **Personal / portfolio project.** The registered game was released free by its author. | Original data is still never committed to a public repo; the asset tools extract it from a local copy. |

### Transition between episodes (D2), for when we get there
- The original resets state at each episode start. The faithful approach is to play the next episode's intro or first level directly after the previous finale, carrying over only what the original would have at a fresh start.
- Whether to carry score/lives/weapons across episodes is a **later design decision** (an "improvement"). Keep it as a single function `Game_BeginEpisode(ep, carry_state)` so either behaviour is one flag.

---

## 2. Architecture

```
/src/core/        Portable game logic: no <SDL.h>, no <ultra64.h>, no fopen/malloc
/src/platform/    platform.h + platform_sdl2.c (Win/macOS) + platform_n64.c (later)
/n64/             spec, Makefile, NuSystem boot (later, from Bow and Arrow 64)
/tools/           Python: unpacker, archive tool, format converters, data-pack builder
/re/              Reverse-engineering notes, Ghidra project exports, symbol lists
/data/            Locally generated data pack (git-ignored, built from the user's game copy)
/tests/           Format round-trip tests, replay/trace comparison tests
```

### Core rules (from the original Prompt.txt, adjusted)
1. **C11 for `/src/core/`** (was C89 until the cleanup, see MODERNIZATION.md): no OS calls, no file I/O, no VLAs, data read byte by byte. Checked with gcc and clang `-std=c11 -pedantic -Wall -Wextra -Wshadow -Wstrict-prototypes -Werror`.
   (The KMC GCC used for Bow and Arrow 64 accepts `//`, but `/* */` keeps core strictly portable.) Platform files may use modern C.
2. **Fixed-width types** `pw_u8 … pw_s32` in `pw_types.h`, mapped to libultra types on N64 and `<stdint.h>` elsewhere.
3. **No struct casting over byte buffers.** All file data goes through `pw_read_u16_le()` etc. (The N64 is big-endian and faults on unaligned reads.)
4. **No hardware code in core.** DOS sound/video/timer code is replaced by `platform.h` hooks, but any *game state* it touched is preserved (e.g. tick counters, RNG seeding, music sync).
5. **No `fopen`/`malloc` in core.** Assets come through `Platform_LoadAsset(id, dst, max)` into a static arena `pw_arena`. The arena size is fixed to fit the N64 budget (4 MB base RAM; decide whether the Expansion Pak is required).
6. **Rendering**: the original uses **Mode X** with compiled tile sprites. We convert tiles to plain bitmaps at build time. Core draws into `pw_u8 fb[320*200]` + `pw_u8 palette[768]` (6-bit VGA values, as stored in the game). The platform layer converts and presents it.

### `platform.h` hooks (minimum set)
| Area | Hooks |
|------|-------|
| Lifecycle | `Platform_Init`, `Platform_Shutdown`, `Platform_ShouldQuit` |
| Timing | `Platform_TicksElapsed()`: fixed game ticks at the **original tick rate** (to be found, see §6 Q3) |
| Video | `Platform_Present(fb, palette)`, `Platform_SetPalette` (palette fades) |
| Input | `Platform_GetInput()` → bitmask of logical buttons (left, right, up, down, jump, fire, weapon-select, enter, escape, pause) |
| Assets | `Platform_LoadAsset(id, dst, max_size)` |
| Audio | `Platform_PlaySFX(id)`, `Platform_PlayMusic(id, loop)`, `Platform_StopMusic()` |
| Saves | `Platform_SaveWrite(slot, buf, len)`, `Platform_SaveRead(...)`: covers `SAVE*.PW1`, `HIGH.PW1` and config |

---

## 3. What we know about the original (summary; details in JOURNAL.md)

- **Executables**: `PW1/PW2/PW3.EXE` are Turbo C (1988) programs packed with **LZEXE 0.91** (signatures renamed `CEBE` / `*CEP*`).
  Unpacked with `tools/unlzexe91.py`; results are in `re/unpacked/`. `PWSETUP.EXE` (Borland C++ 1991) is not packed and is out of scope (sound setup).
- **Archives** (`*.ARC`, `*.GF`, `*.MIS`): sequence of `[128-byte header][data]`. Name in bytes 0–12, `u32` size at 0x10, rest is junk. Tool: `tools/pwarc.py`.
  - `PW1.*` = Episode 1 data; `PW.*` = shared data + Episodes 2 and 3 (`PW2.S*`, `PW3.S*`, …).
  - Some entries are duplicated byte-for-byte across the two sets; some with the same name **differ** (e.g. `F0.SPR`, palette `P0`). The data pack builder must resolve assets **per episode**.

| Entry pattern | Contents (status) |
|---|---|
| `*.P<n>` | 768-byte VGA palette, 6-bit components. **Confirmed.** |
| `M<n>` | Music in **XMIDI** (`FORM XDIR` / `CAT XMID`), played by MIDPAK. **Confirmed.** Convert to standard MIDI. |
| `*.X<n>` | Sound effects, raw unsigned 8-bit PCM (sample rate unknown). **Likely.** |
| `*.H0` | Help/instructions text. **Confirmed.** |
| `*.S<n>` | Levels: header + object tables + 3 RLE tile layers + RLE collision grid. **Decoded** (`tools/level.py`). |
| `*.SPR` (F*, BACK*, DROP*, STATIC) | Full 320x200 screens: RLE `(colour,count)` pairs, bottom-up. Sprite sheets, backdrops, HUD. **Decoded.** |
| `*.T<n>`, `*.<n>` (e.g. `PW1.10`) | Tile sets as **compiled x86 code** writing to Mode X VGA planes. Count + offset table, then code. **Decoded** (`tools/tiles2png.py`). `.T*` = 16x16 level tiles; `.10/.11` = character animations; `.12` = animated objects. |
| `*.R<n>` | Unknown, small byte tables. **To decode.** |
| `*.C<n>` | **x86 code overlays** (contain `push bp; mov bp,sp … retf`). Game logic lives partly here; these need disassembling too! **To investigate.** |
| `*.FT0` | Unknown (font?). |

---

## 4. Phases

Each phase lists what has to be true for it to count as done. Tick off in this file; log details in `JOURNAL.md`.

### Phase 0: Setup and reference ✅ partially
- [x] Unpack `PW1/2/3.EXE` (LZEXE 0.91) → `re/unpacked/`
- [x] Archive lister/extractor (`tools/pwarc.py`), full listing in `re/archive_listing.txt`
- [x] Confirm `re/unpacked/PW1_unpacked.exe` runs in DOSBox-X (proves the unpack is correct)
- [ ] Create the Ghidra project; import `PW1_unpacked.exe` as **x86 real mode 16-bit, MZ**
- [x] `.gitignore` written (data and original files excluded); private GitHub repo via GitHub Desktop
- [x] Windows toolchain working: MSYS2 UCRT64 (gcc 16 + SDL2 2.32 + CMake 4.5) + VS Code

**Done when:** the unpacked EXE plays in DOSBox-X and Ghidra shows `main()` with readable strings cross-referenced.

### Phase 1: Data formats (parallel with Phase 2)
- [ ] Palettes → PNG swatches
- [x] `.SPR` decoder → PNG (`tools/spr2png.py`): RLE pairs, 320x200, bottom-up
- [ ] Screen → palette mapping (from code)
- [ ] Sprite frame rectangles inside each sheet (from code / data tables)
- [x] Tiles (`.T*`, `.<n>`): **compiled Mode X sprites**, extracted with `tools/tiles2png.py` (mini interpreter → PNG + JSON)
- [x] Level (`.S*`) decoder (`tools/level.py`, mirrors `load_level()` at image 0x28BD) + full-level renderer (`tools/render_level.py`). All 42 levels parse.
- [ ] Meaning of object record fields, layer 2 attributes, collision grid values (from the code that uses them)
- [x] Gameplay palette confirmed = P5 (DOSBox-X screenshot)
- [x] ~~Editor marker tiles~~: disproved; the game patches tile-page cells instead (see Phase 3)
- [x] Playfield viewport = (12,21) 296x135 inside `STATIC.SPR`
- [x] XMIDI → standard MIDI; PCM SFX → WAV (test exports in extracted/)
- [ ] `.C*` overlay loader understood (header, relocations, how they're called)
- [ ] Save/high-score/config formats (`SAVE10.PW1` is 37 bytes: 20-char name + state)
- [ ] `tools/build_assets.py` → `data/pw.pak` (deduplicated, per-episode resolution)

**Done when:** every entry in every archive has a known type and a converter, and the level 0 render matches the game.

### Phase 2: Engine skeleton (Windows)
- [x] `pw_types.h`, byte readers, `pw_arena` (strict C89, checked with gcc and clang `-std=c89 -pedantic -Werror`)
- [x] `platform.h` + `platform_sdl2.c` (320x200 shown at 4:3, 6-bit palette → RGB, original key layout, fixed tick at placeholder 70 Hz)
- [x] `platform_headless.c`: scripted input, writes frames as PPM (for tests / CI)
- [x] Asset loading from `data/pw.pak` (`tools/build_pak.py`, `src/platform/pak_mem.c`)
- [x] Asset viewer: browse every `.SPR` screen with every palette
- [x] First build on the user's Windows machine confirmed (`build.ps1` / `run.bat`)

**Done when:** `pickle.exe` opens, shows decoded original graphics, reads keys, runs at the original tick rate.

### Phase 3: Static level viewer
- [x] Draw any level (backdrop + BACK tiles + compiled object tiles) inside the HUD frame, camera scrolling, level switching
- [x] ~~Tile-page patching~~ → real cause: per-cell draw modes (layer 2 nibbles) + compiled-tile cells; exact backdrop parallax ported (image 0xB3CE / 0xAE9F)
- [x] Runtime objects: doors/keys/items via replacement tables (Phase 4 step 1); animated cells; breakable spheres still TODO

**Done when:** scrolling through PW1 level 0 looks identical to DOSBox-X.

### Phase 4: Gameplay port (function by function, see `re/functions.md`)
- [x] Main loop located (`f_0AE7C`), keyboard ISR, timing (120.03 Hz timer, speed 8 → ~15 fps)
- [x] Player movement: walk, jump, ladders, ramps, walls, falling, idle animation (`pw_player.c`)
- [x] Camera follow + look offset, animated cells, player sprite, exit detection, death by falling
- [x] SaladShooters (collect) + exit requirement, pickups, carrots, keys + doors, hazards, warps, score + popups (`pw_items.c`)
- [x] Throwing vegetables (`0xC566`, `0xD775`)
- [x] Warp palette flash
- [x] Door opening animation: 5 steps, 20 timer ticks between them (`0xE0AF`), sound 13
- [x] Red-button switches (grid 9) + moving platforms (`pw_platforms.c`)
- [x] Monsters (all 9 types: AI, hits, fainting, spawners, window aliens, touching the player), trucks, drips, breakable spheres (`pw_monsters.c`)
- [x] Speech bubbles (the "digitized voice" calls), mail text for type 2
- [x] HUD numbers (carrots, score, ammo) + level title + message boxes + +5000 text window (font `FT0` decoded)
- [x] Dying restores the level-start score/carrots/ammo and restarts the level (original rule)
- [x] Death animation: none in the original (instant restart; YIKES bubble when falling)
- [x] Sounds, in-game menus (sound menu, quit box), F1 help, speed keys
- [x] Cinematics engine (`f_08C10`), intro + between-level + story cinematics, main menu, options, save/restore, high scores, demos/attract mode
- [x] PW2/PW3 level → cinematic tables
- [x] Page wipe before level-end cinematics, keyboard redefine, joystick, cheats (E+L+M, A-R-C)
Order: game loop and tick → player movement/physics → collision → camera → weapons/projectiles → pickups (SaladShooters, keys, doors) → enemies (one type at a time) → platforms (H/V), trucks, drips, warps, breakables → HUD → level exit / progression → menus, help, high scores, save/load.
- Every ported function gets a comment block: original address (segment:offset), original name if known, notes on quirks preserved.

**Done when:** Episode 1 is playable start to finish.

### Phase 5: Accuracy verification
- [x] Replay the original's own demo recordings (all six run to the end; videos in `extracted/demo_replays/`)
- [ ] Watch the original's demos in DOSBox-X and compare with our videos
- [ ] Compare player position / key state per tick (our side done: `--trace` + `tools/compare_trace.py`; original side: DOSBox-X debugger memory log)

**Done when:** a recorded run of level 0 stays in sync for the full run.

### Phase 6: Sound
- [x] SFX via SDL2 audio (digitized X samples + PC speaker bank, software mixer)
- [x] Music: XMIDI player → Windows GM synth (winmm). Later: OPL emulation with the TIMB/AdLib bank for the authentic sound, and a synth for non-Windows

### Phase 7: Episodes 2 and 3 + continuous play
- [x] Episode table drives level lists and asset sets
- [x] Diff `PW2/PW3_unpacked.exe` against PW1 in Ghidra (Version Tracking) to find episode-specific code, plus their `.C*` overlays
- [x] Finale of E1 → start of E2 → E3, as one game (incl. the PW3 Doomsday Machine endings, see JOURNAL Phase 8)

### Phase 8: N64 port
- [ ] `platform_n64.c` on NuSystem (based on Bow and Arrow 64's `main.c`, `graphic.c`, `spec`, Makefile)
- [ ] Framebuffer: CI8 texture strips + TLUT via RDP (TMEM limit: 2 KB of CI8 per load when the TLUT is resident), centred 320x200 in 320x240
- [ ] Assets as ROM segments via `nuPiReadRom`
- [ ] Music via Mus library (MIDI → `.bin` sequence + `.ptr/.wbk` bank), SFX as Mus effects
- [ ] Saves to EEPROM or Controller Pak
- [ ] Memory budget check against `pw_arena`

---

## 5. Episode-as-data design

```c
typedef struct {
    pw_u8  episode;          /* 1..3 */
    pw_u8  num_levels;
    pw_u16 level_asset[MAX_LEVELS];   /* asset ids into the pack */
    pw_u16 palette_asset, font_asset, ...;
    pw_u16 overlay_set;      /* which .C* behaviour set applies */
} pw_episode_def;
```
The asset builder writes one table per episode. Core code never hard-codes "PW1".

---

## 6. Open questions

| # | Question | How to answer |
|---|----------|---------------|
| Q1 | `.SPR` compression format | Ghidra: find the sprite loader (xref `.spr` string) |
| Q2 | ~~Level file layout~~ | **Solved**: see JOURNAL 2026-12-09 |
| Q3 | ~~Game tick rate~~ | **Solved**: 120.03 Hz timer, frame every 8 ticks (~15 fps) |
| Q4 | How `.C*` overlays are loaded and called | Ghidra: find where `.MIS` `C` entries are read and far-called |
| Q5 | SFX sample rate | DIGPAK call parameters in Ghidra |
| Q6 | What carries over between episodes | Play-test + D2 design decision |
| Q7 | Expansion Pak required on N64? | Measure arena needs after Phase 4 |

---

## 7. Working with agents

Use parallel agents only for work that's independent. Good splits:
- **Formats agent**: Phase 1 decoders (works on `/tools`, needs extracted data + Ghidra notes)
- **Engine agent**: Phase 2 skeleton (works on `/src/platform`, `/src/core` base; needs no RE)
- **RE agent**: Ghidra function mapping; writes `re/functions.md` (address → name → purpose → ported?)

Rules for every agent:
1. Read `PLAN.md`, then the latest `JOURNAL.md` entries.
2. Only touch your area's folders.
3. Append a journal entry when you finish: date, what you did, findings, files touched, open questions.
4. Never commit original game data or binaries to git.

- [x] Christmas version and Romanian translation (our additions, see JOURNAL)
