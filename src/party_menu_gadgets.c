/* party_menu_gadgets.c - module m278cc ($278CC-$27C40) of the original program.
 *
 * The party menu: twelve buttons (create, delete, modify, train, change
 * class, view, add, remove characters; load, save, begin, exit) around
 * the party list.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  PartyListX;        /* $77930 position of the party list gadget */
extern int16_t  PartyListY;        /* $77932 */
extern uint8_t PartyMenuEnabled[PM_BUTTONS];  /* $73286 the buttons enabled (one flag each) */
extern int16_t  LastPartyMenuChoice;  /* $74A20 the last button chosen */
/* AddUiGadget takes a list of gadgets, ended by 0 (its prototype only
 * shows the first argument) */
typedef void (*AddUiGadgetsFn)(int16_t kind, ...);
#define ADD_GADGETS ((AddUiGadgetsFn)AddUiGadget)

extern __far char MenuCreateCharacter[];        /* $27B78 */
extern __far char MenuDeleteCharacter[];        /* $27B89 */
extern __far char MenuModifyCharacter[];        /* $27B9A */
extern __far char MenuTrainCharacter[];         /* $27BAB */
extern __far char MenuHumanChangeClass[];       /* $27BBB */
extern __far char MenuViewCharacter[];          /* $27BCE */
extern __far char MenuAddCharacter[];           /* $27BDD */
extern __far char MenuRemoveCharacter[];        /* $27BEB */
extern __far char MenuLoadSavedGame[];          /* $27BFC */
extern __far char MenuSaveCurrentGame[];        /* $27C0C */
extern __far char MenuBeginAdventuring[];       /* $27C1E */
extern __far char MenuExitFromGame[];           /* $27C30 */

#define GADGET_BUTTON       1
#define GADGET_KEY_HANDLER  7
#define CHOICE_VIEW         5       /* the party list clicked twice: view */
#define GADGET_ENABLE       0x18
#define GADGET_DISABLE      0x10
#define MENU_MODE_PARTY     9

/* the rest of the arguments of a button: style and colours */
#define BUTTON(x, y, label, key) \
    GADGET_BUTTON, x, y, label, 0x20, key, 0x24, 0x12, 0x14, 0x15

/*
 * PartyMenuGadgets   [$278cc]
 * Builds the menu, waits for a button (or a key, PartyMenuKeyHandler)
 * and returns its number; clicking the party list again means "View".
 */
int16_t PartyMenuGadgets(void)
{
    int16_t i;
    int16_t choice;

    InvalidateMenuBar();
    BeginGadgets();
    ADD_GADGETS(BUTTON(0x1f7b, 0x1f94, MenuCreateCharacter, 'C'),
                BUTTON(0x1f82, 0x1f94, MenuDeleteCharacter, 'D'),
                BUTTON(0x1f89, 0x1f44, MenuModifyCharacter, 'M'),
                BUTTON(0x1f90, 0x1f44, MenuTrainCharacter, 'T'), 0);
    ADD_GADGETS(BUTTON(0x1f97, 0x1f44, MenuHumanChangeClass, 'H'),
                BUTTON(0x1f9e, 0x1f44, MenuViewCharacter, 'V'),
                BUTTON(0x1f7b, 0x1f44, MenuAddCharacter, 'A'),
                BUTTON(0x1f82, 0x1f44, MenuRemoveCharacter, 'R'), 0);
    ADD_GADGETS(BUTTON(0x1f89, 0x1f94, MenuLoadSavedGame, 'L'),
                BUTTON(0x1f90, 0x1f94, MenuSaveCurrentGame, 'S'),
                BUTTON(0x1f97, 0x1f94, MenuBeginAdventuring, 'B'),
                BUTTON(0x1f9e, 0x1f94, MenuExitFromGame, 'E'), 0);
    ADD_GADGETS(GADGET_KEY_HANDLER, PartyMenuKeyHandler, 0x14, 0);
    PartyListX = 0x1f50;
    PartyListY = 0x1f44;
    SetMenuMode(MENU_MODE_PARTY);
    AddPartyListGadget(PartyListX, PartyListY);
    for (i = 0; i < PM_BUTTONS; i++) {
        if (PartyMenuEnabled[i])
            GadgetMessage(i, GADGET_ENABLE);
        else
            GadgetMessage(i, GADGET_DISABLE);
    }
    DrawGadgets(1);
    SetDrawMode(0);
    UpdateScreen();
    choice = RunGadgets(NULL);
    if (PartyListReclicked()) {
        choice = CHOICE_VIEW;
        SetPartyListReclicked(0);
    }
    LastPartyMenuChoice = choice;
    EndGadgets();
    return choice;
}
