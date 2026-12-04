---
name: ts2ge-architecture
description: "State of ReSettlered, the non-obvious decisions behind it, and what is next; details live in docs/ of the repo"
metadata:
  type: project
---

State 2026-12-04: S2.EXE 1.51 runs natively on Linux x86-64: menus, free game, mouse/keyboard, sound effects, music (FM via recompiled Miles drivers + Nuked OPL3, or GM via TinySoundFont), resolutions chosen in the game's own menu (screen at 100-300% when the desktop size is known), map frame fitted to any size, borderless fullscreen (--fullscreen/--window, Alt+Enter remembered), map zoom 100-600% with the mouse wheel, mods, the name ReSettlered on the main menu. All of it is committed and pushed to the private GitHub repo fthomys/ReSettlered (branch main, remote origin over ssh). Commit only when the owner asks.

The repo's docs/ hold the full picture: architecture.md, development.md, game-notes.md (all known addresses of 1.51), porting.md, roadmap.md. Read them before changing a subsystem; update game-notes.md with every new finding.

Non-obvious decisions:
- Image relocated +0x400000 so the low 1 MB stays free for DOS-style buffers and the VGA window.
- Shadow return-address stack: CALL/RET mismatch means continuation (push/ret jumps, int386 stubs, retf to magic ISR addresses 0xFFFF0000+) or unwinding (C++ exceptions, longjmp). Unwinding into a catch block is not supported; the big HEAP_MAX_SIZE avoids the only known case (out of heap).
- Only functions that load DS/SS get segment bases on implicit accesses.
- Game functions are f_X_orig with weak alias f_X, so mods/patches replace them at link time (no measurable cost). Version-specific fixes live in patches/<version>/ (config "patches"), never in runtime/.
- Frame pacing: bank switch back to 0 = frame done, present + cap 60 fps.
- Mouse: absolute sync through the game pointer (mouse_xy) without buttons; host deltas while a button is held (game pins its pointer); SDL relative mode during right-drag; --scroll-speed 33 = 1:1.
- Sound: DIG and GM are native; FM runs the original 16-bit drivers recompiled (mode16) and talks to opl.c; ADLIBG left out (AdLib Gold control chip).
- Resolutions: mode 0x107 (index 3, which the game supports but never offered) is the custom slot; runtime_imm makes the game's size table read video_custom_w/h; patches/s2_v151/resolution.c adds menu buttons (item IDs 0x3a00+), saves SAVE\S2R_RES.TXT next to the game's RES.DAT digit. Heap sized for 3840x2160 always because the size can change at run time. --res only overrides for one run. A percent entry means the whole game drawn at screen/percent and scaled up, map included.
- Frame: game has mask pictures only for 4 sizes and 16-bit row offsets (64 KB cap); patches/s2_v151/frame.c builds fitted masks and replaces the row lookup 0x4875dc.
- Zoom: map view renders into its own 8-bit buffer (window +0x1b bitmap, data obj +9); patches/s2_v151/zoom.c enlarges it in place after renderer 0x477388 and restores the unzoomed copy before the next render; event handler 0x448cd0 gets the event in ECX (not EDX), types 1/2/8 have screen coords at +0x11/+0x13; right-drag slowed via input_drag_percent; level kept in settings.ini. Zooming out below 100% is impossible this way (the game renders only the view).
- Name: patches/s2_v151/name.c adds "ReSettlered - Linux - <git rev>" flush left above the copyright line of the main menu (page builder 0x45f8da, page 1; text widgets centre their text, so the widget is as wide as its text). The Makefile writes build/version.h only when the revision changes ("+" = built with uncommitted changes). Binary build/resettlered, window title "Die Siedler II (WxH) - ReSettlered". The local directory stays ts2ge-recomp because Claude Code's project memory is keyed by the path.
- Runtime prefs: runtime/settings.c, settings.ini in SDL_GetPrefPath("", "ReSettlered") (= ~/.local/share/ReSettlered/), not used headless. S2R_DESKTOP=WxH pretends a screen size in headless tests.

Testing: headless runs with --shots/--script (tests/scripts/), screenshots viewed with Read; --wav for audio. Clicking settings in scripts changes SAVE\ files, so use a copy of the game dir for that. The owner may run the game while tests run and change its settings.

Next, in order:
1. UI scale: windows and menus bigger while the map keeps full detail. Idea: the game runs at the lower resolution, the map view renders at the full one and is composited at presentation.
2. Window and task bar icon: a Settlers II picture instead of the Wayland default; needs SDL_HINT_APP_ID, a .desktop file and an icon taken from the player's game files (not committed); SDL_SetWindowIcon for the title bar.
3. Further features from the ideas list, as the owner picks them (the goal is a definitive edition of the game).
Later: a launcher so players who download a release can point it at their game and play; Windows/macOS ports (docs/porting.md); a config for the second game version.
