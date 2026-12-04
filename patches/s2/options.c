/* The ReSettlered page of the options menu.
 *
 * A green "ReSettlered" button on the game's options page opens a page of
 * our own (number PAGE_SETTINGS) in the same style: a title, one button per
 * setting whose label shows the current value, a button for the key
 * overview, and "Zurück". Choosing a setting moves it to its next value,
 * stores it in the runtime's settings.ini and builds the page again so the
 * label follows. The texts come from lang.h and are set each time a page
 * is built, since the game's language is only final once its command
 * line has been read. */
#include <stdio.h>

#include "features.h"
#include "lang.h"
#include "menu.h"

#define PAGE_SETTINGS  PAGE_FIRST_OURS
#define PAGE_KEYS      (PAGE_FIRST_OURS + 1)

/* Item and text IDs from 0x3b00, unused by the game */
#define ITEM_OPEN   0x3b00
#define ITEM_BACK   0x3b01
#define ITEM_KEYS   0x3b02
#define ITEM_KEYS_BACK 0x3b03
#define ITEM_ROW    0x3b10
#define TEXT_OPEN   0x3b00
#define TEXT_KEYS   0x3b02
#define TEXT_ROW    0x3b10
#define TEXT_BACK   0x189       /* the game's "Zurück" */

#define LABEL_SIZE  64
#define ROW_Y       60
#define ROW_STEP    28

typedef struct {
    LangText name;
    const char *key;            /* in settings.ini */
    int fallback;
    int count;
    int values[4];
    LangText shown[4];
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

static const Option options[] = {
    {L_SPEED, "speed", 1, 3, {1, 2, 4}, {L_SPEED_1, L_SPEED_2, L_SPEED_4}, speed_apply},
    {L_FULLSCREEN, "fullscreen", 0, 2, {0, 1}, {L_OFF, L_ON}, apply_fullscreen},
    {L_SCALING, "smooth", 0, 2, {0, 1}, {L_SHARP, L_SMOOTH}, apply_smooth},
    {L_CAMERA_KEYS, "camera_keys", 1, 2, {1, 0}, {L_ON, L_OFF}, NULL},
    {L_CAMERA_SPEED, "camera_speed", 2, 3, {1, 2, 3}, {L_SLOW, L_NORMAL, L_FAST}, NULL},
    {L_MIDDLE_DRAG, "middle_drag", 1, 2, {1, 0}, {L_ON, L_OFF}, NULL},
    {L_WHEEL_ZOOM, "wheel_zoom", 1, 2, {1, 0}, {L_ON, L_OFF}, NULL},
    {L_MUSIC, "music", 0, 4, {0, 1, 2, 3},
     {L_MUSIC_AUTO, L_MUSIC_FM, L_MUSIC_GM, L_OFF}, NULL},
    {L_SEAFARING, "seafaring", 0, 2, {0, 1}, {L_OFF, L_ON}, NULL},
    {L_DISCORD, "discord", 1, 2, {1, 0}, {L_ON, L_OFF}, discord_apply},
};
#define NOPTIONS (int)(sizeof options / sizeof options[0])

static const LangText key_lines[] = {
    L_KEY_SPEED, L_KEY_ARROWS, L_KEY_MIDDLE, L_KEY_RIGHT,
    L_KEY_WHEEL, L_KEY_FULLSCREEN, L_KEY_SCREENSHOT,
};
#define NKEYLINES (int)(sizeof key_lines / sizeof key_lines[0])

static uint32_t title, keys_title, open_label, keys_label, labels[NOPTIONS];
static uint32_t key_texts[NKEYLINES];
static uint32_t open_desc, descs, keys_back_desc;

static int current(const Option *o)
{
    int v = settings_get(o->key, o->fallback);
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

static void built(uint32_t page, int number)
{
    if (number == PAGE_OPTIONS) {
        menu_add_buttons(page, open_desc, 1);
    } else if (number == PAGE_SETTINGS) {
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, title);
        for (int k = 0; k < NOPTIONS; k++)
            update_label(k);
        menu_set_string(keys_label, LABEL_SIZE, lang(L_KEYS));
        menu_add_buttons(page, descs, NOPTIONS + 2);
    } else if (number == PAGE_KEYS) {
        menu_set_string(keys_title, LABEL_SIZE, lang(L_KEYS));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, keys_title);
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
    case ITEM_KEYS_BACK:
        menu_show(page, PAGE_SETTINGS);
        return true;
    case ITEM_BACK:
        menu_show(page, PAGE_OPTIONS);
        return true;
    case ITEM_KEYS:
        menu_show(page, PAGE_KEYS);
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
    menu_show(page, PAGE_SETTINGS);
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
    return 0;
}

static MenuHook hook = {.built = built, .event = event, .text = text};

static void init(void)
{
    title = menu_string("ReSettlered", 16);
    open_label = menu_string("ReSettlered", 16);
    keys_title = menu_string("", LABEL_SIZE);
    keys_label = menu_string("", LABEL_SIZE);
    for (int k = 0; k < NOPTIONS; k++)
        labels[k] = menu_string("", LABEL_SIZE);
    for (int i = 0; i < NKEYLINES; i++)
        key_texts[i] = menu_string("", LABEL_SIZE);

    /* on the options page, between the mouse lines and "Zurück" */
    open_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(open_desc, 170, 370, 300, 20, TEXT_OPEN, STYLE_GREEN, ITEM_OPEN);

    /* the settings, then the key overview and "Zurück" */
    descs = mod_alloc(BUTTON_DESC_SIZE * (NOPTIONS + 2));
    for (int k = 0; k < NOPTIONS; k++)
        menu_button_desc(descs + BUTTON_DESC_SIZE * k, 120, ROW_Y + ROW_STEP * k, 400, 20,
                         TEXT_ROW + k, STYLE_GREEN, ITEM_ROW + k);
    menu_button_desc(descs + BUTTON_DESC_SIZE * NOPTIONS, 170, ROW_Y + ROW_STEP * NOPTIONS + 12,
                     300, 20, TEXT_KEYS, STYLE_GREEN, ITEM_KEYS);
    menu_button_desc(descs + BUTTON_DESC_SIZE * (NOPTIONS + 1), 220, 440, 200, 20,
                     TEXT_BACK, STYLE_RED, ITEM_BACK);

    keys_back_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(keys_back_desc, 220, 440, 200, 20, TEXT_BACK, STYLE_RED, ITEM_KEYS_BACK);
    menu_hook(&hook);
}

MOD("options", init);
