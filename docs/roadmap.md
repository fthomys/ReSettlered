# Roadmap

What is open, roughly in the order the owner asked for it.

## Requested

- **Scale** and **borderless fullscreen**: done. The resolution menu offers
  the screen at 100% to 300%, scaled with SDL's pixel art mode;
  `--fullscreen`/`--window`, Alt+Enter remembered in `settings.ini`.
- **Camera zoom**: done, 100% to 600% with the wheel, map only.
- **Name and main menu line**: done. The project is called ReSettlered;
  `patches/s2_v151/name.c` adds "ReSettlered - Linux - <git revision>"
  flush left above the copyright line of the main menu. Binary `build/resettlered`, settings in
  `~/.local/share/ReSettlered/`.
- **UI scale.** Windows and menus bigger without losing map detail. Today
  the only way is a lower resolution (the 100% to 300% entries), which
  scales the map too. A real UI scale would run the game at the lower
  resolution and let the map view render at the full one, composited at
  presentation time.
- **Icon.** A Settlers II icon in the title bar and the task bar. On Wayland
  the task bar icon comes from a `.desktop` file matching the app ID
  (`SDL_HINT_APP_ID`); the picture has to come from the player's game files
  (not committed), e.g. extracted at first start.
- **Launcher.** Players who download a release should not need make or a
  terminal: a small program that asks for the game directory, builds or
  runs ReSettlered for it and remembers the choice.
- **Windows and macOS builds**, see [porting.md](porting.md).

## Known gaps

- The second game copy the owner has (another `S2.EXE`, sha256 starting
  `38ad44d1`) needs its own config; see
  [development.md](development.md#supporting-another-game-version).
- C++ exceptions that unwind into a `catch` block are not supported. The
  only known case is the game running out of heap, which the large
  `HEAP_MAX_SIZE` avoids.
- The AdLib Gold music driver (ADLIBG.MDI) is not recompiled: it needs the
  card's control chip. That setting plays General MIDI instead.
- Split screen (`msk*_2l`, `msk*_2r` masks) at custom resolutions is
  untested.
- The map editor (`S2EDIT.EXE`) is not supported.
