---
name: project-ts2ge-recomp
description: "ReSettlered (repo directory ts2ge-recomp): static recompiler for Settlers II Gold (S2.EXE, DOS4GW LE) to native code; hard constraints"
metadata:
  type: project
---

Goal: a static recompiler for "Die Siedler II Gold Edition" v1.51 German, played natively on Linux first, Windows and macOS later. S2.EXE is a Watcom C++32 DOS/4GW LE binary, sha256 9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392.

**Hard requirement:** no DOSBox and no DOS emulation of any kind. Game code is recompiled to C; OS and hardware services (int 21h/31h/10h/33h, VGA ports) are answered by a native runtime on SDL.

**Distribution:** the repo ships only the recompiler and the runtime. Game files (orig/) and everything generated from them (gen/, build/) are gitignored; every player supplies their own copy.

**License:** GPL-3.0-or-later (LICENSE, chosen 2026-12-04). Third-party code keeps its own: SDL3 headers zlib, TinySoundFont MIT, Nuked OPL3 LGPL-2.1-or-later.

**How to apply:** never commit game-derived data; the runtime loads the player's S2.EXE itself and the config is picked by its hash. Commit only when the owner asks.

The owner writes German or English; answer in the same language. See [[ts2ge-architecture]].

A second copy of the game with another S2.EXE (sha256 38ad44d1…7613) needs its own config/<version>.json once the first version is done.
