/* spell_stone_to_flesh.c - module m4358A ($4358A-$436F4) of the original program.
 *
 * The magic-user spell Stone to Flesh.  In combat a petrified combatant
 * lies on the map as a body; brought back, he is removed from the list of
 * bodies and placed on the map again.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t GameMode;
extern struct Body Bodies[];             /* $768F6 */
extern uint8_t BodyCount;                  /* $768FE */
extern struct CombatMap *Combatants;     /* $75E2A: the first entry of the combatant
                                          * table points to the combat map */
extern int8_t TargetX, TargetY;            /* $76C50 aimed square */

extern __far char MsgNoLongerStatue[];   /* $436DC */
extern __far char MsgStoneToFlesh[];     /* $436F2 "" */

/* takes the body of pl off the combat map and puts him there standing */
static void raise_body(struct Player *pl)
{
    uint8_t i, j;
    int8_t x, y;

    for (i = 1; Bodies[i].pl != pl; i++)
        ;
    Combatants->cell[Bodies[i].y][Bodies[i].x] = Bodies[i].cell;
    for (j = i; j <= BodyCount - 1; j++)
        Bodies[j] = Bodies[j + 1];
    BodyCount--;
    y = CombatantY(pl);
    x = CombatantX(pl);
    if (PlaceCombatant(pl, x, y, 1))
        CenterView(TargetX, TargetY, 0, 8);
}

/*
 * SpellStoneToFlesh   [$4358a]
 * A petrified target comes back with 1 hit point; then the effect of the
 * spell goes to every target as usual.
 */
void SpellStoneToFlesh(void)
{
    struct Player *target = FirstSpellTarget;

    if (target->status == STATUS_PETRIFIED) {
        target->status = STATUS_OKAY;
        target->active = 1;
        target->hp = 1;
        PlayerMessage(target, (uint8_t *)MsgNoLongerStatue, 10, 0);
        if (GameMode == GM_COMBAT)
            raise_body(target);
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgStoneToFlesh);
}
