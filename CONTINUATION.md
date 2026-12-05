# Continuation

Handoff from the macOS session (2026-12-05) to the Linux machine. Delete
this file once its content lives in `docs/launcher.md` and
`.claude/memory/`, or once the work below is done.

## How to work with the owner

- Talk German with the owner (they write German or English); code, docs
  and commits are English.
- No em or en dashes anywhere. No AI trailers in commits (no
  `Co-Authored-By`, no "Generated with").
- Load the `antislop` and `antislop-copywriting` skills (mode DURING)
  before writing code or docs. Comments say why, not what.
- Docs, `README.md`, `CLAUDE.md` and `.claude/memory/` change in the
  same commit as the code. After editing `.claude/memory/`, copy it to
  `~/.claude/projects/<path>/memory/`.
- Never commit game files or anything derived from them (`orig*`, `gen/`,
  `build/`).
- Headless test runs use `--user-dir` in a scratch folder; Discord only
  through `S2R_DISCORD_DIR` and `tests/discord-standin.py`.
- The owner allowed commit and push for the launcher work. Only branch
  `main`. The git history was rewritten once on purpose (dates and
  trailers); never rewrite it again.
- The safety check blocks `rm -rf $VAR`: use fresh folders instead.

## State

Pushed on `main`:

| Commit | What |
|---|---|
| `7a23e78` | Native macOS ARM64 build |
| `98e416a` | Launcher steps 1 and 2: `GameModule`, `fpreg`, `make tcc` builds `build/resettlered-tcc`, which compiles `gen/` and the patches with libtcc at start |
| `a4dc208` | Launcher step 3: the recompiler in C (`recomp/`, Capstone 5.0.7 in `third_party/capstone`), byte for byte identical to `tools/recomp.py` for the German 1.51; the Makefile uses it, no venv needed for the build |

The plan and the decisions are in `docs/launcher.md` (release ships the
runtime, the recompiler, libtcc, launcher and patches, never game code;
`S2.EXE` is translated on the player's machine; TinyCC; unsigned zips;
Linux is the main target; own UI in C on SDL3; game files are copied
into the data folder).

Tested on the Mac with the German 1.51 only: every test script passes
with `build/resettlered-tcc`. TinyCC code runs about 2x slower than
clang -O2 (3.4 ms per frame at 1080p, 4.5 ms at 4K), compiling `gen/`
takes 0.2 s.

## Next on Linux

Done on Linux (2026-12-05): the normal build with the C recompiler, and
the TinyCC variant with every test script and a `--wav` run. TinyCC
needed `lib/libtcc1.c` on x86-64 (`__floatundidf`, `__fixxfdi`); the
constructors run as they are. `make recomp-check` reported identical
for the German, English and GOG 1.51, so the Python recompiler, `make
recomp-check` and the venv are gone; `tools/le.py` stays for
`addrmap.py`.

4. Done: `tools/pngtoc.c` replaces `pngtoc.py`; the build runs no Python.
5. Step 4, the launcher:
   - First-start wizard: SDL3 folder dialog for the game files and the
     optional DS cartridge image. Done without the interface: version by
     SHA-256 and the copy into the data folder (`--install`,
     `runtime/install.c`).
   - Done: recompiler and TinyCC in the same program. The translation
     runs in a child process of the program (`--translate`), see
     `docs/launcher.md` step 4 for why.
   - Done: log file (`resettlered.log` in the data folder) and an error
     window for fatal errors. The window was not looked at yet: run a
     windowed build against a folder with a wrong `S2.EXE` to see it.
   - Done: DS maps in C (`--ds-maps`, `runtime/dsmaps.c`).
   - Done: the launcher window, stage 1 (`runtime/launcher.c`, `ui.c`):
     first start, main page, the game as a child process; the page the
     game drew is gone. Not tried: the system's dialogs and opening the
     log (need a desktop), Windows and macOS.
   - Done: the window in the look of the game's menus with the pages
     Karten, Einstellungen and Werkzeuge, error windows with OK, the
     original-or-ReSettlered II tick of the first start, map import into
     "Eigene", the log setting (docs/launcher.md step 4).
   - Done: the Windows installer in German and English with pictures in
     the launcher's look (docs/launcher.md step 5).
   - Open: the game heap at 2560x1440 (not reproducible on Linux; the
     log at "detailed" and the copied `HEAP.LOG` from Windows should
     tell); dragging the board with the right button (decided: on with
     the ReSettlered II improvements) and diagonal right-drag in Windows
     fullscreen; updates; translating the map editor `S2EDIT.EXE`
     (planned after the updates); the unofficial patch (docs/roadmap.md).
   - Configs, headers and patches embedded in the program.
6. Step 5 is built: `.github/workflows/build.yml` and `tools/package.sh`
   (AppImage, DMG, Windows installer and zip; nightly artifacts on
   `main`, releases on tags `v*`). Open: try the DMG on the Mac and the
   installer on Windows, where the TinyCC program has never run.
7. Owner's wishes after trying the launcher page: no command line for
   players ever, a more comprehensive launcher (DS ROM import and the
   rest), probably a standalone launcher window instead of the page in
   the game (no music there). Recommended: one program, the launcher
   window first, the game as its child process, the launcher acting on
   the game's exit codes like `SIEDLER2.EXE` did (2 intro, 3 probably
   the credits video). The owner approved all of it (2026-12-05); the
   plan is in `docs/launcher.md`, Decisions.
   Stage 1 is done, see step 4 in `docs/launcher.md`. The owner also
   asked whether the Makefile needs a rework: yes, together with the
   packages: `make` without `GAME` should build the player program and
   the build with linked-in `gen/` become a developer target.
8. Game errors now unwind into the game's own handlers (config `setjmp`,
   docs/game-notes.md "Errors and exit codes"). The launcher window
   starts the game again on exit 2 and 3 and shows the game's error
   lines after an outer-loop error. Open: `--install` should copy `VIDEO`
   once there is a Smacker player.

Also not yet tried: the TinyCC variant on Windows (PE: `tcc_add_symbol`
through imports, the constructor table may differ), fullscreen on the
Mac, the real Discord client on the Mac, the English and GOG builds on
the Mac.
