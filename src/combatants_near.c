/* combatants_near.c - module m2a854 ($2A854-$2AAD2) of the original program.
 *
 * Sides of the combat: which side a combatant is on, how many stand on
 * each side, the combatants of a side within a range (for the AI and the
 * area spells), the distance between two combatants, and the end of a
 * combatant's turn (guarding).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgGuarding[];         /* $2AAC8 */


/*
 * IsPartySide   [$2a854]
 * True when the combatant fights on the party's side.
 */
int8_t IsPartySide(struct Player *pl)
{
    return (int8_t)(pl->combat_side == SIDE_PARTY);
}

/*
 * CountCombatSides   [$2a872]
 * Active combatants on each side.
 */
void CountCombatSides(void)
{
    struct Player *pl;

    SideCounts[0] = 0;
    SideCounts[1] = 0;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->active)
            SideCounts[(int8_t)pl->combat_side]++;
    }
}

/*
 * CombatantsNear   [$2a8a8]
 * The combatants within range of pl that are on the other side (or on
 * his own side with own_side): they are left in AreaFound[0..n-1] and their
 * indexes in NearCombatants[0..n-1].  Returns n.
 */
int8_t CombatantsNear(struct Player *pl, int16_t range, int16_t own_side)
{
    uint8_t size, found, count, i;
    int8_t x, y;
    uint8_t side;

    size = CombatantSize(pl);
    y = CombatantY(pl);
    x = CombatantX(pl);
    FindInArea(x, y, (uint8_t)range, 0xff, size);
    found = AreaCount;
    count = 0;
    /* IsPartySide is 1 (the enemies' side) for a party member */
    if ((int8_t)own_side)
        side = pl->combat_side;
    else
        side = IsPartySide(pl);
    if (found > 0) {
        for (i = 1; i <= found; i++) {
            if (COMBATANT(AreaFound[i - 1].combatant)->combat_side == side) {
                count++;
                CopyBytes(&AreaFound[i - 1], &AreaFound[count - 1], 4);
            }
        }
        found = count;
        AreaCount = count;
    }
    for (i = 1; i <= found; i++)
        NearCombatants[i - 1] = AreaFound[i - 1].combatant;
    return (int8_t)found;
}

/*
 * CombatantDistance   [$2a994]
 * Distance in squares from pl to target, found with FindInArea over the
 * whole map.  The original means to save the area results around the
 * search, but copies only the 4 bytes before them (TargetX, TargetY,
 * SpellTargetCount, AreaSpell) to and from its 1020-byte buffer.  If target is not found the last
 * result is used.
 */
int8_t CombatantDistance(struct Player *pl, struct Player *target)
{
    struct AreaHit saved[255];
    uint8_t size, i, distance;
    int8_t x, y;
#ifdef POD_FIX_BUGS
    uint8_t saved_count = AreaCount;

    /* fix: save the results of the search in progress, not the 4 bytes
     * before them (restored below) */
    CopyBytes(AreaFound, saved, (int16_t)(saved_count * sizeof(struct AreaHit)));
#else
    CopyBytes(&TargetX, saved, 4);   /* sic: TargetX .. AreaSpell */
#endif
    Combatants.map->sight_through = 1;
    size = CombatantSize(pl);
    y = CombatantY(pl);
    x = CombatantX(pl);
    FindInArea(x, y, 0xff, 0xff, size);
    Combatants.map->sight_through = 0;
    i = 1;
    while (COMBATANT(AreaFound[i - 1].combatant) != target && i < AreaCount)
        i++;
    distance = AreaFound[i - 1].distance / 2;
#ifdef POD_FIX_BUGS
    CopyBytes(saved, AreaFound, (int16_t)(saved_count * sizeof(struct AreaHit)));
    AreaCount = saved_count;
#else
    CopyBytes(saved, &TargetX, 4);
#endif
    return (int8_t)distance;
}

/*
 * ResetCombatTurn   [$2aa5e]
 * Ends the combatant's turn: no initiative left, no spell, not guarding,
 * no movement left.  Returns 1.
 */
int8_t ResetCombatTurn(struct Player *pl)
{
    pl->turn->initiative = 0;
    pl->turn->spell = 0;
    pl->turn->guarding = 0;
    pl->turn->movement_left = 0;
    return 1;
}

/*
 * CombatGuard   [$2aa90]
 * The combatant ends his turn on guard (unless forced to flee).
 */
int8_t CombatGuard(struct Player *pl)
{
    int8_t result = ResetCombatTurn(pl);

    if (!pl->turn->forced_flee) {
        pl->turn->guarding = 1;
        ShowStatus(MsgGuarding);
    }
    return result;
}
