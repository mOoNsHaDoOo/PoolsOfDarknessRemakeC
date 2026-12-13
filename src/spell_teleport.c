/* spell_teleport.c - module m42838 ($42838-$428B6) of the original program.
 *
 * Teleport (in combat): the caster moves to the cell aimed at.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgTeleports[];       /* $428AC */

/*
 * SpellTeleport   [$42838]
 * The caster leaves his cell for the cell aimed at (TargetX, TargetY); the
 * view is centred on him and a message is shown.
 */
void SpellTeleport(void)
{
    Player *caster = CurrentPlayer;
    int8_t x, y;

    DrawCombatCellAt(0, 0, (uint8_t)CombatantIndex(caster));
    PlaceCombatant(caster, TargetX, TargetY, 0);
    y = CombatantY(caster);
    x = CombatantX(caster);
    CenterView(x, y, 0, 8);
    PlayerMessage(caster, MsgTeleports, PANEL_MESSAGE_ROW, 1);
}
