# Porting

Linux and Windows 11 on x86-64 are tested. This page lists what ties the
code to a platform, what the Windows port changed, and what a macOS port
still has to do.

## Requirements of the design

These hold for every port:

- **64-bit little-endian host.** Guest memory is one 4 GiB + 64 KiB
  reservation at the fixed host address `MEMBASE` (0x100000000000), so a
  guest pointer is an offset into it (`runtime/cpu.h`). The address must be
  free in the new process; 0x100000000000 is in the user address space of
  64-bit Windows (8.1 and later) and of macOS on Intel and Apple Silicon.
- **80-bit `long double`.** The x87 model in `runtime/fpu.h` keeps the FPU
  stack in `long double` and loads and stores 80-bit values with
  `memcpy(..., 10)`. That is right for GCC and Clang on x86-64 Linux,
  macOS (Intel) and MinGW-w64. It is wrong for MSVC and for Apple Silicon,
  where `long double` is a 64-bit `double`: there `FLD80`/`FST80` need a
  real conversion between the 80-bit format and `double`, and results lose
  the extra precision (the game uses little floating point).
- **GNU C.** The generated code and the runtime use `__attribute__`,
  `__builtin_expect`, weak aliases and `-fwrapv`/`-fno-strict-aliasing`
  semantics. Use GCC or Clang, not MSVC.

## Platform-specific code

| Place | What differs |
|---|---|
| `runtime/host_posix.c`, `runtime/host_win32.c` | The six functions of `runtime/host.h`. POSIX: `mmap`, `mprotect`, pthreads, `sigaction`, `clock_gettime`. Windows: `VirtualAlloc` (reserve, then commit), `CreateThread` with the stack size as a reservation, a vectored exception handler for faults in guest memory plus an unhandled-exception filter for the rest, `QueryPerformanceCounter`, a high-resolution waitable timer for sleeping. The Makefile builds one of the two. |
| `gen/imagedata.S` (written by `tools/recomp.py`) | Picks the section and symbol name for ELF, COFF and Mach-O with the preprocessor, so `gen/` does not depend on the system that ran the recompiler. |
| `gen/files.mk` | Written with `/` and LF on every host; make cannot match `gen\code_000.c` against `$(GEN)/%.c`. |
| `runtime/dos.c` | MinGW-w64 has `open`/`opendir`/`strcasecmp`; `mkdir` takes no mode there (a macro drops it), and `localtime_r` needs `-D_POSIX_THREAD_SAFE_FUNCTIONS` (set by the Makefile). |
| `runtime/discord.c` | A small connection layer: a Unix domain socket `discord-ipc-N` in `$XDG_RUNTIME_DIR`, `$TMPDIR` or `/tmp`, or on Windows the named pipe `\\.\pipe\discord-ipc-N` (`CreateFile`, `ReadFile`, `WriteFile`, `PeekNamedPipe` in place of `poll`). Pipe names cannot contain `\`, so on Windows `S2R_DISCORD_DIR` is a prefix for the pipe name, not a folder. |
| `runtime/music.c` | SoundFonts are looked for in the game directory, in `soundfonts/` next to the program (all systems; `make soundfont` puts it there on Windows), then in the XDG locations. |
| `Makefile` | Windows is recognised by the compiler's target (`$(CC) -dumpmachine` contains `mingw`), not by `$(OS)`, which an MSYS2 login shell may not pass on. There it builds `host_win32.c`, links without `-lpthread`, names the program `resettlered.exe`, copies `SDL3.dll` into `build/` and makes the venv with `--system-site-packages`. |

The input queue uses an `SDL_Mutex` and the rest goes through SDL3
(windows, rendering, input, audio, the data and Pictures folders), which
covers all three platforms. `platform_sdl.c` runs the event loop on the
main thread, which macOS requires.

## Windows with MSYS2

1. Install MSYS2 (`winget install MSYS2.MSYS2`) and open the UCRT64 shell.
2. `pacman -S make diffutils git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-python mingw-w64-ucrt-x86_64-python-capstone`
3. `make -j GAME=/c/Games/Siedler2` and run the checks from
   [development.md](development.md#before-committing).

`diffutils` brings `cmp`, which the Makefile uses to rewrite stamp files
only when they change; without `git` the main menu shows the revision
`dev`. Capstone comes from pacman because pip finds no wheel for MSYS2's
Python and would need CMake to compile it.

MSYS2's `pkg-config --libs sdl3` adds `-mwindows`, so the program is a
GUI program: no console window opens. Started from an MSYS2 shell it
still logs there, because the shell hands it a pipe; started from
Explorer or a shortcut the log goes nowhere, and a fatal error vanishes
without a message. Writing the log to a file in the data folder (or
showing fatal errors with `SDL_ShowSimpleMessageBox`) would fix that.

Not tried on Windows yet: the English and GOG builds, `tools/dsmaps.py`
with a cartridge image, a General MIDI SoundFont, and fullscreen with
Alt+Enter.

## macOS

1. Install the Xcode command line tools and Homebrew, then
   `brew install sdl3 python pkgconf make`. Apple's make is 3.81; use
   `gmake` from Homebrew.
2. On Apple Silicon, either build for x86-64 and run under Rosetta 2
   (`CFLAGS="-arch x86_64"`, an x86-64 SDL3), where `long double` is
   80-bit, or convert in `FLD80`/`FST80` for a native arm64 build.
3. `gmake GAME=~/Games/Siedler2`.

`host_posix.c` asks `mmap` for the address as a hint on macOS (there is no
`MAP_FIXED_NOREPLACE`) and fails if it gets another one; that has not been
tried there yet. `discord.c` already looks in `$TMPDIR`, where Discord
keeps its socket on macOS.
