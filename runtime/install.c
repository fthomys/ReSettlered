/* The launcher's copy of the game (docs/launcher.md). --install DIR checks
 * that DIR holds a supported S2.EXE and copies what the game reads into
 * game/ in the data folder, so the game runs without the CD, the USB
 * stick or the folder it came from. Without -g the launcher plays that
 * copy.
 *
 * Only what the game opens comes along: S2.EXE and SETUP.INI, DATA, GFX,
 * DRIVERS, SAVE, WORLDS (the map chooser's own maps) and GOG's
 * __support/save, where its installer keeps the SAVE folder. GOG's folder
 * also holds DOSBox, installer files, the intro with its own DOS player
 * and a 279 MB CD image, none of which S2.EXE opens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "host.h"
#include "module.h"
#include "rt.h"

static const struct {
    const char *path;           /* '/' between levels, any case on disk */
    bool needed;
} wanted[] = {
    {"S2.EXE", true}, {"SETUP.INI", false}, {"DATA", true}, {"GFX", true},
    {"DRIVERS", true}, {"SAVE", false}, {"WORLDS", false}, {"__support/save", false},
};

typedef struct {
    uint64_t bytes;
    unsigned files;
    bool failed;
    char err[4400];       /* a path and SDL's reason */
} Copy;

static const char *installed(void)
{
    static char dir[1100];
    const char *data = user_dir();
    if (!data)
        return NULL;
    snprintf(dir, sizeof dir, "%sgame", data);
    return dir;
}

/* path below base, each level found in any case; malloc'd, NULL if absent */
static char *find_path(const char *base, const char *path)
{
    char *cur = xstrdup(base);
    char part[256];
    while (*path) {
        size_t n = strcspn(path, "/");
        snprintf(part, sizeof part, "%.*s", (int)n, path);
        char *next = find_file(cur, part);
        free(cur);
        if (!next)
            return NULL;
        cur = next;
        path += n + (path[n] == '/');
    }
    return cur;
}

/* one directory being copied: SDL hands the callback a single pointer */
typedef struct {
    Copy *c;
    const char *to;
} Level;

static void copy_tree(Copy *c, const char *from, const char *to);

static SDL_EnumerationResult copy_entry(void *data, const char *dir, const char *name)
{
    Level *lv = data;
    Copy *c = lv->c;
    char from[2048], to[2048];
    snprintf(from, sizeof from, "%s%s", dir, name);
    snprintf(to, sizeof to, "%s/%s", lv->to, name);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(from, &info))
        return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        copy_tree(c, from, to);
    } else if (info.type == SDL_PATHTYPE_FILE) {
        if (!SDL_CopyFile(from, to)) {
            snprintf(c->err, sizeof c->err, "cannot copy %s: %s", from, SDL_GetError());
            c->failed = true;
        } else {
            c->bytes += info.size;
            c->files++;
        }
    }
    return c->failed ? SDL_ENUM_FAILURE : SDL_ENUM_CONTINUE;
}

static void copy_tree(Copy *c, const char *from, const char *to)
{
    if (!SDL_CreateDirectory(to)) {
        snprintf(c->err, sizeof c->err, "cannot create %s: %s", to, SDL_GetError());
        c->failed = true;
        return;
    }
    Level lv = {c, to};
    SDL_EnumerateDirectory(from, copy_entry, &lv);
}

static SDL_EnumerationResult remove_entry(void *data, const char *dir, const char *name)
{
    (void)data;
    char path[2048];
    snprintf(path, sizeof path, "%s%s", dir, name);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(path, remove_entry, NULL);
    SDL_RemovePath(path);
    return SDL_ENUM_CONTINUE;
}

/* only ever game/, game.new/ and game.old/ in the data folder */
static void remove_tree(const char *dir)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(dir, &info))
        return;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(dir, remove_entry, NULL);
    SDL_RemovePath(dir);
}

/* the config whose sha256 is the executable's, by file name */
static bool supported(const char *exe, char *config, size_t configsz, char digest[65])
{
    uint8_t *data;
    size_t size;
    if (!read_file(exe, &data, &size))
        return false;
    sha256_hex(data, size, digest);
    free(data);
    char dir[1100];
    snprintf(dir, sizeof dir, "%stcc/config", platform_base_dir());
    int n = 0;
    char **names = SDL_GlobDirectory(dir, "*.json", 0, &n);
    bool found = false;
    for (int i = 0; i < n && !found; i++) {
        char path[1400];
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        uint8_t *text;
        if (read_file(path, &text, &size)) {
            /* the 64 hex digits appear in no config but their own */
            if (strstr((const char *)text, digest)) {
                snprintf(config, configsz, "%s", names[i]);
                found = true;
            }
            free(text);
        }
    }
    SDL_free(names);
    return found;
}

const char *module_game_dir(void)
{
    const char *dir = installed();
    char *exe = dir ? find_file(dir, "S2.EXE") : NULL;
    if (!exe)
        fatal("there is no game to play yet: start once with --install DIR, DIR being "
              "your Siedler II folder, or play a folder directly with -g DIR");
    free(exe);
    launcher_on = true;
    return dir;
}

int module_install(const char *from, char *err, size_t errsz)
{
    const char *to = installed();
    if (!to) {
        snprintf(err, errsz, "no data folder to copy the game into: give --user-dir DIR");
        return LAUNCH_COPY_FAILED;
    }
    char *exe = find_file(from, "S2.EXE");
    if (!exe) {
        snprintf(err, errsz, "there is no S2.EXE in %s; choose the folder Die Siedler II is "
                 "installed in", from);
        return LAUNCH_NO_EXE;
    }
    char config[256], digest[65] = "";
    bool known = supported(exe, config, sizeof config, digest);
    free(exe);
    if (!known) {
        snprintf(err, errsz, "the S2.EXE in %s is not a version ReSettlered knows (it plays "
                 "Die Siedler II Gold 1.51: German, English and GOG's); its sha256 is %s",
                 from, digest);
        return LAUNCH_UNKNOWN_EXE;
    }
    INFO("install: %s holds the version of config %s", from, config);

    /* everything needed is checked before anything is written */
    enum { NWANTED = sizeof wanted / sizeof wanted[0] };
    char *srcs[NWANTED];
    int missing = -1;
    for (size_t i = 0; i < NWANTED; i++) {
        srcs[i] = find_path(from, wanted[i].path);
        if (!srcs[i] && wanted[i].needed && missing < 0)
            missing = (int)i;
    }
    if (missing >= 0) {
        for (size_t i = 0; i < NWANTED; i++)
            free(srcs[i]);
        snprintf(err, errsz, "%s has no %s; choose the folder Die Siedler II is installed in",
                 from, wanted[missing].path);
        return LAUNCH_INCOMPLETE;
    }

    char staging[1200], old[1200];
    snprintf(staging, sizeof staging, "%s.new", to);
    snprintf(old, sizeof old, "%s.old", to);
    remove_tree(staging);
    remove_tree(old);
    uint64_t t0 = host_time_us();
    Copy c = {0};
    if (!SDL_CreateDirectory(staging)) {
        snprintf(c.err, sizeof c.err, "cannot create %s: %s", staging, SDL_GetError());
        c.failed = true;
    }
    for (size_t i = 0; i < NWANTED && !c.failed; i++) {
        char *src = srcs[i];
        if (!src)
            continue;
        char dst[1400];
        snprintf(dst, sizeof dst, "%s/%s", staging, wanted[i].path);
        if (strchr(wanted[i].path, '/')) {
            /* the levels above it, as named here */
            char parent[1400];
            snprintf(parent, sizeof parent, "%s", dst);
            *strrchr(parent, '/') = 0;
            SDL_CreateDirectory(parent);
        }
        SDL_PathInfo info;
        if (SDL_GetPathInfo(src, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
            copy_tree(&c, src, dst);
        } else if (!SDL_CopyFile(src, dst)) {
            snprintf(c.err, sizeof c.err, "cannot copy %s: %s", src, SDL_GetError());
            c.failed = true;
        } else {
            c.bytes += info.size;
            c.files++;
        }
    }
    for (size_t i = 0; i < NWANTED; i++)
        free(srcs[i]);
    if (c.failed) {
        remove_tree(staging);
        snprintf(err, errsz, "%s", c.err);
        return LAUNCH_COPY_FAILED;
    }
    /* The old copy steps aside until the new one is in its place, so a
     * failed rename leaves the old one playable. */
    SDL_PathInfo info;
    bool had_old = SDL_GetPathInfo(to, &info);
    if (had_old && !SDL_RenamePath(to, old)) {
        snprintf(err, errsz, "cannot move %s aside: %s", to, SDL_GetError());
        remove_tree(staging);
        return LAUNCH_COPY_FAILED;
    }
    if (!SDL_RenamePath(staging, to)) {
        snprintf(err, errsz, "cannot rename %s to %s: %s", staging, to, SDL_GetError());
        if (had_old)
            SDL_RenamePath(old, to);
        remove_tree(staging);
        return LAUNCH_COPY_FAILED;
    }
    remove_tree(old);
    INFO("install: copied %u files (%llu MB) from %s to %s in %llu ms", c.files,
         (unsigned long long)(c.bytes >> 20), from, to,
         (unsigned long long)((host_time_us() - t0) / 1000));
    printf("Copied Die Siedler II (%s) from %s to %s\n", config, from, to);
    return 0;
}
