/* The launcher window (docs/launcher.md): what the launcher build shows
 * when it is started without a game to play, so players never need the
 * command line.
 *
 * The first start asks for the game folder, copies the game into the data
 * folder (install.c), offers to take the maps of a Die Siedler DS image
 * (dsmaps.c) and translates S2.EXE (module_tcc.c). Afterwards the main page
 * starts the game, takes another game folder or DS maps and opens the log.
 * Copying and translating run on a thread of their own while the window
 * shows how far they have come. The window plays no sound.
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

#include "host.h"
#include "launcher.h"
#include "module.h"
#include "rt.h"
#include "ui.h"

typedef enum {
    PAGE_WELCOME,               /* first start: no copy of the game yet */
    PAGE_COPY,
    PAGE_DS,                    /* first start: the optional Siedler DS image */
    PAGE_TRANSLATE,
    PAGE_MAIN,
} Page;

static Page page;
static bool first_start;
static char config[256];        /* the copy's version, as the name of its config */
static char game_path[1200], gen_path[1200], ds_path[1200];
static int ds_count;
static int saved_argc;
static char **saved_argv;

/* what the last action did, shown on the page */
static char status[512], detail[1024];
static bool status_error, offer_log;

static const char *const *texts = launcher_en;

const char *tr(Text t)
{
    return texts[t] ? texts[t] : launcher_en[t];
}

static void choose_language(void)
{
    int n = 0;
    SDL_Locale **loc = SDL_GetPreferredLocales(&n);
    if (loc && n > 0 && loc[0]->language && !strcmp(loc[0]->language, "de"))
        texts = launcher_de;
    SDL_free(loc);
}

static void say(bool error, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(status, sizeof status, fmt, ap);
    va_end(ap);
    status_error = error;
    detail[0] = 0;
    offer_log = error;
}

static void count_ds_maps(void)
{
    int n = 0;
    char **names = SDL_GlobDirectory(ds_path, "*.SWD", SDL_GLOB_CASEINSENSITIVE, &n);
    SDL_free(names);
    ds_count = names ? n : 0;
}

static Text reason(int r)
{
    switch (r) {
    case LAUNCH_NOT_DS: return T_NOT_DS;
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

static void open_log(void)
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

/* ---- copying, DS maps and translating, on a thread of their own ---- */

typedef enum { JOB_INSTALL, JOB_DS, JOB_TRANSLATE } Job;

static struct {
    Job job;
    char arg[2048];
    SDL_Thread *thread;
    SDL_AtomicInt finished;
    int result;
    char err[4400];
    Progress progress;
    bool play_after;            /* translating because Play was pressed */
} work;

static int SDLCALL worker(void *data)
{
    (void)data;
    switch (work.job) {
    case JOB_INSTALL:
        work.result = module_install(work.arg, &work.progress, work.err, sizeof work.err);
        break;
    case JOB_DS:
        work.result = dsmaps_import(work.arg, ds_path, work.err, sizeof work.err);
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

static void translate(bool play_after)
{
    work.play_after = play_after;
    page = PAGE_TRANSLATE;
    start_job(JOB_TRANSLATE, "");
}

static void job_done(void)
{
    switch (work.job) {
    case JOB_INSTALL:
        if (work.result) {
            WARN("install: %s", work.err);
            say(true, "%s %s", tr(reason(work.result)), tr(T_SEE_LOG));
            page = first_start ? PAGE_WELCOME : PAGE_MAIN;
            break;
        }
        module_installed(config, sizeof config);
        say(false, "%s", tr(T_GAME_COPIED));
        /* another game needs its own translation, so it comes now and
         * not when the player presses Play */
        if (first_start) {
            page = PAGE_DS;
            status[0] = 0;
        } else {
            translate(false);
        }
        break;
    case JOB_DS:
        if (work.result < 0) {
            WARN("ds maps: %s", work.err);
            say(true, "%s %s", tr(reason(work.result)), tr(T_SEE_LOG));
            break;
        }
        count_ds_maps();
        say(false, tr(T_DS_DONE), work.result);
        if (page == PAGE_DS)
            translate(false);
        break;
    case JOB_TRANSLATE:
        if (work.result) {
            WARN("%s", work.err);
            say(true, "%s %s", tr(T_TRANSLATE_FAILED), tr(T_SEE_LOG));
            page = PAGE_MAIN;
            first_start = false;
            break;
        }
        page = PAGE_MAIN;
        first_start = false;
        if (work.play_after)
            start_game();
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
        SDL_ShowOpenFolderDialog(dialog_answer, NULL, ui_window(), NULL, false);
    else
        SDL_ShowOpenFileDialog(dialog_answer, NULL, ui_window(), nds, 1, NULL, false);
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
    /* the window's own options go along but its test script; the game's
     * arguments stay last */
    const char *args[96];
    int n = 0, i;
    for (i = 0; i < saved_argc && n < 80; i++) {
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
        say(true, tr(T_GAME_CRASHED), -1);
        return;
    }
    INFO("started the game");
    child.out = SDL_GetProcessOutput(child.proc);
    child.started = host_time_us();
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
    if (child.fatal_msg[0]) {
        say(true, "%s", tr(T_GAME_FAILED));
        snprintf(detail, sizeof detail, "%s", child.fatal_msg);
    } else if (child.outer_error) {
        say(true, "%s", tr(T_GAME_FAILED));
        snprintf(detail, sizeof detail, "%s", child.game_msg);
    } else if (code < 0 || code > 3) {
        say(true, tr(T_GAME_CRASHED), code);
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
        translate(true);
}

/* ---- the pages ---- */

#define LEFT 60.f
#define RIGHT 740.f
#define WIDTH (RIGHT - LEFT)
#define TOP 176.f
#define BOTTOM 520.f            /* the row of buttons at the foot */

static void header(void)
{
    ui_logo(46, 30, 104);
    ui_title(160, 34, "ReSettlered");
    ui_text(FONT_BODY, 166, 112, UI_MUTED, tr(T_SUBTITLE));
}

static float heading(const char *s)
{
    ui_text(FONT_HEADING, LEFT, TOP, UI_GOLD, s);
    return TOP + ui_line_height(FONT_HEADING) + 8;
}

/* the status of the last action; returns the y below it */
static float show_status(float x, float y, float w)
{
    if (!status[0])
        return y;
    y += ui_paragraph(FONT_BODY, x, y, w, status_error ? UI_ERROR : UI_GOLD, status);
    if (detail[0])
        y += 4 + ui_paragraph(FONT_SMALL, x, y + 4, w, UI_TEXT, detail);
    return y;
}

static bool busy(void)
{
    return work.thread || dialog.open;
}

static void page_welcome(bool *quit)
{
    float y = heading(tr(T_WELCOME_TITLE));
    y += 14 + ui_paragraph(FONT_BODY, LEFT, y, WIDTH, UI_TEXT, tr(T_WELCOME_TEXT));
    y += 14 + ui_paragraph(FONT_BODY, LEFT, y, WIDTH, UI_TEXT, tr(T_WELCOME_COPY));
    show_status(LEFT, y, WIDTH);
    bool b = busy();
    if (ui_button(LEFT, BOTTOM, 180, 40, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE))
        *quit = true;
    if (offer_log && ui_button(LEFT + 200, BOTTOM, 180, 40, tr(T_OPEN_LOG), BUTTON_GREEN))
        open_log();
    if ((ui_button(RIGHT - 260, BOTTOM, 260, 40, tr(T_CHOOSE_FOLDER), BUTTON_GREEN) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog(JOB_INSTALL);
}

static void page_copy(void)
{
    float y = heading(tr(T_COPY_TITLE));
    char line[2400];
    snprintf(line, sizeof line, tr(T_COPY_FROM), work.arg);
    y += 10 + ui_paragraph(FONT_BODY, LEFT, y, WIDTH, UI_MUTED, line);
    int done = SDL_GetAtomicInt(&work.progress.done), total = SDL_GetAtomicInt(&work.progress.total);
    ui_progress(LEFT, y + 20, WIDTH, 28, total > 0 ? (float)done / total : -1);
    if (total > 0) {
        snprintf(line, sizeof line, tr(T_COPY_AMOUNT), done >> 10, (total + 1023) >> 10);
        ui_text(FONT_SMALL, LEFT, y + 56, UI_MUTED, line);
    }
}

static void page_ds(void)
{
    float y = heading(tr(T_DS_TITLE));
    y += 14 + ui_paragraph(FONT_BODY, LEFT, y, WIDTH, UI_TEXT, tr(T_DS_TEXT));
    show_status(LEFT, y, WIDTH);
    bool b = busy();
    if (b)
        ui_progress(LEFT, BOTTOM - 50, WIDTH, 16, -1);
    if (offer_log && ui_button(LEFT, BOTTOM, 180, 40, tr(T_OPEN_LOG), BUTTON_GREEN))
        open_log();
    if ((ui_button(RIGHT - 480, BOTTOM, 200, 40, tr(T_SKIP), BUTTON_GREEN) || ui_key(SDLK_ESCAPE)) && !b) {
        status[0] = 0;
        translate(false);
    }
    if ((ui_button(RIGHT - 260, BOTTOM, 260, 40, tr(T_DS_CHOOSE), BUTTON_GREEN) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog(JOB_DS);
}

static void page_translate(void)
{
    float y = heading(tr(T_TRANSLATE_TITLE));
    y += 14 + ui_paragraph(FONT_BODY, LEFT, y, WIDTH, UI_TEXT, tr(T_TRANSLATE_TEXT));
    ui_progress(LEFT, y + 20, WIDTH, 28, -1);
}

static float fact(float x, float y, float w, Text label, const char *value)
{
    ui_text(FONT_SMALL, x, y, UI_MUTED, tr(label));
    y += ui_line_height(FONT_SMALL);
    return y + 12 + ui_paragraph(FONT_BODY, x, y, w, UI_TEXT, value);
}

static void page_main(bool *quit)
{
    /* a column of buttons where the game's main menu has its own */
    const float bw = 280, gap = 54;
    bool b = busy(), clicked;
    clicked = ui_button(LEFT, TOP, bw, 48, tr(T_PLAY), BUTTON_GREEN) || ui_key(SDLK_RETURN);
    if (clicked && !b)
        play();
    if (ui_button(LEFT, TOP + 14 + gap, bw, 40, tr(T_CHANGE_FOLDER), BUTTON_GREEN) && !b)
        open_dialog(JOB_INSTALL);
    if (ui_button(LEFT, TOP + 14 + 2 * gap, bw, 40, tr(T_DS_IMPORT), BUTTON_GREEN) && !b)
        open_dialog(JOB_DS);
    if (ui_button(LEFT, TOP + 14 + 3 * gap, bw, 40, tr(T_OPEN_LOG), BUTTON_GREEN))
        open_log();
    if ((ui_button(LEFT, BOTTOM, bw, 40, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !b)
        *quit = true;

    const float x = LEFT + bw + 50, w = RIGHT - x;
    float y = TOP - 4;
    y = fact(x, y, w, T_GAME, edition());
    char n[32];
    snprintf(n, sizeof n, tr(T_DS_COUNT), ds_count);
    y = fact(x, y, w, T_DS_MAPS, ds_count ? n : tr(T_DS_NONE));
    y = fact(x, y, w, T_DATA_FOLDER, user_dir());
    if (work.thread)
        ui_progress(x, y + 4, w, 16, -1);
    else
        show_status(x, y, w);
}

static void footer(void)
{
    char v[128];
    snprintf(v, sizeof v, "ReSettlered - %s %s - %s", rt_platform, rt_arch, rt_revision);
    ui_text(FONT_SMALL, RIGHT - ui_text_width(FONT_SMALL, v), 572, UI_MUTED, v);
}

int launcher_run(int argc, char **argv)
{
    saved_argc = argc;
    saved_argv = argv;
    const char *data = user_dir();
    if (!data)
        fatal("ReSettlered has no data folder: give --user-dir DIR");
    snprintf(game_path, sizeof game_path, "%s", module_installed_dir());
    snprintf(gen_path, sizeof gen_path, "%sgen", data);
    snprintf(ds_path, sizeof ds_path, "%sdsmaps", data);
    choose_language();
    dialog.lock = SDL_CreateMutex();
    if (!ui_open("ReSettlered"))
        fatal("cannot open the launcher window: %s", SDL_GetError());
    first_start = !module_installed(config, sizeof config);
    page = first_start ? PAGE_WELCOME : PAGE_MAIN;
    count_ds_maps();
    INFO("launcher: data folder %s, %s", data, first_start ? "no game yet" : config);

    if (opt_script)
        load_script(opt_script);

    bool quit = false;
    while (!quit) {
        bool moving = work.thread || page == PAGE_COPY || page == PAGE_TRANSLATE || opt_script;
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, child.proc ? 100 : moving ? 16 : 500)) {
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
        if (child.proc)
            continue;           /* hidden while the game runs */
        ui_begin();
        header();
        switch (page) {
        case PAGE_WELCOME: page_welcome(&quit); break;
        case PAGE_COPY: page_copy(); break;
        case PAGE_DS: page_ds(); break;
        case PAGE_TRANSLATE: page_translate(); break;
        case PAGE_MAIN: page_main(&quit); break;
        }
        footer();
        ui_end();
    }
    /* only a test script quits while the game runs */
    if (child.proc)
        SDL_KillProcess(child.proc, false);
    ui_close();
    return 0;
}
