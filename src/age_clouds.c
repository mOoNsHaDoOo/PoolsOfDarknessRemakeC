/* age_clouds.c - module m23b9e ($23B9E-$23EFA) of the original program.
 *
 * Healing a character, bringing a combatant back on the combat map, and
 * the clouds of the combat map (stinking cloud, Cloudkill, ...): drawing
 * them on the map cells and making them fade away.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern int8_t  DirDX[];                   /* $71C2C */
extern int8_t  DirDY[];                   /* $71C35 */
extern uint8_t CloudPartDir[];               /* $71DC7: [1..9] direction of each cloud cell */
extern uint8_t GameMode;                  /* $75B12 */
extern struct Cloud *CloudList;         /* $75B8E */
extern uint8_t CloudPool[];               /* $75B92 */
extern uint8_t TurnIsVisible;                 /* $75E25: follow the combatants with the view */
extern struct CombatMap *Combatants;      /* $75E2A: the combat map */
extern struct Body Bodies[];            /* $768F6 */
extern uint8_t BodyCount;                 /* $768FE */

extern __far char MsgAirClears[];       /* $23EDE */

#define CLOUD_CELL_DIR      CloudPartDir
#define CELL_BODY           0x1f        /* map cell of a body */
#define DISPELLED           (-1)        /* Cloud.duration of a cloud to dispel */

#define STATUS_ANIMATED     1

/*
 * HealPlayer   [$23b9e]
 * Gives hit points (up to the maximum) to a character who is okay,
 * animated, unconscious or dying; with limit, only when he is wounded.
 * A dying character becomes unconscious, and out of combat an
 * unconscious one stands up.
 */
int8_t HealPlayer(Player *pl, int16_t amount, int16_t limit)
{
    int8_t healed = 0;
    int8_t lim = (int8_t)limit;

    if (pl->status != STATUS_OKAY && pl->status != STATUS_ANIMATED &&
        pl->status != STATUS_UNCONSCIOUS && pl->status != STATUS_DYING)
        return healed;
    if (!((pl->hp < pl->hp_max && lim) || !lim))
        return healed;
    pl->hp += (uint8_t)amount;
    if (pl->hp > pl->hp_max)
        pl->hp = pl->hp_max;
    if (!pl->active) {
        if (pl->status == STATUS_DYING)
            pl->status = STATUS_UNCONSCIOUS;
        if (pl->status == STATUS_UNCONSCIOUS && GameMode != GM_COMBAT) {
            pl->status = STATUS_OKAY;
            pl->active = 1;
        }
    }
    healed = 1;
    return healed;
}

/*
 * ReviveCombatant   [$23c32]
 * Puts the combatant back on the map where he was, with hp hit points;
 * false when there is no room.
 */
int8_t ReviveCombatant(Player *pl, int16_t hp, int32_t message)
{
    int8_t y, x;
    uint8_t follow;

    y = CombatantY(pl);
    x = CombatantX(pl);
    if (!PlaceCombatant(pl, x, y, 1))
        return 0;
    pl->status = STATUS_OKAY;
    pl->active = 1;
    pl->hp = (uint8_t)hp;
    if (GameMode == GM_COMBAT) {
        follow = TurnIsVisible;
        TurnIsVisible = 1;
        SetCombatantFrame(pl, 3, 0);
        TurnIsVisible = follow;
    }
    ShowCombatHit(pl, 1, (uint8_t *)message);
    CountCombatSides();
    return 1;
}

/*
 * PaintCloudCells   [$23cbe]
 * Draws every cloud on the cells of the combat map it fills.
 */
void PaintCloudCells(void)
{
    struct Cloud *c;
    uint8_t i;
    uint8_t dir;

    for (c = CloudList; c != NULL; c = c->next) {
        for (i = 1; i <= 9; i++) {
            if (!c->present[i])
                continue;
            dir = CLOUD_CELL_DIR[i];
            Combatants->cell[c->y + DirDY[dir]][c->x + DirDX[dir]] = c->kind;
        }
    }
}

/*
 * AgeClouds   [$23d4a]
 * At the end of a round every cloud loses a round; those at their last
 * round go away (with dispel: only those marked for dispelling go, and
 * the others keep their time).  The cells of a cloud that goes get back
 * what was under it, or a body lying there; the remaining clouds are
 * drawn again.
 */
void AgeClouds(int16_t dispel)
{
    struct Cloud *prev = NULL;
    struct Cloud *c = CloudList;
    struct Cloud *next;
    int8_t cleared = 0;
    int8_t expired;
    uint8_t i, b;
    uint8_t dir;
    int8_t x, y;
    int8_t body;

    while (c != NULL) {
        next = c->next;
        if ((int8_t)dispel)
            expired = c->duration == DISPELLED;
        else
            expired = c->duration <= 1;
        if (!expired) {
            prev = c;
            if (!(int8_t)dispel)
                c->duration--;
            c = next;
            continue;
        }
        for (i = 1; i <= 9; i++) {
            if (!c->present[i])
                continue;
            dir = CLOUD_CELL_DIR[i];
            x = c->x + DirDX[dir];
            y = c->y + DirDY[dir];
            body = 0;
            for (b = 1; b <= BodyCount; b++) {
                if (Bodies[b].pl != NULL && Bodies[b].x == x && Bodies[b].y == y)
                    body = 1;
            }
            if (body)
                Combatants->cell[y][x] = CELL_BODY;
            else
                Combatants->cell[y][x] = c->cell[i];
        }
        cleared = 1;
        if (prev == NULL)
            CloudList = next;
        else
            prev->next = next;
        PoolFree((int32_t)c, sizeof(struct Cloud), CloudPool);
        c = next;
    }
    if (cleared) {
        PaintCloudCells();
        ShowStatus((int32_t)MsgAirClears);
    }
}
