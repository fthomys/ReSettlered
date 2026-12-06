/* Every chapter of the Roman campaign open (the cheat P_ALL_CHAPTERS), and
 * every land of the world campaign (P_ALL_LANDS).
 *
 * The campaign's progress is SAVE\MISSION.DAT: a character per chapter,
 * '1' for open ("1100000000" at first). The menu window reads it into
 * +0x10c when it is set up (FN_MENU_INIT), and the chapter chooser greys
 * out every chapter whose character is not '1'. Finishing a chapter reads
 * the file again, marks the next ones and writes it back.
 *
 * With the cheat on, the menu window's copy says '1' for all ten chapters
 * whenever a page is built; off, it gets back what the file said. The
 * file itself is never touched, so the real progress stays as it was.
 *
 * The world campaign keeps its own progress (SAVE\MISSION2.DAT, a word per
 * land at 0x601c78) and asks FN_WORLD_OPEN whether a land may be played:
 * when it is won, the first one, or next to a won one. With P_ALL_LANDS
 * the answer is always yes; the progress stays as it was there too. */
#include <string.h>

#include "features.h"
#include "patchlist.h"

#define FLAGS     0x10c
#define CHAPTERS  10

static uint32_t window;             /* the menu window that read the file */
static uint8_t real[CHAPTERS];

/* EAX the menu window */
MOD_REPLACE(FN_MENU_INIT)
{
    uint32_t w = EAX;
    MOD_ORIGINAL(FN_MENU_INIT);
    window = w;
    memcpy(real, MEM + w + FLAGS, CHAPTERS);
    unlock_before_build(w);
}

void unlock_before_build(uint32_t page)
{
    if (page != window || !window)
        return;
    if (patch_on(P_ALL_CHAPTERS))
        memset(MEM + window + FLAGS, '1', CHAPTERS);
    else
        memcpy(MEM + window + FLAGS, real, CHAPTERS);
}

/* AL the land (0 to 8); AX 1 if it may be played */
MOD_REPLACE(FN_WORLD_OPEN)
{
    if (!patch_on(P_ALL_LANDS)) {
        MOD_ORIGINAL(FN_WORLD_OPEN);
        return;
    }
    EAX = 1;
    MOD_RETURN(0);
}

MOD("unlock", NULL);
