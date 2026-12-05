/* The launcher page: the first page when the launcher build plays its
 * copy of the game (launcher_on, runtime/install.c). It takes the main
 * menu's place and background, with its buttons where the main menu has
 * its own, so it looks like the game; the owner chose that look for the
 * launcher (2026-12-05). "Spielen" goes on to the main menu, and the page
 * does not come back before the next start.
 *
 * The other buttons open the ReSettlered settings (whose "Zurück" leads
 * back here), take the maps of a Die Siedler DS cartridge image, copy in
 * another game folder (the program then starts again, since another build
 * of the game needs its own translation) and open the log. The system's
 * part of that is in runtime/launcher.c; a line under the buttons says how
 * it went. */
#include <stdio.h>

#include "lang.h"
#include "menu.h"

/* Item and text IDs from 0x3c40, unused by the game, in button order */
enum { ITEM_PLAY = 0x3c40, ITEM_SETTINGS, ITEM_DS, ITEM_FOLDER, ITEM_LOG, ITEM_QUIT };
#define NBUTTONS 6

#define TEXT_COPYRIGHT 0x163    /* "© BlueByte 1997 - Deutsch - V1.51" */
#define TEXT_QUIT      0x15b    /* the main menu's "Programm verlassen" */
#define LABEL_SIZE  64

/* The main menu's column (descriptors at 0x5fd6f0): 200 wide from x 60,
 * a button every 30 pixels from y 140, the red one where the game has
 * "Programm verlassen", the English title above them. The line saying how
 * an action went goes into the gap. */
#define COL_X       60
#define COL_W       200
#define ROW_Y       140
#define ROW_STEP    30
#define QUIT_Y      380
#define TITLE_Y     58
#define STATUS_Y    310

/* the red button says what the game's own says, in every language */
static const LangText names[NBUTTONS - 1] = {
    L_LAUNCH_PLAY, L_LAUNCH_SETTINGS, L_LAUNCH_DS, L_LAUNCH_FOLDER, L_LAUNCH_LOG,
};

static uint32_t descs, labels[NBUTTONS], title, status;
static char status_text[LABEL_SIZE];
static bool left;               /* "Spielen" was chosen */

static int redirect(int number)
{
    return number == PAGE_MAIN && launcher_on && !left ? PAGE_LAUNCHER : number;
}

static int background(int number)
{
    return number == PAGE_LAUNCHER ? PAGE_MAIN : 0;
}

static void built(uint32_t page, int number)
{
    if (number != PAGE_LAUNCHER)
        return;
    for (int i = 0; i < NBUTTONS - 1; i++)
        menu_set_string(labels[i], LABEL_SIZE, lang(names[i]));
    menu_add_buttons(page, descs, NBUTTONS);
    if (lang(L_LAUNCH_TITLE)[0]) {
        /* wider than the buttons in the title font: centred over them */
        menu_set_string(title, LABEL_SIZE, lang(L_LAUNCH_TITLE));
        int w = menu_text_width(title, STYLE_TITLE);
        if (w <= 0 || w > 2 * COL_X + COL_W)
            w = 2 * COL_X + COL_W;
        menu_add_text(page, COL_X + COL_W / 2 - w / 2, TITLE_Y, w, 20, STYLE_TITLE, title);
    }
    if (status_text[0]) {
        menu_set_string(status, LABEL_SIZE, status_text);
        menu_add_text(page, 0, STATUS_Y, COL_X * 2 + COL_W, 20, STYLE_TEXT, status);
    }
    /* which game this is, as on the main menu (name.c adds our line) */
    EAX = TEXT_COPYRIGHT;
    MOD_CALL(FN_TEXT);
    menu_add_text(page, 0, 460, 270, 20, STYLE_TEXT, EAX);
}

static void say(LangText id, int n)
{
    snprintf(status_text, sizeof status_text, lang(id), n);
}

static void report(int result)
{
    switch (result) {
    case LAUNCH_CANCELLED: status_text[0] = 0; break;
    case LAUNCH_NOT_DS: say(L_LAUNCH_NOT_DS, 0); break;
    case LAUNCH_NOT_SAVED: say(L_LAUNCH_NOT_SAVED, 0); break;
    case LAUNCH_NO_EXE: say(L_LAUNCH_NO_EXE, 0); break;
    case LAUNCH_UNKNOWN_EXE: say(L_LAUNCH_UNKNOWN_EXE, 0); break;
    case LAUNCH_INCOMPLETE: say(L_LAUNCH_INCOMPLETE, 0); break;
    case LAUNCH_COPY_FAILED: say(L_LAUNCH_COPY_FAILED, 0); break;
    default: say(L_LAUNCH_DS_DONE, result); break;
    }
}

static bool event(uint32_t page, uint16_t *item)
{
    switch (*item) {
    case ITEM_PLAY:
        left = true;
        status_text[0] = 0;
        menu_show(page, PAGE_MAIN);
        return true;
    case ITEM_SETTINGS:
        menu_settings_back = PAGE_LAUNCHER;
        menu_show(page, PAGE_SETTINGS);
        return true;
    case ITEM_DS:
        report(launcher_ds_maps());
        menu_show(page, PAGE_LAUNCHER);
        return true;
    case ITEM_FOLDER:
        /* returns only when the program did not start again */
        report(launcher_change_game());
        menu_show(page, PAGE_LAUNCHER);
        return true;
    case ITEM_LOG:
        launcher_open_log();
        return true;
    case ITEM_QUIT:
        rt_exit(0);
        return true;
    }
    return false;
}

static uint32_t text(uint32_t id, uint32_t ret)
{
    (void)ret;
    if (id >= ITEM_PLAY && id < ITEM_QUIT)
        return labels[id - ITEM_PLAY];
    return 0;
}

static MenuHook hook = {
    .built = built, .event = event, .text = text, .redirect = redirect, .background = background,
};

static void init(void)
{
    descs = mod_alloc(BUTTON_DESC_SIZE * NBUTTONS);
    for (int i = 0; i < NBUTTONS; i++) {
        bool quit = ITEM_PLAY + i == ITEM_QUIT;
        labels[i] = menu_string("", LABEL_SIZE);
        menu_button_desc(descs + BUTTON_DESC_SIZE * i, COL_X, quit ? QUIT_Y : ROW_Y + ROW_STEP * i,
                         COL_W, 20, quit ? TEXT_QUIT : (uint32_t)(ITEM_PLAY + i),
                         quit ? STYLE_RED : STYLE_GREEN, ITEM_PLAY + i);
    }
    title = menu_string("", LABEL_SIZE);
    status = menu_string("", LABEL_SIZE);
    menu_hook(&hook);
}

MOD("launcher", init);
