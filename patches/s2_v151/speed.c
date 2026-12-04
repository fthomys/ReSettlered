/* Game speed.
 *
 * The game already has a speed factor: the word at 0x5f7928 says how many
 * times the main loop runs the simulation step 0x4271fb per frame, and the
 * map view shows a marker while it is above 1. In the original, V toggles
 * it between 1 and 2, and with the "winter" cheat Alt+1 to Alt+6 set 1, 2,
 * 5, 10, 25 or 100. Here V steps through 1, 2 and 4, the ReSettlered page
 * offers the same values, and the choice is kept in settings.ini. */
#include "features.h"

#define SPEED       0x5f7928u   /* word */
#define KEY_V       0x2f

static const int steps[] = {1, 2, 4};
#define NSTEPS (int)(sizeof steps / sizeof steps[0])

void speed_apply(int factor)
{
    WW(SPEED, (uint16_t)factor);
}

int speed_get(void)
{
    return RW(SPEED);
}

void speed_after_key(int key, int before)
{
    if (key != KEY_V || speed_get() == before)
        return;
    int next = steps[0];
    for (int i = 0; i + 1 < NSTEPS; i++)
        if (steps[i] == before)
            next = steps[i + 1];
    speed_apply(next);
    settings_set("speed", next);
}

static void init(void)
{
    int f = settings_get("speed", 1);
    for (int i = 0; i < NSTEPS; i++)
        if (steps[i] == f)
            speed_apply(f);
}

MOD("speed", init);
