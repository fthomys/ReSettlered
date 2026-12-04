# Roadmap

What is open, roughly in the order the owner asked for it.

## Requested

- **Scale.** Play on a large screen without everything getting small:
  the game renders at a lower resolution (for example 1920x1080 on a
  3840x2160 screen) and the window shows it scaled up. Scaling already
  happens (nearest neighbour, letterboxed); missing are a way to choose a
  scale instead of a resolution (`--scale`, entries like "200%" in the
  resolution menu) and integer scaling so pixels stay even.
- **Borderless fullscreen.** Alt+Enter already switches to borderless
  fullscreen at the desktop resolution. Missing: a start option and
  remembering the choice.
- **Camera zoom with the mouse wheel**, as in later Settlers games. The
  game draws the landscape and its figures at a fixed size. Two routes:
  1. Change the game's resolution on the fly and scale the output; this
     zooms the whole screen including windows. Needs the game to rebuild
     its screen during a running game, which it does when the resolution
     setting changes; to be checked.
  2. Zoom only the map: let the landscape renderer draw into a smaller
     buffer and scale that into the map area before the windows are
     drawn on top. Needs the renderer's entry points and its target
     buffer; more reverse engineering, better result.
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
