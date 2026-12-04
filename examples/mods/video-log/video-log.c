/* Prints every screen mode the game switches to. */
#include "addr.h"
#include "mod.h"

MOD("video-log", NULL);

/* FN_SET_VIDEO_MODE (0x490c75 in the German 1.51) sets the VESA mode in DX
 * and sizes the game's screen object (EAX) to match. */
MOD_REPLACE(FN_SET_VIDEO_MODE)
{
    uint16_t mode = DX;
    MOD_ORIGINAL(FN_SET_VIDEO_MODE);
    mod_log("video-log: VESA mode %#x, %dx%d", mode, video_width(), video_height());
}
