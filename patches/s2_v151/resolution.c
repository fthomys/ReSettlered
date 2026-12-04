/* Modern resolutions in the game's resolution menu.
 *
 * Optionen > "Bildschirm-Auflösung im Spiel" has buttons for 640*480,
 * 800*600 and 1024*768, made from a table of button descriptors. The
 * choice is an index 0-3 for VESA modes 0x101, 0x103, 0x105 and 0x107,
 * saved as one digit in SAVE\RES.DAT. Index 3 (1280x1024) works in the
 * game but never got a button. The runtime gives mode 0x107 the size in
 * video_custom_w/h (config "runtime_imm"); this file adds buttons for
 * modern sizes that all choose index 3, each with its own size. The size
 * is kept in SAVE\S2R_RES.TXT next to the game's digit.
 *
 * With the screen size known the buttons are the screen at 100% to 300%:
 * the game draws at the smaller size and the window scales it up, so a
 * large screen does not make everything tiny. Otherwise (headless) they
 * are common sizes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mod.h"

#define RES_INDEX    0x60126cu  /* word: chosen index 0-3 */
#define RES_BUTTONS  0x5fd7ccu  /* descriptors: 640, 800, 1024, then "Zurück" */
#define DESC_SIZE    20         /* x, y, w, h, text, pad, style, item, help text */
#define ITEM_CUSTOM  0x2db9     /* menu item of index 3 */
#define TEXT_FIRST   0xd4       /* "640*480 Pixel"; index 3 shows TEXT_FIRST + 3 */
#define ITEM_OURS    0x3a00     /* menu items of the added buttons, unused by the game */
#define TEXT_OURS    0x3a00     /* their label text IDs */

/* return addresses that tell the callers of 0x4236f4 and 0x4508a8 apart */
#define RET_STARTUP_MAX  0x41042fu  /* after reading RES.DAT */
#define RET_MENU_MAX     0x460d0cu  /* building the menu, buttons are in place */
#define RET_MENU_INFO    0x460d38u  /* "Maximale Auflösung: %s" */

#define SAVE_FILE "\\SAVE\\S2R_RES.TXT"

typedef struct {
    int w, h;
    int percent;                /* scale of the screen, 0 for a plain size */
    uint32_t label;             /* guest string */
} Size;

static const Size common[] = {
    {1280, 720, 0, 0}, {1366, 768, 0, 0}, {1600, 900, 0, 0},
    {1920, 1080, 0, 0}, {2560, 1440, 0, 0}, {3840, 2160, 0, 0},
};
static const int scales[] = {100, 125, 150, 200, 250, 300};

/* Up to 5 rows in two columns: the game's three buttons and 7 more */
#define MAX_SIZES 7
static Size sizes[MAX_SIZES];
static int nsizes;
static uint32_t descs;          /* guest descriptors of the added buttons */
static uint32_t custom_label, largest_label;

static uint32_t new_label(int w, int h, int percent)
{
    char s[32];
    if (percent)
        snprintf(s, sizeof s, "%d*%d (%d%%)", w, h, percent);
    else
        snprintf(s, sizeof s, "%d*%d Pixel", w, h);
    uint32_t a = mod_alloc(sizeof s);
    memcpy(MEM + a, s, sizeof s);
    return a;
}

static void set_label(uint32_t a, int w, int h, int percent)
{
    if (percent)
        snprintf((char *)MEM + a, 32, "%d*%d (%d%%)", w, h, percent);
    else
        snprintf((char *)MEM + a, 32, "%d*%d Pixel", w, h);
}

static bool valid(int w, int h)
{
    return w >= 640 && h >= 480 && w <= 3840 && h <= 2160;
}

static bool is_original(int w, int h)
{
    return (w == 640 && h == 480) || (w == 800 && h == 600) || (w == 1024 && h == 768);
}

static void add_size(int w, int h, int percent)
{
    if (!valid(w, h) || is_original(w, h) || nsizes == MAX_SIZES)
        return;
    for (int i = 0; i < nsizes; i++)
        if (sizes[i].w == w && sizes[i].h == h)
            return;
    sizes[nsizes++] = (Size){w, h, percent, 0};
}

/* The screen at a scale. The width stays a multiple of 8 in case the
 * renderer copies in larger units. */
static void scaled(int percent, int *w, int *h)
{
    *w = desktop_w * 100 / percent & ~7;
    *h = desktop_h * 100 / percent & ~1;
}

static int by_area(const void *a, const void *b)
{
    const Size *x = a, *y = b;
    return x->w * x->h - y->w * y->h;
}

static void load_size(void)
{
    char path[1024];
    if (!dos_to_host(SAVE_FILE, path, sizeof path, true))
        return;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    unsigned w, h;
    if (fscanf(f, "%ux%u", &w, &h) == 2 && valid((int)w, (int)h)) {
        video_custom_w = w;
        video_custom_h = h;
    }
    fclose(f);
}

static void save_size(void)
{
    char path[1024];
    if (!dos_to_host(SAVE_FILE, path, sizeof path, false))
        return;
    FILE *f = fopen(path, "w");
    if (!f) {
        WARN("cannot write %s", path);
        return;
    }
    fprintf(f, "%ux%u\n", video_custom_w, video_custom_h);
    fclose(f);
}

static void init(void)
{
    bool screen = valid(desktop_w, desktop_h);
    if (!opt_res) {
        if (screen) {
            /* the whole-number scale that comes closest to 1080 lines */
            int k = desktop_h / 1080 > 1 ? desktop_h / 1080 : 1, w, h;
            scaled(100 * k, &w, &h);
            video_custom_w = (uint32_t)w;
            video_custom_h = (uint32_t)h;
        } else {
            video_custom_w = 1920;
            video_custom_h = 1080;
        }
        load_size();
    }

    if (screen) {
        for (unsigned k = 0; k < sizeof scales / sizeof scales[0]; k++) {
            int w, h;
            scaled(scales[k], &w, &h);
            add_size(w, h, scales[k]);
        }
    } else {
        for (unsigned k = 0; k < sizeof common / sizeof common[0]; k++)
            add_size(common[k].w, common[k].h, 0);
    }
    add_size((int)video_custom_w, (int)video_custom_h, 0);
    qsort(sizes, (size_t)nsizes, sizeof sizes[0], by_area);
    int current = 0;
    for (int i = 0; i < nsizes; i++) {
        sizes[i].label = new_label(sizes[i].w, sizes[i].h, sizes[i].percent);
        if (sizes[i].w == (int)video_custom_w && sizes[i].h == (int)video_custom_h)
            current = sizes[i].percent;
    }
    custom_label = new_label((int)video_custom_w, (int)video_custom_h, current);
    largest_label = nsizes ? sizes[nsizes - 1].label : 0;

    /* One column at x 220 as in the game while everything fits into five
     * rows, otherwise two. */
    int total = 3 + nsizes;
    int x0 = total <= 5 ? 220 : 110, x1 = 330;
    for (int i = 0; i < 3; i++)
        WW(RES_BUTTONS + DESC_SIZE * i, (uint16_t)x0);
    descs = mod_alloc(DESC_SIZE * MAX_SIZES);
    for (int i = 0; i < nsizes; i++) {
        int slot = 3 + i;
        uint32_t d = descs + DESC_SIZE * i;
        memcpy(MEM + d, MEM + RES_BUTTONS, DESC_SIZE);
        WW(d + 0, (uint16_t)(slot < 5 ? x0 : x1));
        WW(d + 2, (uint16_t)(140 + 30 * (slot % 5)));
        WD(d + 8, TEXT_OURS + i);
        WW(d + 14, (uint16_t)(ITEM_OURS + i));
        WD(d + 16, TEXT_OURS + i);
    }
}

MOD("resolution", init);

/* Creates the added buttons on the menu page, as the game creates its
 * own: allocate 0x23 bytes, construct from the descriptor, add to page. */
static void add_buttons(uint32_t page)
{
    CPU saved = cpu;
    for (int i = 0; i < nsizes; i++) {
        EAX = 0x23;
        MOD_CALL(0047fba4);
        if (!EAX)
            break;
        EDX = descs + DESC_SIZE * i;
        MOD_CALL(0044e258);
        EDX = EAX;
        EAX = page;
        MOD_CALL(0046101f);
    }
    cpu = saved;
}

/* Highest index the free memory allows, 2 at most */
MOD_REPLACE(004236f4)
{
    uint32_t ret = RD(ESP);
    if (ret == RET_MENU_MAX)
        add_buttons(ESI);
    MOD_ORIGINAL(004236f4);
    if (ret == RET_STARTUP_MAX) {
        /* keep a saved index 3 instead of lowering it */
        if (opt_res)
            WW(RES_INDEX, 3);
        EAX = 3;
    }
}

/* Text by ID (EAX), returns a string */
MOD_REPLACE(004508a8)
{
    uint32_t id = EAX;
    if (id >= TEXT_OURS && id < TEXT_OURS + (uint32_t)nsizes) {
        EAX = sizes[id - TEXT_OURS].label;
        MOD_RETURN(0);
    }
    if (id == TEXT_FIRST + 3) {
        EAX = custom_label;
        MOD_RETURN(0);
    }
    if (RD(ESP) == RET_MENU_INFO && largest_label) {
        EAX = largest_label;
        MOD_RETURN(0);
    }
    MOD_ORIGINAL(004508a8);
}

/* Menu events: item ID in BX */
MOD_REPLACE(0045ee7a)
{
    int k = BX - ITEM_OURS;
    if (k >= 0 && k < nsizes) {
        video_custom_w = (uint32_t)sizes[k].w;
        video_custom_h = (uint32_t)sizes[k].h;
        set_label(custom_label, sizes[k].w, sizes[k].h, sizes[k].percent);
        save_size();
        BX = ITEM_CUSTOM;
    }
    MOD_ORIGINAL(0045ee7a);
}
