/* The texts the patches show, in the game's language.
 *
 * Each language has one file, lang_<code>.c, with a table indexed by the
 * IDs below; the texts are UTF-8 and menu_set_string turns them into the
 * game's code page. The game's language decides: the word LANGUAGE is 1
 * for German and 0 for English, set by the build (the German one starts
 * at 1) and by the command line options DT and ENG. A text missing from a
 * table, or a language without a table, falls back to English, so
 * lang_en.c has every text, including the ones every language writes the
 * same way. */
#ifndef S2R_LANG_H
#define S2R_LANG_H

typedef enum {
    /* the ReSettlered pages: the categories */
    L_CAT_DISPLAY,
    L_CAT_CONTROLS,
    L_CAT_GAME,
    L_CAT_SOUND,
    L_CAT_DISCORD,
    /* the settings */
    L_KEYS,                 /* button and title of the key overview */
    L_ON,
    L_OFF,
    L_SPEED,
    L_SPEED_1,
    L_SPEED_2,
    L_SPEED_4,
    L_FULLSCREEN,
    L_SCALING,
    L_SHARP,
    L_SMOOTH,
    L_CAMERA_KEYS,
    L_CAMERA_SPEED,
    L_SLOW,
    L_NORMAL,
    L_FAST,
    L_MIDDLE_DRAG,
    L_WHEEL_ZOOM,
    L_MUSIC,
    L_MUSIC_AUTO,
    L_MUSIC_FM,
    L_MUSIC_GM,
    L_SEAFARING,
    L_DISCORD,
    /* the key overview, one line each */
    L_KEY_SPEED,
    L_KEY_ARROWS,
    L_KEY_MIDDLE,
    L_KEY_RIGHT,
    L_KEY_WHEEL,
    L_KEY_FULLSCREEN,
    L_KEY_SCREENSHOT,
    /* the resolution menu: the word after "1920*1080", as the game's own
     * buttons write it */
    L_PIXELS,
    /* the map chooser: the section with the maps of "Die Siedler DS" */
    L_DS_MAPS,
    /* the launcher page: the title where the background has none (empty
     * where it has the game's logo), the buttons, the line saying how an
     * action went (L_LAUNCH_DS_DONE takes the number of maps) */
    L_LAUNCH_TITLE,
    L_LAUNCH_PLAY,
    L_LAUNCH_SETTINGS,
    L_LAUNCH_DS,
    L_LAUNCH_FOLDER,
    L_LAUNCH_LOG,
    L_LAUNCH_DS_DONE,
    L_LAUNCH_NOT_DS,
    L_LAUNCH_NOT_SAVED,
    L_LAUNCH_NO_EXE,
    L_LAUNCH_UNKNOWN_EXE,
    L_LAUNCH_INCOMPLETE,
    L_LAUNCH_COPY_FAILED,
    /* Discord's line under the player's name, seen by their friends */
    L_DISCORD_MENU,
    L_DISCORD_FREE,
    L_DISCORD_ROMAN,
    L_DISCORD_CAMPAIGN,
    L_COUNT
} LangText;

extern const char *const lang_de[L_COUNT];
extern const char *const lang_en[L_COUNT];

/* The text in the game's current language, UTF-8 */
const char *lang(LangText id);

#endif
