/* Frame times, to see where a frame's time goes before changing anything.
 *
 * The guest thread reports each finished game frame (video.c): how long
 * the game worked on it, and how long turning its palette picture into
 * colours took. The main thread reports each present (platform_sdl.c):
 * whether it showed a new game frame or the old one again, and how long
 * uploading the picture took. Once a second the numbers become one line,
 * drawn in the corner of the window when the setting "show_fps" or --fps
 * is on, and logged: at the normal level with --fps, at debug level (-v -v)
 * otherwise.
 *
 * The overlay is a tool for measuring, in SDL's built-in 8x8 font; its
 * labels are the units, the same in every language. */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "host.h"
#include "rt.h"

bool opt_fps;

typedef struct {
    int frames;
    uint64_t work, work_max, convert, convert_max;
    int presents, shown, repeated;
    uint64_t upload, upload_max, gap_max;
} Window;

static SDL_Mutex *lock;
static Window cur;
static uint64_t window_start, last_present;
#define NLINES 3
static char line[NLINES][80];
static int shown_setting = -1;      /* read once per second, not per frame */

static void init_once(void)
{
    if (!lock)
        lock = SDL_CreateMutex();
}

void stats_game_frame(uint64_t work_us, uint64_t convert_us)
{
    init_once();
    SDL_LockMutex(lock);
    cur.frames++;
    cur.work += work_us;
    cur.convert += convert_us;
    if (work_us > cur.work_max)
        cur.work_max = work_us;
    if (convert_us > cur.convert_max)
        cur.convert_max = convert_us;
    SDL_UnlockMutex(lock);
}

static double ms(uint64_t us)
{
    return us / 1000.0;
}

/* Turns the last second into the two lines; called with the lock held */
static void summarize(uint64_t now, int refresh_hz)
{
    double secs = (now - window_start) / 1e6;
    Window w = cur;
    cur = (Window){0};
    window_start = now;
    int gf = w.frames ? w.frames : 1, pf = w.presents ? w.presents : 1;
    /* averages, with the worst frame of the second in brackets */
    snprintf(line[0], sizeof line[0], "game %3.0f fps  work %4.1f (%4.1f) ms  colours %4.1f (%4.1f) ms",
             w.frames / secs, ms(w.work / gf), ms(w.work_max), ms(w.convert / gf), ms(w.convert_max));
    snprintf(line[1], sizeof line[1], "screen %3.0f/%d Hz  new %3.0f  again %3.0f",
             w.presents / secs, refresh_hz, w.shown / secs, w.repeated / secs);
    snprintf(line[2], sizeof line[2], "upload %4.1f (%4.1f) ms  longest gap %4.1f ms",
             ms(w.upload / pf), ms(w.upload_max), ms(w.gap_max));
    for (int i = 0; i < NLINES; i++) {
        if (opt_fps)
            INFO("frames: %s", line[i]);
        else
            DEBUG("frames: %s", line[i]);
    }
}

void stats_present(uint64_t upload_us, bool new_frame, int refresh_hz)
{
    init_once();
    uint64_t now = host_time_us();
    SDL_LockMutex(lock);
    if (!window_start)
        window_start = now;
    cur.presents++;
    if (new_frame) {
        cur.shown++;
        cur.upload += upload_us;
        if (upload_us > cur.upload_max)
            cur.upload_max = upload_us;
    } else {
        cur.repeated++;
    }
    if (last_present && now - last_present > cur.gap_max)
        cur.gap_max = now - last_present;
    last_present = now;
    if (now - window_start >= 1000000) {
        summarize(now, refresh_hz);
        shown_setting = settings_get("show_fps", 0);
    }
    SDL_UnlockMutex(lock);
}

/* Without a window nobody presents, so headless runs summarize here */
void stats_headless_tick(void)
{
    init_once();
    uint64_t now = host_time_us();
    SDL_LockMutex(lock);
    if (!window_start)
        window_start = now;
    if (now - window_start >= 1000000)
        summarize(now, 0);
    SDL_UnlockMutex(lock);
}

/* Draws the lines in the top left corner of the output, above everything */
void stats_draw(SDL_Renderer *r)
{
    if (shown_setting < 0)
        shown_setting = settings_get("show_fps", 0);
    if (!opt_fps && !shown_setting)
        return;
    char copy[NLINES][80];
    SDL_LockMutex(lock);
    memcpy(copy, line, sizeof copy);
    SDL_UnlockMutex(lock);
    if (!copy[0][0])
        return;

    /* SDL draws a logical presentation (the desktop's letterbox) over the
     * window when it presents, so the text goes into the logical picture,
     * scaled to come out at s screen pixels per font pixel */
    int ow, oh, lw, lh;
    SDL_RendererLogicalPresentation mode;
    SDL_GetCurrentRenderOutputSize(r, &ow, &oh);
    SDL_GetRenderLogicalPresentation(r, &lw, &lh, &mode);
    float f = 1;
    if (mode != SDL_LOGICAL_PRESENTATION_DISABLED && lw > 0 && lh > 0)
        f = SDL_min((float)ow / lw, (float)oh / lh);
    float s = oh >= 1400 ? 3 : oh >= 700 ? 2 : 1;
    float sx, sy;
    SDL_GetRenderScale(r, &sx, &sy);
    SDL_SetRenderScale(r, s / f, s / f);
    float w = 0;
    for (int i = 0; i < NLINES; i++)
        w = SDL_max(w, (float)SDL_strlen(copy[i]) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0xc0);
    SDL_RenderFillRect(r, &(SDL_FRect){0, 0, w + 8, NLINES * 12 + 6});
    SDL_SetRenderDrawColor(r, 0xff, 0xe0, 0x60, 0xff);
    for (int i = 0; i < NLINES; i++)
        SDL_RenderDebugText(r, 4, 4 + 12 * i, copy[i]);
    SDL_SetRenderScale(r, sx, sy);
}
