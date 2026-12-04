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
  `build/resettlered`, settings and saved games in the player's data
  folder (`~/.local/share/ReSettlered/` on Linux).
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
- **Ships and harbours in free games**: switchable on the ReSettlered
  page ("Seefahrt im freien Spiel", off by default; `seafaring.c`). The
  ship pictures are always loaded, the shipyard's ships/boats button shows
  on maps with harbour sites, and with the switch on a new free game gets
  generated harbour sites. Tested headless: sites appear and the harbour
  is offered at one. Not yet tested in play: building a harbour and ships,
  ships sailing between harbours, expeditions; the owner plays that.
- **ReSettlered maps**: done. `maps/` holds maps that come with
  ReSettlered (Korobo by the owner, 7 players, with harbour sites), and
  the map chooser lists them under a "ReSettlered" button (`maps.c`).
- **Maps from Die Siedler DS**: done. `tools/dsmaps.py` copies the 107
  free-game maps of the DS version (106 different ones, PC format, none
  in any PC version) from the player's cartridge image into the data
  folder, with 8.3 names and repaired headers; the map chooser lists them
  under "Siedler DS" (`maps.c`). Tested headless on all three versions
  with a European cartridge (AUZP); other regions are untried.
- **Saves and settings outside the game folder**: done. The game
  directory is only read; saved games, the game's settings and the files
  it rebuilds live in the player's data folder (SDL's pref path, a folder
  per version, `runtime/userdata.c`, config `user_data`), filled from the
  game's `SAVE` (or GOG's `__support/save/SAVE`) on the first start.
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
