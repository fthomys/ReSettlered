/* Game addresses of the German S2.EXE 1.51
 * (sha256 9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392).
 *
 * The patches in patches/s2/ use these names, so the same code runs on
 * every build of the game that has a table like this one. Functions are 8
 * hex digits without 0x, as MOD_REPLACE, MOD_ORIGINAL and MOD_CALL take
 * them; everything else is a guest address. Other builds get their table
 * from this one with tools/addrmap.py (see docs/development.md). The
 * addresses in comments and docs are the ones in this file. */
#ifndef S2R_ADDR_H
#define S2R_ADDR_H

/* Functions */
#define FN_RES_MAX          004236f4    /* highest resolution index the memory allows */
#define FN_GAME_KEY         00443ffc    /* game window key handler */
#define FN_MAP_DRAW         00448b58    /* draws a map view */
#define FN_MAP_EVENT        00448cd0    /* map view events */
#define FN_MAP_SCROLL       004491ac    /* scrolls a map view */
#define FN_BUTTON_NEW       0044e258    /* button from a descriptor */
#define FN_TEXT_NEW         0044fa70    /* text widget from a string */
#define FN_TEXT             004508a8    /* text by ID */
#define FN_MENU_EVENT       0045ee7a    /* menu page events */
#define FN_MENU_BUILD       0045f8da    /* builds a menu page */
#define FN_MENU_BUTTONS     00460fab    /* adds buttons from descriptors */
#define FN_MENU_ADD         0046101f    /* adds a widget to a page */
#define FN_MENU_BACKGROUND  004610a9    /* loads a page's background */
#define FN_MENU_SHOW        00461338    /* switches a page to another number */
#define FN_RENDER_MAP       00477388    /* renders the landscape of a view */
#define FN_WIDGET_ALLOC     0047fba4    /* memory for a widget */
#define FN_WINDOW_QUEUE     00486f40    /* hands a window's event queue on */
#define FN_MASK_ROW         004875dc    /* row lookup of run-length bitmaps */
#define FN_PICTURE          0048efb5    /* picture by name from an archive */
#define FN_SET_VIDEO_MODE   00490c75    /* sets the VESA mode in DX (examples/mods/video-log) */
#define FN_FRAME_PICTURES   00491732    /* picks the frame pictures for the screen */
#define FN_TEXT_WIDTH       00494b7c    /* width of a string in a font */

/* Return addresses that tell callers apart */
#define RET_STARTUP_MAX     0x41042fu   /* FN_RES_MAX after reading RES.DAT */
#define RET_MENU_MAX        0x460d0cu   /* FN_RES_MAX building the resolution menu */
#define RET_MENU_INFO       0x460d38u   /* FN_TEXT for "Maximale Auflösung: %s" */

/* Data */
#define GAME_WINDOW_VTABLE  0x575010u
#define LANGUAGE            0x5f7924u   /* word: 1 German, else English */
#define SPEED               0x5f7928u   /* word: simulation steps per frame */
#define TEXT_STYLES         0x5fc702u   /* 34 bytes per text style, font number first */
#define RES_BUTTONS         0x5fd7ccu   /* descriptors: 640, 800, 1024, then "Zurück" */
#define MASK_NAMES          0x5ff1b8u   /* 4 sizes x 3 names of 10 bytes, then msk12_1r */
#define RES_CHOICE          0x60126cu   /* word: chosen resolution index 0-3 */
#define SCREEN              0x618a0cu   /* screen object: int16 width at +4, height at +6 */
#define FRAME_SIZE          0x618b20u   /* byte: 0-3 for the 640/800/1024/1280 pictures */
#define FONTS               0x618b2cu   /* font objects by number */

#endif
