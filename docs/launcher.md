# Launcher

Players who download a release get one program per system and no build
tools: no make, no Python, no MSYS2. They point it at their game, and it
translates their `S2.EXE` on their machine. This page holds the plan, the
decisions and the state.

## What a release contains

| In the release (our code) | Made on the player's machine |
|---|---|
| Runtime (DOS services, video, sound, input) | `gen/`, the translated `S2.EXE` |
| Recompiler, in C | the machine code TinyCC makes from it |
| libtcc (TinyCC as a library) | the game data the launcher copies |
| Launcher interface | maps exported from a Die Siedler DS cartridge |
| Patches, configs, headers (addresses, no game bytes) | |

Nothing derived from the game is distributed, as with the repository.
CI builds releases without game files, so nothing derived can get in.

Other recompilation projects (Zelda 64: Recompiled, Unleashed Recompiled)
ship built programs and take only the assets from the player. Unleashed
Recompiled's first-start wizard (game, required update, optional DLC,
"Add Files" or "Add Folder", unmodified files only) is the model for
ours, with the DS cartridge in the place of the DLC.

## For the player

1. Unpack the zip (`ReSettlered.app` on macOS, an AppImage on Linux,
   `ReSettlered.exe` with `SDL3.dll` on Windows) and start it.
2. First start: choose the Siedler II folder; the hash of `S2.EXE` picks
   the version, an unknown or modified file is refused with a message.
   Optionally choose a Die Siedler DS cartridge image for its maps (can be
   added later).
3. The launcher copies the game files into the data folder, so the game
   does not depend on a CD or USB stick, translates `S2.EXE` and starts.
4. Afterwards: play, settings, add DS maps, change the game folder, open
   the log.

## Decisions

- **TinyCC, in the program.** It compiles the 415,000 lines of `gen/` in
  0.45 s on an M4, so the program compiles them at every start and keeps
  no compiled cache. Its code is about twice as slow as clang `-O2`; see
  the measurement below.
- **Recompiler in C.** The Python recompiler (2600 lines) moves to C
  with Capstone linked in. The C version must write the same `gen/` byte
  for byte. Afterwards the build needs no Python; `tools/addrmap.py`,
  `peek.py` and `logo.py` stay as developer tools.
- **Own interface in C on SDL3**, no C++ and no large UI library. SDL3
  has native file and folder dialogs.
- **A launcher window of its own** (owner, 2026-12-05, after trying the
  page the game drew): one program, `ReSettlered`, that opens the
  launcher first and starts the game as its child process when the
  player presses Spielen; afterwards the launcher is back. Players never
  need the command line. No music in the launcher. It replaces the
  launcher page in the game (`patches/s2/launcher.c`), whose limits were
  the game's menu music, no first start (no game files yet), one-line
  texts in 640x480 and a restart for another game folder. Contents:
  first start (welcome, game folder, check and copy with progress,
  optional Die Siedler DS image, translation with progress), main window
  (Spielen; the game found, with "change folder"; Siedler DS maps with
  their count and import; settings, including those that need a
  restart such as music, start resolution, fullscreen; the last error
  and the log), and after the game: the game's message when it ended
  with an error, a new start on exit code 2 (intro) and 3, as
  `SIEDLER2.EXE` did, the video itself once there is a Smacker player.
  Look: the game's background pictures behind it once the game files are
  there, the ReSettlered logo, a dark plain background before that, a
  free font that comes with the program. Built in stages, each
  committed: window, font and first start; main window; settings.
- **Unsigned zips.** macOS asks once (right click, Open); no Apple
  developer account.
- **Mac first**, because development runs on one now; Linux is the main
  target and Windows follows.

## TinyCC measurement

TinyCC (mob branch of 2026-11-27) built on macOS ARM64 compiles `gen/`
and the patches without changes. For the comparison both programs used
the same runtime, built by clang as a shared library; only the game code
differed. Work per frame is the time from the end of one frame's wait to
the next frame (`tests/scripts/free-game.txt`, 900 frames, German 1.51,
Apple M4):

| | clang `-O2` | TinyCC |
|---|---|---|
| Compile `gen/` and the patches | about 5 s on 10 cores | 0.45 s on one |
| Work per frame at 1920x1080 | 1.8 ms | 3.4 ms |
| Work per frame at 3840x2160 | 2.5 ms | 4.5 ms |

On Linux x86-64 (Intel Core Ultra 5 125U) the measurement was rougher:
the CPU time of a whole `free-game.txt` run at 1920x1080 (17 s, menus
included) was 4.8 s with the GCC `-O2` program and 7.7 s with the TinyCC
one, not counting its 0.6 s of compiling. Both times include the
runtime, which GCC built in both programs, so the game code alone
differs by more than the factor of 1.6.

A frame may take 16.7 ms. TinyCC does not inline `static inline`
functions, so every `RD`/`WD` in the generated code is a call; emitting
those as macros is the first thing to try if a slower machine needs it.
TinyCC's ARM64 assembler has no `.incbin`, so the module reads
`image.bin` from the file instead.

## Steps

1. **Runtime and game code apart** (done): the runtime takes everything
   from `gen/` through `GameModule` (`runtime/module.h`); x87 registers
   are `fpreg`, the same type in the runtime and in TinyCC's code.
2. **libtcc in the runtime** (done on macOS ARM64 and Linux x86-64):
   `make tcc` builds `build/resettlered-tcc` (1 MB, no game code), which
   compiles the `gen/` named by `--gen DIR` and the patches at start, in
   0.2 s on an M4 and 0.6 s on a Core Ultra 5 125U, and passes every
   test script. Details:
   - TinyCC sees only headers that come with the program
     (`runtime/tcclibc/`, TinyCC's own `include/`), so the player needs
     no C headers. Runtime and C library functions reach the game code
     through `tcc_add_symbol` (`exports` in `module_tcc.c`).
   - `lib/builtin.c` from TinyCC supplies `__builtin_parity`, `ctz` and
     `clz`. On x86-64 `lib/libtcc1.c` adds the helpers for conversions
     the processor has no instruction for (`__floatundidf`, `__fixxfdi`);
     ARM64 converts in hardware and does not need it.
   - Constructors (patch and mod registration) run through a small
     function compiled with the module; TinyCC names its constructor
     table with one underscore less on macOS.
   - Not yet tried: Windows. There `tcc_add_symbol` goes through PE
     imports and the constructor table may differ.
3. **Recompiler in C** (done): `recomp/`, 4,400 lines with Capstone
   5.0.7 in `third_party/capstone`, wrote the same `gen/` as the Python
   recompiler byte for byte (44 files, 18 MB for the German 1.51) for
   all three versions, in 0.5 s instead of 3.9 s. The build uses it, and
   the Python version is gone; `tools/le.py` stays for `addrmap.py`.
   The window icon comes from `tools/pngtoc.c`, so the build runs no
   Python at all.
4. **Launcher** (in progress): first-start wizard, main page, log file,
   error window, DS maps in C.
   - Done: `resettlered-tcc --install DIR` checks the `S2.EXE` in `DIR`
     against the configs' sha256 and copies what the game opens into
     `game/` in the data folder: `S2.EXE`, `SETUP.INI`, `DATA`, `GFX`,
     `DRIVERS`, `SAVE`, `WORLDS` and GOG's `__support/save` (40 MB; GOG's
     folder has 353 MB with DOSBox, installer files, the intro and a CD
     image). It copies into `game.new/` and replaces `game/` only once
     the copy is complete; missing folders are reported before anything
     is written. Without `-g` the program plays that copy and says how to
     make one when there is none (`runtime/install.c`).
   - Done: `--ds-maps FILE` (`runtime/dsmaps.c`, in both programs)
     copies the maps of a Die Siedler DS cartridge image into `dsmaps/`
     in the data folder and exits; it writes the same 106 files as the
     Python tool it replaces. The wizard will call the same function.
   - Done: the launcher page. The owner chose (2026-12-05) a launcher in
     the game's look over system dialogs with the settings in the game's
     menu and over a window in a style of our own. The game draws it:
     `patches/s2/launcher.c` turns the first build of the main menu into
     a page of ours (`redirect` hook in `menu.c`) with the main menu's
     background (`background` hook) and buttons in the main menu's
     column: Spielen (on to the main menu, for the rest of the session),
     Einstellungen (the ReSettlered settings; their "Zurück" comes back),
     Karten von Siedler DS, Spielordner wechseln, Log öffnen, and the red
     Programm verlassen. The English versions get the main menu's title
     text, which their background lacks. A line under the buttons says
     how the last action went. The page appears only when the launcher
     build plays its copy (`launcher_on`), so `-g` and the test scripts
     go straight to the main menu. `runtime/launcher.c` does the
     system's part: SDL's file and folder dialogs have to be opened on
     the main thread, so the game thread has the main thread open them
     (`SDL_RunOnMainThread`) and waits on a semaphore; another game folder
     is copied in with `module_install` and the program starts itself
     again with the same arguments. Tested headless with all three
     versions (`tests/scripts/launcher.txt`); the dialogs, the restart
     and opening the log are not tried yet, as they need a desktop.
   - Not started: the first start without a copy of the game. It needs
     a plain look, since the game's pictures are not there yet; today
     the program says to run `--install DIR`.
   - Done: the log goes to `resettlered.log` in the data folder too
     (with at least the info lines, the start before in
     `resettlered-previous.log`), and a fatal error opens a message box
     with the message and the log's path, except headless. Both
     programs have it; it matters most for the Windows GUI program.
   - Done: `build/resettlered-tcc -g DIR` translates the `S2.EXE` in
     `DIR` itself, into `gen/` in the data folder, and compiles that. The
     recompiler is linked into the program, which starts itself again as
     `resettlered-tcc --translate GAME_DIR OUT_DIR` for it: the
     recompiler never frees its memory (about 150 MB), and a crash in
     the analysis then ends only that process. Its messages go to the
     log, the last one into the fatal error. `gen/source.txt` names the
     program's revision and the `S2.EXE`'s sha256; while both match, the
     next start skips the translation (1.3 to 1.7 s). A program built
     from uncommitted changes (`+` in its revision) translates at every
     start, since its revision does not tell its recompiler apart. The
     configs come along in `tcc/config/`.
5. **Packages and CI**: `.app` zip, AppImage, Windows zip, built by
   GitHub Actions for all three systems.
