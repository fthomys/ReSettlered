/* Figures that walk between the simulation's steps.
 *
 * The game moves its figures only in the simulation step, 7.5 times a
 * second at speed 1, and the map shows them where the last step left them,
 * however often it is drawn. A walking figure keeps in its record (pool
 * [FIGURES], FIGURE_SIZE bytes each) its node at +2/+4, its direction and
 * speed at +8 (bits 5-7, 0-4), bit 0x40 of +0 while it walks an edge, and
 * at +7 how much of the edge is still to go, out of 256; each step takes
 * the speed off it. The drawer FN_DRAW_FIGURE turns +7 into the offset from
 * the node, linearly (docs/game-notes.md, "Figures on the map").
 *
 * With the patch on (P_SMOOTH_FIGURES), each figure is drawn with +7 set
 * between its value at the step before and its value now, by how much of
 * the time between two steps has passed, and gets its own value back right
 * after. The figure is then shown one step behind the simulation, moving
 * evenly from one step's place to the next. Only the position is smoothed:
 * the legs still change their picture once a step. */
#include <stdlib.h>

#include "features.h"
#include "host.h"
#include "patchlist.h"

#define WALKING     0x40
#define MAX_FIGURES 65536

typedef struct {
    uint32_t time;              /* the game time it was seen at */
    uint16_t x, y;              /* node, or the chain link while at a building */
    uint8_t togo, dir;          /* +7 and the direction bits of +8 */
    bool walking;
} State;

typedef struct {
    State now, before;          /* at the last game time it was drawn, and the one before */
} Seen;

static Seen *seen;
static uint32_t last_time, previous_time;
static uint64_t step_us, step_len_us = 133333;

/* Notes a new game time and how long the steps take: a running average of
 * the gaps, so speed 2x and 4x (more steps a gap, the same gaps) and a slow
 * machine are followed */
static void watch_time(uint32_t t, uint64_t now)
{
    if (t == last_time)
        return;
    if (step_us) {
        uint64_t gap = now - step_us;
        if (gap > 20000 && gap < 500000)
            step_len_us = (step_len_us * 3 + gap) / 4;
    }
    previous_time = last_time;
    last_time = t;
    step_us = now;
}

static State read_state(uint32_t rec, uint32_t t)
{
    return (State){t, RW(rec + 2), RW(rec + 4), RB(rec + 7), (uint8_t)(RB(rec + 8) >> 5),
                   (RB(rec) & WALKING) != 0};
}

/* +7 to draw with, f the part of the step passed (0 to 1) */
static int smoothed(const Seen *s, int speed, double f)
{
    const State *a = &s->before, *b = &s->now;
    double back = 1 - f;
    int togo;
    if (a->time == previous_time && a->x == b->x && a->y == b->y && a->dir == b->dir && a->walking)
        togo = b->togo + (int)((a->togo - b->togo) * back + 0.5);     /* on along the same edge */
    else if (a->time == previous_time && (a->x != b->x || a->y != b->y))
        togo = b->togo + (int)((256 - b->togo) * back + 0.5);         /* left a node this step */
    else
        togo = b->togo + (int)(speed * back + 0.5);                   /* not seen a step ago */
    return togo < b->togo ? b->togo : togo > 255 ? 255 : togo;
}

/* Draws figure EAX at the node pixel EBX, ECX; three stack arguments */
MOD_REPLACE(FN_DRAW_FIGURE)
{
    uint32_t index = EAX & 0xffff;
    uint32_t rec = RD(FIGURES) + index * RD(FIGURE_SIZE);
    if (!patch_on(P_SMOOTH_FIGURES) || index >= MAX_FIGURES || !(RB(rec) & WALKING)) {
        MOD_ORIGINAL(FN_DRAW_FIGURE);
        return;
    }
    if (!seen && !(seen = calloc(MAX_FIGURES, sizeof *seen))) {
        MOD_ORIGINAL(FN_DRAW_FIGURE);
        return;
    }
    uint64_t now = host_time_us();
    uint32_t t = RD(GAME_TIME);
    watch_time(t, now);
    Seen *s = &seen[index];
    if (s->now.time != t) {
        s->before = s->now;
        s->now = read_state(rec, t);
    }
    double f = (double)(now - step_us) / (double)step_len_us;
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    uint8_t togo = RB(rec + 7);
    WB(rec + 7, (uint8_t)smoothed(s, RB(rec + 8) & 0x1f, f));
    MOD_ORIGINAL(FN_DRAW_FIGURE);
    WB(rec + 7, togo);
}

MOD("motion", NULL);
