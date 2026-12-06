/* Faults of the game's ship transport, each a sub-patch of P_SHIP_FIXES.
 * docs/game-notes.md, "Ship transport", has the records and the faults.
 *
 * P_FIX_SHARE: what a ship loads of a ware for a harbour is that harbour's
 * want times the stock, divided by the want of all the owner's harbours,
 * rounded down and with only the low 16 bits of the product. One ware for
 * two wanting harbours made 0: the ship had chosen the trip because there
 * was something to bring, loaded nothing, and the same trip won again, so
 * ships sailed empty for ever. Here the share is rounded up, at least 1
 * while there is stock and want, and reckoned in full.
 *
 * P_FIX_WANT: a request that finds no source by land waits at a harbour
 * and adds to its want. Every place that cancels such a request takes the
 * want off again and marks it, except rebuilding a road, which deleted its
 * carrier requests with the want still standing: the harbour kept asking
 * for carriers and the ships kept bringing them. Here a request deleted
 * while still marked at a harbour is taken off there first.
 *
 * P_FIX_ANCHOR: a destroyed harbour resets the ships bound for it, but only
 * those on a transport; a ship on its way to the harbour's anchorage kept
 * the destroyed harbour and later read the freed record. Here those ships
 * are reset the same way and become transport ships without a goal. */
#include "features.h"
#include "patchlist.h"

#define MISSION_MASK      0x38
#define MISSION_TRANSPORT 0x08
#define MISSION_ANCHOR    0x20
#define STATE_IDLE        3
#define NONE              0xffff
#define WARE_REQUEST      0xff    /* +4 of a ware request; a figure request has its job there */

static uint32_t harbour_at(uint32_t i)
{
    return RD(HARBOURS) + i * RD(HARBOUR_SIZE);
}

static bool alive(uint32_t fn_alive, uint32_t rec)
{
    EAX = rec;
    EDX = rec;
    if (fn_alive == 1)
        MOD_CALL(FN_SHIP_ALIVE);
    else
        MOD_CALL(FN_HARBOUR_ALIVE);
    return AX != 0;
}

/* EAX harbour list, EDX target harbour, BL ware, ECX stock; returns AX */
MOD_REPLACE(FN_WARE_SHARE)
{
    if (!patch_on(P_FIX_SHARE)) {
        MOD_ORIGINAL(FN_WARE_SHARE);
        return;
    }
    uint32_t list = EAX, target = DX, ware = BL, stock = ECX;
    CPU saved = cpu;
    uint32_t t = harbour_at(target);
    EAX = t;
    MOD_CALL(FN_HARBOUR_STORE);
    uint32_t store = EAX;
    uint32_t share = 0;
    EAX = store;
    EDX = ware;
    MOD_CALL(FN_STORE_REFUSES);
    if (AX == 0) {
        EAX = store;
        EDX = ware;
        MOD_CALL(FN_STORE_WANTS_ALL);
        if (AX != 0) {
            share = stock;
        } else {
            EAX = list;
            MOD_CALL(FN_POOL_LAST);
            uint32_t last = AX, sum = 0;
            for (uint32_t i = 0; i <= last; i++) {
                uint32_t h = harbour_at(i);
                if (alive(2, h) && RB(h + 0xf6) == RB(t + 0xf6))
                    sum += RW(h + 2 + 2 * ware);
            }
            uint32_t want = RW(t + 2 + 2 * ware);
            if (sum) {
                share = (want * stock + sum - 1) / sum;
                if (share == 0 && want && stock)
                    share = 1;
                if (share > stock)
                    share = stock;
            }
        }
    }
    cpu = saved;
    EAX = share;
    MOD_RETURN(0);
}

/* EAX request list, EDX address of the request's index word */
MOD_REPLACE(FN_REQUEST_DELETE)
{
    uint32_t index = RW(EDX);
    if (patch_on(P_FIX_WANT) && index != NONE) {
        uint32_t req = RD(REQUESTS) + index * RD(REQUEST_SIZE);
        uint32_t harbour = RW(req + 8);
        if (harbour != NONE) {
            CPU saved = cpu;
            EDX = harbour;
            EBX = RB(req + 5);
            if (RB(req + 4) == WARE_REQUEST)
                MOD_CALL(FN_UNWANT_WARE);
            else
                MOD_CALL(FN_UNWANT_FIGURE);
            WW(req + 8, NONE);
            cpu = saved;
        }
    }
    MOD_ORIGINAL(FN_REQUEST_DELETE);
}

/* EAX ship list, EDX the destroyed harbour */
MOD_REPLACE(FN_SHIPS_HARBOUR_GONE)
{
    uint32_t list = EAX, harbour = DX;
    MOD_ORIGINAL(FN_SHIPS_HARBOUR_GONE);
    if (!patch_on(P_FIX_ANCHOR))
        return;
    CPU saved = cpu;
    EAX = list;
    MOD_CALL(FN_POOL_LAST);
    uint32_t last = AX;
    for (uint32_t i = 0; i <= last; i++) {
        uint32_t ship = RD(SHIPS) + i * RD(SHIP_SIZE);
        if (!alive(1, ship) || (RB(ship) & MISSION_MASK) != MISSION_ANCHOR || RW(ship + 4) != harbour)
            continue;
        /* as the game does for its transport ships, and a transport ship
         * without a goal finds itself a harbour on its sea */
        WW(ship + 4, NONE);
        WB(ship, (uint8_t)((RB(ship) & ~MISSION_MASK) | MISSION_TRANSPORT));
        WB(ship, (uint8_t)((RB(ship) & 0xf8) | STATE_IDLE));
        if (RW(ship + 8) != NONE) {
            EAX = RD(ROUTES);
            EDX = ship + 8;
            MOD_CALL(FN_ROUTE_FREE);
        }
        INFO("shipfix: ship %u was bound for the anchorage of destroyed harbour %u", i, harbour);
    }
    cpu = saved;
}

MOD("shipfix", NULL);
