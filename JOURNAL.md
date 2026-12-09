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
