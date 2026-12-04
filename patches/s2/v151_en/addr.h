/* Game addresses of the English (UK) S2.EXE 1.51
 * (sha256 38ad44d1d10313f5527771cdf7a11aab6cc7eaecc35e2753f3995f1fe9137613).
 *
 * Made from v151_de/addr.h with tools/addrmap.py; see there for what the
 * names mean. The two builds come from the same sources: code up to
 * 0x45fac6 sits at the same place, the menu code after it is laid out a
 * little differently, and everything behind 0x4623c2 is 0x30 bytes lower.
 *
 * LANGUAGE was checked by hand. The German build starts the word at 1, so
 * it lives in initialised data; here it starts at 0 and sits with the
 * zeroed variables. The four instructions that disagree with that read the
 * word next to it (mov eax, [0x5f7924]; sar eax, 16 in the German build). */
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
#define FN_MENU_BUTTONS     00460f7c    /* adds buttons from descriptors */
#define FN_MENU_ADD         00460ff0    /* adds a widget to a page */
#define FN_MENU_BACKGROUND  0046107a    /* loads a page's background */
#define FN_MENU_SHOW        00461309    /* switches a page to another number */
#define FN_RENDER_MAP       00477358    /* renders the landscape of a view */
#define FN_WIDGET_ALLOC     0047fb74    /* memory for a widget */
#define FN_WINDOW_QUEUE     00486f10    /* hands a window's event queue on */
#define FN_MASK_ROW         004875ac    /* row lookup of run-length bitmaps */
#define FN_PICTURE          0048ef85    /* picture by name from an archive */
#define FN_SET_VIDEO_MODE   00490c45    /* sets the VESA mode in DX (examples/mods/video-log) */
#define FN_FRAME_PICTURES   00491702    /* picks the frame pictures for the screen */
#define FN_TEXT_WIDTH       00494b4c    /* width of a string in a font */

/* Return addresses that tell callers apart */
#define RET_STARTUP_MAX     0x41042fu   /* FN_RES_MAX after reading RES.DAT */
#define RET_MENU_MAX        0x460cd6u   /* FN_RES_MAX building the resolution menu */
#define RET_MENU_INFO       0x460d02u   /* FN_TEXT for "Maximale Auflösung: %s" */

/* Data */
#define GAME_WINDOW_VTABLE  0x574ff8u
#define LANGUAGE            0x601210u   /* word: 1 German, else English */
#define SPEED               0x5f790eu   /* word: simulation steps per frame */
#define TEXT_STYLES         0x5fc6e6u   /* 34 bytes per text style, font number first */
#define RES_BUTTONS         0x5fd7b0u   /* descriptors: 640, 800, 1024, then "Zurück" */
#define MASK_NAMES          0x5ff19cu   /* 4 sizes x 3 names of 10 bytes, then msk12_1r */
#define RES_CHOICE          0x601252u   /* word: chosen resolution index 0-3 */
#define SCREEN              0x6189f4u   /* screen object: int16 width at +4, height at +6 */
#define FRAME_SIZE          0x618b08u   /* byte: 0-3 for the 640/800/1024/1280 pictures */
#define FONTS               0x618b14u   /* font objects by number */

#endif
