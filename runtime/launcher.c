/* The launcher window (docs/launcher.md): what the launcher build shows
 * when it is started without a game to play, so players never need the
 * command line.
 *
 * The first start asks for the game folder, copies the game into the data
 * folder (install.c), offers to take the maps of a Die Siedler DS image
 * (dsmaps.c) and translates S2.EXE (module_tcc.c). Afterwards the window
 * is built like the game's menus: a main page on the game's main menu
 * picture with a column of buttons where the game has its own, and pages
 * for maps, settings and tools on the picture of its options page.
 * Copying and translating run on a thread of their own while the window
 * shows how far they have come; what goes wrong opens a window that wants
 * an OK. The window plays no sound.
 *
 * The game runs as a process of its own: this program, started again with
 * the window's options and -g, --gen and --launched. The window hides
 * meanwhile and reads what the game prints, so it can show a fatal error
 * or the game's own error message once the game has ended; the game's log
 * lines go on in the same resettlered.log. Like SIEDLER2.EXE, the DOS
 * starter, it starts the game again when it ends with code 2 (the main
 * menu's "Intro") or 3 (after the credits), where SIEDLER2.EXE played a
 * video in between. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "host.h"
#include "launcher.h"
#include "module.h"
#include "rt.h"
#include "ui.h"
#include "update.h"

typedef enum {
    PAGE_WELCOME,               /* first start: no copy of the game yet */
    PAGE_COPY,
    PAGE_DS,                    /* first start: the optional Siedler DS image */
    PAGE_TRANSLATE,
    PAGE_MAIN,
    PAGE_MAPS,
    PAGE_SETTINGS,
    PAGE_TOOLS,
    PAGE_UPDATE,
} Page;

static Page page;
static bool first_start;
static bool improvements = true;  /* the first start's tick */
static bool update_asked;        /* Check for updates was pressed: say what came of it */
static char config[256];        /* the copy's version, as the name of its config */
static char data_dir[1100], game_path[1200], gen_path[1200], ds_path[1200];
static int ds_count, own_count;
static int saved_argc;
static char **saved_argv;
static bool play_here;          /* Android: the game runs on in this process */

/* what the last action did, under the buttons */
static char status[512];

/* the window above the page when something went wrong */
static struct {
    bool open;
    char text[512];
    char detail[1200];
} modal;

/* settings.ini keys of the launcher's own */
#define SET_LANGUAGE "launcher_language"   /* 1 German, 0 English, unset: the system's */
#define SET_STYLE "playstyle"              /* 1 ReSettlered II, 0 the original */
#define SET_LOG "log"                      /* 0 normal, 1 debug, 2 trace */
#define SET_UPDATES "update_channel"      /* update.h: 0 off, 1 stable, 2 nightly */

/* ---- texts ---- */

static const char *const *texts = launcher_en;

const char *tr(Text t)
{
    return texts[t] ? texts[t] : launcher_en[t];
}

static bool system_german(void)
{
    int n = 0;
    SDL_Locale **loc = SDL_GetPreferredLocales(&n);
    bool de = loc && n > 0 && loc[0]->language && !strcmp(loc[0]->language, "de");
    SDL_free(loc);
    return de;
}

static void choose_language(void)
{
    int set = settings_get(SET_LANGUAGE, -1);
    texts = (set < 0 ? system_german() : set == 1) ? launcher_de : launcher_en;
}

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(status, sizeof status, fmt, ap);
    va_end(ap);
}

static void show_error(const char *text, const char *detail)
{
    modal.open = true;
    snprintf(modal.text, sizeof modal.text, "%s", text);
    snprintf(modal.detail, sizeof modal.detail, "%.1150s", detail ? detail : "");
    status[0] = 0;
}

static Text reason(int r)
{
    switch (r) {
    case LAUNCH_NOT_DS: return T_NOT_DS;
    case LAUNCH_NOT_MAP: return T_NOT_MAP;
    case LAUNCH_NOT_SAVED: return T_NOT_SAVED;
    case LAUNCH_NO_EXE: return T_NO_EXE;
    case LAUNCH_UNKNOWN_EXE: return T_UNKNOWN_EXE;
    case LAUNCH_INCOMPLETE: return T_INCOMPLETE;
    default: return T_COPY_FAILED;
    }
}

static const char *edition(void)
{
    if (!strcmp(config, "s2_v151.json"))
        return tr(T_EDITION_DE);
    if (!strcmp(config, "s2_v151_en.json"))
        return tr(T_EDITION_EN);
    if (!strcmp(config, "s2_v151_gog.json"))
        return tr(T_EDITION_GOG);
    return config;
}

/* ---- the copy's folders and pictures ---- */

static void worlds_dir(char *out, size_t n)
{
    char *w = find_file(game_path, "WORLDS");
    if (w) {
        snprintf(out, n, "%s", w);
        free(w);
    } else {
        snprintf(out, n, "%s/WORLDS", game_path);
        SDL_CreateDirectory(out);
    }
}

/* The version's folder in the data folder (config "user_data": its
 * saved games and the files the game writes, HEAP.LOG among them), and
 * the name of the saved games' folder in it */
static void user_data_dirs(char *out, size_t n, char *save_name, size_t save_n)
{
    char dir[256], save[64] = "SAVE", path[1400];
    snprintf(dir, sizeof dir, "%.*s", (int)strcspn(config, "."), config);
    snprintf(path, sizeof path, "%stcc/config/%s", platform_base_dir(), config);
    uint8_t *text;
    size_t size;
    if (read_file(path, &text, &size)) {
        char err[256];
        Json *j = json_parse((const char *)text, err, sizeof err);
        const Json *ud = j ? json_get(j, "user_data") : NULL;
        const Json *d = ud ? json_get(ud, "dir") : NULL, *s = ud ? json_get(ud, "save") : NULL;
        if (d && d->type == J_STR)
            snprintf(dir, sizeof dir, "%s", d->str);
        if (s && s->type == J_STR)
            snprintf(save, sizeof save, "%s", s->str);
        if (j)
            json_free(j);
        free(text);
    }
    snprintf(out, n, "%.800s%.255s", data_dir, dir);
    snprintf(save_name, save_n, "%s", save);
}

/* where the version keeps its saved games */
static void saves_dir(char *out, size_t n)
{
    char dir[1100], save[64];
    user_data_dirs(dir, sizeof dir, save, sizeof save);
    snprintf(out, n, "%s/%s", dir, save);
    SDL_CreateDirectory(out);
}

/* The game writes the heap's blocks into HEAP.LOG when it runs out; the
 * player sends resettlered.log, so its lines go there too. A HEAP.LOG
 * older than this start is from another run. */
static void log_heap_file(SDL_Time since)
{
    char dir[1100], save[64], path[1200];
    user_data_dirs(dir, sizeof dir, save, sizeof save);
    snprintf(path, sizeof path, "%s/HEAP.LOG", dir);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.modify_time < since)
        return;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        INFO("HEAP.LOG: %s", line);
    }
    fclose(f);
}

static void count_maps(void)
{
    char worlds[1300];
    worlds_dir(worlds, sizeof worlds);
    int n = 0;
    char **names = SDL_GlobDirectory(ds_path, "*.SWD", SDL_GLOB_CASEINSENSITIVE, &n);
    ds_count = names ? n : 0;
    SDL_free(names);
    n = 0;
    names = SDL_GlobDirectory(worlds, "*.SWD", SDL_GLOB_CASEINSENSITIVE, &n);
    own_count = names ? n : 0;
    SDL_free(names);
}

typedef struct {
    uint32_t *argb;
    int w, h;
} Picture;

static Picture pic_main, pic_options;   /* the game's main menu and options pages */
static int backdrop_now = -1;

static void load_picture(Picture *p, const char *name)
{
    free(p->argb);
    p->argb = NULL;
    char *gfx = find_file(game_path, "GFX");
    char *pics = gfx ? find_file(gfx, "PICS") : NULL;
    char *file = pics ? find_file(pics, name) : NULL;
    if (file)
        p->argb = lbm_load(file, &p->w, &p->h);
    if (!p->argb)
        INFO("launcher: no picture %s in the copy", name);
    free(gfx);
    free(pics);
    free(file);
}

static void load_pictures(void)
{
    load_picture(&pic_main, "SETUP010.LBM");
    load_picture(&pic_options, "SETUP013.LBM");
    backdrop_now = -1;
}

static void set_backdrop(Picture *p)
{
    int which = p == &pic_main ? 1 : p == &pic_options ? 2 : 0;
    if (which == backdrop_now)
        return;
    backdrop_now = which;
    ui_backdrop(p && p->argb ? p->argb : NULL, p ? p->w : 0, p ? p->h : 0);
}

/* in the system's file manager or viewer */
static void open_path(const char *path)
{
    if (!path || !path[0])
        return;
    /* a file URL: forward slashes, a third slash before a drive letter,
     * and everything but plain characters percent-encoded */
    char url[3 * 1400 + 16] = "file://";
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

/* ---- the way to play ---- */

/* What the game's settings page offers beyond the original game, with its
 * value in ReSettlered II's default and in the original. The game itself
 * keeps reading them (patches/s2), so the original is simply each one
 * switched to how the game played in 1997. */
static const struct {
    const char *key;
    int resettlered, original;
} style_keys[] = {
    {"camera_keys", 1, 0}, {"middle_drag", 1, 0}, {"drag_board", 1, 0}, {"wheel_zoom", 1, 0},
    {"discord", 1, 0},
};

static void apply_style(bool resettlered)
{
    for (size_t i = 0; i < sizeof style_keys / sizeof style_keys[0]; i++)
        settings_set(style_keys[i].key, resettlered ? style_keys[i].resettlered : style_keys[i].original);
    if (!resettlered) {
        settings_set("speed", 1);
        settings_set("seafaring", 0);
    }
    settings_set(SET_STYLE, resettlered);
    INFO("launcher: way to play %s", resettlered ? "ReSettlered II" : "original");
}

/* ---- copying, maps and translating, on a thread of their own ---- */

typedef enum { JOB_INSTALL, JOB_DS, JOB_MAP, JOB_TRANSLATE } Job;

static struct {
    Job job;
    char arg[2048];
    SDL_Thread *thread;
    SDL_AtomicInt finished;
    int result;
    char err[4400];
    char name[16];              /* the DOS name of an imported map */
    Progress progress;
    bool play_after;            /* translating because Play was pressed */
    Page back;                  /* the page after translating */
} work;

static int SDLCALL worker(void *data)
{
    (void)data;
    char worlds[1300];
    switch (work.job) {
    case JOB_INSTALL:
        work.result = module_install(work.arg, &work.progress, work.err, sizeof work.err);
        break;
    case JOB_DS:
        work.result = dsmaps_import(work.arg, ds_path, work.err, sizeof work.err);
        break;
    case JOB_MAP:
        worlds_dir(worlds, sizeof worlds);
        work.result = map_import(work.arg, worlds, work.name, sizeof work.name, work.err, sizeof work.err);
        break;
    case JOB_TRANSLATE:
        work.result = module_translate(game_path, gen_path, work.err, sizeof work.err) ? 0 : -1;
        break;
    }
    SDL_SetAtomicInt(&work.finished, 1);
    return 0;
}

static void start_job(Job job, const char *arg)
{
    work.job = job;
    snprintf(work.arg, sizeof work.arg, "%s", arg);
    work.err[0] = 0;
    SDL_SetAtomicInt(&work.finished, 0);
    SDL_SetAtomicInt(&work.progress.done, 0);
    SDL_SetAtomicInt(&work.progress.total, 0);
    work.thread = SDL_CreateThread(worker, "launcher work", NULL);
    if (!work.thread)
        fatal("cannot start a thread: %s", SDL_GetError());
}

static void start_game(void);

static void translate(bool play_after, Page back)
{
    work.play_after = play_after;
    work.back = back;
    page = PAGE_TRANSLATE;
    start_job(JOB_TRANSLATE, "");
}

static void job_done(void)
{
    switch (work.job) {
    case JOB_INSTALL:
        if (work.result) {
            WARN("install: %s", work.err);
            show_error(tr(reason(work.result)), work.err);
            page = first_start ? PAGE_WELCOME : PAGE_TOOLS;
            break;
        }
        module_installed(config, sizeof config);
        load_pictures();
        count_maps();
        if (first_start) {
            apply_style(improvements);
            page = PAGE_DS;
            status[0] = 0;
        } else {
            /* another game needs its own translation, so it comes now and
             * not when the player presses Play */
            say("%s", tr(T_GAME_COPIED));
            translate(false, PAGE_MAIN);
        }
        break;
    case JOB_DS:
    case JOB_MAP:
        if (work.result < 0) {
            WARN("maps: %s", work.err);
            show_error(tr(reason(work.result)), work.err);
            break;
        }
        count_maps();
        if (work.job == JOB_DS)
            say(tr(T_DS_DONE), work.result);
        else
            say(tr(T_MAP_DONE), work.name);
        if (page == PAGE_DS)
            translate(false, PAGE_MAIN);
        break;
    case JOB_TRANSLATE:
        page = work.back;
        first_start = false;
        if (work.result) {
            WARN("%s", work.err);
            show_error(tr(T_TRANSLATE_FAILED), work.err);
            break;
        }
        if (work.play_after)
            start_game();
        else if (work.back == PAGE_TOOLS)
            say("%s", tr(T_TRANSLATED));
        break;
    }
}

static void poll_work(void)
{
    if (work.thread && SDL_GetAtomicInt(&work.finished)) {
        SDL_WaitThread(work.thread, NULL);
        work.thread = NULL;
        job_done();
    }
}

/* ---- test scripts ----
 * --script FILE, timed like the game's (runtime/platform_sdl.c):
 *   2.0 click 160 200    a click at design pixels of the 800x600 window
 *   2.5 key Tab          a key, by SDL's name for it
 *   3.0 choose PATH      the answer to the next file or folder dialog,
 *                        which then does not open
 *   4.0 shot NAME        the next frame as <--shots DIR>/NAME.png
 *   4.5 game ARGS        more options for the next start of the game, such
 *                        as a script of its own (no spaces in them)
 *   9.0 quit
 * With SDL_VIDEO_DRIVER=offscreen no window appears on the screen. */

typedef struct {
    double t;
    char action[16];
    char arg[1024];
} Step;
static Step steps[128];
static int nsteps, next_step;
static uint64_t script_start;
static char script_answer[2048];
static bool answer_pending;
static char script_game_args[1024];

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        fatal("cannot open script %s", path);
    char line[1100];
    while (fgets(line, sizeof line, f) && nsteps < (int)(sizeof steps / sizeof steps[0])) {
        Step *st = &steps[nsteps];
        int used = 0;
        if (line[0] == '#' || sscanf(line, "%lf %15s %n", &st->t, st->action, &used) < 2)
            continue;
        snprintf(st->arg, sizeof st->arg, "%s", line + used);
        st->arg[strcspn(st->arg, "\r\n")] = 0;
        nsteps++;
    }
    fclose(f);
    script_start = host_time_us();
}

/* false once the script says quit */
static bool run_script(void)
{
    double t = (host_time_us() - script_start) / 1e6;
    while (next_step < nsteps && steps[next_step].t <= t) {
        Step *st = &steps[next_step++];
        float x, y;
        if (!strcmp(st->action, "click") && sscanf(st->arg, "%f %f", &x, &y) == 2) {
            ui_click(x, y);
        } else if (!strcmp(st->action, "key")) {
            ui_press(SDL_GetKeyFromName(st->arg));
        } else if (!strcmp(st->action, "choose")) {
            snprintf(script_answer, sizeof script_answer, "%s", st->arg);
            answer_pending = true;
        } else if (!strcmp(st->action, "shot") && opt_shot_dir) {
            char path[1200];
            snprintf(path, sizeof path, "%s/%s.png", opt_shot_dir, st->arg);
            ui_shot(path);
        } else if (!strcmp(st->action, "game")) {
            snprintf(script_game_args, sizeof script_game_args, "%s", st->arg);
        } else if (!strcmp(st->action, "quit")) {
            return false;
        }
    }
    return true;
}

/* ---- the system's file and folder dialogs ---- */

static struct {
    SDL_Mutex *lock;
    bool open, answered, chosen;
    Job job;                    /* what the chosen path is for */
    char path[2048];
} dialog;

/* may come on another thread */
static void SDLCALL dialog_answer(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    SDL_LockMutex(dialog.lock);
    if (files && files[0]) {
        snprintf(dialog.path, sizeof dialog.path, "%s", files[0]);
        dialog.chosen = true;
    } else if (!files) {
        WARN("the dialog failed: %s", SDL_GetError());
    }
    dialog.answered = true;
    SDL_UnlockMutex(dialog.lock);
}

static void open_dialog(Job job)
{
    static const SDL_DialogFileFilter nds[] = {{"Nintendo DS", "nds"}};
    static const SDL_DialogFileFilter maps[] = {{"Die Siedler II", "swd;wld;SWD;WLD"}};
    SDL_LockMutex(dialog.lock);
    dialog.open = true;
    dialog.answered = dialog.chosen = false;
    dialog.job = job;
    if (answer_pending) {
        snprintf(dialog.path, sizeof dialog.path, "%s", script_answer);
        dialog.answered = dialog.chosen = true;
        answer_pending = false;
    }
    bool answered = dialog.answered;
    SDL_UnlockMutex(dialog.lock);
    if (answered)
        return;
    if (job == JOB_INSTALL)
#ifdef __ANDROID__
        android_pick_folder(dialog_answer, NULL);
#else
        SDL_ShowOpenFolderDialog(dialog_answer, NULL, ui_window(), NULL, false);
#endif
    else if (job == JOB_DS)
        SDL_ShowOpenFileDialog(dialog_answer, NULL, ui_window(), nds, 1, NULL, false);
    else
        SDL_ShowOpenFileDialog(dialog_answer, NULL, ui_window(), maps, 1, NULL, false);
}

static void poll_dialog(void)
{
    SDL_LockMutex(dialog.lock);
    bool done = dialog.open && dialog.answered, chosen = dialog.chosen;
    if (done)
        dialog.open = false;
    SDL_UnlockMutex(dialog.lock);
    if (!done || !chosen)
        return;
    status[0] = 0;
    if (dialog.job == JOB_INSTALL)
        page = PAGE_COPY;
    start_job(dialog.job, dialog.path);
}

/* ---- the game ---- */

static struct {
    SDL_Process *proc;
    SDL_IOStream *out;
    uint64_t started;
    char line[1024];
    size_t len;
    char fatal_msg[1024];       /* the runtime's fatal error */
    char game_msg[1024];        /* the game's own error lines */
    bool outer_error;           /* the game gave up ("OUTER MAIN LOOP ERROR") */
    SDL_Time started_at;        /* wall clock, for the age of HEAP.LOG */
} child;

static void game_line(const char *s)
{
    if (!strncmp(s, "[fatal] ", 8)) {
        if (!child.fatal_msg[0])
            snprintf(child.fatal_msg, sizeof child.fatal_msg, "%.1000s", s + 8);
        return;
    }
    /* the runtime's log lines are in the log already, and so is the
     * state fatal() adds in indented lines */
    if (s[0] == '[' || s[0] == ' ' || !s[0])
        return;
    /* the game prints to the DOS console, which reaches only this pipe */
    INFO("game: %s", s);
    /* "CRITICAL ERROR: FILE::RESET: ..." says what failed, and "OUTER MAIN
     * LOOP ERROR: ..." that the game gave up (docs/game-notes.md) */
    if (strstr(s, "CRITICAL ERROR") || strstr(s, "OUTER MAIN LOOP ERROR")) {
        size_t k = strlen(child.game_msg);
        snprintf(child.game_msg + k, sizeof child.game_msg - k, "%s%.500s", k ? "\n" : "", s);
    }
    if (strstr(s, "OUTER MAIN LOOP ERROR"))
        child.outer_error = true;
}

static void read_game(void)
{
    char buf[4096];
    size_t n;
    while ((n = SDL_ReadIO(child.out, buf, sizeof buf)) > 0) {
        for (size_t i = 0; i < n; i++) {
            if (buf[i] == '\n' || buf[i] == '\r') {
                child.line[child.len] = 0;
                game_line(child.line);
                child.len = 0;
            } else if (child.len + 1 < sizeof child.line) {
                child.line[child.len++] = buf[i];
            }
        }
    }
}

static void start_game(void)
{
#ifdef __ANDROID__
    /* as the -v the other systems pass the game below */
    play_here = true;
    int setting = settings_get(SET_LOG, 0);
    if (setting > 0 && setting <= 2)
        log_level = LOG_INFO + setting;
    return;
#endif
    /* the window's own options go along but its test script; the game's
     * arguments stay last */
    const char *args[96];
    int n = 0, i;
    for (i = 0; i < saved_argc && n < 76; i++) {
        if (!strcmp(saved_argv[i], "--"))
            break;
        if (!strcmp(saved_argv[i], "--script")) {
            i++;
            continue;
        }
        args[n++] = saved_argv[i];
    }
    args[n++] = "-g";
    args[n++] = game_path;
    args[n++] = "--gen";
    args[n++] = gen_path;
    args[n++] = "--launched";
    /* the log setting: -v -v puts debug lines into the log, a third
     * trace lines */
    int log = settings_get(SET_LOG, 0);
    for (int k = 0; log > 0 && log <= 2 && k <= log; k++)
        args[n++] = "-v";
    static char extra[sizeof script_game_args];
    snprintf(extra, sizeof extra, "%s", script_game_args);
    script_game_args[0] = 0;
    for (char *a = strtok(extra, " "); a && n < 88; a = strtok(NULL, " "))
        args[n++] = a;
    for (; i < saved_argc && n < 94; i++)
        args[n++] = saved_argv[i];
    args[n] = NULL;
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    child.proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!child.proc) {
        WARN("cannot start the game: %s", SDL_GetError());
        char text[256];
        snprintf(text, sizeof text, tr(T_GAME_CRASHED), -1);
        show_error(text, SDL_GetError());
        return;
    }
    INFO("started the game");
    child.out = SDL_GetProcessOutput(child.proc);
    child.started = host_time_us();
    /* a second early, since file times can be coarse */
    if (SDL_GetCurrentTime(&child.started_at))
        child.started_at -= SDL_NS_PER_SECOND;
    else
        child.started_at = 0;
    child.len = 0;
    child.fatal_msg[0] = child.game_msg[0] = 0;
    child.outer_error = false;
    status[0] = 0;
    SDL_HideWindow(ui_window());
}

static void game_ended(int code)
{
    INFO("the game ended with code %d", code);
    /* An exit right after the start would only repeat. */
    bool ran = host_time_us() - child.started > 3000000;
    if ((code == 2 || code == 3) && ran && !child.fatal_msg[0]) {
        start_game();
        if (child.proc)
            return;
    }
    SDL_ShowWindow(ui_window());
    SDL_RaiseWindow(ui_window());
    char text[256];
    if (child.fatal_msg[0]) {
        show_error(tr(T_GAME_FAILED), child.fatal_msg);
    } else if (child.outer_error) {
        if (strstr(child.game_msg, "HEAP"))
            log_heap_file(child.started_at);
        show_error(tr(T_GAME_FAILED), child.game_msg);
    } else if (code < 0 || code > 3) {
        snprintf(text, sizeof text, tr(T_GAME_CRASHED), code);
        show_error(text, tr(T_SEE_LOG));
    }
}

static void poll_game(void)
{
    if (!child.proc)
        return;
    read_game();
    int code = -1;
    if (!SDL_WaitProcess(child.proc, false, &code))
        return;
    read_game();
    if (child.len) {
        child.line[child.len] = 0;
        game_line(child.line);
        child.len = 0;
    }
    SDL_DestroyProcess(child.proc);
    child.proc = NULL;
    game_ended(code);
}

static void play(void)
{
    if (module_translated(game_path, gen_path))
        start_game();
    else
        translate(true, PAGE_MAIN);
}

/* ---- updates (update.c) ---- */

static void poll_update(bool *quit)
{
    static UpdateState last = UPD_IDLE;
    UpdateState s = update_state();
    if (s == last)
        return;
    last = s;
    if (s == UPD_RESTART) {
        /* the installer or the new program takes over */
        *quit = true;
    } else if (s == UPD_FAILED && page == PAGE_UPDATE) {
        page = PAGE_MAIN;
        show_error(tr(T_UPDATE_FAILED), update_error());
    } else if (update_asked && (s == UPD_CURRENT || s == UPD_FAILED || s == UPD_AVAILABLE)) {
        update_asked = false;
        if (s == UPD_CURRENT)
            say("%s", tr(T_UPDATE_NONE));
        else if (s == UPD_FAILED)
            say("%s", tr(T_UPDATE_CHECK_FAILED));
        else
            say(tr(T_UPDATE_AVAILABLE), update_version());
    }
}

/* ---- the pages ---- */

static bool busy(void)
{
    return work.thread || dialog.open;
}

/* The first start's window: the logo and name above, a framed window below
 * as the game frames its own. */
#define WIN_X 60.f
#define WIN_Y 132.f
#define WIN_W 680.f
#define WIN_H 440.f
#define IN_X (WIN_X + 30)
#define IN_W (WIN_W - 60)
#define BTN_Y (WIN_Y + WIN_H - 30 - 36)

static void header(void)
{
    ui_logo(40, 22, 88);
    ui_title(138, 22, "ReSettlered II");
    ui_text(FONT_BODY, 144, 90, UI_MUTED, tr(T_SUBTITLE));
    /* the other language, in its own name */
    bool de = texts == launcher_de;
    if (ui_button(UI_W - 40 - 120, 34, 120, 30, de ? "English" : "Deutsch", BUTTON_GREEN)) {
        settings_set(SET_LANGUAGE, !de);
        choose_language();
    }
}

static void show_status(float x, float y, float w)
{
    if (status[0])
        ui_paragraph(FONT_BODY, x, y, w, UI_GOLD, status);
}

static void page_welcome(bool *quit)
{
    header();
    float y = ui_frame(WIN_X, WIN_Y, WIN_W, WIN_H, tr(T_WELCOME_TITLE));
    y += 12 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_WELCOME_TEXT));
    y += 18 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_WELCOME_COPY));
    ui_checkbox(IN_X, y, IN_W, tr(T_IMPROVEMENTS), &improvements);
    y += 30;
    ui_paragraph(FONT_SMALL, IN_X + 30, y, IN_W - 30, UI_MUTED, tr(T_IMPROVEMENTS_HINT));
    bool b = busy();
    if (ui_button(IN_X, BTN_Y, 180, 36, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE))
        *quit = true;
    if ((ui_button(IN_X + IN_W - 260, BTN_Y, 260, 36, tr(T_CHOOSE_FOLDER), BUTTON_GREEN) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog(JOB_INSTALL);
}

static void page_copy(void)
{
    header();
    float y = ui_frame(WIN_X, WIN_Y, WIN_W, WIN_H, tr(T_COPY_TITLE));
    char line[2400];
    snprintf(line, sizeof line, tr(T_COPY_FROM), work.arg);
    y += 16 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_MUTED, line);
    int done = SDL_GetAtomicInt(&work.progress.done), total = SDL_GetAtomicInt(&work.progress.total);
    ui_progress(IN_X, y + 10, IN_W, 28, total > 0 ? (float)done / total : -1);
    if (total > 0) {
        snprintf(line, sizeof line, tr(T_COPY_AMOUNT), done >> 10, (total + 1023) >> 10);
        ui_text(FONT_SMALL, IN_X, y + 48, UI_MUTED, line);
    }
}

static void page_ds(void)
{
    header();
    float y = ui_frame(WIN_X, WIN_Y, WIN_W, WIN_H, tr(T_DS_TITLE));
    y += 14 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_DS_TEXT));
    show_status(IN_X, y, IN_W);
    bool b = busy();
    if (b)
        ui_progress(IN_X, BTN_Y - 40, IN_W, 16, -1);
    if ((ui_button(IN_X + IN_W - 480, BTN_Y, 200, 36, tr(T_SKIP), BUTTON_GREEN) || ui_key(SDLK_ESCAPE)) && !b) {
        status[0] = 0;
        translate(false, PAGE_MAIN);
    }
    if ((ui_button(IN_X + IN_W - 260, BTN_Y, 260, 36, tr(T_DS_CHOOSE), BUTTON_GREEN) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog(JOB_DS);
}

static void page_translate(void)
{
    if (first_start) {
        header();
        float y = ui_frame(WIN_X, WIN_Y, WIN_W, WIN_H, tr(T_TRANSLATE_TITLE));
        y += 14 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_TRANSLATE_TEXT));
        ui_progress(IN_X, y + 16, IN_W, 28, -1);
        return;
    }
    /* later, over the game's picture */
    set_backdrop(&pic_main);
    float y = ui_frame(130, 190, UI_W - 260, 220, tr(T_TRANSLATE_TITLE));
    y += 10 + ui_paragraph(FONT_BODY, 160, y, UI_W - 320, UI_TEXT, tr(T_TRANSLATE_TEXT));
    ui_progress(160, y + 6, UI_W - 320, 22, -1);
}

static void page_update(void)
{
    set_backdrop(&pic_main);
    char text[400];
    snprintf(text, sizeof text, tr(T_UPDATE_TEXT), update_version());
    float y = ui_frame(130, 190, UI_W - 260, 220, tr(T_UPDATE_TITLE));
    y += 10 + ui_paragraph(FONT_BODY, 160, y, UI_W - 320, UI_TEXT, text);
    ui_progress(160, y + 6, UI_W - 320, 22, update_progress());
}

/* The game's main menu: buttons 200 by 20 from 60,140, 30 apart, the red
 * one at 380 (docs/game-notes.md), here in design pixels. */
#define COL_X (60 * UI_GAME)
#define COL_Y (140 * UI_GAME)
#define COL_W (200 * UI_GAME)
#define COL_H (21 * UI_GAME)
#define COL_STEP (30 * UI_GAME)
#define COL_QUIT (380 * UI_GAME)

static void bottom_lines(void)
{
    char v[160];
    snprintf(v, sizeof v, "ReSettlered II - %s %s - %s", rt_platform, rt_arch, rt_revision);
    ui_gold(FONT_SMALL, COL_X, 448 * UI_GAME, v);
    ui_gold(FONT_SMALL, COL_X, 464 * UI_GAME, edition());
}

static void page_main(bool *quit)
{
    set_backdrop(&pic_main);
    /* the English pictures leave the title to the game, which writes it */
    if (strcmp(config, "s2_v151.json"))
        ui_gold(FONT_PAGE, 48 * UI_GAME, 46 * UI_GAME, "The Settlers II Gold Edition");
    bool b = busy();
    if ((ui_button(COL_X, COL_Y, COL_W, COL_H, tr(T_PLAY), BUTTON_GREEN) || ui_key(SDLK_RETURN)) && !b)
        play();
    if (ui_button(COL_X, COL_Y + COL_STEP, COL_W, COL_H, tr(T_MAPS), BUTTON_GREEN) && !b) {
        status[0] = 0;
        page = PAGE_MAPS;
    }
    if (ui_button(COL_X, COL_Y + 2 * COL_STEP, COL_W, COL_H, tr(T_SETTINGS), BUTTON_GREEN) && !b) {
        status[0] = 0;
        page = PAGE_SETTINGS;
    }
    if (ui_button(COL_X, COL_Y + 3 * COL_STEP, COL_W, COL_H, tr(T_TOOLS), BUTTON_GREEN) && !b) {
        status[0] = 0;
        page = PAGE_TOOLS;
    }
    if ((ui_button(COL_X, COL_QUIT, COL_W, COL_H, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !b)
        *quit = true;
    float sy = COL_Y + 4 * COL_STEP + 16;
    if (update_state() == UPD_AVAILABLE) {
        char line[200];
        snprintf(line, sizeof line, tr(T_UPDATE_AVAILABLE), update_version());
        ui_gold(FONT_BODY, COL_X, sy, line);
        if (ui_button(COL_X, sy + 30, COL_W, COL_H, tr(T_UPDATE_BUTTON), BUTTON_GREEN) && !b) {
            status[0] = 0;
            update_start();
            page = PAGE_UPDATE;
        }
        sy += 30 + COL_H + 14;
    }
    show_status(COL_X, sy, 330);
    bottom_lines();
}

/* The pages below, as the game's options page: its picture, the title on
 * top, a column of buttons in the middle and the red Zurück at the foot. */
#define SUB_X 240.f
#define SUB_W 320.f
#define SUB_Y 222.f
#define SUB_STEP (30 * UI_GAME)

static float sub_page(Text title, const char *text)
{
    set_backdrop(&pic_options);
    const char *t = tr(title);
    ui_gold(FONT_PAGE, (UI_W - ui_text_width(FONT_PAGE, t)) / 2, 24, t);
    return 92 + ui_paragraph(FONT_BODY, 130, 92, UI_W - 260, UI_TEXT, text);
}

static bool sub_button(int row, const char *label)
{
    return ui_button(SUB_X, SUB_Y + row * SUB_STEP, SUB_W, COL_H, label, BUTTON_GREEN) && !busy();
}

static void sub_back(void)
{
    show_status(130, SUB_Y + 7 * SUB_STEP + 4, UI_W - 260);
    if ((ui_button(275, 440 * UI_GAME, 250, COL_H, tr(T_BACK), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !busy()) {
        status[0] = 0;
        page = PAGE_MAIN;
    }
}

static void page_maps(void)
{
    char counts[160];
    snprintf(counts, sizeof counts, tr(T_MAPS_COUNT), own_count, ds_count);
    float y = sub_page(T_MAPS, tr(T_MAPS_TEXT));
    ui_gold(FONT_BODY, 130, y + 8, counts);
    if (sub_button(0, tr(T_DS_IMPORT)))
        open_dialog(JOB_DS);
    if (sub_button(1, tr(T_MAP_IMPORT)))
        open_dialog(JOB_MAP);
    if (sub_button(2, tr(T_MAPS_OPEN))) {
        char worlds[1300];
        worlds_dir(worlds, sizeof worlds);
        open_path(worlds);
    }
    if (work.thread)
        ui_progress(SUB_X, SUB_Y + 3 * SUB_STEP + 6, SUB_W, 14, -1);
    sub_back();
}

static void page_settings(void)
{
    sub_page(T_SETTINGS, tr(T_SETTINGS_TEXT));
    char label[160];
    int fullscreen = settings_get("fullscreen", 0);
    snprintf(label, sizeof label, tr(T_SET_FULLSCREEN), tr(fullscreen ? T_ON : T_OFF));
    if (sub_button(0, label))
        settings_set("fullscreen", !fullscreen);
    int smooth = settings_get("smooth", 0);
    snprintf(label, sizeof label, tr(T_SET_SCALING), tr(smooth ? T_SMOOTH : T_SHARP));
    if (sub_button(1, label))
        settings_set("smooth", !smooth);
    static const Text music[] = {T_MUSIC_AUTO, T_MUSIC_FM, T_MUSIC_GM, T_OFF};
    int m = settings_get("music", MUSIC_AUTO);
    if (m < MUSIC_AUTO || m > MUSIC_OFF)
        m = MUSIC_AUTO;
    snprintf(label, sizeof label, tr(T_SET_MUSIC), tr(music[m]));
    if (sub_button(2, label))
        settings_set("music", (m + 1) % 4);
    if (sub_button(3, tr(T_SET_LANGUAGE))) {
        settings_set(SET_LANGUAGE, texts != launcher_de);
        choose_language();
    }
    int style = settings_get(SET_STYLE, 1);
    snprintf(label, sizeof label, tr(T_SET_STYLE), tr(style ? T_STYLE_RS : T_STYLE_ORIGINAL));
    if (sub_button(4, label))
        apply_style(!style);
    static const Text logs[] = {T_LOG_NORMAL, T_LOG_DEBUG, T_LOG_TRACE};
    int log = settings_get(SET_LOG, 0);
    if (log < 0 || log > 2)
        log = 0;
    snprintf(label, sizeof label, tr(T_SET_LOG), tr(logs[log]));
    if (sub_button(5, label))
        settings_set(SET_LOG, (log + 1) % 3);
    static const Text channels[] = {T_OFF, T_UPD_STABLE, T_UPD_NIGHTLY};
    int ch = settings_get(SET_UPDATES, UPDATE_DEFAULT);
    if (ch < UPDATE_OFF || ch > UPDATE_NIGHTLY)
        ch = UPDATE_DEFAULT;
    snprintf(label, sizeof label, tr(T_SET_UPDATES), tr(channels[ch]));
    if (sub_button(6, label)) {
        /* stable, nightly, off; another channel may offer another version */
        ch = ch == UPDATE_STABLE ? UPDATE_NIGHTLY : ch == UPDATE_NIGHTLY ? UPDATE_OFF : UPDATE_STABLE;
        settings_set(SET_UPDATES, ch);
        if (update_possible())
            update_check(ch, data_dir);
    }
    sub_back();
}

static void check_copy(void)
{
    static const char *const needed[] = {"S2.EXE", "DATA", "GFX", "DRIVERS"};
    char name[256];
    bool ok = module_installed(name, sizeof name);
    for (size_t i = 0; ok && i < sizeof needed / sizeof needed[0]; i++) {
        char *p = find_file(game_path, needed[i]);
        ok = p != NULL;
        free(p);
    }
    if (ok)
        say(tr(T_CHECK_OK), edition());
    else
        show_error(tr(T_CHECK_BAD), game_path);
}

static void page_tools(void)
{
    sub_page(T_TOOLS, tr(T_TOOLS_TEXT));
    char path[1400];
    if (sub_button(0, tr(T_CHANGE_FOLDER)))
        open_dialog(JOB_INSTALL);
    if (sub_button(1, tr(T_RETRANSLATE)))
        translate(false, PAGE_TOOLS);
    if (sub_button(2, tr(T_CHECK)))
        check_copy();
    if (sub_button(3, tr(T_OPEN_SAVES))) {
        saves_dir(path, sizeof path);
        open_path(path);
    }
    if (sub_button(4, tr(T_OPEN_DATA)))
        open_path(data_dir);
    if (sub_button(5, tr(T_OPEN_LOG)))
        open_path(rt_log_path());
    if (sub_button(6, tr(T_CHECK_UPDATES))) {
        if (update_possible()) {
            int ch = settings_get(SET_UPDATES, UPDATE_DEFAULT);
            update_check(ch == UPDATE_OFF ? UPDATE_STABLE : ch, data_dir);
            update_asked = true;
            status[0] = 0;
        } else {
            say("%s", tr(T_UPDATE_SELF_BUILT));
        }
    }
    sub_back();
}

/* the window that wants an OK, above whatever page is shown */
static void draw_modal(void)
{
    ui_dim();
    ui_block(false);
    const float x = 130, w = UI_W - 260;
    float h = 150 + ui_paragraph_height(FONT_BODY, w - 60, modal.text) +
              (modal.detail[0] ? ui_paragraph_height(FONT_SMALL, w - 60, modal.detail) + 10 : 0);
    if (h > UI_H - 80)
        h = UI_H - 80;
    float y0 = (UI_H - h) / 2;
    float y = ui_frame(x, y0, w, h, tr(T_ERROR));
    y += 6 + ui_paragraph(FONT_BODY, x + 30, y, w - 60, UI_ERROR, modal.text);
    if (modal.detail[0])
        ui_paragraph(FONT_SMALL, x + 30, y + 4, w - 60, UI_TEXT, modal.detail);
    float by = y0 + h - 30 - 34;
    if (ui_button(x + 30, by, 200, 34, tr(T_OPEN_LOG), BUTTON_GREEN))
        open_path(rt_log_path());
    if (ui_button(x + w - 30 - 140, by, 140, 34, tr(T_OK), BUTTON_GREEN) ||
        ui_key(SDLK_RETURN) || ui_key(SDLK_ESCAPE))
        modal.open = false;
}

int launcher_run(int argc, char **argv)
{
    saved_argc = argc;
    saved_argv = argv;
    const char *data = user_dir();
    if (!data)
        fatal("ReSettlered II has no data folder: give --user-dir DIR");
    snprintf(data_dir, sizeof data_dir, "%s", data);
    snprintf(game_path, sizeof game_path, "%s", module_installed_dir());
    snprintf(gen_path, sizeof gen_path, "%sgen", data);
    snprintf(ds_path, sizeof ds_path, "%sdsmaps", data);
    settings_load();
    choose_language();
    dialog.lock = SDL_CreateMutex();
    if (!ui_open("ReSettlered II"))
        fatal("cannot open the launcher window: %s", SDL_GetError());
    first_start = !module_installed(config, sizeof config);
    page = first_start ? PAGE_WELCOME : PAGE_MAIN;
    if (!first_start) {
        load_pictures();
        count_maps();
    }
    INFO("launcher: data folder %s, %s", data, first_start ? "no game yet" : config);
    if (opt_script)
        load_script(opt_script);
    if (update_possible() && (!opt_script || SDL_getenv("S2R_UPDATE_URL")))
        update_check(settings_get(SET_UPDATES, UPDATE_DEFAULT), data_dir);

    bool quit = false, again = false;
    while (!quit && !play_here) {
        UpdateState us = update_state();
        bool moving = work.thread || page == PAGE_COPY || page == PAGE_TRANSLATE || opt_script ||
                      us == UPD_CHECKING || us == UPD_DOWNLOADING || us == UPD_INSTALLING;
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, child.proc ? 100 : again ? 0 : moving ? 16 : 500)) {
            do {
                if ((e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) && !child.proc)
                    quit = true;
                ui_event(&e);
            } while (SDL_PollEvent(&e));
        }
        if (opt_script && !run_script())
            quit = true;
        poll_dialog();
        poll_work();
        poll_game();
        poll_update(&quit);
        if (child.proc)
            continue;           /* hidden while the game runs */
        ui_begin();
        if (page <= PAGE_DS || (page == PAGE_TRANSLATE && first_start))
            set_backdrop(NULL);
        ui_block(modal.open);
        switch (page) {
        case PAGE_WELCOME: page_welcome(&quit); break;
        case PAGE_COPY: page_copy(); break;
        case PAGE_DS: page_ds(); break;
        case PAGE_TRANSLATE: page_translate(); break;
        case PAGE_MAIN: page_main(&quit); break;
        case PAGE_MAPS: page_maps(); break;
        case PAGE_SETTINGS: page_settings(); break;
        case PAGE_TOOLS: page_tools(); break;
        case PAGE_UPDATE: page_update(); break;
        }
        if (modal.open)
            draw_modal();
        again = ui_end();
    }
    /* only a test script quits while the game runs */
    if (child.proc)
        SDL_KillProcess(child.proc, false);
    ui_close();
    if (play_here) {
        game_dir = game_path;
        return -1;
    }
    return 0;
}

const char *launcher_gen_dir(void)
{
    return play_here ? gen_path : NULL;
}
