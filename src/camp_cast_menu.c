/* camp_cast_menu.c - module m104ee ($104EE-$105AC) of the original program.
 *
 * The "Cast" entry of the camp magic menu.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgNoSpellsMemorized[];   /* $10594 */

/*
 * CampCastMenu   [$104ee]
 * Lets the current character cast memorized spells, one after the other,
 * until the player leaves the spell list.  The screen is redrawn at the end
 * if a spell was cast or the list was shown.
 */
void CampCastMenu(void)
{
    int8_t redraw = 0;
    int8_t spell;
    int8_t has_spells;            /* set by ChooseSpell: the list was not empty */
    uint8_t cast_result;          /* output of CastSpell, not used here */
    int16_t cursor = -1;           /* position in the spell list, kept by ChooseSpell */

    MenuSelection = 1;
    if (CanUseMagicHere(MAGIC_CAST)) {
        do {
            spell = ChooseSpell(0, 1, &cursor, &has_spells);
            if (spell != 0) {
                redraw = 1;
                ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
                CastSpell((uint8_t)spell, 0, 1, &cast_result);
            } else if (has_spells) {
                redraw = 1;
            } else {
                PlayerMessage(CurrentPlayer, MsgNoSpellsMemorized, PANEL_MESSAGE_ROW, 1);
            }
        } while (spell != 0);
    }
    if (redraw)
        RedrawScreen();
}
