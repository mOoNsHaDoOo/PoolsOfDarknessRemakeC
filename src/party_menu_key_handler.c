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

extern uint8_t FreeTraining;      /* $76E8B training costs nothing */
extern uint8_t MenuTrainEnabled;  /* $73289 the "Train" entry of the party menu */
extern int8_t  CouldChangeClass;  /* $7792D the member before the key could change class */
extern uint8_t  RebuildPartyMenu;  /* $7792E the party menu must be rebuilt */
extern __far char ArgDebug[];           /* $278AE argument that allows free training */
extern __far char MsgTrainingOn[];      /* $278B3 */
extern __far char MsgTrainingOff[];     /* $278BF */

#define KEY_SOUND           0x13        /* ctrl-S */
#define KEY_MUSIC           0x14        /* ctrl-T */
#define KEY_UP              0x104       /* keys that move to another member */
#define KEY_LEFT            0x105
#define KEY_DOWN            0x107
#define KEY_RIGHT           0x108
#define CYCLE_NEXT          0x87        /* CyclePartyMember: next member */
#define CYCLE_PREVIOUS      0x85
#define FORMER_CLASS_CAN_CHANGE 0x11    /* HumanFormerClass: may change class */
#define GADGET_REDRAW       0x14

/* the current member is a human who may change class */
static int8_t can_change_class(void)
{
    return IsHuman(CurrentPlayer) && HumanFormerClass(CurrentPlayer) == FORMER_CLASS_CAN_CHANGE;
}

/*
 * SliderHookNop   [$27722]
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
    while (KeyPressed()) {
        if (key == KEY_SOUND)
            ToggleSound();
        else if (key == KEY_MUSIC)
            ToggleMusic();
        else
            key = GetKey();
    }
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
        if (CompareStrings((uint8_t *)GetProgramArg(2), (uint8_t *)ArgDebug) != 0) {
            FreeTraining = 0;
            return 0;
        }
        FreeTraining = !FreeTraining;
        if (FreeTraining)
            ShowError((int32_t)MsgTrainingOn);
        else
            ShowError((int32_t)MsgTrainingOff);
        if (!GameVars->training_allowed)
            MenuTrainEnabled = 0;
        GadgetMessage(gadget, GADGET_REDRAW);
        return 1;
    }

    if (key == KEY_DOWN || key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP) {
        CouldChangeClass = can_change_class();
        if (key == KEY_DOWN || key == KEY_RIGHT)
            key = CYCLE_NEXT;
        else
            key = CYCLE_PREVIOUS;
        CyclePartyMember(key);
        ShowPartyList(CurrentPlayer);
        /* the menu changes when the new member differs in that */
        RebuildPartyMenu = (can_change_class() != CouldChangeClass) && GameVars->training_allowed > 0;
        return 1;
    }
    return 0;
}
