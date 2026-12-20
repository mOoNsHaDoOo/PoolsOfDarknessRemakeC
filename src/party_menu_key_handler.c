/* party_menu_key_handler.c - module m27722 ($27722-$278CC) of the original program.
 *
 * Keys of the party menu (the menu of gadgets before the adventure):
 * sound and music on/off, the free training toggle (only when the game
 * was started with a certain argument) and the keys that move to the
 * next or previous party member.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern uint8_t MenuTrainEnabled;  /* $73289 party menu: training entry */
extern int8_t  CouldChangeClass;  /* $7792D the member before the key could change class */
extern __far char ArgDebug[];           /* $278AE argument that allows free training */
extern __far char MsgTrainingOn[];      /* $278B3 */
extern __far char MsgTrainingOff[];     /* $278BF */

#define CYCLE_PREVIOUS      0x87        /* CyclePartyMember: the previous member (KEYPAD(7)) */
#define GADGET_REDRAW       0x14

/* the current member is a human who may change class */
static int8_t can_change_class(void)
{
    return (int8_t)(IsHuman(CurrentPlayer) && HumanFormerClass(CurrentPlayer) == NO_CLASS);
}

/*
 * SliderHookNop   [$27722]
 * Empty: stands for the vertical slider drawing of the PC version
 * (called by slider.c with five arguments).
 */
void SliderHookNop(void)
{
}

/*
 * PartyMenuKeyHandler   [$27724]
 * Returns 1 when the key was used (the menu is to be redrawn), else 0.
 * While keys are waiting the last one is taken (sound and music keys
 * toggle at once, sic: also every time they are seen in the loop).
 */
int32_t PartyMenuKeyHandler(int16_t gadget, int16_t key)
{
#ifdef POD_FIX_BUGS
    /* fixed: only the last key waiting is used, sound and music
     * included (they toggle once, below) */
    while (KeyPressed())
        key = GetKey();
#else
    while (KeyPressed()) {
        if (key == KEY_SOUND)
            ToggleSound();
        else if (key == KEY_MUSIC)
            ToggleMusic();
        else
            key = GetKey();
    }
#endif
    if (key == KEY_SOUND) {
        ToggleSound();
        return 0;
    }
    if (key == KEY_MUSIC) {
        ToggleMusic();
        return 0;
    }
    if (CurrentPlayer == NULL)
        return 0;

    if (key == 'J' || key == 'j') {
        if (CompareStrings(GetProgramArg(2), ArgDebug) != 0) {
            FreeTraining = 0;
            return 0;
        }
        FreeTraining = !FreeTraining;
        if (FreeTraining)
            ShowError(MsgTrainingOn);
        else
            ShowError(MsgTrainingOff);
        if (!GameVars->training_allowed)
            MenuTrainEnabled = 0;
        /* sets GADF_EXIT, which the key handler has already: returning 1
         * ends the menu, which is then built again */
        GadgetMessage(gadget, GMSG_SET_FLAG + 4);
        return 1;
    }

    if (key == KEY_UP_LEFT || key == KEY_DOWN_LEFT || key == KEY_UP || key == KEY_DOWN) {
        CouldChangeClass = can_change_class();
        if (key == KEY_UP_LEFT || key == KEY_UP)
            key = KEY_PREV1;
        else
            key = KEY_NEXT2;
        CyclePartyMember(key);
        ShowPartyList(CurrentPlayer);
        /* the menu changes when the new member differs in that */
        RebuildPartyMenu = (can_change_class() != CouldChangeClass) &&
                           GameVars->training_allowed > 0;
        return 1;
    }
    return 0;
}
