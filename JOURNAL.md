# OpenPickleWars: Journal

Log of work done and findings. Newest entries at the bottom. Each entry has: what was done, findings, files touched, open questions.

---

## 2026-12-09: Initial survey, EXE unpacking, archive format

### Done
- Reviewed `Prompt.txt` (original plan) and *Bow and Arrow 64* (NuSystem N64 project, to be used as the N64 platform template later).
- Wrote `PLAN.md`.
- Unpacked `PW1.EXE`, `PW2.EXE`, `PW3.EXE` statically (no DOSBox memory dump needed).
- Worked out the archive format; wrote a lister/extractor; listed all 272 entries in the six archives.

### Findings: executables
- `PW1.EXE` header: `e_crlc = 0` (no relocations), entry `CS:IP = 11AF:000E` at the very end of the file, and strings in the body were fragmented → packed.
- Disassembling the entry stub (ndisasm) showed the **LZEXE 0.91** decompressor exactly: a self-relocating copy, a bit-stream LZ77 decoder with short (2–5 byte, 8-bit offset) and long (13-bit offset) matches, then a relocation table decoder at stub+0x158.
  The usual signatures are renamed: header `LZ91` → `CEBE`, stub `*FAB*` → `*CEP*` (likely to stop stock `UNLZEXE` from recognising it).
- `tools/unlzexe91.py` re-implements the decoder. Note: the bit buffer must be refilled *immediately* after the 16th bit is consumed (before reading literal/offset bytes), exactly as the stub does.
- Results:
  | File | Unpacked image | Relocs | Entry | Stack |
  |---|---|---|---|---|
  | PW1 | 167,234 B | 1734 | 0000:0000 | 2B8C:00E6 |
  | PW2 | 164,642 B | 1732 | 0000:0000 | 2AEA:00E6 |
  | PW3 | 164,930 B | 1748 | 0000:0000 | 2AFC:00E6 |
- Entry code is the standard Turbo C `c0` startup (`mov dx,DGROUP; mov cs:[..],dx; int 21h ah=30h …`). The banner `Turbo-C - Copyright (c) 1988 Borland Intl.` is present. Ghidra should recognise the Borland RTL patterns.
- `PWSETUP.EXE` is not packed (has its own relocations), Borland C++ 1991, sound config only. Out of scope.
- Interesting strings in PW1 (good Ghidra anchors):
  - Level loader limits: `Maxx or Maxy too big`, `Nmonst to big`, `Drips to big`, `Hplats to big`, `Vplats to big`, `Ntrucks to big`, `Nwarps to big`, `Bonus too big`, `Breaks to big`
  - Data files: `PW1.MIS`, `PW1.arc`, `PW1.GF`, `static.spr`, `high.pw1`, `.pw1` (saves), `.spr`
  - Sound: `MIDPAK.COM`, `MIDPAK.ADV`, `MIDPAK.AD`, `SOUNDRV.COM`, memory warnings
  - Gameplay text: SaladShooters, colour-coded keys, exits activated with Enter, "all Ancient Weapons"
- **Unverified:** the unpacked EXEs haven't been run yet. Next step is to run `PW1_unpacked.exe` in DOSBox-X from the game folder.

### Findings: archives (`.ARC`, `.GF`, `.MIS`)
- Layout: repeated `[128-byte header][data]` until EOF, no directory.
  - `0x00` name, 13 bytes, NUL-terminated (bytes after the NUL are junk)
  - `0x10` `u32` LE data size
  - Rest of the header looks like uninitialised stack memory (the same junk pattern appears in every file); ignore it.
- All six archives parse to exactly EOF (272 entries). The listing is in `re/archive_listing.txt`.
- `PW1.*` = Episode 1. `PW.*` = shared data + all of Episode 2 and 3 (levels `PW2.S0–S14`, `PW3.S0–S14`, their `C*` overlays, etc.).
  So all three episodes' data is present.
- Duplicates: `BACK2.SPR`, `PW1.10`/`PW.10`, `F5.SPR`, `M1` are byte-identical across sets. But `F0.SPR` and the `P0` palette **differ** between `PW1.*` and `PW.*`, so assets must be resolved per episode.
- Entry types:
  - `P<n>`: 768 bytes, all values < 64 → raw 6-bit VGA palette. Confirms 256-colour VGA (Mode 13h, 320x200).
  - `M<n>`: starts `FORM....XDIR` / `CAT ....XMID` → **XMIDI** (MIDPAK). Music is MIDI, not raw AdLib FM, so it's easy to convert.
  - `X<n>`: bytes centred on 0x80 → unsigned 8-bit PCM sound effects.
  - `H0`: plain text instructions (CRLF).
  - `C<n>`: **x86 code** (`55 8B EC … CB` = `push bp; mov bp,sp; … retf`) after a small header (`01 00 7A 00 …`). Overlays loaded at runtime, maybe per-level behaviour or cutscenes. Must be included in the RE work.
  - `S<n>`: 16-bit LE words; first words of PW1.S0 are `100, 61, 0, 2, 10, 12, 5, 126, …`, maybe width/height in tiles then counts. Looks uncompressed.
  - `.SPR`: lots of `00 FF` pairs, then other data. Some kind of RLE / transparency encoding.
  - `R<n>`, `T<n>`, `<n>` (e.g. `PW1.10`), `FT0`: not yet identified.
- `SAVE10.PW1` (37 bytes): 20 × `_` (empty name field), then `AE 00` and zeros, then `05 00`.
- `CONFIG.PW1` (6 bytes): `02 00 00 00 00 00`.

### Files touched
- `tools/unlzexe91.py`, `tools/pwarc.py` (new)
- `re/unpacked/PW1_unpacked.exe`, `PW2_unpacked.exe`, `PW3_unpacked.exe` (generated, don't put in public git)
- `re/archive_listing.txt` (generated)
- `PLAN.md`, `JOURNAL.md`

### Open questions
- ~~Does `PW1_unpacked.exe` run correctly in DOSBox-X?~~ Yes, see next entry.
- Q1–Q7 in PLAN.md §6.

---

## 2026-12-09: Unpack verified, repo setup

### Done
- User confirmed `PW1_unpacked.exe` runs in DOSBox-X → **LZEXE unpack verified**. Phase 0 item ticked.
- Added `.gitignore` (excludes original data, unpacked EXEs, Ghidra projects, build output) and `README.md`.
- The repo is being published as a **private** GitHub repo via GitHub Desktop (the assistant has no direct GitHub access in this session).

### Environment (user's PC)
- Windows, VS Code, Python, Git, GitHub Desktop, Ghidra, DOSBox-X installed.
- No C compiler yet for the Windows build. Plan: MSYS2 (UCRT64) with gcc, SDL2, CMake.
  (The N64 build uses the separate KMC GCC in `c:\ultra`, as Bow and Arrow 64 does.)
- MSYS2 UCRT64 installed and on PATH: gcc 16, CMake 4.5.1, SDL2 2.32.10. **Windows toolchain complete.**

---

## 2026-12-09: Screen (.SPR) format decoded; tiles are compiled x86 code

### Done
- `tools/spr2png.py`: converts any `.SPR` to PNG with a chosen palette.
- Rendered all 122 `.SPR` files with every palette of their set → `extracted/spr_screens.zip` (git-ignored) and `extracted/palette_test.png`.

### Findings: `.SPR`
- The whole file is `(colour, run_length)` byte pairs. The runs add up to **exactly 64,000 pixels** in 120 of the 122 files → every `.SPR` is one full **320x200 screen**.
  Exceptions: `FT0.SPR` (15,581 px, likely a font) and `F84.SPR` (18,240 px = 320x57 strip).
- Rows are stored **bottom-up** (the "Copyright 1993 Karen Crowther" text and the Redwood logo came out upside down until flipped).
- Colour 0 runs fill empty areas: probably transparent / unused.
- `F*` files are sprite sheets laid out on a 320x200 page (DeluxePaint style). `BACK*` / `DROP*` are backdrops (parallax layers). `STATIC.SPR` is the HUD/status screen.
- No palette in the file. Each screen uses a specific `P<n>` palette chosen by the code. Confirmed: intro screens `F1` and `F3` use **`PW1.P1`** (correct colours: spaceship, planet, town with airship). The screen → palette mapping is **still to find** (Ghidra: where `.P` entries are loaded and the DAC is set).
- The sprite **frame rectangles** inside each sheet aren't in the `.SPR` file. They're probably tables in the EXE or in the level data (still to find).

### Findings: tiles (`PW1.10`, `PW1.11`, `PW1.12`, `PW1.T10`, `PW.T3`…) are compiled sprites
- `PW1.10` starts with a `u16` count (`0x1A` = 26) then a table of offsets; `PW1.T10` starts with `0x71` = 113 then offsets.
- At the offsets is **x86 code** that draws a tile directly into VGA memory:
  ```
  mov cx,di / shr di,2 / and cl,3 / mov ah,11h / rol ah,cl   ; plane mask from x
  mov al,2 / mov dx,3C4h / out dx,ax                          ; VGA Sequencer Map Mask
  mov word [di+1],0DBDFh / add di,bx                          ; write 2 pixels, next row
  ...
  ```
- So the game runs in **Mode X (unchained 256-colour VGA)**, and its tiles are **compiled sprites** (one generated routine per tile, per plane).
  This is a classic early-90s speed trick.
- **Consequence:** to get tile images we need a small interpreter for this restricted instruction set (`mov [di+disp],imm8/imm16`, `add di,bx`, `out`, `rol`, `inc di`, `retf`, …) that writes into a 4-plane buffer. That's a **tile extractor**, not a full emulator. Added to PLAN Phase 1.
- Mode X also means the original probably page-flips in VGA memory and may use hardware scrolling (CRTC start address) for smooth scrolling. Our engine just redraws the 320x200 buffer each frame, but scroll *behaviour* (speeds, granularity) must match.

---

## 2026-12-09: Compiled tile/sprite sets extracted

### Done
- `tools/tiles2png.py`: runs the compiled Mode X drawing code with a tiny interpreter (only the ~20 instruction forms the game uses) into a 4-plane model, then writes PNGs, a contact sheet and a JSON per set.
- Extracted all 13 sets → `extracted/tiles.zip`, preview in `extracted/tiles_preview.png` (both git-ignored).

### Findings
- Tile-set layout: `u16 count`, `u16 code_size[count]`, then the code blocks back to back. Sizes add up exactly to the file length.
  **Size 0 = empty slot** (the `.T` sets have gaps, e.g. `PW1.T10` has 27 empty slots out of 113).
- Each block: prologue (plane mask from `x&3`, `DI/=4`, `BX/=4`), 4 plane passes of `mov byte/word [di+disp],imm` + `add di,bx`,
  "next plane" glue, `retf`, NOP padding, then **`u16 width, u16 height`** of the frame (e.g. `0C 00 29 00` = 12x41).
- Pixels never written are transparent, so the code itself is the transparency mask.
- Tile origin matters: the PNGs keep the origin at (0,0) (not cropped), so draw offsets match the original.
- Contents:
  | Set | Count | Size | Contents |
  |---|---|---|---|
  | `PW1.T10`, `PW.T10` | 113 | 16x16 | Episode 1 level tiles: branches, ramps, platforms, keys, food pickups, score pop-ups (100/200/300/1000) |
  | `PW.T3/T4/T5/T7/T8` | 94 each | 16x16 | Other tile themes (Episodes 2/3) |
  | `PW1.10`, `PW.10` | 26 | up to 39x49 | Character animation (grey shirt / red trousers): run, jump, shoot, throw |
  | `PW1.11`, `PW.11` | 26 | up to 36x48 | Second character, same animation set (green hair / purple) |
  | `PW1.12`, `PW.12` | 67 | up to 16x24 | Animated objects: trucks, green slime, machines, drips(?) |
- Rendered with palette `P0`, which looks right for these.
- `PW.D3` is the same size as `DROP3.SPR` (14,280), so it's probably a screen, not a tile set.

### Next
- Level format (`.S*`) so tiles can be placed. Then the engine skeleton can show a real level.

---

## 2026-12-09: Engine skeleton + asset viewer (Phase 2)

### Done
- `src/core/`: `pw_types.h` (fixed-width types, button bits), `pw_bytes.c` (LE readers), `pw_arena.c` (2 MB static 16-byte-aligned pool),
  `pw_spr.c` (.SPR decoder), `pw_game.h` + `pw_viewer.c` (asset viewer as the current "game").
- `src/platform/`: `platform.h` (timing, video, input, assets, audio/save stubs), `platform_sdl2.c`, `platform_headless.c`, `pak_mem.c`.
- `tools/build_pak.py` → `data/pw.pak` ("PWPK" v1: name[32] + offset + size table). 266 assets (duplicate names inside one archive keep the first copy).
- `CMakeLists.txt`: `pwcore` (C90, warnings on), `pickle_headless`, and `pickle` when SDL2 is found. On Windows the SDL2 DLL is copied next to the exe.
- Tested in the cloud workspace: core passes `gcc` and `clang -std=c89 -pedantic -Wall -Wextra -Wdeclaration-after-statement -Werror`.
  The headless runner browsed screens and palettes correctly. The SDL2 build has **not** been compiled yet (no SDL2 in the workspace): it needs a first build on the Windows machine.
- **Update:** the user built and ran it on Windows. It works. Added `build.ps1` (`-Run`, `-Clean`, `-Pak`, `-GameDir`) and `run.bat` (double-click).

### Findings
- **Original controls** (from the `PW1.H0` help text): Left/Right move, **Ctrl or Up = jump**, **Alt or Space = SaladShooter**, PgUp/PgDn look up/down,
  Enter = doors/switches/warps (hold Enter while walking past a warp), S = sound toggle, Esc = menu. Joystick: button 1 jump, button 2 fire.
  Keys are redefinable in the original's Options menu. Saves happen automatically on quit.
- Gameplay notes from the help: collect SaladShooters (all of them are needed to pass certain doors), carrots = health, pickles steal carrots,
  aliens "faint" when hit by vegetables, shoot spheres to break them, red buttons + Enter start moving platforms, blinking-red switches are on.
- **Palettes give the time of day**: `DROP12.SPR` with `PW1.P10` is the same town at night. So palette choice is a per-level property.

---

## 2026-12-09: Level format (.S*) reverse-engineered from the loader

### How it was found (no Ghidra, just ndisasm + Python)
1. DGROUP (DS) is `0x2239`, from the first instruction of the Turbo C startup (`mov dx,2239h`). Strings in the data segment are at image offset `0x22390 + ds_offset`.
2. `Maxx or Maxy too big` is at DS:`0935`. Searched the code for `mov ax,0935h` → one hit at image `0x2A54`.
   The other limit strings (`Nmonst`, `Drips`, `Hplats`, `Vplats`, `Ntrucks`, `Nwarps`, `Nswitch`, `Bonus`, `Breaks`) each have exactly one reference in the same function.
3. Walked back to the prologue (`push bp; mov bp,sp`): **`load_level()` at image `0x28BD`**. It builds the name `"pw1." + "S" + itoa(level)`, reads it through the archive reader at `0EC6:0009` into a far buffer (DS:`8FB8`), then parses it word by word with `les bx,[bp-6]; mov ax,es:[bx]; add [bp-6],2`.
4. Map layers go through a helper at **image `0x2668` = `rle_read(src, dst, max)`**: u16 byte length, then `(count, value)` byte pairs.
   It returns the advanced source pointer, so blocks are back to back.
5. Wrote `tools/level.py` to mirror the loader exactly, ran it over **all 42 levels** (PW1.S0–S11, PW2.S0–S14, PW3.S0–S14): no limit errors.
   Many levels end exactly at the last byte of the file. The rest have trailing bytes (0–5022), probably editor leftovers (`PW1.S0` and `S2` have identical sizes) or extra data. TBD.
6. Rendered layer 0 with `BACK<n>.SPR` cut into 16x16 cells (20 per row) and layer 1 with the compiled tiles. The result is coherent level architecture → **format confirmed**.

### Format (full detail in `tools/level.py`)
| Part | Content |
|---|---|
| header, 11 words | `maxx, maxy` (tiles; the game uses 2x internally), `?`, **`back_set`** (BACK<n>.SPR), **`tile_set`** (T<n> compiled set), **`backdrop`** (DROP<n>.SPR), `palette?` (always 5), **`start_x, start_y`** (8-px cells), `?`, `?` |
| monsters | n ≤ 60 × (x, y, type). Type < 5 → y += 2, type > 8 → 0 |
| drips | n ≤ 10 × 3 words |
| hplats / vplats | n ≤ 10 × 6 words each (moving platforms) |
| trucks | n ≤ 10 × 3 words (also appended to the monster list as type 4) |
| warps | n ≤ 10 × 4 words |
| switches | n ≤ 160 words |
| bonus | 4 groups, limits 16/16/16/160: count, count bytes, count bytes |
| breaks | n ≤ 50 words (breakable spheres) |
| 3 RLE layers | maxx × maxy bytes each: **0 = background tile** (index into BACK sheet, 255 = empty), **1 = object tile** (index into T set, 255 = empty), **2 = attributes** (1/2/3/32/34/50: solid/air/ladder/door?, TBD) |
| collision grid | 2·maxx RLE columns of 2·maxy bytes (8-px cells, column-major). Mostly 0/1/2, a few larger values (switch/door ids?) |

### Asset mapping per level (from the header)
- `back_set` ∈ {2,3,4,5,7,8,9} ↔ `BACK2…BACK9.SPR` (all exist)
- `tile_set` ∈ {10,3,4,5,7,8} ↔ `PW1.T10`, `PW.T3…T10` (all exist)
- `backdrop` ∈ {12,9,8,20,21,22,23,10,3} ↔ `DROP*.SPR` (all exist)
- Palette: **`P5` is likely** the gameplay palette (header word 6 = 5 everywhere). It renders Episode 2 correctly. `P0` also looks plausible for Episode 1.
  → **Need a DOSBox-X screenshot of PW1 level 1 to confirm.**

### Output
- `tools/level.py` (parser), `tools/render_level.py` (full-level PNG, marks the player start)
- `extracted/levels.zip` (all 42 levels rendered), `extracted/level_PW1.S0.png`

### Still unknown
- Header words 2, 9, 10; meaning of the record fields for each object type; layer 2 / collision grid values; trailing bytes.
  These are best learned from the code that *uses* each table (the DS addresses are listed in `level.py`).

---

## 2026-12-09: Palette confirmed with a DOSBox-X screenshot; HUD viewport; editor marker tiles

### Done
- User provided a DOSBox-X screenshot of PW1 level 1 at the player start. Compared it with `render_level.py` output at the start position
  (`extracted/compare_PW1_L1.png`: original | P5 render | P0 render).

### Findings
- **Gameplay palette is `P5`** (header word 6). Wall colour in the screenshot is RGB (146,130,146); the P5 render gives (145,129,145) (rounding);
  P0 gives (153,153,153). The wood tones match P5 too. → header word 6 renamed `palette`.
- **The playfield is a window inside the HUD**, not the full screen. `STATIC.SPR` is the frame: "Level N" title at the top,
  then the bottom bar with carrot (health) count, score, "Pickle Wars ©1993 Karen Crowther" and the SaladShooter count.
  The viewport is roughly 288x136 px (exact rectangle to measure/find in code). The camera scrolls only inside it.
- **Some layer-0 tiles are editor markers and aren't drawn in-game.** The arches next to the start show purple aliens and "RP" signs in the render,
  but the backdrop (trees) in the real game. Those tiles come from the lower part of `BACK2.SPR` (aliens, "RP"/"WA" signs).
  They probably mark spawn points. Which index range is skipped must come from the tile-drawing code (TODO).
- Player sprite in the screenshot = the `PW1.10` character (grey shirt), confirming that set is the player.

---

## 2026-12-09: Phase 3, level viewer in the engine

### Done
- `src/core/pw_level.c`: C89 port of `load_level()` + `rle_read()` (all tables, 3 layers, collision grid).
- `src/core/pw_gfx.c`: clipped blits: 16x16 cells from a 320x200 page, masked compiled tiles, wrapped backdrop page.
- `src/core/pw_viewer.c`: LEVEL mode (default; PgUp/PgDn level, arrows scroll, Enter screen browser) and SCREEN mode.
  Levels are listed in play order (PW1.S0…S11, PW2.S0…S14, PW3.S0…S14), with per-episode asset lookup (PW1.* first for episode 1, PW.* for 2/3).
- `tools/build_pak.py`: compiled tile sets are now converted at build time to plain bitmaps + mask (`<set>.CT`), so the engine (and later the N64) never runs x86 code.
- `build.ps1` rebuilds the pack automatically when anything in `tools/` is newer than `data/pw.pak`.
- Tested headless: core passes gcc + clang strict C89; the PW1.S0 start view matches the DOSBox-X screenshot layout (HUD, walls, beams, door, arch tops).

### Findings
- **Playfield viewport = x 12..307, y 21..155 (296x135)** inside `STATIC.SPR` (measured: the colour-0 window at columns 250/300 spans rows 21–155).
  The rest of `STATIC.SPR`'s black area holds spare art (speech bubble, icons) used elsewhere.
- **BACK tiles are fully opaque**: colour 0 never appears in BACK2, and 255 only fills unused parts of the sheet. Empty cells (255 in layer 0) show the backdrop.
- **Layer 2 low nibble looks like a draw/collision mode**: 1 where the backdrop shows through (layer 0 = 255), 2 for solid background tiles, 3 at edges/overlays.
  The level post-processing at image `0x2284`–`0x2330` writes platform tiles into layer 0 and keeps layer 2's high nibble (`and al,0F0h; add al,2/3`).
- Comparing with the screenshot **disproved the "marker tile" idea**. The tiles that differ are **92/111/112** (arch side brackets in-game; "RP" signs, purple shapes and a ladder in `BACK2.SPR`).
  So the game must **patch cells of the tile page after loading** (or draw those indices from another source). To find: code that writes into the BACK page buffer.
- **Backdrop parallax rate/offset unknown**: through the arches the game shows the trees part of `DROP12`, the viewer (rate 1/4, provisional) shows houses.

### Next
- Find the tile-page patching and the parallax rate in the code (needed for pixel-exact backgrounds).
- Phase 4 starts with the player: sprite set `PW1.10`, movement, gravity, collisions against the grid.
- **Fix (user report):** `build_pak.py` failed on Windows with `No module named 'PIL'`, because it imports `tiles2png`, which imported Pillow at the top.
  Pillow is now imported only inside `tiles2png.main()` (PNG output). Building the pack needs nothing but Python; checked by blocking Pillow and comparing the pack byte-for-byte.
  The PNG tools (`spr2png`, `tiles2png`, `render_level`) still need `pip install pillow`.

### User check of the level viewer (Windows build)
- Background and front layers look right. Things that look off: **purple enemies garbled**, **doors show only the keyhole and part of the frame**, **no keys visible**.
- None of these are static-layer data; all are runtime objects:
  - Switches and breaks are **cell indices** (`y*maxx + x`): PW1.S0 switches `402, 403, 5579, 5580`; breaks `5489, 5589 … 5025` (vertical/horizontal runs of spheres).
  - The 4 "bonus" groups are **(tile value, attribute) pairs**: PW1.S0 group 0 = 12 × `(255, 1)` (= "becomes empty + see-through", e.g. what a door cell turns into when opened),
    group 3 = 59 pairs like `(120, 2)` (solid floor tile). These are probably the tiles to write when something opens or breaks, so doors and blocks are stamped in and out at runtime.
    Rename `bonus` → `replacements` once confirmed in the code that uses DS:84A2/86E6.
  - Purple window aliens: fragments in the BACK page that the game animates by patching cells (same mechanism as the arch brackets).
  - Keys live in the T10 object set, but they're placed by the game, not in layer 1.
- → All handled in Phase 4 (objects). Not bugs in the format decoding.

---

## 2026-12-09: Phase 4 (part 1), player movement, camera, timing

### How the main loop was found
- Wrote `tools/funcmap.py`: splits the image into 359 functions at `push bp; mov bp,sp`, disassembles each with ndisasm,
  and lists the DS globals each one reads/writes plus its calls → `re/functions.md` documents the important ones.
- Keyboard: the only `in al,60h` is the **INT 9 handler at 0xE216**. It keeps a key table at `DS:92E4[scancode]` and sets action flags
  through a 20-entry scancode table + jump table: **jump `3E46`** (Ctrl, Up), **left `3E48`**, **right `3E4A`**, **down `3E50`**, **fire `3E56`** (Alt, Space),
  Esc `3E4E`, Q `3E4C`, H/F1–F10 `3E54`. Redefined keys are compared first (`92E3`, `93E4..93E7`).
- The only function reading left/right is **`f_0AE7C` = main_loop** (10 KB). Loop head `0xBC65`, back-jump at `0xC55F`.

### Timing (PLAN Q3 solved)
- `f_0198D(divisor)` reprograms PIT channel 0; it's called with **0x26D5 → 1193182/9941 = 120.03 Hz**. The ISR (`0x1A39`) increments `DS:00A8`.
- Each frame, the draw routine waits until `DS:00A8 >= DS:6E0A` (speed, **default 8**, set in `f_04F40`), then resets it → **~15 game frames/s**.
  `+`/`-` (key table) change the speed. Optional vertical-retrace wait when `DS:3D48` is set.

### Player logic (0xBE00..0xC4C3), ported line by line to `src/core/pw_player.c`
- **Movement is cell-based**: every move is ±8 px on screen and ±1 cell (`DS:6DA6` x, `DS:6DA8` y = foot row). No sub-cell physics.
- Collision grid values: **0 empty, 1 ladder, 2 wall, 3/4 ramps**. The player is 3 cells wide (x..x+2) and 5 tall (y−5..y−1).
- Ground probe: grid at (x+1, y), else (x+2, y), value 1..4.
- Jump: while held, up 1 cell/frame for 10 frames (`DS:0428` 0..9), then falls; a wall at y−5 above x..x+2 stops it (sound 15).
  Ladders: climbing uses frame 9 and flips facing every 2nd step. Down on a ladder climbs down.
- Walking: 1 cell/frame, walk frames 2..7 (tables `DS:0438`/`044A`), ramps step up/down, walls (2) in rows y−5..y−1 push back.
- Idle: after 26 idle frames the idle facing toggles; landing frame 10 → stand after 4 frames.
- Exit: within ±2 cells of (header word 9, word 10+5..+7) + Enter → level done, **if SaladShooters collected ≥ needed** (`86DE` ≥ `84CC`), else a message.
  → header words 9/10 renamed exit_x/exit_y in docs (code still calls them unknown_9/10).
- Falling below row 2·maxy−1 = death (sound 18).

### Camera (0xB584..0xB5FC)
- Moves one cell per frame to keep the player's screen x within 140..148, y within 88+look..112+look. Map drawn with origin (12,20).

### Animated cells (0xB690..0xB6E5)
- The level's "switches" table (`DS:8720`, count `849C`) is a list of **animated layer-0 cells**: +1 per frame, −3 every 4th → 4-tile loops.
  This is why the window aliens looked "garbled" in the static viewer. They animate now (game and viewer).

### Player sprite (0xBAA3)
- Index = frame + 13 if facing left (frame 1 uses the idle facing). Drawn at (screen x, screen y − 44). Sprite set = `PW1.10` (26 routines, far pointers at `DS:6D2C`).

### Spawn
- Camera = start − (18,10) clamped; screen = (start − cam)·8 + (12, 28); cell = (start_x − 1, start_y + 1) (`load_level` + `f_03693`).

### Engine changes
- New: `pw_world.c` (shared level/asset loading + drawing), `pw_player.c`, `pw_play.c` (game loop, 120 Hz ticks, speed 8),
  `pw_main.c` (game by default, `--viewer` for the viewer), `pw_viewer.c` rebuilt on pw_world.
- `PW_TICK_HZ` = 1193182/9941. Headless runner: one script character = one game frame (8 ticks).
- Headless test on PW1.S0: the start frame matches the DOSBox-X screenshot (player in front of the door). Walking, camera scrolling,
  jumping up onto the ledge and falling back all behave (`extracted/phase4_player.png`).

### Not yet ported (next)
- Monsters, SaladShooter collection/throwing (`0xC566`), keys/doors, switches, platforms, warps (`f_01E91`), carrots/health, score and HUD numbers,
  sounds, menus, the `+`/`-` speed keys, loop-head extras (E+L+M cheat?), what `0x1B3:0x532` does each frame (called before the player update).

---

## 2026-12-09: Map renderer ported exactly. Fixes the "garbled sprites", arch brackets and parallax

### User report
- Movement "feels pretty close" to the original. Sprites were off: purple shapes looked fine in one image but garbled in-game.

### Findings: the real map renderer (image 0xB3CE, called from the frame routine at 0xB70A)
- Draws a **19 x 9 block of 16x16 cells** from tile (cam_x/2, cam_y/2), screen origin (12 − 8·(cam_x&1), 20 − 8·(cam_y&1)).
- **Draw mode per cell = layer 2 low nibble** (jump table at CS:05D6, CS = 0x0AE7):
  - `0` draw nothing
  - `1` **backdrop**: copy 16x16 from the DROP page at **x = (cam_x·4 + screen_x) mod 304**, **y = cam_y·54 / (2·maxy) + screen_y**
    → horizontal parallax at half the camera speed, and only 54 px of vertical travel over the whole map (PLAN parallax item solved)
  - `2` background tile: copy from the BACK page at (`DS:6DEE`[v], `DS:6DF2`[v]). The tables are built in `f_042A2` as plain (v mod 20)·16, (v/20)·16 for 240 tiles
  - `3` backdrop **plus a compiled tile from the T set** (`DS:8746` far-pointer table), index = layer-0 value, drawn with transparency
- **Layer 1 is a foreground layer**, drawn by a second pass (image 0xAE9F) **after the player** (call at 0xBAE0), so it can hide the player.
  Mode = **layer 2 high nibble**: `0x20` BACK tile, `0x30` compiled T tile, else nothing.
- So **the "patched tile page" theory was wrong**. Cells like 92/111/112 are mode 3, where the value indexes the compiled set, not BACK2.
  The purple "garbled" pieces were BACK2 tiles drawn for cells that should show backdrop + compiled art.
- Loader (image 0x3090): every **type-7 monster** adds its cell `(y/2)·maxx + x/2` to the animated-cell list (window aliens). Added to `pw_level.c`.

### Spawn note
- The player spawns 2 cells above the floor and falls for 2 frames (frame 12 → 10 → 0) before standing. That's what the port does, and it's consistent with the original's spawn maths.

### Result
- Start view of PW1 level 1 after landing now matches the DOSBox-X screenshot (arch brackets, trees through the arches, paint cans, robot, door, player pose and position)
  → `extracted/compare_PW1_L1.png`. Remaining visible difference: HUD numbers and "Level 1" title (not ported yet).

### Code
- `pw_world_draw()` rewritten as the original background pass; new `pw_world_draw_front()` (foreground pass) called after the player in the game and viewer.

---

## 2026-12-09: Phase 4 step 1, SaladShooters, pickups, keys, doors, hazards, warps, score

### User feedback
- Sprites look good now. Can't get past the first door, which is expected: doors weren't ported yet. Enemies aren't ported either.

### touch_cells() (image 0xAFBD), called every frame after the player update
Special collision-grid values (all unique per level; their counts match the level's replacement tables):
| Grid value | Where checked | Meaning | Handler |
|---|---|---|---|
| `0x10..0x1F` | (x, y−2) + **Enter** | warp `value−0x10` | `f_01E91` |
| `0x20..0x2E` | columns x−2..x+4, row y−2 (first match wins) | **key** (odd) / **door** (even), colour = (value−0x20)/2 | `f_0DE34` |
| `6` | rows y−6..y−1, columns x..x+3 | hazard: sound 18, −1 carrot (difficulty 2: dead), 20 frames blink (10 if difficulty ≠ 0) | inline |
| `9` | same area + **Enter** | red button: toggles a moving platform (sound 9) | inline (TODO step 2) |
| `0x2n` | same area | key/door again | `f_0DE34` |
| `0x3n` | same area | **SaladShooter** n | `f_0DBD6` |
| `≥ 0x60` | same area | **pickup** n = value−0x60 | `f_0DD2B` |

- **Replacement tables** (the level's "bonus" groups) = what a map cell becomes when its item is taken: layer0 = tile[n], layer2 = mode[n].
  Group 0 = SaladShooters, group 3 = pickups. Group counts are stored at `DS:84CC+2g`, so **`DS:84CC` (SaladShooters needed for the exit) = group-0 count** (12 in PW1.S0).
- **SaladShooter**: collected++, +3 vegetables (ammo `DS:0416`) if its tile was 0x27/0xEB, +200 points, sound 9. When all are found: message −3.
  (Tile 39 = 0x27, which I once took for an "editor marker", is the SaladShooter graphic.)
- **Pickup**: +100 points, sound 8, and +1 carrot (`DS:048E`, max 999) if the tile was 0x3B/0xEF.
- **Keys**: 4 colours, count per colour at `DS:3D5C`; the HUD icon is drawn at (0xA0+20·colour, 0xA2) with T tile `DS:9298[colour]`
  (`58,60,33,5F` for tile set 10, else `3C..3F`). +200 points, sound 7.
- **Doors**: need a key of the colour (else message −2, once per colour). Opening clears the collision of columns x, x+1, rows y−9..y+1 (sound 13)
  and strips the door's foreground overlay row by row while tile 0x5D slides down (5 steps with 20 ms redraws; we apply the same steps at once).
- **Score popup** `f_0DB46(x, y, kind)`: points `DS:03F0` = 100/200/300/1000, popup tile `DS:03C4` = 47/49/68/73 (alternating with the next tile each frame),
  30 frames rising 1 px per frame, hidden when outside the view. Score is a 32-bit value at `DS:040E`.
- **Warp** `f_01E91(n)`: warp record = (x1, y1, x2, y2). Standing at end 1 → (x2−2, y2), else → (x1+2, y1); camera re-centred (clamped);
  screen y uses +19 (spawn uses +20: a 1-px quirk kept as is). 10-frame palette flash not yet ported.
- New game (`f_05B6A`): 5 carrots, 5 vegetables. `DS:3288` = difficulty (default 0).
- The exit (0xC4A1) needs `shooters >= needed`, else message −1.
- Enter is a key-table flag that warps/switches clear; keyboard auto-repeat sets it again while held (the help says to hold Enter near warps).
  Emulated: set on press, then again every 2nd frame after 4 frames held.

### Engine
- `src/core/pw_items.c/.h`: port of touch_cells + handlers. `pw_level` now keeps the replacement tables.
- `pw_play.c`: frame order player → exit → touch_cells → camera/animation; score popup, key icons in the HUD, hit blink.
  Per-frame state (page flip, popup timer, blink) moved into the game frame, so it runs at 15 Hz like the original, not at the display rate.
- HUD numbers and message boxes need the original font (`FT0`), not decoded yet. **For now the window title shows carrots, score, SaladShooters x/y and messages.**
- Tests: a C harness checked a SaladShooter, a pickup, door-without-key → message, key → door opens, warp 0 → far end (all as the disassembly says).
  A 600-frame random-input run under AddressSanitizer + UBSan was clean.
- **User check (Windows):** keys/doors/pickups all work and look right. Difference noticed: in the original the **door slides down slowly with a sound effect**;
  ours opens instantly (we apply the 5 animation steps at once; the original redraws and pauses 20 ms between steps at 0xE0AF and plays sound 13). Logged in PLAN, fix later.

---

## 2026-12-09: Phase 4 step 2a, red buttons and moving platforms

### Platform mover: `move_platforms()` at image 0x2062
(Earlier I labelled this "level post-processing". It's actually called every frame from the main loop at 0xBE00, before the player update.)
- Does work **every 2nd frame** (counter `DS:6B6C`). Clears `DS:8F52` (squeeze) every frame and `DS:8E84` (frame lock) on move frames.
- Records as loaded (image 0x2DB7 / 0x2E8D):
  - hplat: `min_x(=x) y max_x button_x button_y active` → `6BD0/84DA, 84F2, 6BE4, 8E5A, 8E70, 8E9C`; row base `6DB4 = y·2·maxx/4`
  - vplat: `x min_y(=y) max_y button_x button_y active` → `86CA, 6C0E/86FC, 6CB0, 8E88, 8F28, 8F3E`
- **Riding** = player foot row == platform y+1 and x−2 ≤ player x < x+7. A riding player is carried left/right (hplat) or up (vplat). Riding an hplat sets the squeeze flag; riding a vplat sets the frame lock.
- Each move: clear the collision row (y+1, 7 columns), set the covered map cells back to backdrop, step one cell, write the collision row (value **1**) and stamp the tiles again.
- **Direction state machines**: hplat `dir` −1/0/1/2 (0 left, 1 right, −1/2 = one-step pause after reversing; the pause step moves without carrying the player);
  vplat `dir` −2..3 (0 up, 1 down, two-step pauses at both ends; only moving up carries the player, going down they just fall onto it).
- **Tiles depend on parity** (moves are 8 px, map tiles 16 px): hplat odd `1B,00,00,1D` / even `14,00,01,15` (modes 3,2,2,3);
  vplat odd as hplat odd / even two rows `28,29,29,2A` over `2B,2C,2C,2D` (all mode 3).
  Quirk kept: the hplat stamps tiles at the cell computed **before** the move; the vplat after.

### Red buttons (touch_cells, image 0xB14E)
- Grid value **9** + Enter (Enter is consumed even if nothing matches). Finds the first hplat (then vplat) whose button cell matches (x±1, same row) and toggles `active`, sound 9.
- While active, the button's map cell `(by/2)·maxx + (bx+1)/2` joins the animated-cell list (tiles `0x14..0x17`, in sync with the global counter); deactivating removes it (`f_0E1B8`) and resets the tile to 0x14.
  Original quirk kept: removing an entry renumbers the window aliens' anim indices but not the other platforms'.

### Test
- Harness: PW1.S0 has 1 hplat (x 92..164, row 88) and 2 vplats. Toggling the hplat's button and running the mover shows the plank sliding right with the backdrop restored behind it
  (`extracted/phase4_platform.png`). Strict C89 build clean.

---

## 2026-12-09 (evening, user away): Phase 4 step 2b, throwing, monsters, drips, breakable spheres

### `update_objects()` = image 0xC566..0xD704 (4.5 KB, called every frame after touch_cells)
Read end to end, then ported to `src/core/pw_monsters.c`. Order inside one call:
1. **Fire** (`DS:3E56` flag, cleared when read). Cooldown `DS:3D5A` counts up to 9, a throw needs ≥ 6.
   With ammo (`DS:0416`): frame 8 (throw pose), ammo −1, first free of **10 shot slots** gets x = player x+3 (−2 facing left), y = player y−5, direction = facing+1. Sound 5.
   Without ammo: a one-time voice (0x3DDA).
2. **Drips** (`DS:040C` of them; x / top / bottom): fall 1 cell per frame and loop. They are **never drawn**, and only kill when difficulty ≠ 0.
3. **Every monster** (table `DS:04BC` entries):
   - `move_ctr++`. Type-1 "spawners" may start a drop (rand() % 250 == 0, max 6 per level, only near the view).
   - **Animation timer** (`DS:8394`) 0..23 for all types (types 1/7/8 only while > 0). On wrap: type 1 drops a **type-2 creature**,
     type 7/8 window aliens go back into their window (7 re-joins the animated-cell list with tile 0xD7+counter).
   - **Hit test** against the shots (size tables `DS:0494` width / `DS:04A6` height: `4,4,2,4,8,4,6,6,6` / `2,3,2,4,4,3,2,6,6`).
     Hits (sound 1, state −2): type 0 → **faints** (type 5), type 3 → faints (type 6) for 600/100/50 frames by difficulty,
     window aliens → empty/defeated window tiles, truck → +300 and a burst, type 1 → when the last one is hit +5000 + message, otherwise −200,
     type 2 → −200 (you hit the friendly creature). Popup 300 for the faints/windows/truck.
   - **Movement** (jump table CS:2104), only near the view and every `DS:04BA` frames (8/4/2 by difficulty), or while falling:
     type 0 flies toward the player (flees for 10 frames after hurting them), with a random step when `rand() % (26 − DS:04B8)` hits 0;
     type 1/2 drift randomly; type 3 walks toward the player and falls when there's no ground; types 5/6 drop to the ground;
     type 6 turns back into type 3 when its timer runs out; trucks (type 4) go back and forth between their limits every frame.
     Walls (grid 2) block all of them.
   - **Removed** when below the map, or when hit (except the fainted types).
   - **Touching the player** (per-type reach; window aliens use their phase): costs a carrot (sound 18, one-time voice), 20 frames of blinking,
     and the monster flees for 10 frames. Types 1/5/6 are harmless. A window alien at phase 0 **wakes up** instead (starts its 24-frame pop-out).
     Type 2 opens a **speech bubble** (`0x1B3F` = the message-box routine with a monster index) instead of hurting.
   - Window aliens (types 7/8) are drawn by writing 3x3 tile frames into layer 0 (frame table `DS:060E`, tile tables `DS:06F0..0777` per BACK set).
4. **Shots** (`f_0D775`): break a **sphere** if one is in the shot's tile or the one above/below (breaks table = map cells;
   layer-2 high nibble stripped, 2x2 collision cleared, sound 14, burst). Otherwise leave the view → gone; wall → gone with a burst; move 1 cell.
   Quirk kept: the sphere check uses x/2 *before* the wall test, so a sphere whose wall cell faces you can only be broken from the other side.

### Other findings
- `rand()` is **Turbo C's LCG** (image 0x2156B): `seed = seed·0x015A4E35 + 1`, returns bits 16..30. The game seeds it from the clock at start
  (srand(200) in demo mode), so monster randomness can't be replayed against a real session. We use the same generator, seeded from the tick count.
- Monster sprites for types 0..6 are the **`PW1.12` / `PW.12`** compiled set (67 sprites). Frame table `DS:04BE` (24 frames per type);
  a monster is a grid of 16x16 sprites: 1–4 columns by width, a 2nd row when height > 3.
  Shots use T-set tiles 35/36 (alternating), the burst T tiles 16..19.
- `remove_monster()` (`f_0DAA7`) shifts only 7 of the 10 per-monster arrays (`move_ctr`, `flee`, `falling` stay); kept as is.
- **Level start** (`f_034D1`) stores score/carrots/ammo; **dying restores them and restarts the level** (`f_03693`). Implemented.
  The player also **starts facing left** (`DS:84B2 = 1`). Fixed.
- Difficulty (`f_05B6A`): 0 → monsters every 8th frame, random 1/24; 1 → 4th, 1/16; 2 → 2nd, 1/8. Default difficulty 0 also guarantees ≥ 5 carrots and ≥ 5 ammo.

### Tests
- Harness: level 1 has 31 monsters (12 spawners, 6 aliens, 6 pickles, 2 creatures, 2 trucks, 3 window aliens); each type renders with its sprites
  (`extracted/phase4_monsters.png`). Throwing and pickups in the real loop: `extracted/phase4_throwing.png`.
- Sphere test: from the left the shot stops at the sphere's wall cell (original order); from the right the sphere breaks
  (entry −1, collision cleared, overlay removed, burst).
- **All 42 levels × 400 frames** with random input (throwing, jumping, Enter) at all 3 difficulties under AddressSanitizer + UBSan: clean.
  1500-frame headless run of the real game loop: clean. Strict C89 (gcc + clang, incl. `-Wimplicit-fallthrough`): clean.

### Not done / TODO
- Digitized voices (`0x266:0x2A32` calls), the speech-bubble text for type 2 and the +5000 message text (need the message/font code).
- The type-1 drop: when a spawner's timer wraps it adds a type-2 creature; spawners with `aux` < 3 only. `aux` for spawners is never set by the original
  (whatever was in memory); we use 0.

## 2026-12-09 (evening) — Phase 5: font, HUD, message boxes, mail, speech bubbles

### Font (`PW1.FT0` / `PW.FT0`) — `src/core/pw_font.c`
- Text routine `f_0640E` = moveto(x,y) + draw; glyph routine `f_161AA`. Layout: 2-byte header (`02 08`), widths[96] at +2,
  row counts[96] at +98, 96 × 16-byte bitmaps at +194 (`width/8+1` bytes per row, MSB left). Chars 0x20..0x7F, 0x7F escapes the next byte.
- **Glyphs are drawn upward from the cursor**: the cursor y is the baseline (bottom row). Lowercase glyphs have 6 rows, capitals 8,
  so bottom alignment is what makes "Level 1" line up — confirmed against the user's DOSBox screenshot (HUD digit rows 166..173 for y=173).
- `f_163C0` = text width (sum of widths), `f_1615E` = text height (max row count).
- BGI-like conventions in this EXE: `bar`/`rectangle` take **(x1, x2, y1, y2)**; `putimage` (`f_197A1`) draws upward from the cursor too and
  **skips colour 0** (transparent). `rectangle` (`f_164A5`) uses a pen `[40DA]` rows × `[40DC]` cols set by `f_16534`.

### HUD (`0xD707`, `0xDDEA`, `0xDCDE`, `0xDB46`) and title (`0x3693`)
- Box colour 0x83, text colour 0x88. Carrots: box x 30..62, text (32,173). Ammo: box 270..302, text (272,173). Score: box 76..143, text (78,173).
  Box y 164..177. "Level N" (DS:09F0 + itoa(level+1)) at (130,18) in 0x88.

### Message box `0x1B3F` (messages −1..−3 and the mail machines)
- Grows in 6 steps: size (k+2)·20 × (k+2)·18 (final 140×126), anchor −8/−8 each step, clamped to x ≥ 16, x ≤ 0x134−w−4, y ≥ 24, y ≤ 0x9C−h−4.
  Anchor = player screen pos (DS:6B7C/6BA6) for messages; for a mail machine (type 2) = ((mx−camx)·8+12, (my−camy−3)·8+20).
- Fill 0x10, bands 0x11/0x12/0x13 two rows each at top and bottom (darkest at the edge). Text colour 0, lines at (x+4, y+14+8i).
- Message texts: far-pointer table DS:0322, 12 lines per message (3 messages). Then delay(150) and wait for a key.
- **Mail**: lines come from `PW1.15` (`PW2.15`, `PW3.15` in PW.MIS): 84 lines per level = 6 mails × 14 lines; `f_028BD` copies level n's block
  (or lines 84..167 if the file is too short). DS:02FA picks the next mail (reset per level, stops at the 6th).
  After the box: sound 9, burst at the machine (`DS:0426`), +200 popup at player cell (x+1, y−7), and the machine is removed (`f_0DAA7`).
  The monster loop index steps back afterwards. Implemented.

### Speech bubble `0x5092` (the "digitized voice" calls `0x266:0x2A32`)
- Bubble image and 26 letter images are **captured from STATIC.SPR at load** (`0x419E`): letters 6×6 at (16+6n, 24..29), bubble 92×51 at (16..107, 32..82).
- Position: x = clamp(scr_x−30, 0, 0xD4), bottom = clamp(scr_y−32, 0x46, 0x9C). Lines at (x+16, b−36), (x+2, b−28), (x+16, b−20);
  space advances 4, a letter 6. Waits for **Enter** (key table +1Ch).
- Uses: RATS/NO SALAD (no ammo, once per run DS:03D8), OUCH (first hit, once DS:03D6), OOPS I HIT A MAIL MACHINE, OOPS I DESTROYED MY MAIL,
  YIKES (falling off the map, then the death path, sound 18).

### Text window `0x70C1` + frame `0x64D2` (the +5000 bonus, later the menus)
- Width = widest line + widest average char width; height = min(n,10)·line_h + line_h/2; centred at ((319−15−w)/2, (199−15−h)/2).
- Frame style d=2: fill 0x40, rectangle at 3d with pen 2d in 0xFB, rectangles at 4d and d with pen d in 0xFE, bevel lines in 0xF8.
  Text 0xFE at (x + avg/2 + 2, y + (i+1−top)·line_h). Up/Down/PgUp/PgDn scroll, Enter closes (waits for release).
- Bonus text: DS:3D4A → 4 lines "Aha! That was the last / of those pesky junk mail / machines!  You get a / Bonus of 5,000 points!".

### Engine
- `pw_items` now has a message queue (`pw_items_post`); `pw_play` shows them one at a time as **modals** (no game frames run, like the original).
  Death and falling restart the level once the modals are closed.
- Headless script digits `1`..`7` queue test messages (`pw_play_debug_post`).
- Tests: every modal rendered (`extracted/phase5_modals.png`), ASAN/UBSan run through all modals + 700 frames of play: clean. Strict C89 gcc+clang: clean.

## 2026-12-09 (night) — Phase 5: door slide, warp flash, death

- **`delay(n)` (`0x5EE:0xA2`, image 0x5F82) counts 120 Hz timer ticks** (`DS:00A8`), not milliseconds. So the message box
  holds for 150 ticks (1.25 s) before it takes a key, and the door waits 20 ticks (1/6 s) between steps. Fixed both.
- **Door** (`0xDFEF..0xE0EF`): after the collision is cleared and sound 13 plays, the overlay is stripped in 5 steps
  with `delay(20)` + a full redraw (`0xB57E`) after steps 0..3, then the cell below the last step. Ported as
  `pw_items_door_step()`; the game loop runs no frames while it slides (≈ 0.67 s), like the original.
- **Warp** (`f_01E91`): marks warp n used (`DS:8B06+2n`, not ported, never read), sound 13, then **10 steps of 8 ticks** of palette flashing on
  colours 1..39, then the move. Off-by-one quirks reproduced: the white buffer is filled from its 2nd byte but sent from its 1st,
  so colour 1 is (R of colour 0, 63, 63); odd steps copy the palette one colour too high (colour k shows colour k−1);
  and the final restore only sets colours 0..38, so **colour 39 keeps colour 38's value after a warp** until the palette is reloaded.
- **Death**: there is no death animation. Dying (`DS:06E0`) sets `DS:0418`, and the main loop (`0xBD99`) calls the level restart
  (`f_03693`) at the top of the next iteration, which restores score/carrots/ammo from the level start. Falling off shows "YIKES" first.
- Tests: debug digit `8` starts warp 0 (flash frames: white, shifted, then the new place — checked visually). Stress harness over
  all 42 levels × 400 frames drawing the HUD, mail boxes, bubbles and text windows each time a message is queued: ASAN/UBSan clean.
- Note for PW2/PW3: `PW2.15` has 841 lines (10 levels of mail) for 15 levels; under PW1's rule levels 10..14 would show lines 84..167.
  Check PW2.EXE's loader before trusting that.

## 2026-12-10 — Phase 6: sound effects and music

### Sound effects (`f_0E0F3`, timer ISR `0x1A39`, loaders `f_04623` / `f_06100`)
- Two paths. **Digitized** (DIGPAK present, `DS:009A`): sound id n plays `PW1.Xn` — raw **unsigned 8-bit mono PCM, 8000 Hz**
  (rate 0x1F40 set at load). Files exist for 1,3,4,5,7,9,13,14,18; larger than 0x7D00 bytes would be skipped.
  One voice: a new sound is dropped while a playing one has higher priority (`DS:6B6A`), otherwise it replaces it.
- **PC speaker**: ids without a sample (or no DIGPAK) play entry n−1 of `PW1.8`, an Apogee-style **"SND\0" bank**:
  header (`SND\0`, u16 size, u16 count = 24, ...), 16-byte entries {u16 offset, u8 priority, u8 rate, char name[12]}
  (GRUZZLE, FOOTSTEP, JUMP, NEWLEVEL, SLIME, ENDLEVEL, KEYDONE, ... WARP2, BEGINGAME, BONKHEAD, ...).
  Data: one u16 PIT divisor per **120 Hz** timer tick (0 = silent, 0xFFFE = hold, 0xFFFF = end). Priorities come from the bank; id 1 forced to 5.
- `src/core/pw_audio.c`: software mixer (speaker square wave + resampled PCM) pulled by the platform's audio callback
  (`pw_audio_render`), calls bracketed by `Platform_AudioLock`. SDL2 opens a 44.1 kHz mono device.
  All effects rendered to `extracted/phase5_sfx_all.wav` (episode 1, ids 1..24 back to back; 17, 19, 21–24 are empty in the bank).
- The **S key** opens a 4-item sound menu (`f_05C09`, texts at DS:2302) that sets `DS:009E` (0 off, 1 sound, 2 sound + music) — menus phase.

### Music (MIDPAK + XMIDI)
- `M1`, `M30`..`M33` (PW1.MIS) and `M1, M2, M4..M7, M30..M37` (PW.MIS) are **Miles XMIDI** (FORM XDIR / CAT / FORM XMID / TIMB / EVNT).
  M1 holds 15 sequences (title and jingles).
- At init the game preloads M30..M33 and M1 (`0x3E89..`); at level load (`f_028BD`) it picks **M(30 + level % 4)** and starts sequence 0
  when `DS:009E == 2`.
- `src/core/pw_music.c`: XMIDI player ticking at 120 Hz (XMIDI's native rate = the game timer), note durations scheduled as note-offs,
  FOR/NEXT loops (controllers 116/117), restarts at the end. Output is MIDI short messages through `Platform_MidiOut()`:
  on **Windows the built-in GM synth (winmm `midiOut`)**, silent on other platforms for now.
- Test: every sequence plays 90 s without errors under ASAN/UBSan; the four PW1 level tunes exported as standard MIDI
  (`extracted/music_PW1_M30..33.mid`) for listening.

## 2026-12-10 — Phase 7 (part 1): in-game menus, help, speed keys, level end

- **Main loop keys** (`0xBC65..0xBD29`, key table `DS:92E4 + scancode`): `+`/`=` (keypad +) → `DS:6E0A--` (faster, not below 0),
  `-` → `DS:6E0A++`; F1 (`DS:3E54`) → help; `E`+`L`+`M` held together → `0x266:0x14B3` (cheat, not ported yet);
  `S` → sound menu `f_05C09`; Esc (`DS:3E4C`) → `0x288C` quit box; `A` then `R`/`C` within a tick window → `0x266:0x13C6` (cheat, not ported).
- **Menu** `f_07EF8` (strings: title, blank, items): width = widest + 17 (`DS:3298`), line 15 (`DS:329A`) + gap 6, frame style 2,
  title at (x+4, y+17), item i box top = (i+1)·21 + y + 7 − 3, text at (x+8, top+15), first letter redrawn in 0xFB (hotkey),
  selection = 2-px rectangle in 0xFE (erased with 0x40). Keys: Up/Down, Enter, Esc → −1, hotkey letter. Ported (hotkeys not yet).
- **Sound menu** (DS:2302): "Sound & music on" → `DS:009E`=2, "Music off" → 1, "All sound off" → 0, "Choose new soundcard" → 5-line notice.
- **Yes/No box** `f_07864`: "Are you sure you want to quit?" (DS:090F); `Y` → yes, `N` or Enter → no; frame style 1; Yes/No boxed. Ported.
- **Help** `f_06B85`: loads `PW1.H0` as lines (≤ 301) into the text window at y = 30, centred, scrolling. Ported (F1).
- **Level end** `f_0388B`: redraw, sound 13 (first level) or 6, page wipe (`0x8C1:0x17CC`), `0x5EE:0x2A32`, then a **cinematic per level**
  via `0x8C1:0x0(n)` (`f_08C10`, ~1900 lines: the F*.SPR cutscene engine), level++, best level in `DS:030A`;
  after level 12 the episode ends: high scores (`0x266:0x217A`), "Play new game". Sound ported; wipe + cinematics are next.
- Strings found for what's left: high scores (`high.pw1`, "What is your name?", "High Scores"), saves (`SAVE0..SAVE10.PW1`, "Saved Games",
  "Last game played", "No saved games to restore"), `CONFIG.PW1`, the episode-1 ordering screens (DS:232F..2EB5).

## 2026-12-10 — Phase 7 (part 2): the cinematic engine (f_08C10) decoded

- Scripts are **`PW1.C0..C8`** (PW1.MIS), **`PW2.C0..C7`**, **`PW3.C0..C9`** (PW.MIS). Header: u16 ?, u16 start offset (0x7A), u16 size;
  bytes 6..0x79 are junk. Then a byte-coded script; `tools/cinematic.py` disassembles all 27 scripts cleanly.
- Interpreter: opcode byte, jump table at CS:01F8 of segment 0x8C1 (56 entries, unknown → "mistake in action").
  Before each opcode Esc (`DS:3E4E`) or Q (`DS:3E4C`) aborts the cinematic (palette restored, cycling stopped).
- Opcodes used by the shipped scripts (operands: b = signed byte, w = s16):

  | op | operands | meaning |
  |---|---|---|
  | 1 | b n, b page, w x, w y | setactivepage(page); decode `F<n>.SPR` (GF archive) with its bottom-left at (x, y) |
  | 2 | w page | setvisualpage |
  | 3 | w page | setactivepage + clear page to 0 |
  | 4 | — | wait for any key (palette cycling continues) |
  | 5 | w ticks | wait (Esc breaks) |
  | 6 | w page, w colour, 3 × (b len, chars, NUL) | caption: bar rows 156..199 in colour 0, lines at (0, 164 + 10i) in the game font |
  | 7 | b mode, b frames, w delay, w repeat, w items, [mode ≥ 3: 8 w background rect], frames × items × 8 w | sprite animation; item = x1,x2,y1,y2,dx,dy,srcpage,dstpage: x2 = 0 → putimage slot x1 at (dx,dy), else copy rect (opaque in modes 0/4, transparent otherwise). Mode ≥ 3 double-buffers pages 0/1 and restores the background rect every frame. repeat 0x9B = until Esc |
  | 11 | w cmd, b a, b b | music: 0x704 = load M\<a\>, 0x702 = play sequence a |
  | 13 | — | end |
  | 16 | 8 w | "rain" wipe `f_0A3DC`: copy rect x1..x2,y1..y2 from srcpage to dstpage (dest bottom = dy) via 80 passes of random 1..8-pixel growth (Turbo C `rand()`), even rows/columns from left/top, odd from right/bottom |
  | 17 | b src, b dst | copy whole page |
  | 18 | b slot, w x1, w x2, w y1, w y2, w page | getimage from page into slot |
  | 19 | 4 w | clip rect x1, x2, y1, y2 (for putimage) |
  | 20 | b n, b delay, b once, 7 w bg, n × 7 w (slot, x, y, x_end, y_end, dx, dy) | move sprites until they reach the end (then stop if `once`, else restart) |
  | 21 | b | no-op |
  | 22 | b sub, ... | palette: 0x17 a b = start cycling colours a..a+b−1 (b < 0 reverses); 0x18 w = stop the cycle starting at w (none → restore all); 0x20 w = cycle speed |
  | 25 | b seq | music: loop sequence |
  | 30 | b slot, w x, w y, w page | putimage |
  | 31 | b count, b delay, b flag, b n, 7 w bg, count × n × 3 w (slot, x, y) | frame list, double-buffered |
  | 33 | b id | sound effect (digitized only) |
  | 43 | w page, w colour, w x, w y, w n, n × (b len, chars, NUL) | text lines at (x, y + 10i) |
  | 56 | w n | load palette `PW1.P<n>` (colour 0 forced black) |
- Palette cycling (`f_06BE1`): three slots; every `speed` ticks (DS:8F70) the colours rotate by one inside the range; the stored palette
  (DS:8FB0) is never changed, only the DAC.
- Graphics primitives of the library (segments 0x16xx..0x1Exx): `0x1E2B:8` copy rect between pages (dest bottom-left, opaque),
  `0x1D50:E` same, transparent, `0x1654:7` putimage at the cursor (bottom-left), `0x1A0C:7` getimage, `0x172A:6` copy page,
  `0x1C2D:7` clip rect, `0x19F6:D` clear page.
- **Where they play**: startup = C0 (title) then C1 (story intro). After level L (0-based) the table at CS:12B1 (seg 0x266) picks:
  L1 → C2, L3 → C3, L5 → C4, L6 → C5, L8 → C6, L10 → C7, L11 → C8 (episode end). Attract mode (`f_04E03`): demo R0, C0, demo R10, C1, repeat.
  "Story" in the main menu (`f_04E6F`) replays C1 up to the cinematic of the best level reached.
- **Keyboard ISR** (`f_0E1B8`, table at CS:00D5 of seg 0xE21): **Esc → DS:3E4E = main menu** (in game) / skip (cinematics),
  **Q → DS:3E4C = quit box**, H or F1..F10 → help, Ctrl/Up jump, Alt/Space fire, arrows. Any key → DS:3E5C.
  So my earlier Esc = quit box was wrong; fixed with the main menu below.
- **Main menu** (`f_0A783`, strings DS:356C): MAIN MENU — Play game (becomes "Back to game"), Instructions, Ordering, Game options,
  Demo, Story, High scores, About, Read mail, Quit.

## 2026-12-10 — Phase 7 (part 3): cinematics, main menu, options, saves, high scores

- **`src/core/pw_cine.c`**: port of the interpreter (all opcodes the 27 scripts use), four 320×200 pages, 31 image slots,
  clip rect, palette cycling, the rain wipe, captions in the game font, music and sound commands. Runs as a state machine,
  one step per 120 Hz tick. All 27 scripts play to the end under ASAN/UBSan (20 s .. 165 s each).
  **putimage is transparent** (colour 0) — the title sprites only look right that way.
- **Video mode DS:8FB4 = 0x14** is set by the first cinematic and never changes after, so every window frame uses
  style d = 1 and menus use the mode-0x14 metrics: line height = tallest glyph (8), gap 2, frame centred then moved 10 up.
  Fixed `pw_ui` (style was 2 and line height 15, which made the 10-item main menu taller than the screen).
- **Flow** now matches `f_03B9B` / `f_0388B`: start → C0 (title) → C1 (story) → main menu → level 1; level end → sound →
  cinematic of that level (table above) → next level; Esc skips a cinematic, Q asks to quit.
- **Main menu** (Esc in game): Play/Back to game, Instructions (H0), Ordering (`EXE/PW1.ORDER`, 173 lines read out of PW1.EXE
  by `build_pak.py`), Game options, Demo (not yet), Story (replays C1.. by best level, table DS:0792), High scores, About
  (`EXE/PW1.ABOUT`), Read mail (all mail so far, `PW1.15` lines 0 .. level·84 + mail·14), Quit. Sub-screens return to the
  menu they came from, like the original's loops.
- **Options** (`f_0A97E`, DS:359C): Back, Save game, Restore game, Difficulty (Easy/Medium/Hard → DS:3288),
  Keyboard redefine / Joystick (not ported), Music & sound.
- **Saves** (`f_0568D` / `f_05D46` / `f_05560`): `SAVEn.PW1`, 37 bytes = name[21], u16 level, u16 best level, u16 mail index,
  u32 score, u16 difficulty, u16 ammo, u16 carrots (checked against the user's SAVE10.PW1). Save lists slots 1..9 ("Unused"),
  the name is edited in place; Restore lists the existing SAVE0..9 (SAVE0 = "Last game played", written on quit), reloads the
  level, then writes SAVE10 (also written at every level start). Files go to SDL's per-user folder (`%APPDATA%\Redwood\PickleWars`).
- **High scores** (`f_047DA`): `HIGH.PW1` = 10 × {u32 score, char name[10]}; a score above the 10th asks
  "What is your name?" (9 chars); the table is a style-1 frame at (0x34, 0x18, 0xD8, 0x80), "High Scores" at (0x78, 0x24),
  names at (0x3C, 0x2C + 8i), scores right-aligned to x = 0x104. Quitting checks the score first (`f_05A36`).
- Platform API: `Platform_FileRead/Write(name)` (replaces the slot stubs) and `Platform_GetChar()` (SDL text input) for name entry.
- Headless: `--intro` plays the intro (off by default so old scripts still work), `"text"` types text + Enter,
  `Q` = quit key, digit `9` = finish the level.
- Not yet: the attract-mode demos (`R0`/`R10` are input recordings for `f_04CE4`), the page wipe before a level-end
  cinematic, the PW2/PW3 level → cinematic tables (their EXEs are built differently; for now PW1's table is used), keyboard redefine.

## 2026-12-10 — Phase 7 (part 4): demos, attract mode, continuous episodes, game end

- **Demos** (`f_04CE4`, input decoder `f_037FA`): `PW1.R0` / `PW1.R10` hold one byte per game frame
  (1 jump, 2 down, 4 right, 8 left, 0x10 fire, 0x40 Enter, 0x20 end). The demo plays level n with 20 carrots, 10 vegetables,
  difficulty hard and **`srand(200)` before every (re)start** of the level (0xBC4E, 0xBDA7); any key ends it and the saved
  game state comes back. Message boxes wait `delay(200)` and bubbles `delay(100)` instead of a key in demo mode.
  **Our port replays R0 through the whole level** (score 10 700 after ~3 600 frames, doors, keys, ladders, the shooter
  message all where the recording expects them) — the strongest check so far that movement, monsters and items match the original.
- **Attract mode** (`f_04E03`, the "Demo" menu item): R0, C0, R10, C1, repeat until a key.
- **Continuous game**: when the next level is in another episode, that episode's story intro (`PW2.C1`, `PW3.C1`) plays after
  the level-end cinematic. After the last level of episode 3: high score entry/table, then the main menu with a new game.
- Fix: `pw_items_new_game()` zeroes the door/warp state, so it must run before `start_level()` (a game restart showed the warp-flash palette).
- Headless test aids: `@NN` jumps to level NN, `9` finishes the level.
- Still open: the PW2/PW3 level → cinematic tables (their EXEs compile the jump differently; the PW1 table is used for now),
  the page wipe before a level-end cinematic (`0x3640` → `0x8C1:0x17CC`), keyboard redefine/joystick, demo-mode "OUCH" every time.

## 2026-12-10 — Phase 8: Episodes 2 and 3

Compared the unpacked `PW2.EXE` and `PW3.EXE` with `PW1.EXE`, function by function and as raw regions with addresses
normalised (data segment PW1 0x2239, PW2 0x21A7, PW3 0x21B8; PW2/PW3 variables sit 8 bytes below PW1's).
**The gameplay code and its data tables (points, monsters, walk tables, bubbles, story table) are the same in all three.**
The only episode differences are:

| What | PW1 | PW2 | PW3 |
|---|---|---|---|
| Levels | 12 | 15 | 15 |
| Player sprites (`.10`/`.11`, `f_027F4`, DS:0414 / 040C) | levels 0–6 `.10`, 7+ `.11` | 0–7 `.11`, 8+ `.10` | per level: 1 0 1 0 0 0 1 1 0 1 0 1 0 1, then `.10` |
| Mail per level (`.15` file) | 6 × 14 lines | 4 × 14 lines | 4 × 14 lines |
| Level music | M30 + level % 4 | M30 + level % 8 | M30 + level % 8 |
| "You must collect…" line 4 | `all the` (L0–3) / `all Ancient Weapons` + `and SaladShooters` | `all credits and` on levels 5–6 | `all fuel and` on levels 0–2 |
| Cinematic after level (index level + 1) | 2→C2 4→C3 6→C4 7→C5 9→C6 11→C7 12→C8 | 3→C2 5→C3 8→C4 11→C5 13→C6 15→C7 | 3→C2 6→C3 8→C4 15→C9 |

**PW3 level 13 (number 12), the Doomsday Machine** has three hooks that only PW3.EXE has:
- `0xB2B9` (red-button loop of the vertical platforms): the buttons of platforms 0 and 1 don't move a platform; they play
  **C6** or **C5** (the two endings), reset the palette and quit through the high-score check.
- `0xC5B6` (death): **C7**, then a yes/no box *"Want to try again?"*; Yes restarts the level, No quits.
- `0xD9C8` (a sphere breaks): no burst; the player jumps straight to row 28 (frame 12), one frame is drawn with frame 10 and
  three with frame 1, then **C8** ("We destroyed the Doomsday Machine!") plays **over the game screen with the game palette**
  (C8 loads no palette) and the game goes to level 14 without the usual level end.

Port:
- `pw_world_player_set()` / `pw_world_mails_per_level()`. **This also fixes PW1 levels 8–12**, which used `PW1.10` (Dave)
  instead of `PW1.11` (Linda).
- Per-episode music, mail cap, message −1 text, the three level → cinematic tables and the story index (best level in the current episode).
- PW3 finale: `pw_platforms.final_buttons/ending`, `pw_monsters.broke_sphere`, and `play_ending` / `play_try_again` /
  `boss_fall_step` in `pw_play.c`. In the continuous game both endings go to the normal game end (high scores, then the menu).
- `pw_cine_seed()`: cinematics started from gameplay begin with the game screen on page 0 and the game palette, as in the
  original (needed by PW3.C8; it was black before).
- Headless keys for tests: `a`/`b` = final red button 0/1, `c` = break the machine, `k` = die, `y` = Yes.

Checked headless: every PW2/PW3 level loads with the right player and message text; PW2 → PW3 plays PW2.C7 then PW3.C1;
the last PW3 level ends the game; C5/C6 endings; death → C7 → "Want to try again?" (Yes restarts, No ends the game);
the machine breaking → C8 → level 14. The stress harness (42 levels, ASAN/UBSan) is clean. Mail blocks verified against `PW2.15`
(block 14 starts with "Kids! Get your Secret Decoder Ring").
Not ported: the PW2/PW3 fallback when a `.15` file is short (their files are long enough), and the start/exit screens of
the separate EXEs (not used in the continuous game).

## 2026-12-10 — Phase 9: wipe, cheats, keyboard redefine, joystick, demo checks

- **Level-end wipe** (`f_03640`, called from `f_0388B` at every level end): the hidden page is cleared and the rain wipe
  `f_0A3DC` (`0x8C1:0x17CC`) copies it over the visible page, `[0,319,0,199]`. Ported as `pw_cine_start_wipe()`, queued
  before the level-end cinematic. The screen rains away to colour 0 of the game palette.
- **Cheats** (main loop `0xBCED..0xBD99`; key table `DS:92E4 + scan code`):
  - **E + L + M** held (`0x266:0x14B3`): score = 0 (the cost of cheating), carrots = 20, vegetables += 20; waits for the keys to be let go.
  - **A**, then **R** within one timer tick, then **C** within the next (`0x266:0x13C6`): reads typed keys with no
    prompt. `F` finishes the level (`f_0388B`). `L` shows "Level n" (DS:0A05). Digits then Enter (or 8 digits): go to that level (1..12);
    it raises the best level (DS:030A) and plays sound 10. The original only takes upper-case F/L; we take both.
- **Keyboard redefine** (`f_0ABFE`, options item 4): a style-1 window at y = 0x1C, 0x78 high; "Keyboard Redefine", then
  "Press Right/Left/Up/Down/Zap key" 10 px apart, each answered by a scan code (`f_0AB9F`: not Left Shift, below 0x59) whose
  name (table DS:35D6) is shown, then "Save this? (Y/N)". `Y` sets DS:92E1 = 1. The custom keys are checked before the fixed ones
  in the keyboard ISR (`0xE25E`), so the fixed keys keep working. Up = jump, Zap = throw.
- **Joystick** (`f_0A924`, options item 5): "Use a Joystick? (Y/N)", then "Center Joystick and press 'J'" (reads the centre).
  In play (`f_07598`), port 0x201: button 1 = jump, button 2 = throw, X/Y beyond ±50 % of the centre = left/right/down/up.
  Ours: `Platform_Joystick()` (SDL game controller or plain joystick, 50 % dead zone), used only when it is turned on.
- **CONFIG.PW1** (`f_05329` write / `f_053FC` read): u16 sound card, u16 custom-keys flag, [5 scan codes], u16 joystick flag.
  Ours keeps the same layout with our sound mode in the first word.
- Platform API: `Platform_KeyHeld(scan)`, `Platform_GetScan()` (PC set-1 scan codes; SDL maps its scancodes to them) and
  `Platform_Joystick()`. Headless: `{ABC}` holds keys for one frame, `%ENN` plays demo `PWe.RNN`, `--trace` prints the state.
- **Door slide**: already timed like the original since Phase 5 (`delay(20)` = 20 ticks of the 120 Hz timer, 4 waits, sound 5).
- **Demo replays** (all six recordings, `PW1/PW2/PW3 .R0/.R10`, now per episode, also in the attract loop): every one runs to its
  end marker with nothing stuck. Results:
  PW1.R0 finishes level 1 (11 100 points), PW1.R10 dies at frame 3 523 with 0 carrots after 12 500 points,
  PW2.R0 dies at frame 3 694 of 3 695 with 15 carrots left (the recording ends right there, which suggests we follow it exactly),
  PW2.R10 17 800 points / 11 shooters, PW3.R0 18 100 / 13, PW3.R10 11 000 / 7.
  Videos of our replays are in `extracted/demo_replays/` to compare with the original's "Demo" in DOSBox-X.
  `tools/compare_trace.py` compares traces frame by frame, for when we have a memory trace of the original.
- **Windows check (by Claude, through computer use):** `run.bat` built the new code with no errors and `pickle.exe` ran: intro,
  main menu, Game options, Keyboard redefine (D/A/W/S/K shown with their names, "Save this?" answered No so your keys are unchanged),
  then the game. The cheats need several keys held at once, which the remote control can't do; they were tested headless.
  Note: very short synthetic key taps (under one 8 ms tick) can be missed because input is read as held keys, like the original's key table.

## 2026-12-10 — Hold Enter to skip cinematics (our addition)

- Not in the original: holding **Enter** for half a second (60 ticks) skips the cinematic, and while it stays held every following
  cinematic in the queue is skipped too, so holding Enter at start-up goes straight to the main menu (also between levels).
  A short press still does what it did (answers the script's "wait for a key"). Esc still skips one cinematic, as in the original.

## 2026-12-10 — Fix: HUD key box

Keys were drawn straight over the "Pickle Wars ©1993 Karen Crowther" title. The original (0xDE89..0xDEB3) pastes a box first:
with the first key of a level it puts an 88 × 24 block over the title at x 156, rows 158..181. The block is captured at start-up
(0x4133) from `STATIC.SPR` at x 40, rows 96..119, the dark framed box under the speech bubble. Then the icons go on top at
x = 0xA0 + 20·colour, y = 0xA2. When a colour is used up, its icon is cleared to colour 0 (0xDF83). The box stays until the
level starts again. (Note: the graphics library counts rows from the bottom, like the `.SPR` files.)
Ported as `pw_items.key_panel` + `draw_hud`. Headless test key `g` gives one key of each colour.

## 2026-12-10 — Christmas version (our addition, `pw_festive.c`)

- **When:** `Platform_GetMonth()` is 12 or 1. SDL (Windows/Mac) reads the local date; `--festive` / `--no-festive` override it.
  Platforms with no clock (headless, later the N64) return 0, so it is off there. Headless: `--festive 0|1` (0 = hat, 1 = Santa).
- **Who:** each new game picks the Santa hat or the Santa suit at random (`Platform_Seed()`). The hat is drawn over the player.
  It sits on the top hair row of each frame, with the bobble at the back: frames 0..12 face right, 13..25 face left (mirrored),
  and 9/22 are seen from behind. The suit recolours the player frames: clothes red (white shirt and blue/purple clothes by
  hue), boots black, hair white, and a white beard for Dave. Linda is Mrs. Claus, with no beard. In frames 8/21 the shooter
  in the hand turns orange.
- **What:** object tiles (the same numbers in every T set): 35/36 thrown salad → a clementine (two spins), 39 SaladShooter →
  orange Fruit Shooter, 57 pop can → an original holiday soda can (no real brand), 59 carrot → a slice of cozonac.
  By tile set: 56 burger (sets 3, 4, 10) → sarmale, 58 pickle (set 10) → cornulete, 58 ice cream (sets 3, 4) → mici,
  56 purple gem (sets 5, 7, 8) → a bag of seminte. The orb (58 in sets 5/7/8) is not food and stays.
  HUD (`STATIC.SPR` in memory): the carrot icon becomes cozonac and the shooter icons turn orange.
- All the art is small text templates of named colours, matched to each level's palette (`nearest`), so no new data files.
- **Words:** `pw_festive_text()` is applied in `pw_font_draw` / `pw_font_width` and in the bubble letters. That covers message
  boxes, mail, help, menus, cinematic captions and the window title.
  It swaps SaladShooter → FruitShooter, salad → fruit, vegetable(s) → clementine(s), carrot(s) → cozonac, burger → sarmale,
  ice cream → mici. A longer word eats one of two following spaces, so fixed-width mail lines keep their length.
- Test helper: headless `z` shows every object tile and player frame (with hats) over the screen in the level's palette.
- **Fixes after the first try:**
  - The food also lives in the `BACK*.SPR` sheets: cells 235..239 hold the shooter and the four foods over a background,
    for maps that place pickups as background cells. `back_patch` finds the item where the original object tile matches the
    cell, fills its pixels from the nearest background pixel of the row, then draws the new food. The PW1 pickle is drawn
    differently there, so for it the green pixels are taken instead.
  - The soda can is now blue with a red and a white band (no logo, no name).
  - Hat on the ladder (back-view frames 9/22): the raised hands share the hair colours. The head is now the first row with
    4+ hair-coloured pixels in a row.
  - Mrs. Claus keeps her own hair, because her long hair turned white looked like a beard.
- The N64 does have a clock if an EverDrive 64 with RTC is present; the N64 platform layer should read it.

## 2026-12-10 — Romanian translation and fixes (our additions)

- **Palette:** colour 0 is black in the original (your DOSBox screenshot: the strip under the HUD is black). The `P5` file holds
  dark teal there, so `pw_world_load` now sets colour 0 to black. That also fixes the inside of the key box.
- **Fat Santa:** the Santa frames get 4 extra columns each side; a belly bulges from the widest red run of rows hy+13..hy+22
  (bigger in front), with a black belt and gold buckle at hy+20. `pw_festive_frame_dx()` shifts the draw by the padding.
- **Languages (`pw_lang.c`):** setting Automatic / English / Romanian (Game options → Language, saved as an extra word at the
  end of `CONFIG.PW1`). Automatic means Romanian in the festive season and English otherwise.
  - Short texts: `pw_tr()` hashes the English string (FNV-1a 32) and looks it up in `LANG/RO/STRINGS`. That table is
    `lang/ro/strings.txt`, "hash<TAB>Romanian", so the repo holds no English game text. `pw_font_draw/width/height` and the
    bubble letters call it, so menus, message boxes, prompts, the level title and every cinematic caption are covered.
    Caption lines keep their leading spaces (they place the speaker) when the Romanian fits in 320 px.
  - Long texts are whole files with the same layout: `lang/ro/PW1.15/PW2.15/PW3.15.txt` (mail, same 14-line blocks, wrapped
    to the English pixel width minus 8), `PW1.H0` and `PW.H0` (help), `PW1.ABOUT` and `PW1.ORDER`. `pw_lang_asset()` finds
    them for `load_lines` and the mail.
  - **Letters:** bytes 0x80..0x89 = ă â î ș ț Ă Â Î Ș Ț, made at font load from a/i/s/t/A/I/S/T. A breve or circumflex goes
    two rows above with a gap row; î loses its dot; ș/ț get a comma 2 rows below the baseline (`xdrop`). Line heights use the
    base letter, so layouts don't move. `build_pak.py` converts the UTF-8 files (`lang_encode`).
  - Speech bubbles only have A..Z, so their Romanian has no diacritics and is re-centred.
  - The festive word swap has a Romanian list (legume → clementine, salată → fructe, morcovi → cozonaci) used before the
    English one.
  - Authoring: the English → Romanian dictionaries are in `extracted/ro_src/` (kept out of git: they contain the English).
    `python tools/lang_ro_build.py <game dir>` writes `lang/ro/strings.txt` and the mail files and reports untranslated or
    too-wide lines; `--dump` lists hash, English and Romanian side by side.
- Headless: `#ENN` plays cinematic `PWe.CNN`.

## 2026-12-10 — Assets folder

- Our own data now lives in `assets/`: `assets/lang/ro` (moved from `lang/ro`) and `assets/festive/*.png`. Those are the
  Christmas sprites, exported once from the old C templates, so they look the same.
- `build_pak.py` packs `assets/<set>/*.png` as `ART/<SET>/<NAME>` (u16 width, u16 height, RGBA). It uses `tools/png.py`, a
  small PNG reader, so the build still needs only Python. `pw_festive.c` loads the sprites with `load_art()` and matches
  their colours to the level palette (alpha < 128 = transparent). The C templates are gone; only the recolour colours stay
  in code. If a sprite is missing, the original one stays.
- `build.ps1` rebuilds the pak when anything in `tools\`, `assets\lang` or `assets\*\*.png` is newer than it.
- **Text that ran off screen (Romanian):**
  - Text windows (help, Ordering, About, notes) now move left when a translation makes them wider (`pw_ui_textwin_layout`).
  - The keyboard-redefine window is as wide as its widest prompt.
  - Message-box lines were shortened to fit the 140 px box.
  - Mail is wrapped at 126 px, the text width of the mail box; three PW2 mails were shortened to fit 14 lines.
- **Oversized sprites:** `build_pak.py` now shrinks any PNG in `assets/` bigger than 16x16 to fit one map cell, keeping its shape (it averages the pixels). Before, a big picture showed only its top-left 16x16 corner.
- **English by default:** the language no longer follows the date. English is the default and Romanian is chosen in Game options → Language (two choices now). An old "Automatic" setting in CONFIG.PW1 reads as English.
- **Taller festive sprites:** `build_pak.py` now fits art into 16 wide by 24 tall (it was 16 by 16), so a tall picture keeps its shape without going slim; the 19x43 can becomes 11x24.
  - `pw_festive_rise(tile)` gives how far an object tile reaches above its cell. The map draws such a tile standing on its cell's bottom, centred, reaching into the cell above (`draw_object` in pw_world.c).
  - Hitbox: `pw_items_touch` also takes a pickup below the player's feet when its picture reaches up into the player (only for map-drawn tiles).
  - Where the item is part of the BACK*.SPR sheet (a 16x16 cell), the tall art is shrunk to fit the cell.
- **Santa suit off:** every game now uses the Santa hat over the original clothes. The suit code (`PW_FESTIVE_SANTA`, `make_fat`) is still there but never chosen.
- **App icon:** `build_pak.py` makes the icon from the game: sprites 8-11 of PW1.12 (the walking pickle, a 2x2 block of 16x16 tiles) in palette PW1.P0. It writes `data/pickle.ico` (PNG sizes 16-256, for the .exe through a generated `pickle.rc` in CMakeLists.txt) and the pak asset `ICON` (32x32 RGBA, `SDL_SetWindowIcon` in platform_sdl2.c).
- **Packaging:** `build.ps1 -Package` / `package.bat` make `dist\PickleWars.zip` (exe renamed "Pickle Wars.exe", SDL2.dll plus any MSYS2 DLL found with objdump, data\pw.pak). `dist/` is gitignored.

## Modernization, phase 0: the safety net (MODERNIZATION.md)

- `pickle_headless --hash` prints, per frame, an FNV-1a checksum of the screen and palette ("H frame checksum"), and a checksum of each window caption ("C ..."), instead of writing images. With `--trace` it also prints the game state.
- `tools/check.py` plays 99 tests (6 demos, all 42 levels, all 27 cinematics, every main-menu and Game-options item, Romanian, both cheats, dying, keys and doors, the festive version, the PW3 finale), about 60,000 frames in under 10 seconds, and compares them with `tests/baseline/`. The first run records the baseline. `check.bat` builds first, then checks.
- The baseline holds only checksums and numbers, but depends on the local `data/pw.pak`, so it is gitignored and each computer records its own.
- Tried on purpose: changing the 100-point pickup to 99 fails 31 tests; 300 to 301 fails 14. Known gap: no test collects a 1000-point pickup.

## Modernization, phase 1: C11

- The core is built as C11 (`C_STANDARD 11` in CMakeLists.txt) with `-Wall -Wextra -pedantic -Wshadow -Wstrict-prototypes`.
- `pw_types.h` now gives `u8 s8 u16 s16 u32 s32` (from `<stdint.h>`, or `<ultra64.h>` on the N64) and uses `<stdbool.h>`. Every `pw_u8`... `pw_bool`, `PW_TRUE`, `PW_FALSE` in src/ was renamed (1,244 places); nothing else changed. Before renaming, checked that no code compared a bool with `== PW_TRUE` or stored a non-0/1 value in one, since `bool` turns any non-zero value into 1.
- `tools/check.py` passes (99 tests), also with an AddressSanitizer + UBSan build through the new `PW_HEADLESS` variable.

## Modernization, phase 2 (part 1)

- No short type names (`u8`, `s16`): the user prefers standard types. Cleaned modules use `int` and `bool`, and `<stdint.h>` types only for data whose size matters. `pw_types.h` keeps the short names until every module is done.
- Cleaned: `pw_bytes` (string helpers renamed `pw_str_copy`, `pw_str_append`, `pw_str_append_int`, `pw_str_equal`; readers are `static inline`), `pw_arena` (`alignas(16)`, `size_t`), `pw_spr`, `pw_keys` (enum), `pw_level` (named structs for monsters, drips, platforms, trucks, warps; `width`/`height`), `pw_gfx`, `pw_font` (`pw_font_letter` for the Romanian letters; one `next_char` for the 0x7F escape), `pw_audio`, `pw_music`, `pw_lang`, `pw_festive` (sections; the Santa suit split into `dress_santa` and `make_belly`), new `pw_tiles.h`.
- `check.py` format 2: each frame also records "A", a checksum of the 1470 sound samples (22050 Hz) and the MIDI messages made in it. An older baseline is compared without them and, if everything else matches, re-recorded with them.
- One bug avoided while rewriting `read_rle`: skipping the unread rest of a run must only happen when fewer bytes were read than the length says (an odd length would otherwise step back a byte).
- The Santa suit is off, so no test reaches it: checked by forcing it on in the old and new `pw_festive.c` (identical output over 1,080 lines; 506 frames differ from the hat version, so the suit code ran).
- `re/NOTES.md` holds the original's addresses removed from the cleaned code.

## Modernization, phase 2 (part 2): done

- Cleaned: `pw_platforms` (states as an enum, platform pictures as tables, `pw_platforms_start_all` test hook), `pw_items` (grid values named; carrot and shooter recognised by `TILE_`/`SHEET_` names), `pw_player` (split into jump/fall/walk/idle functions; `exit_x/exit_y`), `pw_monsters` (types and states as enums; split into fire, drips, timer, hits, chase, drift, touch), `pw_world` (one cell loop for both drawing passes), `pw_ui` (hex coordinates in decimal), `pw_cine` (opcodes as an enum), and the type names in `pw_play`, `pw_viewer` and the platform files. `pw_types.h` no longer has short type names.
- Every platform in the game starts still (97 of 97), so a platform's `active` flag is safely a bool, and the window aliens' list entries never need renumbering when a button entry is removed.
- `check.py`: tests added since the baseline are recorded on their first run instead of failing. New tests: `platforms_NN`, `combat_NN`, `viewer_levels`, `viewer_screens` (185 in all). Each new set was recorded here with the old code of the module, before checking the new code.
- Windows: `check.bat` passes after every batch, and the windowed game builds.

## Modernization, phase 3: `pw_play.c` split

- Stage 1: the 91 file-level variables of `pw_play.c` became one struct, `pw_game game`, defined with designated initialisers for the few that don't start at 0. Nothing else changed; all tests pass.
- Stage 2: a script moved each function to a topic file (`pw_play_level`, `_modal`, `_menu`, `_save`, `_cheat`, `_cine`, `_draw`, `_debug`), made the 43 functions used across files non-static with a `game_` name, and wrote their prototypes into `pw_play_internal.h`. It compiled cleanly with gcc and clang the first time, and every test matched.
- The comments were turned into `//` and the original addresses (93 comments) moved to a table in `re/NOTES.md`. Hex numbers that were not bit flags became decimal; the demo input bits got names (`DEMO_JUMP` ...); saves use new `pw_write_u16_le`/`pw_write_u32_le` helpers.
- New: `pickle.exe --debug`, where F9 jumps to the level before and F10 to the next one, across all three episodes (they open help otherwise). Not during cutscenes or the demo. In the headless runner they are `[` and `]`.
- Saving and high scores had no test: breaking the save file format on purpose changed nothing. `check.py` can now run one test as several runs of the game in the same folder; `save_restore` saves, restores, quits with a high score, then in a new run restores and adds a second score. It was recorded with the old single-file `pw_play.c` and matches the new code; it catches a wrong ammo offset and a wrong high-score value. It does not catch a wrong best level or mail index in a save.
- 187 tests pass here, under AddressSanitizer + UBSan, and on Windows.

## Modernization, phase 4: ready for the N64

- `pw_arena` keeps its peak; `pickle_headless --mem` prints it. Over all 187 tests the peak is 394,912 bytes (386 KB), so the arena is now 512 KB instead of 2 MB. Every test still passes.
- The core's fixed memory is 1.57 MB in all; the N64's 4 MB is enough without the Expansion Pak.
- No pointer casts, unions or wide `memcpy` on game data; only `pw_audio.c` uses floating point (sound timing). The headless sound checksum is now computed from little-endian bytes, so it is the same on a big-endian machine.
- Not done here: a big-endian test run (no MIPS compiler or QEMU in this workspace, and installing is blocked).

## Phase 4 follow-ups: test gaps, N64 saves, music converter

- **Test gaps closed.** New test hooks in the headless runner: `o` (stand on the first moving platform), `m` (hit every monster once), `t` (take every pickup), `x`/`v` (the exit's near/far corner), `w` (every SaladShooter). New tests: `easy` (the Easy hurt blink, and an Easy pickle waking after 600 moves), `ride_NN`, `hit_all_NN`, `pickups_NN`, `exit_NN` (all 42 levels each), `save_restore_2`, `config_restore`. 365 tests, about 25 seconds.
- Each gap was checked by breaking the rule on purpose before and after: every one now fails a test. Two findings: the hurt blink and the faint time on Easy were never tested (the tests play on Medium), and a speech bubble left open stops the game frames, so a test has to close it before waiting.
- Three gaps can't be tested because the game never reaches them: no level has a warp with both ends in the same place, no cinematic uses the "repeat forever" animation code (0x9B), and nothing awards the 1000-point score (it is only in the points table). Possible Cutting Room Floor material.
- The warp's placement code became `pw_player_place()`, which the test hooks use too.
- **Sound timing without floating point**: whole-number sums, checked equal to the old floating-point ones for all 65,535 tones at 8,000 to 96,000 Hz.
- **EEPROM save image** (`src/platform/save_image.c`): 616 bytes in a 2 KB image with a checked header. `pickle_headless --eeprom` uses it; the `eeprom_*` tests must match the file-based ones exactly. `tests/test_save_image.c` checks blank, damaged and other-version images, every file name, and too-long files.
- **XMIDI to MIDI** (`tools/xmi2mid.py`): writes all 57 songs as standard MIDI. The tool plays the songs with the same rules as the game; all messages of all songs match the C player (`pickle_headless --music` prints them). `check.py` checks three songs every run.
- All passes here (also under AddressSanitizer + UBSan) and on Windows.

## Getting ready for the N64 build

- Bow and Arrow 64 (2018) was built with the original Windows N64 SDK: `c:\ultra`, the KMC GCC, NuSystem and `mild`, with `loader64` sending the ROM to the EverDrive. That compiler predates C11, so Pickle Wars uses the Modern SDK instead: the same libultra 2.0L and NuSystem with GCC 12, in Ubuntu 22.04 under WSL2.
- New: `setup_n64.bat` / `tools/setup_n64.sh` (installs the SDK, builds a NuSystem demo as a check, saves the demo's makefile and linker script as the model for ours) and `build_n64.bat` (builds the ROM in Ubuntu, with a log). `.gitattributes` keeps `.sh` files with Unix line endings so Ubuntu can run them.
- Decided: no Expansion Pak; a steady 60 Hz picture at the game's original pace (a "smooth motion" option maybe later); test in ares first, the EverDrive later; black bars above and below; a letter picker for names; PC-only menus hidden; Romanian and Christmas mode kept.
- The N64 toolchain works on the laptop. Two snags on the way: WSL kept every command waiting until Ubuntu's first-run setup (username and password) had finished and WSL was restarted; and `wsl --install` gave a distribution named "Ubuntu" that is 26.04, not 22.04. The Modern SDK installs and builds there too, once `cpp` is installed (the demos run their linker scripts through it). `setup_n64.bat` now finds either name. The NuSystem demo `nu0` built into a 1 MB ROM, and the SDK has a General MIDI bank for the music.

## N64 port, first ROM

- The first ROM builds with no warnings (`build_n64.bat` → `build/n64/pickle.z64`, about 9 MB with the game data and the General MIDI instruments). Not yet run: there is no emulator on the laptop.
- Modelled on the NuSystem sample `nu0`: the same start-up code, ROM header (now named PICKLE WARS, with the Advanced Homebrew header: region-free, 16 Kbit EEPROM) and linker script, with the game data and the instruments as ROM-only segments. The makefile is `n64/pickle.mk`: a file called `Makefile` can't be written from Claude's tools.
- The N64 layer is split so most of it can be tested on the PC: `pak_rom.c` (assets read in aligned pieces, like cartridge DMA), and `n64_logic.c` (picture conversion, controller mapping, tick timing, speaker tones as MIDI notes, the letter picker for names), all checked by `tests/test_n64_logic.c`, which `check.py` runs. `platform_n64.c` holds only the SDK calls.
- Music: NuSystem's audio library has a "send MIDI" call, so the game's own music player drives the N64's synthesizer directly, with no song conversion. (NuSystem's own macro for this calls a function that doesn't exist; the code calls `alCSPSendMidi` itself.) `tools/xmi2mid.py` stays as a fallback.
- Sound effects: the PC speaker versions, as notes of a square-wave instrument; new core calls `pw_audio_use_samples()` and `pw_audio_speaker_step()`, unused on the PC. One floating-point sum was still in `pw_audio.c` (the sample rate step); now whole numbers, the same for all common rates.
- Menus without a keyboard: `Platform_HasKeyboard()`; the N64 hides "Quit", "Keyboard redefine", "Joystick" and the sound card choice, and choices still map to the full menu's rows (new test `no_keyboard_menus`, checked by breaking the mapping on purpose).
- 366 tests pass here (also under the sanitizers) and on Windows.

## N64 port, in the emulator (15 Dec)

- First runs found, in order: a crash after about 10 seconds (graphics tasks started from the main thread raced NuSystem; the game now runs inside NuSystem's refresh callback); no buttons (a controller status bit read as "no controller"); a freeze with no crash screen as soon as music started (the game's MIDI sent live to a sequence player with no song; the songs are now converted at build time and played as a sequence bank); a slow game (ticks now come from the CPU clock); a crash in `alSynAllocVoice` on picking up an item (too few synthesizer updates, raised to 256, and no pitch bends on the effect notes); silent effects (they used the channel the silent song turns down).
- A crash box now stays on screen in the middle (the top of the picture is hidden by the TV's overscan) with the crashing thread, PC, RA, bad address and cause.
- The effects sounded high and thin next to DOS, and "OOPS" was missing: DOS with a sound card plays the recorded sounds X1..X18, and the N64 had only the PC speaker beeps. Now the nine recordings are in the ROM (once, though both episode sets list them) as 16-bit samples, played on NuSystem's sound player with two handles each (a sound can restart while its last start is still stopping). The core still decides which one plays: new `pw_audio_external_samples()` and `pw_audio_sample_step()`, which tells the platform each tick what to start or stop and times the sample's end for the priorities. `pw_audio_use_samples()` is gone. The PC's sound output is unchanged (all 366 tests).
- Open: the music sounds lower and "deflated" next to DOS (General MIDI instruments instead of the DOS sound card; to compare against the Windows build), and some choppiness.

## N64 port, smoothness, step 1 (15 Dec)

- Game ticks now follow NuSystem's refresh count instead of the CPU clock: exactly 2 per refresh at 60 Hz (counted at 120 Hz instead of the original's 120.03, 0.02% slower, so there is no 3-tick jump every 38 seconds), 2.4 at 50 Hz; refreshes the game missed are still caught up. An emulator's clock can jump, which made the tick count per frame wobble.
- A frame that can't be shown (the previous one still on the RCP) is no longer drawn at all.
- The picture conversion writes two pixels per store, and the black bars are cleared once per frame buffer at start (`n64_clear`) instead of every frame.
- The status line is now a speed meter in milliseconds: the longest TICK, GAME (drawing the 8-bit picture) and PIC (conversion to the frame buffer) time of the last second, and MISS, the refreshes in that second with no new picture.

## N64 port, smoothness, step 2 (15 Dec)

- The meter in the emulator showed GAME 42 ms and PIC 23 ms (a refresh is 16.7 ms), so only about 15 pictures a second, each 8 game ticks apart: the run animation skipped frames unevenly and looked wrong. The same drawing takes about 30 µs on the PC (gprof).
- Cause 1: `n64_libc.c` copied and cleared one byte at a time, and the game copies its 64 KB background every frame. `memcpy` / `memset` now move 16 bytes (a data cache line) per loop when aligned, and the compiler is kept from turning the loops back into calls to themselves. Checked against the PC's library for every alignment and size up to 300, with the sanitizers.
- Cause 2: the CPU turned every pixel into 16-bit colour. Now the RDP does it: the 8-bit picture is loaded into texture memory 6 rows at a time and drawn in copy mode with the palette as a 256-colour lookup table. Load Tile, not Load Block: Load Block's line step is wrong for 320-pixel rows. The CPU path stays for after a crash (the crash box) and for a picture not 8-byte aligned; `game.fb` is now aligned to 8.
- The SDK probe (`tools/n64_sdk_info.sh`) now also copies `gbi.h` and other headers.

- Result in the emulator: every meter reading 0 (under 0.05 ms shown as 0.0 for the times), no missed refreshes: a steady 60 frames a second, and the running animation looks right.

## N64 port, controller polish (15 Dec)

- Cheats on the controller, as the user chose: hold L + R, then Z (E+L+M) or C-down (A+R+C). The core gets them as two new buttons, `PW_BTN_CHEAT_ELM` and `PW_BTN_CHEAT_ARC`, next to the keyboard checks, so the PC is unchanged. With no keyboard, A+R+C's digits typed blind become a level chooser: a "Level n" box, up/down to pick, Start to go, R (Yes, the F key's job) to finish the level, Z to close; it waits for the combo's buttons to be let go first, so letting go of R doesn't finish the level. While L and R are both held no other button counts. New test `no_keyboard_cheats` (checked by trace: carrots 5 → 20, vegetables 5 → 25; level 1 → 3; closing changes nothing; R moves on to level 4). The first try used `c` in the test script, which the runner already uses as a hook; it is `G` now.
- The speed meter is hidden at start; L + R + C-up shows or hides it.
- Help with no keyboard is a page of our own (`assets/n64/N64HELP.txt`, Romanian in `assets/lang/ro/N64HELP.txt`, both written for this port): the buttons, typing names, and the game's tips in new words. `build_pak.py` adds `assets/n64/*.txt` as `N64/<name>`; `data/pw.pak` was rebuilt from the original files: the same 299 assets byte for byte, plus the two pages.
- 367 tests pass. (Two Christmas tests needed re-recording in Claude's workspace only: its copy of the pak had the older can sprite.)

## N64 port, autosave (15 Dec)

- The original saves "Last game played" (slot 0) only when you quit, and it shows up in Restore game; the N64 has no Quit, so that never happened. With no keyboard, slot 0 is now written at every level start of a game being played (not in demos, and not when a game over reloads level 1, which clears "played" first). Play game, when slot 0 exists and no game is under way, opens a small menu: "Continue last game" (as Restore game: that level with the score, carrots and vegetables it began with) or "New game". The PC keeps the original's behaviour. Romanian: "JOACĂ", "Continuă ultimul joc", "Joc nou" (added to `extracted/ro_src/ui.py`; `strings.txt` regenerated, only those three lines new).
- New test `no_keyboard_autosave`: three runs of the game sharing one save folder, like switching the N64 off and on (check.py already ran a list of scripts in one folder), plus its EEPROM twin. 369 tests pass.

## Music through a SoundFont (15 Dec)

- Music on Windows through TinySoundFont (one header, MIT, `src/platform/third_party/tsf.h`) and the GeneralUser GS SoundFont (32 MB, free to share, in `data\`, not in git). The game's MIDI messages go straight to it inside the audio callback, mixed with the sound effects; the Windows synth is the fallback and `--midi` forces it. `build.ps1 -Package` copies the SoundFont and its licence.
- A high-resolution version for Windows was tried at the same time and taken out again (25 Dec): the Windows game keeps its original look.

## N64 port, first run on the console (25 Dec)

- Reported: the game works in the emulator, but on a real N64 the crash screen comes up right away, in the sound thread. The crash box's numbers are not known yet.
- Tool: a small strict VR4300 interpreter (`build/n64/strict_emu/emu.c`, not in git) runs the real ROM's code with the OS and hardware calls replaced. RAM starts as garbage, and it stops on what a console traps and some emulators let through: unaligned accesses, bad addresses, float operations on denormals / NaN / out-of-range conversions, unaligned cartridge DMA. It does not model caches, the RSP / RDP or real timing.
- Clean in it: NTSC and PAL, thousands of frames (of the intro and credits, see the next entry), largest audio buffers. So no float, alignment or uninitialised-memory fault was found; the audio heap (256 of 320 KB), the command list (at most 805 of 2048) and the game's stack (1.2 of 8 KB) have room.
- Found by interrupting start-up at every instruction: `nuAuMgrInit` starts the audio thread before the players exist, and `alSndpNew` gives the synthesizer the sound player before its first event is queued. A screen refresh in between makes the audio thread "play" a blank event: a crash in `_sndpVoiceHandler`, bad address 0000001C, thread 6. 224 of 83,244 points crashed.
- Fix: `audio_open` stops the audio thread after `nuAuMgrInit` and starts it when everything is ready. 0 of 83,253 points crash now. The window was short (about 220 instructions), so this may not be what the console hit: to be confirmed on the N64, or by the crash box's PC.
- The crash box also shows SP and FC (the floating-point status). The 15 Dec ROM and its symbols are kept in `build/n64/rom_dec15`, to look up a PC from that build.
- Confirmed (25 Dec): with the fixed ROM on the EverDrive 64 the user reports it is "perfect" on the real N64. Not reported separately yet: saves after a power-off, and a full playthrough.

## N64 port, Christmas by the cartridge's clock (25 Dec)

- Reported: no Christmas version on the N64, with an EverDrive 64 whose clock is right. `Platform_GetMonth` was still the stub that returns 0, and the ROM header didn't ask for the clock.
- The header's save type byte is now 0x21 (16 Kbit EEPROM, plus bit 0: uses the clock). `platform_n64.c` reads the clock once at start: Joybus command 7, block 2, on the cartridge channel, in NuSystem's serial thread. `n64_rtc_month` checks the date makes sense (new checks in `test_n64_logic`). No clock: as before, no Christmas.
- L + R + C-up (the speed meter) also shows the clock at the top: CLOCK, then day, month, year, status; or NO CLOCK.
- In the strict interpreter with a made-up clock: December and January turn it on, July and no clock don't; 4,200 frames, most of them in level 1 (walking, jumping, throwing, pickups, monsters), without a fault, with the hat and the Christmas food on screen. To be confirmed on the console.
- The interpreter's earlier runs (the entry above) only covered the intro and credits: its button presses never reached a level. They do now; the command list's most is 1347 of 2048 in play.

## N64 port, menu settings and new buttons (25 Dec)

- The console said NO CLOCK. Two reasons: an EverDrive doesn't offer the clock to a game with EEPROM saves (both answer on the same line), and this card's EverDrive OS is a 2.x from 2019, while RTC for games came with OS 3.04. So saves moved to SRAM (same 2 KB image, header 0x31), and Game options has a Christmas mode switch.
- That OS also ignores the ROM header's save type, so nothing of ours was ever saved on this card (no file in `ED64/SAVE`). Added `ED=3` to the card's `save_db.txt`.
- Correction: a new game's first autosave comes at the next level start (or after dying), not when it begins: level 1 is already loaded behind the menu.
- Buttons: Start = menu, Z, L or R = doors, switches and warps (L and R still answer No / Yes in questions); in windows A chooses and B goes back (`controller_keys` in `pw_play_modal.c`). A press that answered a window is ignored until let go, so it doesn't also jump or throw. Esc on the main menu now asks Continue / New game too when there is an autosave.
- Settings in `CONFIG.PW1`, in bytes that were always 0, so old files still load: music and effects volume, Christmas mode, screen size. The sound mode (music off, all off) is now saved and used at start as well.
- The jump's recording is half as loud as the others: played at twice its level, on both platforms. On the N64 the effects went from 75% to 100% of the sound player's volume.
- Stretched screen: 5 rows become 6, the fifth drawn twice by the RDP, so no extra CPU work.
- Checks: the strict interpreter now runs the display list too and compares all 320x240 pixels of every frame (9,002 frames: stretched, bars, switching), and keeps the SRAM between runs (autosave, power off, Continue). Two new tests, `no_keyboard_settings` and `no_keyboard_pad`. With the jump's gain off, only the changed menus differ from the old baseline; then re-recorded.

## N64 port, the music's pitch (26 Dec)

- The music (and the speaker tones, which are notes too) played 5.55 semitones too low on the N64. The SDK's GenMidiBank is recorded for 44100 Hz output; NuSystem plays at 32000 Hz, and the audio library plays recordings at the output rate without correcting. Measured by decoding recordings from the bank: 52 of 52 fit 44100 Hz. Found first in another project that uses the same bank.
- Fix at build time, `tools/n64_bank.py` (run by `tools/n64_music.sh`): all 294 key maps up 555 cents, so no extra processor time (a 44100 Hz output would cost about 38% more audio work). The library can't play a recording at more than twice its speed; 31 of the songs' 49468 notes and the highest speaker tones would need more, so programs 36, 58 and 80 get a half-rate copy of their recording for the top keys. The build stops if a note is still out of reach.
- The recorded effects (X1..X18) were right already: their pitch is worked out from the output rate.
- Checked in the simulator, old ROM against new: the same notes on the same frames, each at 1.378 times its old speed.

## Letters with their top half missing on another computer (27 Dec)

- Reported with a photo: M, N, E, P, a, m, r, g, h, 0 and others were half as high; S, t, Q and others were fine. The broken ones are exactly the letters 8 pixels wide.
- Cause, worked out from the photo: that computer's `pw.pak` comes from a game copy whose font file has 8 bytes per character, one per row. Ours has 16, with a spare byte after each row of an 8 pixels wide letter, and the code always expected that spare byte, so it showed every second row. Converting our font to that layout gives the same picture as the photo, letter for letter. That copy's own font file hasn't been seen.
- Fix: `pw_font.c` picks the row size by the file's length. `test_n64_logic` draws every character with both layouts.

## No text at all in episodes 2 and 3 on that computer (27 Dec)

- Reported: in the levels with Linda, no score, SaladShooter count, keys or level title, and the menu is a tiny empty box that still works.
- That is what the game does without a font. Episodes 2 and 3 have their own copy (`PW.MIS/PW.FT0`); a pak where it is missing, empty or all zeros gives exactly this. Memory is not the cause (395 KB of 512 used at most in the levels measured). That computer's pak hasn't been seen, so why its copy is unusable isn't known.
- Fix: `pw_font_load`, used by the levels and the cinematics. A font whose letters or digits have no size or no ink is refused, and the other copies are tried (`PW1.MIS/PW1.FT0`, `PW.GF/FT0.SPR`); in our files all three are identical. `test_n64_logic` covers it.
