/* Player preferences of the runtime (not of the game), as key=value lines
 * in settings.ini in SDL's per-user preferences directory:
 * ~/.local/share/ReSettlered on Linux, %APPDATA%\ReSettlered on Windows,
 * ~/Library/Application Support/ReSettlered on macOS. Headless runs
 * neither read nor write it, so tests do not depend on or change a
 * player's setup. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

#define MAX_KEYS 32

static struct {
    char key[32];
    int value;
} items[MAX_KEYS];
static int nitems;
static char path[1024];

void settings_load(void)
{
    if (opt_headless)
        return;
    char *dir = SDL_GetPrefPath("", "ReSettlered");
    if (!dir)
        return;
    snprintf(path, sizeof path, "%ssettings.ini", dir);
    SDL_free(dir);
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
    for (int i = 0; i < nitems; i++)
        if (!strcmp(items[i].key, key))
            return items[i].value;
    return fallback;
}

void settings_set(const char *key, int value)
{
    if (!path[0])
        return;
    int i = 0;
    while (i < nitems && strcmp(items[i].key, key))
        i++;
    if (i == nitems) {
        if (nitems == MAX_KEYS)
            return;
        snprintf(items[nitems++].key, sizeof items[0].key, "%s", key);
    }
    items[i].value = value;
    FILE *f = fopen(path, "w");
    if (!f) {
        WARN("cannot write %s", path);
        return;
    }
    for (int k = 0; k < nitems; k++)
        fprintf(f, "%s=%d\n", items[k].key, items[k].value);
    fclose(f);
}
