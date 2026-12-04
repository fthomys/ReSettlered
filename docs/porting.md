# Porting to Windows and macOS

Only Linux on x86-64 is tested. This page lists what ties the code to it
and what a port has to change. Estimate: one to two days per platform for
someone who can build and test there.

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

## What is platform-specific today

| Place | Linux specifics | Port |
|---|---|---|
| `runtime/host_posix.c` | `mmap`, `mprotect`, pthreads, `sigaction` for SIGSEGV/SIGBUS, `clock_gettime` | Already covers macOS. Windows needs `host_win32.c` with the six functions of `runtime/host.h`: `VirtualAlloc(MEM_RESERVE)` at the fixed base, `VirtualAlloc(MEM_COMMIT)`, `CreateThread` with a 256 MB stack, `AddVectoredExceptionHandler`, `QueryPerformanceCounter`, a high-resolution waitable timer for sleeping. |
| `gen/imagedata.S` (written by `tools/recomp.py`) | ELF: `.section .rodata`, `.section .note.GNU-stack`, symbol `image_data` | Mach-O: `.section __TEXT,__const`, symbol `_image_data`, no `.note.GNU-stack`. Windows x64 (COFF): `.section .rdata,"dr"`, symbol `image_data`, no `.note.GNU-stack`. Have `recomp.py` write the variant for the target, or generate `image.c` as a byte array (slower to compile). |
| `runtime/dos.c` | `open`/`read`/`lseek`/`ftruncate`, `opendir`/`readdir`, `mkdir(path, mode)`, `localtime_r`, `strcasecmp` | MinGW-w64 has most of these; `mkdir` takes one argument there, and `localtime_r` needs `_POSIX_THREAD_SAFE_FUNCTIONS` or `localtime_s`. `dos_to_host` builds paths with `/`, which Windows accepts. Case-insensitive file systems need no change. |
| `runtime/music.c` | `opendir` for finding a SoundFont, `$HOME/.local/share/soundfonts`, `/usr/share/soundfonts` | Add `%APPDATA%` and `~/Library/Application Support` style locations. |
| `runtime/input.c` | `pthread_mutex_t` for the event queue | Replace with `SDL_Mutex`, then it is portable. |
| `runtime/discord.c` | Unix domain socket `discord-ipc-N` in `$XDG_RUNTIME_DIR`, `$TMPDIR` or `/tmp` | macOS: the same in `$TMPDIR`, already covered. Windows: the named pipe `\\.\pipe\discord-ipc-N` with `CreateFile`, `ReadFile`, `WriteFile` and `PeekNamedPipe` in place of `poll`. |
| `runtime/main.c` | `_exit`, `strncasecmp` | Available in MinGW-w64 (`<unistd.h>`, `<strings.h>`) and macOS. |
| `Makefile` | stops on Windows; SDL3 from `pkg-config` or `/usr/lib*/libSDL3.so.0`; `.venv/bin/python` | MSYS2 provides `pkg-config sdl3`. A native Windows Python puts the venv interpreter in `.venv/Scripts/python.exe`. The binary is `resettlered.exe`. |

SDL3 already handles windows, rendering, input and audio on all three
platforms. `platform_sdl.c` runs the event loop on the main thread, which
macOS requires.

## Windows with MSYS2

1. Install MSYS2 and open the UCRT64 shell.
2. `pacman -S make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-python`
3. Write `runtime/host_win32.c`, let the Makefile pick it instead of
   `host_posix.c` when `$(OS)` is `Windows_NT`, and remove the `$(error)`.
4. Make `imagedata.S` COFF-compatible (see the table).
5. Fix the remaining compile errors in `dos.c` and `input.c`.
6. `make GAME=/c/Games/Siedler2` and run the checks from
   [development.md](development.md#before-committing).

Faults: Windows reports access violations through the vectored handler
with the address in `ExceptionInformation[1]`; pass it to the report
callback like the signal handler does.

## macOS

1. Install the Xcode command line tools and Homebrew, then
   `brew install sdl3 python pkgconf make`. Apple's make is 3.81; use
   `gmake` from Homebrew.
2. Make `imagedata.S` Mach-O compatible (see the table).
3. On Apple Silicon, either build for x86-64 and run under Rosetta 2
   (`CFLAGS="-arch x86_64"`, an x86-64 SDL3), where `long double` is
   80-bit, or convert in `FLD80`/`FST80` for a native arm64 build.
4. `gmake GAME=~/Games/Siedler2`.

`host_posix.c` asks `mmap` for the address as a hint on macOS (there is no
`MAP_FIXED_NOREPLACE`) and fails if it gets another one; that has not been
tried there yet.
