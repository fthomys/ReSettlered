/* The game window's key handler, shared by speed.c and camera.c.
 *
 * 0x443ffc gets EAX the game window and EDX the key event, with the key
 * code at +0xa: set 1 scancodes, bit 7 set when the key is let go, the
 * arrow keys as 0x66 (up), 0x68 (left), 0x69 (right) and 0x6b (down). It
 * always returns 0, after handing the window's queue to 0x486f40. */
#include "features.h"

MOD_REPLACE(FN_GAME_KEY)
{
    uint32_t game = EAX;
    int key = RB(EDX + 0xa);
    CPU saved = cpu;
    bool swallow = camera_key(game, key);
    cpu = saved;
    if (swallow) {
        EAX = game;
        MOD_CALL(FN_WINDOW_QUEUE);
        EAX = 0;
        MOD_RETURN(0);
    }
    int before = speed_get();
    MOD_ORIGINAL(FN_GAME_KEY);
    speed_after_key(key, before);
}
