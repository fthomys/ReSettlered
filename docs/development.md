# Development

## Setup

You need GNU make, a C compiler (GCC or Clang), Python 3, SDL3, and your own
copy of the game with `S2.EXE` (German version 1.51, see the sha256 in
`config/s2_v151.json`). Put the game anywhere; the repository never holds
game files.

```
make GAME=/path/to/settlers2          # recompile and build build/resettlered
make run GAME=/path/to/settlers2
make soundfont                        # optional: a General MIDI SoundFont
```

The first `make` creates `.venv/` with capstone. `gen/files.mk` depends on
`tools/*.py`, `config/*.json` and `S2.EXE`, so editing the recompiler or the
config regenerates `gen/` on the next `make`. `make clean` removes `build/`,
`make distclean` also `gen/` and `.venv/`.

For a game directory other than `orig/`, pass `GAME=` every time or export
it. Inside the repository, `orig/` is ignored by git and is the default.

## Repository layout

| Path | Contents |
|---|---|
| `tools/` | The recompiler (Python) and `peek.py` |
| `runtime/` | The native runtime (C) |
| `config/` | One JSON file per supported executable |
| `patches/<version>/` | C fixes for one executable, written against `runtime/mod.h` |
| `mods/` | The player's mods; `mods/README.md` is the guide |
| `examples/mods/` | Example mods |
| `tests/scripts/` | Input scripts for headless test runs |
| `third_party/` | SDL3 headers, TinySoundFont, Nuked OPL3 |
| `docs/` | This documentation |
| `gen/`, `build/`, `.venv/`, `orig/` | Generated or local, ignored by git |

## Looking at the game

`gen/code_NNN.c` is the recompiled game, one function per guest function,
each instruction kept as a comment above its C code. Search it like a
disassembly:

```
grep -n "0049175d:" gen/code_*.c            # where an address lives
grep -n "call 0x490c75" gen/code_*.c         # callers
grep -n "0x60126c\]" gen/code_*.c            # uses of a global
awk '/^void f_00491732_orig\(void\)$/,/^}$/' gen/code_021.c | grep "/\*"   # one function, as assembly
```

`gen/analysis.log` lists the analysis decisions and warnings.
`tools/peek.py ADDRESS [LENGTH] [--str]` prints the image's bytes at a
guest address, as int16 rows or as strings. It reads the image as built,
before the game or a patch changed anything.

What is already known about the game is in [game-notes.md](game-notes.md).
Add to it whenever you find something.

## Running and debugging

| Option | Use |
|---|---|
| `-v`, `-v -v`, `-v -v -v` | info, debug, trace logging; `S2R_LOG=N` does the same |
| `--headless` | no window; with `--shots DIR` and `--script FILE` for tests |
| `--shots DIR` | where screenshots go (PrintScreen, script `shot`, `--shot-ms`) |
| `--shot-ms N` | headless: a screenshot every N ms |
| `--script FILE` | timed input, see below |
| `--quit-after S` | exit after S seconds |
| `--wav FILE` | record sound effects to FILE and music to FILE.music.wav |
| `--res WxH` | start in a resolution without changing the saved choice |
| `--music auto\|fm\|gm\|off` | music synthesizer |
| `S2R_DESKTOP=WxH` | headless: pretend a screen size (the resolution menu lists scales of it) |

A fatal error prints the guest registers and the guest call stack (exact,
from the shadow stack). `gdb -p $(pgrep resettlered)` shows host frames named
`f_XXXXXXXX_orig`, which are guest addresses.

### Input scripts

One action per line, times in seconds from the start, coordinates in game
pixels (the menus are 640x480):

```
3.0 mouse 320 240        move the pointer
3.5 click 320 240        left click; "click 320 240 r" for the right button
4.0 down 500 400 r       press and hold (r right, m middle, else left)
4.5 up 560 400 r         release
5.0 key 1c               press and release a set-1 scancode (hex, 14b = left arrow)
5.5 wheel 2              mouse wheel, two steps away from the player
5.6 keydown 11           hold a key (W) ...
5.9 keyup 11             ... and let it go
6.0 shot menu            save <shots>/menu.png
9.0 quit
```

`tests/scripts/free-game.txt` starts a free game and scrolls the map;
`tests/scripts/resolution-menu.txt` opens the resolution menu;
`tests/scripts/observation-window.txt` (with `--res 1360x768`, its clicks
need that size) zooms the map and checks that an observation window keeps
the game's own scale. Lines starting with `#` are comments.

```
build/resettlered -g $GAME --headless --nosound --shots /tmp/shots \
    --script tests/scripts/free-game.txt
```

Menu clicks change the game's settings files in `SAVE\` (the resolution
buttons write `RES.DAT` and `S2R_RES.TXT`). Run scripts that click settings
on a copy of the game directory.

### Temporary debug mods

The fastest way to watch a game function is a throwaway mod in
`mods/<name>/` that wraps it and prints registers or memory with
`mod_log`; `make` links it in, deleting the directory takes it out again.
See [mods/README.md](../mods/README.md).

```c
#include "mod.h"
MOD("probe", NULL);
MOD_REPLACE(00491732)
{
    mod_log("before: index %u", RB(0x618b20));
    MOD_ORIGINAL(00491732);
    mod_log("after: index %u", RB(0x618b20));
}
```

### Audio

`--wav out.wav` writes `out.wav` (effects) and `out.wav.music.wav`. Python's
`wave`/`array` modules are enough to check levels or pitch in a recording,
which is how the FM and General MIDI paths were compared.

## Before committing

1. `make` builds without warnings from `runtime/`, `patches/` and `mods/`
   (generated code is compiled with `-w`).
2. `tests/scripts/free-game.txt` reaches the map at 1024x768 and at a
   custom size (`--res 1920x1080`); look at the screenshots.
3. For changes to the map view (`zoom.c`, `camera.c`), also run
   `tests/scripts/observation-window.txt`.
4. For sound changes, record with `--wav` and check that both files have
   signal.
5. No game files, nothing from `gen/` or `build/`.

## Conventions

- C11 with GNU extensions (`-std=gnu11`), 4 spaces, Linux kernel brace
  style. Runtime code compiles with `-Wall -Wextra`.
- Comments say why, not what: DOS and x86 behaviour, why a heuristic
  exists, what a game structure means. No banner comments.
- Plain, factual prose in docs and comments. No em dashes.
- Game-specific addresses belong in `config/<version>.json` or
  `patches/<version>/`, never in `runtime/`.
- Commit messages describe the change.

## Supporting another game version

1. Copy `config/s2_v151.json` to a new file, set `sha256` to the new
   executable's hash, and remove the address-based entries
   (`extra_entries`, `extra_entry_ranges`, `mouse_xy`, `runtime_imm`,
   `relocate`, `patches`).
2. `make GAME=...` and run it. Missing code shows up as fatal errors naming
   the address; add `extra_entries` where needed.
3. Find the version's addresses for the entries you removed. The functions
   are the same code at other places: search `gen/` for the instruction
   patterns listed in [game-notes.md](game-notes.md).
4. Copy `patches/s2_v151/` to a new directory and update the addresses.
