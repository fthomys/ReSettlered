/* More sections in the map chooser: the maps that come with ReSettlered II,
 * and the ones imported from "Die Siedler DS".
 *
 * The free game's map chooser (FN_MAP_CHOOSER) has three buttons that fill
 * its list: "Eigene" with worlds\*.swd, "Alte" with data\maps3\*.wld and
 * "Neue" with data\maps4\*.wld. FN_MAP_LIST copies the pattern and the
 * directory for the chosen section into the window and lists the files;
 * the window keeps the directory and builds the path of the map from it.
 *
 * Each section here is a button below "Neue" that runs the list of the own
 * maps with the game's "worlds" briefly replaced by the section's DOS
 * directory, which the runtime mounts onto a host folder. The names have
 * six letters like "worlds", so they fit where the game keeps it.
 *
 * - "ReSettlered II" lists maps/ next to the program, the maps that ship
 *   with it.
 * - "Siedler DS" lists dsmaps/ in the player's data folder, where
 *   --ds-maps (runtime/dsmaps.c) puts the maps it takes from the
 *   player's DS cartridge image. Those maps belong to the player, so the
 *   button only appears when that folder holds some.
 *
 * All of them are .swd files like the own maps; maps that bring harbour
 * sites get ships (see seafaring.c). */
#include <stdio.h>
#include <string.h>

#include "lang.h"
#include "menu.h"

#define LIST_OWN        0           /* FN_MAP_LIST's section for worlds\*.swd */

/* The game's buttons are 20 pixels high with 2 between them, from y 25 on,
 * at x 114 and 83 wide; ours continue below its three. "Ok" starts at
 * y 133, which leaves room for two of ours only at 19 pixels high. */
#define BUTTON_X        0x72
#define BUTTON_Y        (0x19 + 3 * 0x16)
#define BUTTON_W        0x53
#define BUTTON_H        0x14
#define BUTTON_GAP      2
#define LABEL_SIZE      16

typedef struct {
    const char *dos_dir;
    uint16_t item;          /* item and text ID of the button, unused by the game */
    uint32_t label;
} Section;

enum { RESETTLERED, DS, NSECTIONS };

static Section sections[NSECTIONS] = {
    [RESETTLERED] = {"RSMAPS", 0x3c00, 0},
    [DS] = {"DSMAPS", 0x3c01, 0},
};

static uint32_t rect;
static bool have_ds;            /* the data folder, and with it dsmaps/, is known */

static void add_button(uint32_t window, int y, int h, const Section *s)
{
    WW(rect + 0, BUTTON_X);
    WW(rect + 2, y);
    WW(rect + 4, BUTTON_W);
    WW(rect + 6, h);
    EAX = 0x23;
    MOD_CALL(FN_WIDGET_ALLOC);
    if (!EAX)
        return;
    EDX = rect;
    EBX = s->item;
    ECX = 0;
    PUSH32(0xffffffffu);            /* no help text */
    PUSH32(s->item);
    MOD_CALL(FN_WINDOW_BUTTON);
    EDX = EAX;
    EAX = window;
    MOD_CALL(FN_WINDOW_ADD);
}

/* After the game built the window, our buttons below "Neue" */
MOD_REPLACE(FN_MAP_CHOOSER)
{
    uint32_t window = EAX;      /* this; the function returns no window */
    MOD_ORIGINAL(FN_MAP_CHOOSER);
    CPU saved = cpu;
    /* counted each time, so maps imported while the game runs show up */
    bool ds = have_ds && dos_count(sections[DS].dos_dir, "*.SWD");
    int h = ds ? BUTTON_H - 1 : BUTTON_H;
    add_button(window, BUTTON_Y, h, &sections[RESETTLERED]);
    if (ds)
        add_button(window, BUTTON_Y + h + BUTTON_GAP, h, &sections[DS]);
    cpu = saved;
}

/* The game passes items it does not know on to the window's base class,
 * so the original runs for ours as well. */
MOD_REPLACE(FN_MAP_CHOOSER_EVENT)
{
    for (int i = 0; i < NSECTIONS; i++) {
        if (BX != sections[i].item)
            continue;
        CPU saved = cpu;
        char worlds[8];
        memcpy(worlds, MEM + OWN_MAPS_DIR, sizeof worlds);
        memcpy(MEM + OWN_MAPS_DIR, sections[i].dos_dir, strlen(sections[i].dos_dir) + 1);
        EDX = LIST_OWN;
        MOD_CALL(FN_MAP_LIST);
        memcpy(MEM + OWN_MAPS_DIR, worlds, sizeof worlds);
        cpu = saved;
    }
    MOD_ORIGINAL(FN_MAP_CHOOSER_EVENT);
}

static uint32_t text(uint32_t id, uint32_t ret)
{
    if (id == sections[DS].item)
        menu_set_string(sections[DS].label, LABEL_SIZE, lang(L_DS_MAPS));
    for (int i = 0; i < NSECTIONS; i++)
        if (id == sections[i].item)
            return sections[i].label;
    return 0;
}

static MenuHook hook = {.text = text};

static void init(void)
{
    char dir[1024];
    snprintf(dir, sizeof dir, "%smaps", platform_base_dir());
    dos_mount(sections[RESETTLERED].dos_dir, dir);
    /* headless runs without --user-dir have no data folder and no DS maps */
    const char *user = user_dir();
    if (user) {
        snprintf(dir, sizeof dir, "%sdsmaps", user);
        dos_mount(sections[DS].dos_dir, dir);
        have_ds = true;
    }
    rect = mod_alloc(8);
    /* the chooser's buttons are too narrow for "ReSettlered II" */
    sections[RESETTLERED].label = menu_string("ReSettlered", LABEL_SIZE);
    sections[DS].label = menu_string("", LABEL_SIZE);
    menu_hook(&hook);
}

MOD("maps", init);
