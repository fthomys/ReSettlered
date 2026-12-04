# Mods

A mod is a directory of C files in `mods/`. `make` compiles every mod it
finds there and links it into the game, so a mod can replace any function of
the recompiled game, or run code before and after it.

```
make GAME=/path/to/settlers2                  every directory in mods/
make GAME=/path/to/settlers2 MODS="a b"       only mods/a and mods/b
make GAME=/path/to/settlers2 MODS=            no mods
```

`examples/mods/` has a mod to start from:

```
cp -r examples/mods/video-log mods/
make GAME=/path/to/settlers2 run
```

It prints a line for every screen mode the game switches to.
`patches/s2/frame.c`, which fits the map frame to any screen size, is
a larger example: it replaces three game functions and builds a picture in
guest memory with `mod_alloc`.

## Game versions

Each build of the game has its functions and variables at its own
addresses: 0x490c75 in the German 1.51 is 0x490c45 in the English one. A
mod that writes addresses as digits works on one build only. To work on
every supported build, include `addr.h` and use its names, as
`examples/mods/video-log` does; `make` puts the table of the game being
built on the include path (`patches/s2/<version>/addr.h`). An address the
table lacks goes into every version's table; `tools/addrmap.py` finds it in
the other builds (see [docs/development.md](../docs/development.md#supporting-another-game-version)).
The addresses in the docs are the German 1.51's.

## Writing a mod

```c
#include "mod.h"

MOD("video-log", NULL);

MOD_REPLACE(00490c75)
{
    uint16_t mode = DX;
    MOD_ORIGINAL(00490c75);
    mod_log("video-log: VESA mode %#x", mode);
}
```

`MOD(name, init)` names the mod once. `init` is a `void init(void)`
function, or `NULL`. It runs after the game is loaded into memory and before
its first instruction, which is the place to change game data.

`MOD_REPLACE(address)` replaces the game function at that address. Write the
address as 8 hex digits without `0x`, as in the function names in
`gen/funcs.h`, or as a name from `addr.h` (see [Game versions](#game-versions)). The replacement has to return to the game in one of two ways:

| Macro | Effect |
|---|---|
| `MOD_ORIGINAL(address)` | runs the original function, which returns to the game's caller; C code after it still runs |
| `MOD_RETURN(n)` | returns to the caller without the original; `n` is the number of bytes of stack arguments the function removes, 0 for none |

Every call reaches the replacement: direct calls, calls through function
pointers and jumps from other functions.

## The game's conventions

The game is Watcom C code. Its functions take the first four arguments in
EAX, EDX, EBX and ECX, further ones on the stack, and return a value in EAX.
A function with a fixed number of stack arguments removes them itself; for
printf-style functions with a variable number the caller does (`add esp, n`
after the call in the disassembly). Read stack arguments on entry with
`MOD_STACK_ARG(i)`, where 0 is the first argument after the register
arguments. Callers rely on the registers a function leaves alone, so the
safest replacement changes only EAX and restores whatever else it uses.

`runtime/cpu.h` names the registers (`EAX`, `AX`, `AL`, ...) and accesses guest
memory: `RB`, `RW`, `RD` read 8, 16 and 32 bits at a guest address, `WB`,
`WW`, `WD` write them, and `MEM + address` is the host pointer to it.

`MOD_CALL(address)` calls a game function from a mod. Put the arguments into
registers first. Push stack arguments with `PUSH32`, last argument first,
and after a printf-style function remove them again with `ESP += 4 * count`.

`mod_alloc(size)` returns guest memory for objects a mod hands to the game,
such as a picture. It is never freed, and must not reach the game's own
`free`.

`mod_log` prints a line to the terminal. The runtime's `WARN` works too, and
`INFO`, which only shows with `-v`.

## Finding functions

`gen/code_*.c` is the recompiled game. Every function is named after its
address, and every instruction is kept above its C code as a comment, so
the disassembly and the code that runs are read side by side.
`gen/funcs.h` lists all functions.

Addresses belong to one executable: the one whose hash is in `config/`. A mod
written for it does not fit another version of the game.

## Limits

- Two mods cannot replace the same function; the link fails with "multiple
  definition of f_...". The fixes in `patches/` count as mods here.
- If the address names no game function, or has fewer than 8 digits, the
  game stops at startup and names the file and line.
- Mod code runs on the game's thread, like the game's own code, so it needs
  no locking.
