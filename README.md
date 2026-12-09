# OpenPickleWars

A faithful re-implementation of **Pickle Wars** (1993, MS-DOS, Karen Crowther / Redwood Games) in portable C,
built from reverse engineering the original. Windows first (SDL2), then Nintendo 64 (official SDK + NuSystem).

Personal reverse-engineering project. **No original game data is included.** The tools in `tools/` extract it from your own copy of the game
(the registered version was released free by its author).

- Plan and architecture: [`PLAN.md`](PLAN.md)
- Work log and findings: [`JOURNAL.md`](JOURNAL.md)
- Map of the original code: [`re/functions.md`](re/functions.md)

## Build and run (Windows, MSYS2 UCRT64 + SDL2)

Double-click **`run.bat`** to build and start, or from PowerShell:
```
.\build.ps1           # build (also builds data\pw.pak from ..\Pickle Wars\Pickle_Wars the first time)
.\build.ps1 -Run      # build and run
.\build.ps1 -Clean    # full rebuild
.\build.ps1 -Pak      # rebuild data\pw.pak
```
If PowerShell refuses to run scripts, use `run.bat`, or `powershell -ExecutionPolicy Bypass -File .\build.ps1`.
`pickle.exe` starts the **game** (Phase 4 in progress): you can walk, jump, climb ladders and ramps with the original controls
(arrows move, Ctrl or Up jump, PgUp/PgDn look, Enter for doors/warps/the exit; Esc quits). SaladShooters, food, carrots, keys, doors, warps,
hazards, red buttons, moving platforms, monsters, throwing vegetables (Alt or Space) and breakable spheres work; the window title shows carrots, score and SaladShooters until the HUD font is ported.

`pickle.exe --viewer` (or `run.bat -Viewer`) starts the **level viewer**: arrows scroll, PgUp/PgDn change level, Enter switches to the
screen browser (Left/Right screen, Up/Down palette).

The window title shows what you're looking at. `build.ps1` rebuilds `data\pw.pak` automatically when the tools change.

Building only needs Python. The PNG export tools (`spr2png`, `tiles2png`, `render_level`) also need `pip install pillow`.

`build\pickle_headless.exe data\pw.pak outdir ".R.R.D"` runs the same core without a window and writes every frame as a `.ppm` (for tests).

## Tools so far
| Script | Purpose |
|---|---|
| `tools/unlzexe91.py` | Unpacks the LZEXE 0.91 compressed `PW1/2/3.EXE` (renamed signatures) for analysis in Ghidra |
| `tools/pwarc.py` | Lists / extracts entries from the game's `.ARC`, `.GF`, `.MIS` archives |
| `tools/tiles2png.py` | Extracts the compiled-sprite tile and animation sets (`.T*`, `.10`–`.12`) to PNG + JSON |
| `tools/level.py` | Parses a level file (`PW1.S0` …) into header, object tables, tile layers, collision grid |
| `tools/render_level.py` | Renders a whole level to PNG from the extracted data |
| `tools/funcmap.py` | Splits the unpacked EXE into functions and lists the globals/calls of each (static analysis) |
| `tools/build_pak.py` | Packs all game archives into `data/pw.pak`, the only file the engine reads |
| `tools/spr2png.py` | Converts `.SPR` screens (sprite sheets, backdrops) to PNG with a given palette |

```
python tools/unlzexe91.py <game>/PW1.EXE re/unpacked/PW1_unpacked.exe
python tools/pwarc.py list <game>/PW1.ARC
python tools/pwarc.py extract extracted <game>/PW1.ARC <game>/PW1.GF <game>/PW1.MIS
```
