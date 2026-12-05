/* What the launcher page asks of the system (patches/s2/launcher.c draws
 * the page with the game's own widgets): a file or folder dialog, opening
 * the log, starting the program again.
 *
 * SDL's dialogs must be opened on the main thread and answer through a
 * callback, while the page runs on the game thread. So the game thread
 * has the main thread open the dialog and waits for the answer; the main
 * thread keeps showing the page and handling events meanwhile, which the
 * dialog needs. */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "module.h"
#include "rt.h"

bool launcher_on;
static char **saved_argv;

void launcher_args(int argc, char **argv)
{
    (void)argc;
    saved_argv = argv;          /* argv[argc] is NULL, as SDL wants it */
}

typedef struct {
    bool folder;
    bool chosen;
    char path[2048];
    SDL_Semaphore *done;
} Pick;

static void SDLCALL picked(void *data, const char *const *files, int filter)
{
    (void)filter;
    Pick *p = data;
    if (files && files[0]) {
        snprintf(p->path, sizeof p->path, "%s", files[0]);
        p->chosen = true;
    } else if (!files) {
        WARN("the dialog failed: %s", SDL_GetError());
    }
    SDL_SignalSemaphore(p->done);
}

static void SDLCALL open_dialog(void *data)
{
    Pick *p = data;
    static const SDL_DialogFileFilter nds[] = {{"Nintendo DS", "nds"}};
    if (p->folder)
        SDL_ShowOpenFolderDialog(picked, p, platform_window(), NULL, false);
    else
        SDL_ShowOpenFileDialog(picked, p, platform_window(), nds, 1, NULL, false);
}

/* the path the player chose; false when cancelled or there is no window */
static bool pick(bool folder, char *out, size_t outsz)
{
    if (opt_headless || !platform_window())
        return false;
    Pick p = {.folder = folder, .done = SDL_CreateSemaphore(0)};
    if (!p.done || !SDL_RunOnMainThread(open_dialog, &p, false)) {
        WARN("cannot open a dialog: %s", SDL_GetError());
        if (p.done)
            SDL_DestroySemaphore(p.done);
        return false;
    }
    SDL_WaitSemaphore(p.done);
    SDL_DestroySemaphore(p.done);
    if (!p.chosen)
        return false;
    snprintf(out, outsz, "%s", p.path);
    return true;
}

int launcher_ds_maps(void)
{
    char nds[2048], out[1100], err[1400];
    const char *data = user_dir();
    if (!data || !pick(false, nds, sizeof nds))
        return LAUNCH_CANCELLED;
    snprintf(out, sizeof out, "%sdsmaps", data);
    int n = dsmaps_import(nds, out, err, sizeof err);
    if (n < 0)
        WARN("ds maps: %s", err);
    return n;
}

/* The game's code and data addresses differ between versions, so another
 * game folder means translating and compiling again: a new process. */
static void restart(void)
{
    SDL_Process *p = SDL_CreateProcess((const char *const *)saved_argv, false);
    if (!p)
        fatal("cannot start ReSettlered again: %s", SDL_GetError());
    SDL_DestroyProcess(p);      /* only the handle; the new process runs on */
    rt_exit(0);
}

int launcher_change_game(void)
{
    char dir[2048], err[4400];
    if (!pick(true, dir, sizeof dir))
        return LAUNCH_CANCELLED;
    int r = module_install(dir, err, sizeof err);
    if (r) {
        WARN("install: %s", err);
        return r;
    }
    restart();
    return 0;
}

void launcher_open_log(void)
{
    const char *path = rt_log_path();
    if (!path[0])
        return;
    /* a file URL: forward slashes, a third slash before a drive letter,
     * and everything but plain characters percent-encoded */
    char url[3 * 1100 + 16] = "file://";
    size_t k = strlen(url);
    if (path[0] != '/')
        url[k++] = '/';
    for (const unsigned char *c = (const unsigned char *)path; *c && k + 4 < sizeof url; c++) {
        if (*c == '\\') {
            url[k++] = '/';
        } else if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') ||
                   (*c >= '0' && *c <= '9') || strchr("/-_.~:", *c)) {
            url[k++] = (char)*c;
        } else {
            snprintf(url + k, sizeof url - k, "%%%02X", *c);
            k += 3;
        }
    }
    url[k] = 0;
    if (!SDL_OpenURL(url))
        WARN("cannot open %s: %s", url, SDL_GetError());
}
