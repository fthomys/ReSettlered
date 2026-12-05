/* The launcher window's drawing kit (ui.c): text in the fonts that come
 * with the program, buttons in the look of the game's own, a progress bar.
 *
 * Pages are drawn anew every frame from the launcher's state, and a button
 * says whether it was clicked as it is drawn. Coordinates are in design
 * pixels of a UI_W x UI_H window; the kit scales them to the screen and
 * renders text at the screen's real pixel size, so it stays sharp on high
 * density displays. */
#ifndef S2R_UI_H
#define S2R_UI_H

#include <stdbool.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#define UI_W 800
#define UI_H 600

typedef enum {
    FONT_BODY,
    FONT_SMALL,
    FONT_BUTTON,
    FONT_HEADING,
    FONT_TITLE,                 /* the blackletter of the logo */
    FONT_COUNT
} UiFont;

typedef struct {
    uint8_t r, g, b, a;
} UiColor;

/* Colours from the game's main menu: its grey sky behind everything, gold
 * lettering, the green and the red of its buttons. */
#define UI_TEXT   ((UiColor){0xe8, 0xe2, 0xd4, 0xff})
#define UI_MUTED  ((UiColor){0xa6, 0xa6, 0xb0, 0xff})
#define UI_GOLD   ((UiColor){0xff, 0xbe, 0x30, 0xff})
#define UI_ERROR  ((UiColor){0xff, 0x8f, 0x78, 0xff})

typedef enum {
    BUTTON_GREEN,
    BUTTON_RED,                 /* leaving, like the game's "Programm verlassen" */
} UiButtonStyle;

bool ui_open(const char *title);
void ui_close(void);
SDL_Window *ui_window(void);

/* every event goes here before the frame that reacts to it */
void ui_event(const SDL_Event *e);
void ui_begin(void);
void ui_end(void);
/* k was pressed since the last frame, and no focused button took it */
bool ui_key(SDL_Keycode k);
/* for test scripts: a click at x, y (design pixels), a key, and a
 * screenshot of the next frame as a PNG file */
void ui_click(float x, float y);
void ui_press(SDL_Keycode k);
void ui_shot(const char *path);

/* Text: x, y is the top left of the line. Returns the width. */
float ui_text(UiFont f, float x, float y, UiColor c, const char *s);
float ui_text_width(UiFont f, const char *s);
float ui_line_height(UiFont f);
/* the title in the logo's gold, shaded from top to bottom */
void ui_title(float x, float y, const char *s);
/* Text wrapped at width w, at spaces or, for a long path, anywhere;
 * returns the height it takes. ui_paragraph_height only measures. */
float ui_paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s);
float ui_paragraph_height(UiFont f, float w, const char *s);

void ui_logo(float x, float y, float size);
/* true when clicked, or chosen with the keyboard (Tab, then Enter) */
bool ui_button(float x, float y, float w, float h, const char *label, UiButtonStyle style);
/* fraction from 0 to 1, or below 0 for a task of unknown length */
void ui_progress(float x, float y, float w, float h, float fraction);

#endif
