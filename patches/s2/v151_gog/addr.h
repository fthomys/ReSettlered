/* Game addresses of the English (US) S2.EXE 1.51 that GOG sells
 * (sha256 2ca89f363618ff012e29d21d064e39f5b0980b63c93306941ff5232c2cf066d5).
 *
 * Made from v151_de/addr.h with tools/addrmap.py; see there for what the
 * names mean. This executable calls itself "The Settlers II Mission CD.
 * V1.51. Copyright BlueByte 1996": an earlier build of 1.51 than the
 * German and English Gold Edition ones. Much of the code is the same, but
 * it is 0x4f0 bytes shorter in 58 places; the game window's key handler,
 * for one, does not yet ignore keys while the game is paused. The
 * functions the patches use are the same code.
 *
 * LANGUAGE was checked by hand, as in v151_en/addr.h: the word starts at
 * 0 and sits with the zeroed variables; the four instructions that
 * disagree read the word next to it. */
#ifndef S2R_ADDR_H
#define S2R_ADDR_H

/* Functions */
#define FN_RES_MAX          00423634    /* highest resolution index the memory allows */
#define FN_GAME_KEY         00443eec    /* game window key handler */
#define FN_MAP_DRAW         00448868    /* draws a map view */
#define FN_MAP_EVENT        004489e0    /* map view events */
#define FN_MAP_SCROLL       00448ebc    /* scrolls a map view */
#define FN_BUTTON_NEW       0044df50    /* button from a descriptor */
#define FN_TEXT_NEW         0044f768    /* text widget from a string */
#define FN_TEXT             004505a0    /* text by ID */
#define FN_MENU_EVENT       0045eaaa    /* menu page events */
#define FN_MENU_BUILD       0045f454    /* builds a menu page */
#define FN_MENU_BUTTONS     00460ade    /* adds buttons from descriptors */
#define FN_MENU_ADD         00460b52    /* adds a widget to a page */
#define FN_MENU_BACKGROUND  00460bdc    /* loads a page's background */
#define FN_MENU_SHOW        00460e6b    /* switches a page to another number */
#define FN_RENDER_MAP       00476ea0    /* renders the landscape of a view */
#define FN_WIDGET_ALLOC     0047f6b4    /* memory for a widget */
#define FN_WINDOW_QUEUE     00486a50    /* hands a window's event queue on */
#define FN_MASK_ROW         004870ec    /* row lookup of run-length bitmaps */
#define FN_PICTURE          0048eac5    /* picture by name from an archive */
#define FN_SET_VIDEO_MODE   00490785    /* sets the VESA mode in DX (examples/mods/video-log) */
#define FN_FRAME_PICTURES   00491242    /* picks the frame pictures for the screen */
#define FN_TEXT_WIDTH       0049468c    /* width of a string in a font */

/* Return addresses that tell callers apart */
#define RET_STARTUP_MAX     0x41042fu   /* FN_RES_MAX after reading RES.DAT */
#define RET_MENU_MAX        0x460838u   /* FN_RES_MAX building the resolution menu */
#define RET_MENU_INFO       0x460864u   /* FN_TEXT for "Maximale Auflösung: %s" */

/* Data */
#define GAME_WINDOW_VTABLE  0x574fc8u
#define LANGUAGE            0x601154u   /* word: 1 German, else English */
#define SPEED               0x5f7862u   /* word: simulation steps per frame */
#define TEXT_STYLES         0x5fc63au   /* 34 bytes per text style, font number first */
#define RES_BUTTONS         0x5fd704u   /* descriptors: 640, 800, 1024, then "Zurück" */
#define MASK_NAMES          0x5ff0e0u   /* 4 sizes x 3 names of 10 bytes, then msk12_1r */
#define RES_CHOICE          0x601196u   /* word: chosen resolution index 0-3 */
#define SCREEN              0x618934u   /* screen object: int16 width at +4, height at +6 */
#define FRAME_SIZE          0x618a48u   /* byte: 0-3 for the 640/800/1024/1280 pictures */
#define FONTS               0x618a54u   /* font objects by number */

#endif
