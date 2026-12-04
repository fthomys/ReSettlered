/* Prints every screen mode the game switches to. */
#include "mod.h"

MOD("video-log", NULL);

/* 0x490c75 sets the VESA mode in DX and sizes the game's screen object
 * (EAX) to match. */
MOD_REPLACE(00490c75)
{
    uint16_t mode = DX;
    MOD_ORIGINAL(00490c75);
    mod_log("video-log: VESA mode %#x, %dx%d", mode, video_width(), video_height());
}
