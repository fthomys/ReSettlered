/* Maps that come with ReSettlered, in their own section of the map chooser.
 *
 * The free game's map chooser (FN_MAP_CHOOSER) has three buttons that fill
 * its list: "Eigene" with worlds\*.swd, "Alte" with data\maps3\*.wld and
 * "Neue" with data\maps4\*.wld. FN_MAP_LIST copies the pattern and the
 * directory for the chosen section into the window and lists the files;
 * the window keeps the directory and builds the path of the map from it.
 *
 * Here a fourth button, "ReSettlered", lists the maps in the maps/
 * directory next to the program. The runtime shows that directory to the
 * game as MAPS_DOS_DIR, and the button runs the list of the own maps with
 * the game's "worlds" briefly replaced by that name. Both have six
 * letters, so the name fits where "worlds" is kept. The maps are .swd
 * files like the own maps; maps that bring harbour sites get ships (see
 * seafaring.c). */
#include <stdio.h>
#include <string.h>

#include "menu.h"

#define MAPS_DOS_DIR    "RSMAPS"
#define LIST_OWN        0           /* FN_MAP_LIST's section for worlds\*.swd */

/* The game's buttons are 22 pixels apart from y 25 on, at x 114, 83 by 20 */
#define BUTTON_X        0x72
#define BUTTON_Y        (0x19 + 3 * 0x16)
#define BUTTON_W        0x53
#define BUTTON_H        0x14

#define ITEM_MAPS       0x3c00      /* unused by the game */
#define TEXT_MAPS       0x3c00

static uint32_t rect, label;

/* After the game built the window (EAX), the fourth button below "Neue" */
MOD_REPLACE(FN_MAP_CHOOSER)
{
    uint32_t window = EAX;      /* this; the function returns no window */
    MOD_ORIGINAL(FN_MAP_CHOOSER);
    CPU saved = cpu;
    WW(rect + 0, BUTTON_X);
    WW(rect + 2, BUTTON_Y);
    WW(rect + 4, BUTTON_W);
    WW(rect + 6, BUTTON_H);
    EAX = 0x23;
    MOD_CALL(FN_WIDGET_ALLOC);
    if (EAX) {
        EDX = rect;
        EBX = TEXT_MAPS;
        ECX = 0;
        PUSH32(0xffffffffu);        /* no help text */
        PUSH32(ITEM_MAPS);
        MOD_CALL(FN_WINDOW_BUTTON);
        EDX = EAX;
        EAX = window;
        MOD_CALL(FN_WINDOW_ADD);
    }
    cpu = saved;
}

/* The game passes items it does not know on to the window's base class,
 * so the original runs for ours as well. */
MOD_REPLACE(FN_MAP_CHOOSER_EVENT)
{
    if (BX == ITEM_MAPS) {
        CPU saved = cpu;
        char worlds[8];
        memcpy(worlds, MEM + OWN_MAPS_DIR, sizeof worlds);
        memcpy(MEM + OWN_MAPS_DIR, MAPS_DOS_DIR, sizeof MAPS_DOS_DIR);
        EDX = LIST_OWN;
        MOD_CALL(FN_MAP_LIST);
        memcpy(MEM + OWN_MAPS_DIR, worlds, sizeof worlds);
        cpu = saved;
    }
    MOD_ORIGINAL(FN_MAP_CHOOSER_EVENT);
}

static uint32_t text(uint32_t id, uint32_t ret)
{
    return id == TEXT_MAPS ? label : 0;
}

static MenuHook hook = {.text = text};

static void init(void)
{
    char dir[1024];
    snprintf(dir, sizeof dir, "%smaps", platform_base_dir());
    dos_mount(MAPS_DOS_DIR, dir);
    rect = mod_alloc(8);
    label = menu_string("ReSettlered", 16);
    menu_hook(&hook);
}

MOD("maps", init);
