# OpenPickleWars

A faithful re-implementation of **Pickle Wars** (1993, MS-DOS, Karen Crowther / Redwood Games) in portable C,
built from reverse engineering the original. Windows first (SDL2), then Nintendo 64 (official SDK + NuSystem).

Personal reverse-engineering project. **No original game data is included.** The tools in `tools/` extract it from your own copy of the game
(the registered version was released free by its author).

- Plan and architecture: [`PLAN.md`](PLAN.md)
- Work log and findings: [`JOURNAL.md`](JOURNAL.md)

## Build and run (Windows, MSYS2 UCRT64 + SDL2)

Double-click **`run.bat`** to build and start, or from PowerShell:
```
.\build.ps1           # build (also builds data\pw.pak from ..\Pickle Wars\Pickle_Wars the first time)
.\build.ps1 -Run      # build and run
.\build.ps1 -Clean    # full rebuild
.\build.ps1 -Pak      # rebuild data\pw.pak
```
If PowerShell refuses to run scripts, use `run.bat`, or `powershell -ExecutionPolicy Bypass -File .\build.ps1`.
Right now `pickle.exe` is an **asset viewer**: Left/Right = previous/next screen, Up/Down = previous/next palette, Esc = quit.
The window title shows which screen and palette you're looking at.

`build\pickle_headless.exe data\pw.pak outdir ".R.R.D"` runs the same core without a window and writes every frame as a `.ppm` (for tests).

## Tools so far
| Script | Purpose |
|---|---|
| `tools/unlzexe91.py` | Unpacks the LZEXE 0.91 compressed `PW1/2/3.EXE` (renamed signatures) for analysis in Ghidra |
| `tools/pwarc.py` | Lists / extracts entries from the game's `.ARC`, `.GF`, `.MIS` archives |
| `tools/tiles2png.py` | Extracts the compiled-sprite tile and animation sets (`.T*`, `.10`–`.12`) to PNG + JSON |
| `tools/level.py` | Parses a level file (`PW1.S0` …) into header, object tables, tile layers, collision grid |
| `tools/render_level.py` | Renders a whole level to PNG from the extracted data |
| `tools/build_pak.py` | Packs all game archives into `data/pw.pak`, the only file the engine reads |
| `tools/spr2png.py` | Converts `.SPR` screens (sprite sheets, backdrops) to PNG with a given palette |

```
python tools/unlzexe91.py <game>/PW1.EXE re/unpacked/PW1_unpacked.exe
python tools/pwarc.py list <game>/PW1.ARC
python tools/pwarc.py extract extracted <game>/PW1.ARC <game>/PW1.GF <game>/PW1.MIS
```
