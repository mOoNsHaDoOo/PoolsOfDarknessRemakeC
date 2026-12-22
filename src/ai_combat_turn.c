/* ai_combat_turn.c - module m1662c ($1662C-$16828) of the original
 * program.
 *
 * The turn of a combatant under the computer's control (the monsters, and
 * the party members left to the computer): use an item, cast the spell being
 * prepared, turn undead, cast, or else fight and move until the turn is
 * over.  Also the random step deviation of a fleeing combatant.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgFleesInPanic[];    /* $16818 */


/*
 * AiCombatTurn   [$1662c]
 * The automatic turn (monster_turn of the Krynn games; formerly named
 * after the message it may show): a target if it has none, the keys, the
 * step deviation, the morale (CheckMorale), then an item, the spell
 * prepared, Turn Undead, a spell, or the weapons and the attacks
 * (MonsterTurn).
 */
void AiCombatTurn(struct Player *pl)
{
    uint8_t done;                 /* address passed to CastSpell */
    uint8_t deviation;

    if (pl->turn->target == NULL)
        AiPickTarget(pl, 0xff, 1, 0, 0);
    done = CheckCombatHotkeys(pl);
    ClearStatusLine();
    ClearMessageArea();
    if (!pl->active)
        done = ResetCombatTurn(pl);

    /* the step deviation (1..6) changes now and then */
    deviation = pl->turn->step_deviation;
    if (deviation == 0 || deviation > 4 || RollDice(1, 4) == 1) {
        deviation = (uint8_t)RollDice(1, 8);
        if (deviation == 8)
            deviation = RollDice(1, 2) + 4;
        else
            deviation = (uint8_t)RollDice(1, 4);
    }
    pl->turn->step_deviation = deviation;

    if (!done)
        done = CheckMorale(pl);
    if (pl->turn->fleeing && !pl->turn->forced_flee)
        PlayerMessage(pl, MsgFleesInPanic, PANEL_MESSAGE_ROW, 1);
    if (done)
        return;

    if (AiTryUseItem(pl)) {
        done = ResetCombatTurn(pl);
    } else if (pl->turn->spell > 0) {
        CastSpell(pl->turn->spell, 1, 1, &done);
        done = ResetCombatTurn(pl);
    } else if (AiTryTurnUndead(pl)) {
        ActionDone = ResetCombatTurn(pl);   /* sic: not the turn's result */
    } else if (AiTryCast(pl)) {
        done = 1;
    } else {
        AiReadyBestWeapon(pl, pl->turn->target);
        done = CheckCombatHotkeys(pl);
        while (!done) {
            if (AiPickTarget(pl, 0xff, 1, 0, 0) && pl->turn->initiative > 0 && pl->active)
                done = MonsterTurn(pl);
            else
                done = MonsterEndTurn(pl);
        }
    }
}
