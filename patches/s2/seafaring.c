/* Harbours and ships in free games.
 *
 * The game has harbours, ships and expeditions, but a free game never
 * offers them (docs/game-notes.md, "Seafaring"). Three things are in the
 * way:
 *
 * - Only three campaign maps mark harbour sites (bit 0x40 of a node's
 *   first terrain byte); the map editor cannot set them.
 * - The ship pictures are loaded only in the Roman campaign. The message
 *   list draws "a ship is ready" with them, so a ship without them would
 *   crash the game.
 * - The shipyard's ships/boats button is shown only in the Roman
 *   campaign; without it a shipyard builds boats.
 *
 * Here the ship pictures are loaded in every game, since a saved game may
 * hold ships whatever the patch is set to now; without ships nothing
 * draws them. The rest follows the patch P_SEAFARING at once, in the
 * running game too (the Patches page asks first): the shipyard's button
 * shows when the map has harbour sites, and with the sub-patch
 * P_HARBOUR_SITES a free game on a map without harbour sites gets them,
 * when its map is loaded or, switched on later, at the next drawing of
 * the map. They go where the campaign maps have theirs: castle sites whose
 * six neighbours are land, with open sea two steps away. The rule finds 33 of
 * the 36 sites of the campaign maps. The game itself checks only for the
 * mark and a castle site, so a mark inland would offer a harbour that no
 * ship can reach. */
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "features.h"
#include "patchlist.h"

#define MAX_AREAS       250
#define AREA_SIZE       9       /* type, x, y (16 bits each), size (32 bits) */
#define AREA_LAND       1
#define AREA_WATER      2
#define QUALITY_CASTLE  4
#define HARBOUR_MARK    0x40
#define GRAPHICS_SHIPS  0x140   /* the ship archive in the graphics object */

/* Water bodies smaller than this are lakes, not seas */
#define MIN_SEA         300
/* Sea nodes two steps from a site; every campaign site has at least one,
 * most have three or more */
#define MIN_NEAR        2
/* Generated sites keep this many nodes apart, and a map gets at most
 * MAX_SITES; the campaign maps have 8 to 15 on smaller maps */
#define SPACING         10
#define MAX_SITES       32

static int map_w, map_h;
/* the running game's map has been looked at for harbour sites */
static bool sites_checked;

static uint32_t at(uint32_t layer, int x, int y)
{
    x = (x % map_w + map_w) % map_w;
    y = (y % map_h + map_h) % map_h;
    return RD(layer) + (uint32_t)(y * map_w + x);
}

/* The six neighbours of a node; odd rows sit half a node to the right. */
static void neighbours(int x, int y, int n[6][2])
{
    int o = y & 1;
    int d[6][2] = {{-1, 0}, {1, 0}, {o - 1, -1}, {o, -1}, {o - 1, 1}, {o, 1}};
    for (int i = 0; i < 6; i++) {
        n[i][0] = x + d[i][0];
        n[i][1] = y + d[i][1];
    }
}

static int area_type(int x, int y)
{
    int a = RB(at(LAYER_AREA, x, y));
    return a < MAX_AREAS ? RB(MAP_AREAS + AREA_SIZE * (uint32_t)a) : 0;
}

static bool open_sea(int x, int y)
{
    int a = RB(at(LAYER_AREA, x, y));
    if (a >= MAX_AREAS)
        return false;
    uint32_t e = MAP_AREAS + AREA_SIZE * (uint32_t)a;
    return RB(e) == AREA_WATER && RD(e + 5) >= MIN_SEA;
}

static bool is_site(int x, int y)
{
    if ((RB(at(LAYER_QUALITY, x, y)) & 7) != QUALITY_CASTLE)
        return false;
    int n[6][2];
    neighbours(x, y, n);
    for (int i = 0; i < 6; i++)
        if (area_type(n[i][0], n[i][1]) != AREA_LAND)
            return false;
    /* the ring two steps out: neighbours of neighbours that are neither
     * the site nor next to it; each node is counted once */
    int near = 0;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++) {
            int rx = x + dx, ry = y + dy;
            if (rx == x && ry == y)
                continue;
            bool ring1 = false, ring2 = false;
            for (int i = 0; i < 6; i++) {
                if (n[i][0] == rx && n[i][1] == ry)
                    ring1 = true;
                int m[6][2];
                neighbours(n[i][0], n[i][1], m);
                for (int j = 0; j < 6; j++)
                    if (m[j][0] == rx && m[j][1] == ry)
                        ring2 = true;
            }
            if (ring2 && !ring1 && open_sea(rx, ry))
                near++;
        }
    return near >= MIN_NEAR;
}

static bool has_harbour_sites(void)
{
    if (!RD(LAYER_TERRAIN))
        return false;
    int w = RW(MAP_WIDTH), h = RW(MAP_HEIGHT);
    const uint8_t *t = MEM + RD(LAYER_TERRAIN);
    for (int i = 0; i < w * h; i++)
        if (t[i] & HARBOUR_MARK)
            return true;
    return false;
}

static int distance(int x0, int y0, int x1, int y1)
{
    int dx = abs(x0 - x1), dy = abs(y0 - y1);
    dx = dx < map_w - dx ? dx : map_w - dx;
    dy = dy < map_h - dy ? dy : map_h - dy;
    return dx > dy ? dx : dy;
}

static void add_sites(void)
{
    map_w = RW(MAP_WIDTH);
    map_h = RW(MAP_HEIGHT);
    int sites[MAX_SITES][2], n = 0;
    for (int y = 0; y < map_h && n < MAX_SITES; y++)
        for (int x = 0; x < map_w && n < MAX_SITES; x++) {
            bool apart = true;
            for (int i = 0; i < n && apart; i++)
                apart = distance(x, y, sites[i][0], sites[i][1]) >= SPACING;
            if (!apart || !is_site(x, y))
                continue;
            WB(at(LAYER_TERRAIN, x, y), RB(at(LAYER_TERRAIN, x, y)) | HARBOUR_MARK);
            sites[n][0] = x;
            sites[n][1] = y;
            n++;
        }
    INFO("seafaring: %d harbour sites on %s", n, (const char *)MEM + MAP_FILE);
}

/* A free game started from a map file (.wld, or .swd for own maps), not
 * from a saved game */
static bool new_free_map(void)
{
    const char *name = (const char *)MEM + MAP_FILE;
    size_t len = strlen(name);
    return RW(GAME_TYPE) == 0 && len > 4
           && (!strcasecmp(name + len - 4, ".wld") || !strcasecmp(name + len - 4, ".swd"));
}

/* A new game's map has been loaded and its layers are in place */
MOD_REPLACE(FN_MAP_LOAD)
{
    MOD_ORIGINAL(FN_MAP_LOAD);
    sites_checked = false;
    if (patch_on(P_HARBOUR_SITES) && new_free_map()) {
        sites_checked = true;
        if (!has_harbour_sites())
            add_sites();
    }
}

/* The window reads the game type only for the shipyard's button */
MOD_REPLACE(FN_BUILDING_WINDOW)
{
    uint16_t type = RW(GAME_TYPE);
    bool show = type != 1 && patch_on(P_SEAFARING) && has_harbour_sites();
    if (show)
        WW(GAME_TYPE, 1);
    MOD_ORIGINAL(FN_BUILDING_WINDOW);
    if (show)
        WW(GAME_TYPE, type);
}

/* Called once per drawing of the map. The game decides about the ship
 * pictures when a game starts and frees them when it ends, so loading them
 * here, where the game keeps them, leaves the freeing to the game. */
void seafaring_frame(void)
{
    uint32_t g = RD(GRAPHICS);
    if (!g)
        return;
    /* harbour sites switched on during a free game, or a loaded one */
    if (!sites_checked && patch_on(P_HARBOUR_SITES) && RW(GAME_TYPE) == 0 && RD(LAYER_TERRAIN)) {
        sites_checked = true;
        if (!has_harbour_sites())
            add_sites();
    }
    if (RD(SHIP_GRAPHICS))
        return;
    /* the game frees the pictures when it ends, so this is a game starting,
     * new or loaded */
    sites_checked = false;
    CPU saved = cpu;
    EAX = RW(PICTURE_SET_Y) ? SHIP_FILE_Y : SHIP_FILE_Z;
    MOD_CALL(FN_ARCHIVE_LOAD);
    WD(SHIP_GRAPHICS, EAX);
    WD(g + GRAPHICS_SHIPS, EAX);
    INFO("seafaring: ship pictures loaded");
    cpu = saved;
}

MOD("seafaring", NULL);
