/* The phone's touch bar: a column of buttons left of the game, drawn with
 * the launcher's kit (ui.c) so it has the look of the game's own buttons.
 * They press what the game has keys for, which a phone does not have:
 *
 *   Menu      M, the game's main selection (map, statistics, options)
 *   Sites     Space, the building sites on the map
 *   Right     the next tap is a right click (closes a window, cancels)
 *   Zoom +/-  the wheel, around the middle of the map
 *   Speed     V, 1x, 2x, 4x (patches/s2/speed.c)
 *   Pause     P
 *
 * The bar takes the left edge, where a phone held sideways has its camera
 * and round corners; platform_sdl.c tells the game the screen is that much
 * narrower, so the game keeps its 480 lines. */
#ifdef __ANDROID__

#include <math.h>

#include <SDL3/SDL.h>

#include "launcher.h"
#include "rt.h"
#include "ui.h"

/* in design pixels of ui.c's phone layout, about 15 mm on a phone */
#define BAR_W 92.f

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_FRect game_at;           /* the game's picture, in window pixels */
static int frame_w, frame_h;
static SDL_FingerID bar_finger;
static bool bar_held;

int hud_width(int screen_h)
{
    return (int)(BAR_W * screen_h / UI_COMPACT_H);
}

void hud_init(SDL_Window *w, SDL_Renderer *r)
{
    window = w;
    renderer = r;
    ui_attach(w, r);
}

static void press(int scancode)
{
    input_push_key(scancode, true);
    input_push_key(scancode, false);
}

static void zoom(int steps)
{
    /* the wheel zooms around the pointer (patches/s2/zoom.c) */
    input_push_mouse(frame_w / 2, frame_h / 2, 0);
    input_push_wheel(steps);
}

static void draw_bar(void)
{
    const float x = 6, w = BAR_W - 12, h = 46, step = 52;
    float y = 8;
    if (ui_button(x, y, w, h, tr(T_HUD_MENU), BUTTON_GREEN))
        press(0x32);
    y += step;
    if (ui_button(x, y, w, h, tr(T_HUD_SITES), BUTTON_GREEN))
        press(0x39);
    y += step;
    /* red while armed, like the game's buttons for leaving */
    bool armed = touch_right_armed();
    if (ui_button(x, y, w, h, tr(T_HUD_RIGHT), armed ? BUTTON_RED : BUTTON_GREEN))
        touch_arm_right(!armed);
    y += step;
    if (ui_button(x, y, w, h, "Zoom +", BUTTON_GREEN))
        zoom(1);
    y += step;
    if (ui_button(x, y, w, h, "Zoom -", BUTTON_GREEN))
        zoom(-1);
    y += step;
    if (ui_button(x, y, w, h, tr(T_HUD_SPEED), BUTTON_GREEN))
        press(0x2f);
    y += step;
    if (ui_button(x, y, w, h, tr(T_HUD_PAUSE), BUTTON_GREEN))
        press(0x19);
}

void hud_present(SDL_Texture *tex, int fw, int fh)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    float bar = (float)hud_width(ph);
    ui_begin();
    if (tex && fw > 0 && fh > 0) {
        float s = SDL_min((pw - bar) / fw, (float)ph / fh);
        game_at = (SDL_FRect){bar + floorf((pw - bar - fw * s) / 2), floorf((ph - fh * s) / 2),
                              fw * s, fh * s};
        SDL_RenderTexture(renderer, tex, NULL, &game_at);
        frame_w = fw;
        frame_h = fh;
    }
    draw_bar();
    ui_end();
}

/* a finger as ui.c's mouse, in window coordinates */
static void as_mouse(SDL_EventType type, float x, float y)
{
    float d = SDL_GetWindowPixelDensity(window);
    if (d <= 0)
        d = 1;
    SDL_Event m = {0};
    m.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        m.motion.x = x / d;
        m.motion.y = y / d;
    } else {
        m.button.button = SDL_BUTTON_LEFT;
        m.button.x = x / d;
        m.button.y = y / d;
    }
    ui_event(&m);
}

bool hud_event(union SDL_Event *e)
{
    if (e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
        ui_event(e);
        return false;
    }
    if (e->type != SDL_EVENT_FINGER_DOWN && e->type != SDL_EVENT_FINGER_MOTION &&
        e->type != SDL_EVENT_FINGER_UP && e->type != SDL_EVENT_FINGER_CANCELED)
        return false;
    /* in window pixels: platform_sdl.c draws without SDL's logical size here */
    float x = e->tfinger.x, y = e->tfinger.y;
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    if (e->type == SDL_EVENT_FINGER_DOWN && x < hud_width(ph) && !bar_held) {
        bar_finger = e->tfinger.fingerID;
        bar_held = true;
        as_mouse(SDL_EVENT_MOUSE_MOTION, x, y);
        as_mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
        return true;
    }
    if (bar_held && e->tfinger.fingerID == bar_finger) {
        if (e->type == SDL_EVENT_FINGER_MOTION) {
            as_mouse(SDL_EVENT_MOUSE_MOTION, x, y);
        } else {
            /* a cancelled touch must not click */
            if (e->type == SDL_EVENT_FINGER_CANCELED)
                x = y = -1000;
            as_mouse(SDL_EVENT_MOUSE_BUTTON_UP, x, y);
            as_mouse(SDL_EVENT_MOUSE_MOTION, -1000, -1000);
            bar_held = false;
        }
        return true;
    }
    if (game_at.w <= 0 || game_at.h <= 0)
        return true;
    e->tfinger.x = (x - game_at.x) * frame_w / game_at.w;
    e->tfinger.y = (y - game_at.y) * frame_h / game_at.h;
    return false;
}

#endif
