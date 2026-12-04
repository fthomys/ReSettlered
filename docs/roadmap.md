# Roadmap

What is open, roughly in the order the owner asked for it.

## Requested

- **Scale** and **borderless fullscreen**: done. The resolution menu offers
  the screen at 100% to 300%, scaled with SDL's pixel art mode;
  `--fullscreen`/`--window`, Alt+Enter remembered in `settings.ini`.
- **Camera zoom**: done, 100% to 600% with the wheel, map only.
- **Name and main menu line**: done. The project is called ReSettlered;
  `patches/s2/name.c` adds "ReSettlered - Linux x86-64 - <git
  revision>" flush left above the copyright line of the main menu. Binary
  `build/resettlered`, settings in `~/.local/share/ReSettlered/`.
- **ReSettlered page**: done. Options has a "ReSettlered" button that
  opens a page in the game's style with game speed, fullscreen, sharp or
  smooth scaling, keyboard scrolling and its speed, middle-button dragging,
  wheel zoom, the music synthesizer and a key overview
  (`patches/s2/options.c`, `menu.c`).
- **Game speed**: done, 1x/2x/4x with V or on the page (`speed.c`).
- **Camera**: done, smooth scrolling with the arrows and W, A, S, D, and
  dragging with the middle button (`camera.c`).
- **Observation window zoom (bug)**: fixed. The observation window
  ("Beobachtungsfenster") is another map view, which `zoom.c` enlarged on
  top of the game's own magnification. Only the game window's map view is
  zoomed now (`tests/scripts/observation-window.txt`).
- **Other game versions**: done. The English (UK) 1.51 and GOG's English
  (US) 1.51 run with every feature (`config/s2_v151_en.json`,
  `s2_v151_gog.json`). The patches are shared (`patches/s2/`) and take
  their addresses from one table per version; `tools/addrmap.py` made the
  English and GOG tables from the German one. Builds for each version
  live side by side (`GEN=gen/en BUILD=build/en`), and a binary refuses
  another version's game directory.
- **German and English texts**: done. The ReSettlered pages and the added
  resolution buttons follow the game's language (`LANGUAGE` in the
  address table), from one UTF-8 file per language (`patches/s2/lang_de.c`,
  `lang_en.c`), with English as the fallback.
- **Ships and harbours in free games** (analysis done, see
  [game-notes.md](game-notes.md#seafaring); implementation next, after
  the owner's decisions below). Three things keep seafaring out of a free
  game: free maps have no harbour sites, the ship graphics are loaded only
  in the Roman campaign, and the shipyard's ships/boats button appears only
  there. Plan:
  1. Load the ship graphics in every game type (wrap 0x416518).
  2. Show the shipyard's button in every game type (run the building
     window 0x45633b with the game type reading 1; it checks the type only
     for that button).
  3. Give free maps harbour sites at load: castle sites next to open water,
     spread out and capped at what the campaign maps have, unless the map
     brings its own (maps from other editors may). The game checks the
     coast itself before offering a harbour.
  4. A switch on the ReSettlered page.

  Open before step 3: the limits the README hints at (how many seas and
  harbours the game's tables hold), so generated sites cannot overflow
  them; and a longer test with a harbour, ships and an expedition.
- **Saves and settings outside the game folder** (asked for; after the
  ships). The game writes its saved games, `RES.DAT` and `S2R_RES.TXT`
  into `SAVE\` of the game directory. They should go to the player's data
  folder instead: `~/.local/share/ReSettlered`
  on Linux, Application Support on macOS, the matching folder on Windows,
  one subfolder per game version. `dos.c` would map `SAVE\` there and fill
  it from the game's own `SAVE\` (or GOG's `__support/save/SAVE`) on the
  first start, which also removes the copying step for GOG.
- **Gameplay mods** that can be switched on on the ReSettlered page; the
  original rules stay the default.
- **Fixes for known bugs of 1.51**, once they are collected.
- **Discord presence** (agreed; application ID 1578418827870347360, from
  the owner's Discord developer portal): shows ReSettlered as the
  game being played, switchable on the ReSettlered page. Discord's local
  IPC is a socket (`$XDG_RUNTIME_DIR/discord-ipc-0`, a named pipe on
  Windows) speaking small JSON frames, so no SDK is needed; without Discord
  the runtime tries again now and then and stays silent. It shows main
  menu or game, free game or campaign, and the game time, later the map
  name and statistics that change during play; not the speed. The picture
  is a ReSettlered logo of our own (the game's logo belongs to Blue Byte),
  in the medieval style of the game's "II" with an R.
- **Icon.** A Settlers II icon in the title bar and the task bar. On Wayland
  the task bar icon comes from a `.desktop` file matching the app ID
  (`SDL_HINT_APP_ID`); the picture has to come from the player's game files
  (not committed), e.g. extracted at first start.
- **UI scale** (later). Windows and menus bigger without losing map
  detail. Today the only way is a lower resolution (the 100% to 300%
  entries), which scales the map too. A real UI scale would run the game at the lower
  resolution and let the map view render at the full one, composited at
  presentation time.
- **Launcher.** Players who download a release should not need make or a
  terminal: a small program that asks for the game directory, builds or
  runs ReSettlered for it and remembers the choice.
- **Windows and macOS builds**, see [porting.md](porting.md).

## Known gaps

- C++ exceptions that unwind into a `catch` block are not supported. The
  only known case is the game running out of heap, which the large
  `HEAP_MAX_SIZE` avoids.
- The AdLib Gold music driver (ADLIBG.MDI) is not recompiled: it needs the
  card's control chip. That setting plays General MIDI instead.
- Split screen (`msk*_2l`, `msk*_2r` masks) at custom resolutions is
  untested.
- The map editor (`S2EDIT.EXE`) is not supported.
