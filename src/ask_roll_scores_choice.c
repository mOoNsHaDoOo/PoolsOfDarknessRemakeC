/* ask_roll_scores_choice.c - module m1e6c4 ($1E6C4-$1E7AE) of the original program.
 *
 * The buttons under the rolled ability scores of a new character.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char RollDoneText[];       /* $1E794 */
extern __far char RerollText[];         /* $1E799 */
extern __far char RollModifyText[];     /* $1E7A6 */
extern __far char RollExitText[];       /* $1E7AD */

/*
 * AskRollScoresChoice   [$1e6c4]
 * Four buttons: done (hotkey D), roll again (R), modify (M) and exit
 * (E or #): returns the gadget used, also kept in RollScoresChoice.
 */
int16_t AskRollScoresChoice(void)
{
    InvalidateMenuBar();
    BeginGadgets();
    AddUiGadget(G_BUTTON, BUTTON_ROW, 0x1f94, RollDoneText, G_SET_FLAG(4),
                    G_HOTKEY, 'D', G_WIDTH, 4, G_SET_FLAG(5),
                G_BUTTON, BUTTON_ROW, 0x1f44, RerollText, G_SET_FLAG(4),
                    G_HOTKEY, 'R', G_WIDTH, 12, G_SET_FLAG(5),
                G_BUTTON, BUTTON_ROW, 0x1f78, RollModifyText, G_SET_FLAG(4),
                    G_HOTKEY, 'M', G_WIDTH, 6, G_SET_FLAG(5),
                G_BUTTON, BUTTON_ROW, 0x1fa8, RollExitText, G_SET_FLAG(4),
                    G_HOTKEY, 'E', G_HOTKEY2, '#', G_WIDTH, 4, G_SET_FLAG(5),
                0);
    RollScoresChoice = RunGadgets(NULL);
    EndGadgets();
    return RollScoresChoice;
}
