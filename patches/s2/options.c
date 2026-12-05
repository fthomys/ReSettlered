/* The ReSettlered II pages of the options menu.
 *
 * A green "ReSettlered II" button on the game's options page opens a page of
 * our own (number PAGE_SETTINGS) in the same style, with one button per
 * category. Each category has a page with one button per setting whose
 * label shows the current value, and "Zurück", which leads back up one
 * level. Choosing a setting moves it to its next value, stores it in the
 * runtime's settings.ini and builds the page again so the label follows.
 * The controls page also leads to the key overview. The texts come from
 * lang.h and are set each time a page is built, since the game's language
 * is only final once its command line has been read. */
#include <stdio.h>

#include "features.h"
#include "lang.h"
#include "menu.h"

#define PAGE_SETTINGS  PAGE_FIRST_OURS
#define PAGE_KEYS      (PAGE_FIRST_OURS + 1)
#define PAGE_CATEGORY  (PAGE_FIRST_OURS + 2)   /* + category index */

/* Item and text IDs from 0x3b00, unused by the game */
#define ITEM_OPEN      0x3b00
#define ITEM_BACK      0x3b01
#define ITEM_KEYS      0x3b02
#define ITEM_KEYS_BACK 0x3b03
#define ITEM_CAT_BACK  0x3b04
#define ITEM_ROW       0x3b10   /* + option index */
#define ITEM_CAT       0x3b30   /* + category index */
#define TEXT_OPEN      0x3b00
#define TEXT_KEYS      0x3b02
#define TEXT_ROW       0x3b10
#define TEXT_CAT       0x3b30
#define TEXT_BACK      0x189    /* the game's "Zurück" */

#define LABEL_SIZE  64
#define CAT_Y       100
#define CAT_STEP    40
#define ROW_Y       80
#define ROW_STEP    28

typedef struct {
    LangText name;
    const char *key;            /* in settings.ini */
    int fallback;
    int count;
    int values[5];
    LangText shown[5];
    void (*apply)(int value);   /* NULL if the feature reads the setting */
} Option;

static void apply_fullscreen(int on)
{
    platform_set_fullscreen(on);
}

static void apply_smooth(int on)
{
    platform_set_smooth(on);
}

enum { OPT_SPEED, OPT_FULLSCREEN, OPT_SCALING, OPT_CAMERA_KEYS, OPT_CAMERA_SPEED,
       OPT_MIDDLE_DRAG, OPT_RIGHT_DRAG, OPT_WHEEL_ZOOM, OPT_MUSIC, OPT_SEAFARING, OPT_DISCORD, NOPTIONS };

/* a fallback that is the way of playing chosen in the launcher (1 with the
 * ReSettlered II improvements, 0 as the original) */
#define FOLLOW_STYLE -1

static Option options[NOPTIONS] = {
    [OPT_SPEED] = {L_SPEED, "speed", 1, 3, {1, 2, 4}, {L_SPEED_1, L_SPEED_2, L_SPEED_4}, speed_apply},
    [OPT_FULLSCREEN] = {L_FULLSCREEN, "fullscreen", 0, 2, {0, 1}, {L_OFF, L_ON}, apply_fullscreen},
    [OPT_SCALING] = {L_SCALING, "smooth", 0, 2, {0, 1}, {L_SHARP, L_SMOOTH}, apply_smooth},
    [OPT_CAMERA_KEYS] = {L_CAMERA_KEYS, "camera_keys", 1, 2, {1, 0}, {L_ON, L_OFF}, NULL},
    [OPT_CAMERA_SPEED] = {L_CAMERA_SPEED, "camera_speed", 2, 3, {1, 2, 3},
                          {L_SLOW, L_NORMAL, L_FAST}, NULL},
    [OPT_MIDDLE_DRAG] = {L_MIDDLE_DRAG, "middle_drag", 1, 2, {1, 0}, {L_ON, L_OFF}, NULL},
    [OPT_RIGHT_DRAG] = {L_RIGHT_DRAG, "drag_board", FOLLOW_STYLE, 2, {1, 0},
                        {L_DRAG_BOARD, L_DRAG_ORIGINAL}, NULL},
    [OPT_WHEEL_ZOOM] = {L_WHEEL_ZOOM, "wheel_zoom", 1, 2, {1, 0}, {L_ON, L_OFF}, NULL},
    /* "Siedler DS" (MUSIC_DS) only once the pieces are imported, see init */
    [OPT_MUSIC] = {L_MUSIC, "music", 0, 4, {0, 1, 2, 3, 4},
                   {L_MUSIC_AUTO, L_MUSIC_FM, L_MUSIC_GM, L_OFF, L_MUSIC_DS}, NULL},
    [OPT_SEAFARING] = {L_SEAFARING, "seafaring", 0, 2, {0, 1}, {L_OFF, L_ON}, NULL},
    [OPT_DISCORD] = {L_DISCORD, "discord", 1, 2, {1, 0}, {L_ON, L_OFF}, discord_apply},
};

#define MAX_IN_CATEGORY 6

typedef struct {
    LangText name;
    int count;
    int option[MAX_IN_CATEGORY];
    bool keys;                  /* ends with the button for the key overview */
} Category;

static const Category categories[] = {
    {L_CAT_DISPLAY, 2, {OPT_FULLSCREEN, OPT_SCALING}, false},
    {L_CAT_CONTROLS, 5, {OPT_CAMERA_KEYS, OPT_CAMERA_SPEED, OPT_MIDDLE_DRAG, OPT_RIGHT_DRAG, OPT_WHEEL_ZOOM}, true},
    {L_CAT_GAME, 2, {OPT_SPEED, OPT_SEAFARING}, false},
    {L_CAT_SOUND, 1, {OPT_MUSIC}, false},
    {L_CAT_DISCORD, 1, {OPT_DISCORD}, false},
};
#define NCATEGORIES (int)(sizeof categories / sizeof categories[0])
#define CAT_CONTROLS 1

static const LangText key_lines[] = {
    L_KEY_SPEED, L_KEY_ARROWS, L_KEY_MIDDLE, L_KEY_RIGHT,
    L_KEY_WHEEL, L_KEY_FULLSCREEN, L_KEY_SCREENSHOT,
};
#define NKEYLINES (int)(sizeof key_lines / sizeof key_lines[0])

static uint32_t title, page_title, open_label, keys_label;
static uint32_t labels[NOPTIONS], cat_labels[NCATEGORIES], key_texts[NKEYLINES];
static uint32_t open_desc, settings_descs, keys_back_desc, cat_descs[NCATEGORIES];
static int cat_buttons[NCATEGORIES];

static int current(const Option *o)
{
    int fallback = o->fallback == FOLLOW_STYLE ? settings_get("playstyle", 1) : o->fallback;
    int v = settings_get(o->key, fallback);
    for (int i = 0; i < o->count; i++)
        if (o->values[i] == v)
            return i;
    return 0;
}

static void update_label(int k)
{
    char s[LABEL_SIZE];
    snprintf(s, sizeof s, "%s: %s", lang(options[k].name), lang(options[k].shown[current(&options[k])]));
    menu_set_string(labels[k], LABEL_SIZE, s);
}

/* The category whose page shows option k */
static int category_of(int k)
{
    for (int c = 0; c < NCATEGORIES; c++)
        for (int i = 0; i < categories[c].count; i++)
            if (categories[c].option[i] == k)
                return c;
    return 0;
}

static void built(uint32_t page, int number)
{
    int c = number - PAGE_CATEGORY;
    if (number == PAGE_OPTIONS) {
        menu_add_buttons(page, open_desc, 1);
    } else if (number == PAGE_SETTINGS) {
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, title);
        for (int i = 0; i < NCATEGORIES; i++)
            menu_set_string(cat_labels[i], LABEL_SIZE, lang(categories[i].name));
        menu_add_buttons(page, settings_descs, NCATEGORIES + 1);
    } else if (c >= 0 && c < NCATEGORIES) {
        menu_set_string(page_title, LABEL_SIZE, lang(categories[c].name));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, page_title);
        for (int i = 0; i < categories[c].count; i++)
            update_label(categories[c].option[i]);
        menu_set_string(keys_label, LABEL_SIZE, lang(L_KEYS));
        menu_add_buttons(page, cat_descs[c], cat_buttons[c]);
    } else if (number == PAGE_KEYS) {
        menu_set_string(page_title, LABEL_SIZE, lang(L_KEYS));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, page_title);
        for (int i = 0; i < NKEYLINES; i++) {
            menu_set_string(key_texts[i], LABEL_SIZE, lang(key_lines[i]));
            menu_add_text(page, 20, 90 + 30 * i, 600, 20, STYLE_TEXT, key_texts[i]);
        }
        menu_add_buttons(page, keys_back_desc, 1);
    }
}

static bool event(uint32_t page, uint16_t *item)
{
    switch (*item) {
    case ITEM_OPEN:
    case ITEM_CAT_BACK:
        menu_show(page, PAGE_SETTINGS);
        return true;
    case ITEM_BACK:
        menu_show(page, PAGE_OPTIONS);
        return true;
    case ITEM_KEYS:
        menu_show(page, PAGE_KEYS);
        return true;
    case ITEM_KEYS_BACK:
        menu_show(page, PAGE_CATEGORY + CAT_CONTROLS);
        return true;
    }
    int c = *item - ITEM_CAT;
    if (c >= 0 && c < NCATEGORIES) {
        menu_show(page, PAGE_CATEGORY + c);
        return true;
    }
    int k = *item - ITEM_ROW;
    if (k < 0 || k >= NOPTIONS)
        return false;
    const Option *o = &options[k];
    int v = o->values[(current(o) + 1) % o->count];
    settings_set(o->key, v);
    if (o->apply)
        o->apply(v);
    menu_show(page, PAGE_CATEGORY + category_of(k));
    return true;
}

static uint32_t text(uint32_t id, uint32_t ret)
{
    if (id == TEXT_OPEN)
        return open_label;
    if (id == TEXT_KEYS)
        return keys_label;
    if (id >= TEXT_ROW && id < TEXT_ROW + NOPTIONS)
        return labels[id - TEXT_ROW];
    if (id >= TEXT_CAT && id < TEXT_CAT + NCATEGORIES)
        return cat_labels[id - TEXT_CAT];
    return 0;
}

static MenuHook hook = {.built = built, .event = event, .text = text};

static void init(void)
{
    if (dsmusic_imported()) {
        Option *m = &options[OPT_MUSIC];
        m->values[3] = MUSIC_DS;
        m->shown[3] = L_MUSIC_DS;
        m->values[4] = MUSIC_OFF;
        m->shown[4] = L_OFF;
        m->count = 5;
    }
    title = menu_string("ReSettlered II", 16);
    open_label = menu_string("ReSettlered II", 16);
    page_title = menu_string("", LABEL_SIZE);
    keys_label = menu_string("", LABEL_SIZE);
    for (int k = 0; k < NOPTIONS; k++)
        labels[k] = menu_string("", LABEL_SIZE);
    for (int c = 0; c < NCATEGORIES; c++)
        cat_labels[c] = menu_string("", LABEL_SIZE);
    for (int i = 0; i < NKEYLINES; i++)
        key_texts[i] = menu_string("", LABEL_SIZE);

    /* on the options page, between the mouse lines and "Zurück" */
    open_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(open_desc, 170, 370, 300, 20, TEXT_OPEN, STYLE_GREEN, ITEM_OPEN);

    /* the categories, then "Zurück" to the game's options */
    settings_descs = mod_alloc(BUTTON_DESC_SIZE * (NCATEGORIES + 1));
    for (int c = 0; c < NCATEGORIES; c++)
        menu_button_desc(settings_descs + BUTTON_DESC_SIZE * c, 170, CAT_Y + CAT_STEP * c, 300, 20,
                         TEXT_CAT + c, STYLE_GREEN, ITEM_CAT + c);
    menu_button_desc(settings_descs + BUTTON_DESC_SIZE * NCATEGORIES, 220, 440, 200, 20,
                     TEXT_BACK, STYLE_RED, ITEM_BACK);

    /* each category: its settings, the key overview on the controls
     * page, then "Zurück" to the categories */
    for (int c = 0; c < NCATEGORIES; c++) {
        const Category *cat = &categories[c];
        int n = 0;
        cat_buttons[c] = cat->count + cat->keys + 1;
        cat_descs[c] = mod_alloc(BUTTON_DESC_SIZE * cat_buttons[c]);
        for (; n < cat->count; n++)
            menu_button_desc(cat_descs[c] + BUTTON_DESC_SIZE * n, 120, ROW_Y + ROW_STEP * n, 400, 20,
                             TEXT_ROW + cat->option[n], STYLE_GREEN, ITEM_ROW + cat->option[n]);
        if (cat->keys) {
            menu_button_desc(cat_descs[c] + BUTTON_DESC_SIZE * n, 170, ROW_Y + ROW_STEP * n + 12,
                             300, 20, TEXT_KEYS, STYLE_GREEN, ITEM_KEYS);
            n++;
        }
        menu_button_desc(cat_descs[c] + BUTTON_DESC_SIZE * n, 220, 440, 200, 20,
                         TEXT_BACK, STYLE_RED, ITEM_CAT_BACK);
    }

    keys_back_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(keys_back_desc, 220, 440, 200, 20, TEXT_BACK, STYLE_RED, ITEM_KEYS_BACK);
    menu_hook(&hook);
}

MOD("options", init);
