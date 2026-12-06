/* What the patches of this directory offer each other. Every feature reads
 * its setting from settings.ini when it needs it; options.c calls the
 * apply functions when the player changes one on the ReSettlered II page. */
#ifndef S2R_FEATURES_H
#define S2R_FEATURES_H

#include "addr.h"
#include "mod.h"

/* speed.c */
int speed_get(void);
/* The speed patch or its starting speed changed on the Patches page */
void speed_patch_changed(void);
/* After the game handled key `key` with the speed at `before` */
void speed_after_key(int key, int before);

/* camera.c */
/* A key event of the game window `game`: true if the game must not see it */
bool camera_key(uint32_t game, int key);
/* Once per drawing of the game window's map view: percent is its zoom,
 * inside says whether the pointer is over it and not over an observation
 * window */
void camera_frame(uint32_t window, int percent, bool inside);
/* The camera's position beyond whole map pixels, in map pixels */
void camera_fraction(uint32_t window, double *fx, double *fy);
/* a map window's flag for the game's right-drag scrolling, set by the
 * right button's press (event type 4 of FN_MAP_EVENT) */
#define MAP_RIGHT_DRAG 0x23

/* seafaring.c */
/* Once per drawing of the game window's map view, before it is drawn */
void seafaring_frame(void);

/* unlock.c: before the menu page `page` is built */
void unlock_before_build(uint32_t page);

/* discord.c */
/* Once per drawing of the game window's map view */
void discord_frame(void);
/* The player switched the Discord status on or off */
void discord_apply(int on);

#endif
