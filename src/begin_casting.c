/* begin_casting.c - module m19d44 ($19D44-$19F24) of the original program.
 *
 * CurrentPlayer casts a spell in combat (chosen from its memorized spells
 * when none is given): a quick spell takes effect at once; a slower one
 * costs initiative (casting time / 3) and the caster is moved back in the
 * turn order, to cast when its turn comes again.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct Player *TurnOrder[];      /* $75CFC combatants by initiative, NULL ends */
extern uint8_t TurnOrderIndex;            /* $75E20 position of the combatant playing */
extern uint8_t TurnIsVisible;                 /* $75E25 the moves are shown on the map */
extern uint8_t RedrawCombatPanel;         /* $75E26 */

extern __far char MsgCampOnlySpell[];   /* $19F04 */
extern __far char MsgBeginsCasting[];   /* $19F14 */

#define FRAME_CASTING   3               /* SetCombatantFrame */

/*
 * BeginCasting   [$19d44]
 * spell 0: the player chooses it.  ai: the computer casts (no display of
 * the caster first).  *done: the caster's action is over.
 */
void BeginCasting(int16_t spell, int16_t ai, uint8_t *done)
{
    struct Player *caster = CurrentPlayer;
    struct Player *next;
    uint8_t id, delay, pos;
    uint8_t choose_flag = 1;    /* ChooseSpell in/out */
    int16_t choose_index = -1;   /* ChooseSpell in/out */

    *done = 0;
    id = (uint8_t)spell;
    if (id == 0)
        id = ChooseSpell(0, 1, (uint8_t *)&choose_index, (int32_t)&choose_flag);
    if (id != 0 && !SpellTable[id].combat_usable) {
        ShowStatus((int32_t)MsgCampOnlySpell);
        id = 0;
    }
    if (!(int8_t)ai) {
        CenterViewOnCursor();
        TurnIsVisible = 1;
        RedrawCombatPanel = 1;
        SetCombatantFrame(caster, FRAME_CASTING, 1);
        ShowCombatantPanel(caster);
    }
    if (id == 0)
        return;

    delay = SpellTable[id].casting_time / 3;
    if (delay == 0) {
        CastSpell(id, (int8_t)ai, 1, done);
        *done = ResetCombatTurn(caster);
        return;
    }

    *done = 1;
    PlayerMessage(caster, (uint8_t *)MsgBeginsCasting, 10, 1);
    caster->turn->spell = id;
    if (delay < caster->turn->initiative)
        caster->turn->initiative -= delay;
    else
        caster->turn->initiative = 1;

    /* move back in the turn order behind those with more initiative
     * (equal: one chance in two) */
    pos = TurnOrderIndex;
    next = TurnOrder[pos + 1];
    while (next != NULL) {
        if (next->turn->initiative <= caster->turn->initiative) {
            if (next->turn->initiative != caster->turn->initiative || RollDice(1, 2) != 1)
                break;
        }
        TurnOrder[pos] = next;
        pos++;
        next = TurnOrder[pos + 1];
    }
    TurnOrder[pos] = caster;
    TurnOrderIndex--;
    *done = 1;
}
