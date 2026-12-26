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
`pickle.exe` starts the **game** at level 1 (episode 1 flows straight into 2 and 3). Controls are the original's:
arrows move, Ctrl or Up jump, Alt or Space throw vegetables, PgUp/PgDn look, Enter for doors/warps/the exit,
**F1** or **H** help, **S** sound menu, **+ / -** game speed, **Esc** main menu, **Q** quit (asks first).
The HUD, message boxes, mail, speech bubbles, door and warp effects, sound effects (digitized + PC speaker) and
the level music work. Music plays through the GeneralUser GS SoundFont when `data\GeneralUser-GS.sf2` is there (it's free to share, but large, so it stays out of git: download it from https://schristiancollins.com/generaluser.php), otherwise through the Windows General MIDI synth; `pickle --midi` forces the Windows synth.
The game starts with the original intro cinematics (Esc skips one; **hold Enter** to skip them all) and the main menu; the story cinematics play between levels.
Save/restore and high scores work; files are kept in `%APPDATA%\Redwood\PickleWars\` (same format as the DOS files).
The main menu "Demo" runs the original recorded demos and title cinematics of the episode you are in.
**Game options → Keyboard redefine** sets your own Right/Left/Up/Down/Zap keys (the normal keys keep working);
**Game options → Joystick** turns on a game controller or joystick (stick/d-pad moves, A jumps, B/X throws, Start = Enter, Back = Esc).
Both are kept in `CONFIG.PW1`.
Cheats from the original: hold **E + L + M** for 20 carrots and 20 more vegetables (your score goes back to 0);
hold **A + R + C**, then type a level number and Enter to jump there, **F** to finish the level, or **L** to show the level number.

**Sharing the game:** double-click `package.bat` (or `.\build.ps1 -Package`). It makes `dist\PickleWars.zip` with
`Pickle Wars.exe`, `SDL2.dll` (and any other DLL it needs) and `data\pw.pak`. Unzip it anywhere and double-click
`Pickle Wars.exe`; nothing needs installing. The zip holds the game's data, so it is for the people you give it to, not the repo.

The app icon is the game's own green pickle (episode 1's walking pickle). `build_pak.py` makes it from the game data as
`data\pickle.ico` (the .exe icon) and the pak's `ICON` (the window icon), so the repo holds none of the game's art.

**Christmas version:** from 1 December to 31 January (by the computer's date, Windows and Mac only) the game turns festive.
The players keep their original clothes and wear a Santa hat. SaladShooters become
Fruit Shooters, you throw clementines, carrots become cozonac, and the food is Romanian: sarmale, cornulete, mici and bags of
seminte, plus a holiday soda can. The texts (messages, mail, help) change to match.
`pickle.exe --festive` turns it on any time of year; `--no-festive` turns it off.

**Romanian:** the whole game is translated into Romanian (menus, messages, mail, help, About, Ordering and all the cutscene
captions), with ă â î ș ț added to the game's fonts. The game starts in English;
**Game options → Language** switches between English and Romanian, and the choice is saved in `CONFIG.PW1`. Holding Enter skips cutscenes.
The translation lives in `assets/lang/ro/` (see JOURNAL "Romanian").

## Nintendo 64 build (in progress)

The N64 version uses the Modern SDK (libultra and NuSystem with a modern GCC) in Ubuntu 22.04 under WSL2. See MODERNIZATION.md, phase 5.

1. Once: in PowerShell as administrator, `wsl --install -d Ubuntu-22.04`, restart, and open Ubuntu once to create your user.
2. Once: double-click `setup_n64.bat` (installs the SDK; log in `build\n64\setup_log.txt`).
3. Double-click `build_n64.bat` to build `build\n64\pickle.z64` (log in `build\n64\build_log.txt`). Test it in the ares emulator, or on the EverDrive 64.

The ROM needs no Expansion Pak.

Controls on the N64: stick or D-pad to move, **A** jump, **B** throw, **Z**, **L** or **R** = doors, switches and warps, **Start** = the menu, in menus **A** chooses and **B** goes back, **C-up/C-down** look up/down, in questions **R** = Yes, **L** = No, **C-left** sound on/off, **C-right** help. To type a name: up/down change the letter, right adds a letter, left deletes, A when done. Help (C-right, or Instructions in the menu) is a page of our own that names the controller's buttons (`assets/n64/N64HELP.txt`, and its Romanian version).

Game options on the N64 also has **Christmas mode** (by the date, on, off), **Screen size** (the original with black bars, or stretched to fill the screen) and, under Music & sound (on the PC too), the music and effects volumes. They are saved in `CONFIG.PW1`.

The N64 saves to the cartridge's SRAM. An EverDrive 64 with an OS older than 3.x doesn't read the save type from the ROM: add the line `ED=3 (Pickle Wars)` to `ED64\save_db.txt` on the card. Those versions, as far as we can tell, don't give games the clock either: use the Christmas mode switch.

Saving on the N64: the game saves itself at the start of every level after the first of a new game (as "Last game played", which the PC version writes when you quit). When there is such a save, Play game asks whether to continue it or start a new game. Save game / Restore game in Game options work as on the PC, with nine slots.

Cheats and extras on the N64: hold **L + R**, then press **Z** for the E+L+M cheat (20 carrots, 20 more vegetables, score back to 0), **C-down** for the A+R+C cheat (a level chooser: up/down pick the level, A goes there, R finishes this level, B closes it), or **C-up** to show or hide the speed meter (milliseconds spent per frame on game ticks, drawing and the picture, and missed frames). While L and R are both held no other button counts.

## Our own assets (`assets/`)
| Folder | What |
|---|---|
| `assets/festive/*.png` | Christmas sprites (clementine, soda can, sarmale, cornulete, mici, seminte, cozonac, Santa hat). Any 8-bit PNG up to 32x32; transparent pixels stay transparent; colours are matched to each level's palette in the game. |
| `assets/lang/ro/*.txt` | Romanian texts (UTF-8). |

`build.ps1` / `run.bat` pack them into `data\pw.pak` together with the game's own data, and rebuild the pak by themselves
whenever a file in `assets\` or `tools\` changes, so editing a PNG and running `run.bat` is enough. No extra Python packages are needed
(`tools/png.py` reads the PNGs).

`pickle.exe --viewer` (or `run.bat -Viewer`) starts the **level viewer**: arrows scroll, PgUp/PgDn change level, Enter switches to the
screen browser (Left/Right screen, Up/Down palette).

`tools/xmi2mid.py` writes the game's music as standard MIDI files to `build\music` (for the N64 version; they hold the game's music, so they stay out of the repo).

`pickle.exe --debug` is for testing: **F9** jumps to the level before and **F10** to the next one, through all
three episodes (instead of opening help). Not during cutscenes or the demo.

The window title shows what you're looking at. `build.ps1` rebuilds `data\pw.pak` automatically when the tools change.

Building only needs Python. The PNG export tools (`spr2png`, `tiles2png`, `render_level`) also need `pip install pillow`.

`build\pickle_headless.exe data\pw.pak outdir ".R.R.D"` runs the same core without a window and writes every frame as a `.ppm` (for tests).
`--trace` also prints the game state each frame; `%100` in the script plays the demo `PW1.R0` (`%210` = `PW2.R10`), and
`tools/compare_trace.py` compares two traces.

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
| `tools/png.py` | Small PNG reader/writer used by the pak builder (no Pillow needed) |
| `tools/lang_ro_build.py` | Builds the Romanian short-text table and mail files from the translation sources |
| `tools/compare_trace.py` | Compares two per-frame game traces (ours vs another run or the original) |
| `tools/cinematic.py` | Disassembles the cinematic scripts (`.C*`) |
| `tools/spr2png.py` | Converts `.SPR` screens (sprite sheets, backdrops) to PNG with a given palette |

```
python tools/unlzexe91.py <game>/PW1.EXE re/unpacked/PW1_unpacked.exe
python tools/pwarc.py list <game>/PW1.ARC
python tools/pwarc.py extract extracted <game>/PW1.ARC <game>/PW1.GF <game>/PW1.MIS
```
