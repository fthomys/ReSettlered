/* Files the German and the English (UK) version leave on the CD. Their
 * installation copies everything but the credits picture, which the game
 * then reads from SOURCE_PATH in SETUP.INI (D:\S2\); without the CD it
 * ends with "OUTER MAIN LOOP ERROR". GOG's folder has the picture. When it
 * is missing, a picture of the game's own stands in, so the credits run
 * with their texts, photos and settlers. The main menu's would put its
 * logo under the first lines. */
#include "mod.h"

#define CREDITS_PICTURE "GFX\\PICS2\\CREDIT00.LBM"
#define STAND_IN        "GFX\\PICS\\SETUP013.LBM"   /* the options page's, dark like the original */

static void init(void)
{
    char host[1024];
    if (dos_to_host(CREDITS_PICTURE, host, sizeof host, true))
        return;
    if (dos_to_host(STAND_IN, host, sizeof host, true))
        dos_mount(CREDITS_PICTURE, host);
}

MOD("cdfiles", init);
