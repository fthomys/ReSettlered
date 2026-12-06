/* Player preferences of the runtime (not of the game), as key=value lines
 * in settings.ini in SDL's per-user preferences directory:
 * ~/.local/share/ReSettlered2 on Linux, %APPDATA%\ReSettlered2 on Windows,
 * ~/Library/Application Support/ReSettlered2 on macOS. Headless runs
 * neither read nor write it, so tests do not depend on or change a
 * player's setup. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

/* the patches alone take some twenty, and a key past the end was lost
 * without a word */
#define MAX_KEYS 128

static struct {
    char key[32];
    int value;
} items[MAX_KEYS];
static int nitems;
static char path[1024];
/* the game thread and the window thread both change settings */
static SDL_Mutex *lock;

void settings_load(void)
{
    lock = SDL_CreateMutex();
    /* headless runs without --user-dir keep settings in memory */
    const char *dir = user_dir();
    if (!dir)
        return;
    snprintf(path, sizeof path, "%ssettings.ini", dir);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[128];
    while (fgets(line, sizeof line, f) && nitems < MAX_KEYS) {
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#')
            continue;
        *eq = 0;
        if (strlen(line) >= sizeof items[0].key)
            continue;
        memcpy(items[nitems].key, line, strlen(line) + 1);
        items[nitems].value = atoi(eq + 1);
        nitems++;
    }
    fclose(f);
}

int settings_get(const char *key, int fallback)
{
    int value = fallback;
    SDL_LockMutex(lock);
    for (int i = 0; i < nitems; i++)
        if (!strcmp(items[i].key, key))
            value = items[i].value;
    SDL_UnlockMutex(lock);
    return value;
}

/* Headless runs keep the value for the run but write nothing */
void settings_set(const char *key, int value)
{
    SDL_LockMutex(lock);
    int i = 0;
    while (i < nitems && strcmp(items[i].key, key))
        i++;
    if (i == nitems && nitems < MAX_KEYS)
        snprintf(items[nitems++].key, sizeof items[0].key, "%s", key);
    else if (i == nitems)
        WARN("settings: no room for %s", key);
    if (i < nitems)
        items[i].value = value;
    FILE *f = path[0] ? fopen(path, "w") : NULL;
    if (f) {
        for (int k = 0; k < nitems; k++)
            fprintf(f, "%s=%d\n", items[k].key, items[k].value);
        fclose(f);
    } else if (path[0]) {
        WARN("cannot write %s", path);
    }
    SDL_UnlockMutex(lock);
}
