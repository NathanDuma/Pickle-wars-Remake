# Cutting Room Floor findings

Unused, leftover and odd things in the original game, found while rebuilding
it. Everything here can be checked against your own copy with

    python tools/tcrf_scan.py "C:\path\to\Pickle_Wars" build\tcrf

which prints each finding and, with Pillow installed, saves the pictures. No
game data is kept in this repository. Addresses follow `re/NOTES.md`: image
offsets in the unpacked `PW1.EXE`, `DS:xxxx` in its data segment.

## Unused graphics

- **`PW.D3`** (`PW.ARC`, 14,280 bytes): `(colour, count)` byte pairs that add
  up to exactly 64,000 pixels, a 320x200 screen. Decoded, it is
  pixel-for-pixel `DROP3.SPR`, the space backdrop of Episode 3's last levels,
  in a simpler format. Nothing loads it: levels name their backdrop by number
  and the game opens `DROP<n>.SPR`.
- **1000-point popup**: the points table at `DS:03F0` is 100, 200, 300, 1000
  and the popup tiles at `DS:03C4` are 47, 49, 68, 73 (`PW1.T10`, each
  alternating with the next tile). Nothing in the game gives the 1000 kind:
  SaladShooters give 200, pickups 100, fainted aliens, window aliens and trucks
  300.
- **`FT0.SPR`** (`PW.GF`): byte-identical to the font `PW.FT0` in `PW.MIS`,
  filed among the cutscene pictures, where only `F<n>.SPR` names are loaded.

## Unused music

`PW.MIS` holds M1, M2, M4, M5, M6, M7 and M30 to M37. The EXEs load M1/M2/M4
and the level songs (M30 + level % 4 or % 8) by number (`push imm8; push
0x704; call` into the MIDPAK driver); the cutscene scripts load M1, M2, M4 and
M6 (opcode 11, command `0x704`). **M5** (one sequence, about 2 min 24 s) and
**M7** (one sequence, about 1 min 36 s) are never loaded. Lengths measured with
`tools/xmi2mid.py` at the game's 120 ticks a second.

## Unused objects: drips

The level format has a table of up to 10 drips (`x`, `top`, `bottom`), with
its own limit message ("Drips to big"). `update_objects` (`0xC638`) moves each
drip down one cell a frame, looping from `bottom` back to `top`, and a drip
touching the player kills on Medium and Hard. Drips are never drawn. None of
the 42 levels places a single drip.

## Unused code

- **Cutscene opcodes.** The interpreter `f_08C10` has a 56-entry jump table
  (`0x8E08`); unknown numbers go to `0xA392`, which shows "mistake in action".
  33 opcodes have code of their own, the 27 scripts use 22 of them. Never used:

  | Op | Code | What it seems to do |
  |----|------|---------------------|
  | 26 | `0xA311` | clears the music flag `DS:69E0` |
  | 27 | `0xA319` | sets `DS:69E0` and stores a byte operand in `DS:69E8` |
  | 28 | `0x8E9D` | if slot n of the table at `DS:3456` is empty, loads resource n (`0x1640:5`) and marks it |
  | 29 | `0x8EFC` | releases slot n (`0x1A06:4`) |
  | 34 | `0x8EDD` | reads two byte operands, then continues into op 27 |
  | 35 | `0x9068` | changes the graphics mode (`DS:8FB4`); asking for 25 falls back to 24, else "Not enough video memory for hires VGA" |
  | 36 | `0x90EB` | builds a file name from a number (itoa) and loads it |
  | 37 | `0x925A` | sets a colour, moves the pen, draws from a table of slots |
  | 38 | `0x93B2` | blacks out all 256 colours (another routine above mode 0x14) |
  | 44 | `0xA237` | draws with the current colour from three word operands |
  | 45 | `0xA121` | sets the four window colours `DS:32CA..32D0` (fill, frame, shade, text) |

  Op 7's repeat count 0x9B means "until Esc"; the scripts only use 0 to 6 and 11.
- **Warp flags.** `f_01E91` marks warp n as used (`DS:8B06 + 2n`); nothing
  reads them.

## Leftovers

- **Archive headers.** Each entry has a 128-byte header: the name (13 bytes),
  the size (`u32` at 0x10), and the rest never cleared. At offset 0x3B there
  are names of `.BAK` files: `PW1.BAK` (8 headers in `PW1.ARC`), `NEW.BAK`
  (23 in `PW1.MIS`), `MIS.BAK` (45) and `S.BAK` (9) in `PW.MIS`. The name
  field keeps the tail of the previous, longer name too (the `M33` header has
  the `15` of `PW3.15`, the entry before it).
- **Level tails.** 25 of the 42 level files go on after the last byte the
  loader reads, by 6 to 5,022 bytes (`PW3.S3`). The extra bytes look like the
  run-length collision columns each file ends with, as if a level was saved
  over a longer older file without cutting it short.
- **Loader messages.** "Maxx or Maxy too big", "Nmonst to big", "Drips to
  big", "Hplats to big", "Vplats to big", "Ntrucks to big", "Nwarps to big",
  "Bonus too big", "Breaks to big": never shown, every level is within the
  limits.
- **Packing.** The three EXEs are LZEXE 0.91 with the signatures renamed
  (`LZ91` to `CEBE` in the header, `*FAB*` to `*CEP*` in the stub), so stock
  UNLZEXE refuses them (`tools/unlzexe91.py` unpacks them). Turbo C 1988
  runtime. `PWSETUP.EXE` is Borland C++ 1991 and not packed.

## Differences between the episodes' files

- `F0.SPR` (the Redwood Games screen that opens the title cutscene) and the
  `P0` palette differ: Episode 1 has redwood trees and a wooden sign,
  Episodes 2 and 3 a forest seen through an oval wooden frame.
- Only `PW1.EXE` has "Copyright 1993, 1994 Karen Crowther."; all three have
  "Copyright Karen Crowther 1992." and "(c) Copyright 1993 Karen Crowther".
  Episode 1's order screen offers "the next 2 episodes", 2 and 3 offer all
  three and carry a "NOT shareware" notice. Every order screen promises "the
  secret cheat passwords".
- Only `PW3.EXE` has the Doomsday Machine code (level 13): the two red buttons
  play the two endings (C6, C5), dying plays C7 and asks "Want to try again?",
  breaking the machine's sphere plays C8 over the game screen. See JOURNAL.md,
  Phase 8.

## Oddities (bugs the remake keeps)

- Warp flash: the white palette is filled from its 2nd byte but sent from its
  1st, so colour 1 flashes as (red of colour 0, 63, 63); odd steps send the
  palette one colour off; the restore sets colours 0..38 only, so colour 39
  keeps colour 38's value until the next palette load.
- Spheres: the sphere test runs before the wall test, so a sphere whose wall
  cell faces you can only be broken from the other side.
- `remove_monster` (`f_0DAA7`) shifts 7 of the 10 per-monster arrays; the move
  counter, flee timer and falling flag stay with the slot, so the next monster
  takes them over.
- Spawners' `aux` is never set by the loader (whatever was in memory).
- `PW2.R0`, the recorded demo, ends one frame after the player dies, on
  frame 3,695 (replayed in the remake with `srand(200)`, as the original does
  before every demo start).
