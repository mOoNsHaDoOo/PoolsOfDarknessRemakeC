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


extern __far char MsgCampOnlySpell[];   /* $19F04 */
extern __far char MsgBeginsCasting[];   /* $19F14 */

/*
 * BeginCasting   [$19d44]
 * spell 0: the player chooses it.  ai: the computer casts (no display of
 * the caster first).  *done: the caster's action is over.
 */
void BeginCasting(int16_t spell, int16_t ai, uint8_t *done)
{
    struct Player *caster = CurrentPlayer;
    struct Player *next;
    uint8_t spell_id, delay, order_pos;
    int8_t has_spells = 1;     /* ChooseSpell in/out */
    int16_t cursor = -1;   /* ChooseSpell in/out */

    *done = 0;
    spell_id = (uint8_t)spell;
    if (spell_id == 0)
        spell_id = ChooseSpell(0, 1, &cursor, &has_spells);
    if (spell_id != 0 && !SpellTable[spell_id].combat_usable) {
        ShowStatus(MsgCampOnlySpell);
        spell_id = 0;
    }
    if (!(int8_t)ai) {
        CenterViewOnCursor();
        TurnIsVisible = 1;
        RedrawCombatPanel = 1;
        SetCombatantFrame(caster, VIEW_MARGIN, 1);
        ShowCombatantPanel(caster);
    }
    if (spell_id == 0)
        return;

    delay = SpellTable[spell_id].casting_time / 3;
    if (delay == 0) {
        CastSpell(spell_id, (int8_t)ai, 1, done);
        *done = ResetCombatTurn(caster);
        return;
    }

    *done = 1;
    PlayerMessage(caster, MsgBeginsCasting, PANEL_MESSAGE_ROW, 1);
    caster->turn->spell = spell_id;
    if (delay < caster->turn->initiative)
        caster->turn->initiative -= delay;
    else
        caster->turn->initiative = 1;

    /* move back in the turn order behind those with more initiative
     * (equal: one chance in two) */
    order_pos = TurnOrderIndex;
    next = TurnOrder[order_pos + 1];
    while (next != NULL) {
        if (next->turn->initiative <= caster->turn->initiative) {
            if (next->turn->initiative != caster->turn->initiative || RollDice(1, 2) != 1)
                break;
        }
        TurnOrder[order_pos] = next;
        order_pos++;
        next = TurnOrder[order_pos + 1];
    }
    TurnOrder[order_pos] = caster;
    TurnOrderIndex--;
    *done = 1;
}
