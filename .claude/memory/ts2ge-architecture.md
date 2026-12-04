---
name: ts2ge-architecture
description: "State of ts2ge-recomp, the non-obvious decisions behind it, and what is next; details live in docs/ of the repo"
metadata:
  type: project
---

State 2026-12-04: S2.EXE 1.51 runs natively on Linux x86-64: menus, free game, mouse and keyboard, sound effects, music (FM through the recompiled Miles drivers + Nuked OPL3, or General MIDI through TinySoundFont), resolutions up to 3840x2160 chosen in the game's own menu with the map frame fitted, mods. Commits: ef8a8ec (initial), f2040fd (mods + frame); later work stays uncommitted until the owner asks.

The repo's docs/ hold the full picture: architecture.md, development.md, game-notes.md (all known addresses of 1.51), porting.md, roadmap.md. Read them before changing a subsystem; update game-notes.md with every new finding.

Non-obvious decisions:
- Image relocated +0x400000 so the low 1 MB stays free for DOS-style buffers and the VGA window.
- Shadow return-address stack: CALL/RET mismatch means continuation (push/ret jumps, int386 stubs, retf to magic ISR addresses 0xFFFF0000+) or unwinding (C++ exceptions, longjmp). Unwinding into a catch block is not supported; the big HEAP_MAX_SIZE avoids the only known case (out of heap).
- Only functions that load DS/SS get segment bases on implicit accesses.
- Game functions are f_X_orig with weak alias f_X, so mods/patches replace them at link time (no measurable cost). Version-specific fixes live in patches/<version>/ (config "patches"), never in runtime/.
- Frame pacing: bank switch back to 0 = frame done, present + cap 60 fps.
- Mouse: absolute sync through the game pointer (mouse_xy) without buttons; host deltas while a button is held (game pins its pointer); SDL relative mode during right-drag; --scroll-speed 33 = 1:1.
- Sound: DIG and GM are native; FM runs the original 16-bit drivers recompiled (mode16) and talks to opl.c; ADLIBG left out (AdLib Gold control chip).
- Resolutions: mode 0x107 (index 3, which the game supports but never offered) is the custom slot; runtime_imm makes the game's size table read video_custom_w/h; patches/s2_v151/resolution.c adds menu buttons (item IDs 0x3a00+), saves SAVE\S2R_RES.TXT next to the game's RES.DAT digit. Heap sized for 3840x2160 always because the size can change at run time. --res only overrides for one run.
- Frame: game has mask pictures only for 4 sizes and 16-bit row offsets (64 KB cap); patches/s2_v151/frame.c builds fitted masks and replaces the row lookup 0x4875dc.

Testing: headless runs with --shots/--script (tests/scripts/), screenshots viewed with Read; --wav for audio. Clicking settings in scripts changes SAVE\ files, so use a copy of the game dir for that. The owner may run the game while tests run and change its settings.

Next, in order: scale (the game at a lower internal resolution, scaled up; menu entries like 200%), borderless fullscreen as a remembered start option (Alt+Enter already switches to borderless desktop fullscreen), camera zoom with the mouse wheel (either changing the resolution on the fly or a zoom of the map view alone, which needs reverse engineering of the landscape renderer). Later: Windows/macOS ports (docs/porting.md), a config for a second game version.
