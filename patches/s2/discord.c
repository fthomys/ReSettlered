/* What Discord shows under the player's name (runtime/discord.c does the
 * talking): "In the main menu", or the kind of game with its map and the
 * time since it started. On by default, switched off on the ReSettlered II
 * page ("discord"); the texts follow the game's language.
 *
 * The game keeps no flag that says a game is running, so the state comes
 * from what is drawn: the main menu page being built means menus, the game
 * window's map view being drawn means a game (zoom.c calls discord_frame
 * then). The map's title is part of the game state a saved game restores
 * (MAP_TITLE), so a loaded game shows its map too. Another title or game
 * type while playing, as after loading another saved game, starts the
 * clock again. The music of Die Siedler DS follows the same state
 * (runtime/dsmusic.c). */
#include <string.h>
#include <time.h>

#include "features.h"
#include "lang.h"
#include "menu.h"

#define TITLE_SIZE  20              /* the map header's title field */

static enum { NOTHING, MENUS, PLAYING } where;
static uint16_t game_type;
static char title[TITLE_SIZE + 1];  /* as the game keeps it, code page 437 */
static int64_t started;

static LangText kind(uint16_t type)
{
    switch (type) {
    case 0:
        return L_DISCORD_FREE;
    case 1:
        return L_DISCORD_ROMAN;
    default:
        return L_DISCORD_CAMPAIGN;  /* 2, presumably the world campaign */
    }
}

static void show(void)
{
    /* the language is final only once the game has read its command line */
    discord_logo_text(lang(L_DISCORD_LOGO));
    if (!settings_get("discord", 1) || where == NOTHING) {
        discord_show(NULL, NULL, 0);
        return;
    }
    if (where == MENUS) {
        discord_show(lang(L_DISCORD_MENU), NULL, 0);
        return;
    }
    char map[3 * TITLE_SIZE + 1];
    menu_utf8(map, sizeof map, (const uint8_t *)title, TITLE_SIZE);
    for (size_t n = strlen(map); n && map[n - 1] == ' ';)
        map[--n] = 0;
    discord_show(lang(kind(game_type)), map, started);
}

void discord_frame(void)
{
    uint16_t type = RW(GAME_TYPE);
    if (where == PLAYING && type == game_type && !memcmp(title, MEM + MAP_TITLE, TITLE_SIZE))
        return;
    if (where != PLAYING)
        dsmusic_scene(DSMUSIC_GAME);
    where = PLAYING;
    game_type = type;
    memcpy(title, MEM + MAP_TITLE, TITLE_SIZE);
    started = time(NULL);
    show();
}

void discord_apply(int on)
{
    (void)on;                       /* show() reads the setting */
    show();
}

static void built(uint32_t page, int number)
{
    if (number != PAGE_MAIN || where == MENUS)
        return;
    where = MENUS;
    dsmusic_scene(DSMUSIC_MENUS);
    show();
}

static MenuHook hook = {.built = built};

static void init(void)
{
    menu_hook(&hook);
}

MOD("discord", init);
