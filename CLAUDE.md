# ReSettlered

Static recompiler for Die Siedler II Gold (German 1.51, `S2.EXE`, Watcom
C++ under DOS/4GW): the game's x86 code is translated to C before the build
and linked with a native SDL3 runtime. Start with `docs/README.md`.

@.claude/memory/MEMORY.md

The files linked there are the project memory carried between machines
(`.claude/memory/`). Claude Code's own memory for this checkout lives under
`~/.claude/projects/<path>/memory/`; on a new machine, copy
`.claude/memory/*` there, and copy back what changed before committing.

## Rules

- No DOSBox and no DOS emulation of any kind. Game code is recompiled; DOS,
  DOS/4GW, BIOS and hardware services are native C in `runtime/`.
- Never commit game files or anything derived from them: `orig/`, `gen/`,
  `build/`, `*.EXE`, `*.DAT` and the rest in `.gitignore`. Every player
  supplies their own copy. Game directories inside the checkout are named
  `orig*` so git ignores them.
- Commit only when the owner asks. Commit messages describe the change.
- Answer in the owner's language (German or English).
- Before writing code, comments or docs, load the `antislop` and
  `antislop-copywriting` skills (mode DURING) if you have them. Comments
  explain why, not what. No em dashes anywhere.
- Game-specific addresses go into `config/<version>.json` or
  `patches/<version>/`, never into `runtime/`. New findings about the game
  go into `docs/game-notes.md`.
- Keep `docs/`, `README.md`, this file and `.claude/` up to date with
  every change, in the same commit as the change: new features, options,
  files, findings, decisions and the state in `.claude/memory/`. A change
  is not done while they describe the old state.

## Commands

```
make GAME=orig                     # recompile (when tools/config change) and build
make run GAME=orig
build/resettlered -g orig --headless --nosound --shots /tmp/s \
    --script tests/scripts/free-game.txt          # headless check with screenshots
tools/peek.py 0x5fd7cc 40 --width 20               # bytes of the image at a guest address
```

The game directory used for testing is `orig/` (ignored by git). Scripts
that click settings change files in `orig/SAVE/`; use a copy of the game
directory for those. Look at screenshots before calling a visual change
done.
