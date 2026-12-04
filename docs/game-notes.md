# Notes on the game (German version 1.51)

What is known about `S2.EXE` with sha256
`9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392`.
Addresses are after relocation by 0x400000, as in `gen/code_*.c`,
`config/s2_v151.json` and `tools/peek.py`. Another executable has other
addresses; the findings carry over, the numbers do not.

## Conventions of the code

- Watcom C++ with the register calling convention: arguments in EAX,
  EDX, EBX, ECX, then on the stack; result in EAX. Functions with fixed
  stack arguments remove them (`ret n`); printf-style ones leave that to
  the caller (`add esp, n`).
- Most functions save the registers they use, but not every argument
  register. Replacements should change only EAX.
- Objects start with a vtable pointer. Virtual calls look like
  `mov edi, [eax]; call [edi + n]`.
- `[0x616d4c]` heads a chain of records on the stack that the C++
  exception code walks; functions that construct objects link a local
  record into it on entry and restore the old head on exit.

## Startup and memory

| Address | What |
|---|---|
| 0x493c5c | Entry point |
| 0x4a888a | 256 `int386` stubs, 3 bytes each (`extra_entry_ranges`): Watcom calls them with `push stub; ret` |
| 0x4a9064 | Float formatting helper, only referenced as `mov edx, imm` (`extra_entries`) |
| 0x616d31 | Heap size in bytes, as `HEAP_MAX_SIZE` gave it |

The game sizes its heap from the `HEAP_MAX_SIZE=` command line argument
(default 11 MB). Screen buffers come out of that heap. Running out throws a
C++ exception into a `catch` in `main`, which the runtime cannot unwind
into yet, so the runtime passes a heap for 3840x2160.

## Screen modes and the resolution menu

| Address | What |
|---|---|
| 0x60126c | Word: chosen index 0-3, saved as one digit in `SAVE\RES.DAT` |
| 0x410424 | Startup: reads the digit, then clamps with 0x4236f4 |
| 0x4236f4 | Highest index the memory allows: 0 up to 6 MB, 1 up to 6.5 MB, else 2. Never 3. |
| 0x413daa | Switches the display: index → VESA mode 0x101, 0x103, 0x105, 0x107 (jump table 0x413d9a) |
| 0x490b66 | Sets up the screen object in EAX for the mode in DX and makes it current (`[0x618a0c]`) |
| 0x490c75 | Sets the VESA mode in DX for the screen object in EAX |
| 0x490cfc | Mode → screen size. The 0x107 entry (`push 0x400` at 0x490d35, `mov ecx, 0x500` at 0x490d3a) reads `video_custom_h/w` through `runtime_imm`. |
| `[0x618a0c]` | Screen object: int16 width at +4, height at +6 |

The menu "Optionen > Bildschirm-Auflösung im Spiel":

| Address | What |
|---|---|
| 0x5fd7cc | Button descriptors, 20 bytes each: x, y, w, h (int16), text ID (int32), style (int16, 3 green, 1 red), item ID (int16), help text ID (int32). Entries: 640, 800, 1024, then "Zurück". |
| 0x460cb3 | Builds the page from those four descriptors: `0x47fba4(0x23)` allocates, `0x44e258(this, descriptor)` constructs, `0x46101f(page, widget)` adds. Then it disables the buttons above the 0x4236f4 limit and prints the memory line. |
| 0x45ee7a | Menu event handler: item ID in BX, `ret 4`. IDs are looked up in a word list at 0x45ed7a (43 entries), with the jump table at 0x45edce. |
| 0x2db6-0x2db9 | Resolution items for index 0-3 (0x2db9 has no button in the game). The case at 0x45f29c stores the index, writes `SAVE\RES.DAT` and returns to the options page (`0x461338(page, 4)`). |
| 0x2dba | "Zurück" |
| 0x4508a8 | Text by ID in EAX; the high word picks the text table (`[0x601276]`, `[0x60127a]`, `[0x60127e]`) |
| 0xd4-0xd7 | Texts "640*480 Pixel" to "1280*1024 Pixel" in `DATA\TXT\ONGAME.GER` |
| 0x188 | Format of the line "... Bytes alloziert. Maximale Auflösung: %s" |

`patches/s2_v151/resolution.c` adds buttons with item IDs from 0x3a00
(unused by the game) and maps them to item 0x2db9.

## Menu pages

| Address | What |
|---|---|
| 0x45f8da | Builds a menu page (EAX page). The page number is the word at page +0xc8; jump table 0x45f8ae, 11 entries. Page 1 is the main menu (case 0x45fa3d). |
| 0x47fc90 | Fills a rectangle at EAX: int16 x (EDX), y (EBX), w (ECX), h (stack), `ret 4` |
| 0x47fba4 | Allocates EAX bytes for a widget; text widgets take 0x1a |
| 0x44f720 | Text widget from a text ID: EAX this, EDX rectangle, EBX text ID, ECX style, one stack argument, `ret 4` |
| 0x44fa70 | Text widget from a string: same, EBX the string (copied) |
| 0x494b7c | Width in pixels of the string in EDX for the text context in EAX (font at +4) |
| 0x46101f | Adds the widget in EDX to the page in EAX |
| 0x460fab | Adds buttons from EDX descriptors at EBX (main menu: 9 at 0x5fd6f0) |

On the main menu, text 0x163 ("© BlueByte 1997 - Deutsch - V1.51") is a
text widget at x 0, y 460, 270 wide, style 0. Text 0x164 ("Datiert am:
%s - %s") is formatted with the build time and date at 0x571045 and
0x57104e and shown at x 420. Text widgets centre their text in the
rectangle (draw method 0x44fb50); the width comes from 0x494b7c, which
adds up the glyph widths of the style's font (style table 0x5fc702, 34
bytes per style, font number first; fonts at 0x618b2c).
`patches/s2_v151/name.c` adds "ReSettlered - Linux - <revision>" at y 440
with a rectangle exactly as wide as the text, starting where the copyright
text starts.

## The frame around the map

| Address | What |
|---|---|
| 0x491732 | Sets the picture size index `[0x618b20]` from the screen width (640, 800, 1024, 1280 → 0-3; any other width leaves it alone) and loads the frame pieces |
| 0x5ff24e | Frame pieces, 17 bytes each: picture pointer (+0), x (+0xd), y (+0xf). 0-3 corner statues, 4 the toolbar, 5 and 6 vary with the size index and are taller than the screen minus the border, probably the split screen divider. |
| 0x5ff1b8 | Mask picture names, 10 bytes each: `msk_6_1`, `msk_6_2l`, `msk_6_2r`, `msk_8_*`, `msk10_*`, `msk12_1l`, `msk12_2l`, `msk12_2r`, then `msk12_1r` at 0x5ff230. `_1` is the single view, `_2l`/`_2r` split screen. The 1280 frame is two masks because of the 64 KB limit below. |
| `[0x618b18]` | The archive the pictures come from |
| 0x48efb5 | Picture by name: archive in EAX, name in EDX. Loaded pictures stay cached in the archive. |
| 0x48f043 | Releases a picture, found by pointer in the archive. Pointers it does not know are ignored. |
| 0x48b770 | Builds the map window's frame: loads the mask into `[window+0x9c]` (and the 1280 right half into `[window+0xa0]`) |
| 0x48c6e0 | Draws the window, the mask through vtable slot +0x2c |
| 0x48c69c | Window destructor, releases the mask |

Pictures of class vtable 0x5cbd14 are run-length coded:

- Picture object, 24 bytes: +0 vtable, +4/+6 position, +8/+10 width and
  height, +12 pointer to a data object.
- Data object (vtable 0x5e7960), 24 bytes: +4 length, +9 pointer to the
  data (`[this+9]` is what vtable slot +0x20 returns).
- Data: `height` 16-bit row offsets from the data start, then the rows.
  A row is (count of drawn pixels ≤ 254, the pixels, count of transparent
  pixels), repeated, ending with 0xFF where the next drawn count would be.
- 0x4875dc (vtable slot +0x28) finds a row through the offset table. The
  blitter 0x550081 then reads the following rows in sequence. Offsets are
  16 bits, which limits a picture to about 64 KB.

`patches/s2_v151/frame.c` builds masks for other sizes and replaces
0x4875dc for them with a 32-bit row table.

## The map view

| Address | What |
|---|---|
| 0x5b496c | Vtable of the map view window; slot +0x14 draws it, +0x20 handles its events |
| 0x448b58 | Draws the map view (EAX window): if the word at +0x39 is set, renders through 0x477388 and clears it; then draws some icons on the buffer; 0x48e43c copies it out |
| 0x477388 | Renders the landscape for a view object (EAX): 0x477611, then 0x47743a (0x477b48, then slots +0xc and +0x10 of the object at view+0x50) |
| 0x448cd0 | Map view events: EAX window, ECX event, BX type 1-9, `ret 4`. Types 1, 2 and 8 read the pointer's screen position at event +0x11/+0x13; 4 and 5 are the right button (drag scrolling). |
| 0x4494ac | Screen position → window position (subtracts the window's and its parent's position), then map position |

Window fields: +4 position and size (int16 x, y, w, h; 12, 12, W-24,
H-24), +0xc parent (the frame window), +0x1b the buffer's bitmap, +0x1f the
view object, +0x29/+0x2d scroll position in map pixels, +0x39 render flag.
The bitmap (vtable 0x589a64) has its size at +0x10/+0x12, the row length
at +0x18 and a pixel data object at +0x14 (vtable 0x5e7960, length at +4,
data pointer at +9): the map is rendered into its own 8-bit buffer of the
view's size.

`patches/s2_v151/zoom.c` enlarges part of that buffer after 0x477388 and
moves the event positions back.

## Input

| Address | What |
|---|---|
| 0x61784f | Mouse object; the pointer position (int16 x, y) is at +0x16 = 0x617865 (`mouse_xy`) |

The game's `int 33h` event handler moves the pointer one pixel per mickey
from SI/DI. Map scrolling with the right button moves about three times
the mickeys; `--scroll-speed 33` makes it 1:1.

## Rendering

| Address | What |
|---|---|
| 0x630084-0x636084 | Per-scanline table of the landscape renderer, sized for 1024 lines. The config moves it to a new object at 0x700000 with room for 4608 lines (`relocate`, scale 6). Splitting it at referenced addresses broke the renderer, so it moves as one piece. |

## Sound (Miles AIL 3.03)

AIL reads `DRIVERS\DIG.INI` and `DRIVERS\MDI.INI`, loads the named driver
into DOS memory and calls it with `int 66h` through DPMI 0300h. AX is the
function, BX the driver number.

Driver header (`AIL3DIG` / `AIL3MDI`): +0x2E service rate, +0x32 driver
number, +0x34 this ISR, +0x36 previous ISR (the `int 66h` chain), +0xBA
name. The code table at 0x10A lists the entry points the analysis seeds.

| Function | Meaning |
|---|---|
| 0x300 DRV_INIT, 0x301 DRV_GET_INFO, 0x302 DRV_SERVE, 0x303 DRV_PARSE_ENV, 0x304 DRV_VERIFY_IO, 0x305 DRV_INIT_DEV, 0x306 DRV_SHUTDOWN_DEV | Common. GET_INFO returns DX:AX = description table, CX:BX = state table. |
| 0x400-0x405 | Digital: hardware volume, start playback (CX rate, DX format: bit 0 16-bit, bit 1 stereo), stop, record |
| 0x500-0x506 | MIDI: volume, instrument manager, MIDI_XMIT (CX messages at state table + 0x100), timbre functions |

Digital state table: +0 and +4 far pointers to the two buffer halves, +8
`active_buffer`, toggled when a half is done, -1 when stopped. AIL's timer
routine refills the finished half.

Things the AIL code needs from the machine: selector 0x40 must point at the
BIOS data area, and BDA 0x463 must hold 0x3D4, because `AIL_delay` polls
the retrace bit through it. The mixer calls through a table at 0x4ad44c
that has null slots.

The FM drivers detect the chip by starting OPL timer 1 and polling the
status port about 200 times. `opl.c` advances its timer clock by a
microsecond per status read so that works on any host speed. ADLIBG.MDI
also probes the AdLib Gold's control chip, which is not modelled.
