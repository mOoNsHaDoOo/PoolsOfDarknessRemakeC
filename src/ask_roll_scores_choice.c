/* ask_roll_scores_choice.c - module m1e6c4 ($1E6C4-$1E7AE) of the original program.
 *
 * The buttons under the rolled ability scores of a new character.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t RollScoresChoice;           /* $76E88 button chosen (gadget number) */

extern __far char RollDoneText[];       /* $1E794 */
extern __far char RerollText[];         /* $1E799 */
extern __far char RollModifyText[];     /* $1E7A6 */
extern __far char RollExitText[];       /* $1E7AD */

/* AddUiGadget takes a list of words and pointers, ended by 0 */
#define ADD_GADGETS      ((void (*)(int16_t, ...))AddUiGadget)
#define G_BUTTON         1      /* x, y, label */
#define G_SET_FLAG(n)    (0x10 + (n))
#define G_HOTKEY         0x20
#define G_HOTKEY2        0x21
#define G_HEIGHT         0x24
#define BUTTON_X         0x1f9e

/*
 * AskRollScoresChoice   [$1e6c4]
 * Done (D), Reroll Stats (R), Modify (M), Exit (E, #): returns the
 * gadget used, also kept in RollScoresChoice.
 */
int16_t AskRollScoresChoice(void)
{
    InvalidateMenuBar();
    BeginGadgets();
    ADD_GADGETS(G_BUTTON, BUTTON_X, 0x1f94, RollDoneText, G_SET_FLAG(4),
                    G_HOTKEY, 'D', G_HEIGHT, 4, G_SET_FLAG(5),
                G_BUTTON, BUTTON_X, 0x1f44, RerollText, G_SET_FLAG(4),
                    G_HOTKEY, 'R', G_HEIGHT, 12, G_SET_FLAG(5),
                G_BUTTON, BUTTON_X, 0x1f78, RollModifyText, G_SET_FLAG(4),
                    G_HOTKEY, 'M', G_HEIGHT, 6, G_SET_FLAG(5),
                G_BUTTON, BUTTON_X, 0x1fa8, RollExitText, G_SET_FLAG(4),
                    G_HOTKEY, 'E', G_HOTKEY2, '#', G_HEIGHT, 4, G_SET_FLAG(5),
                0);
    RollScoresChoice = RunGadgets(NULL);
    EndGadgets();
    return RollScoresChoice;
}
