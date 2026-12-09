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
