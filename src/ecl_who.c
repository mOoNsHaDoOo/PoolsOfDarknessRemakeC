/* ecl_who.c - module m2f498 ($2F498-$2F5E6) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands CLOCK, PRINT RETURN, CLEAR
 * BOX and WHO (the player picks the party member the script talks about).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgWhoDisarmLong[];   /* $2F5A8 question of the scripts, too long */
extern __far char MsgWhoDisarm[];       /* $2F5CD shorter question shown instead */

extern char EclStrings[][40];           /* $76F6E string operands, from [1] */
#define EclStringBuffer    EclStrings[1]
extern uint16_t EclPC;                  /* $76EA4 */

extern uint8_t TextRow;                 /* $76AD4 */
extern uint8_t TextColumn;              /* $7759F */
extern uint8_t PartyListHidden;               /* $77936 */
extern uint8_t ExploreFrameDirty;               /* $779C0 */
extern uint8_t MenuHasKeys;               /* $7695A */

/* data without a name before (names given for this module) */
extern uint8_t NoSuchMember;            /* $77A02 LOAD CHARACTER: no member with that index */
extern uint8_t PrintReturnPending;      /* $77A07 cleared by PRINT RETURN */
extern uint8_t TextBoxCleared;          /* $77A08 set by CLEAR BOX, cleared by EXIT */

/*
 * EclClock   [$2f498]
 * CLOCK amount, unit: the game time goes forward.
 */
void EclClock(void)
{
    uint8_t amount;
    int8_t unit;

    EclReadOperands(2);
    amount = (uint8_t)EclEvalOperand(1);
    unit = (int8_t)EclEvalOperand(2);
    AdvanceTime(amount, unit);
}

/*
 * EclPrintReturn   [$2f4d2]
 * PRINT RETURN: the next PRINT starts a new line.
 */
void EclPrintReturn(void)
{
    EclPC++;
    PrintReturnPending = 0;
    TextColumn = 1;
    TextRow++;
}

/*
 * EclClearBox   [$2f4f8]
 * CLEAR BOX: the frame, the party list and the position line are drawn
 * again (the position line twice, as in the original).
 */
void EclClearBox(void)
{
    EclPC++;
    PartyListHidden = 0;
    DrawExploreFrame();
    ShowPartyList(CurrentPlayer);
    ShowPositionLine();
    ShowPositionLine();
    ExploreFrameDirty = 0;
    TextBoxCleared = 1;
}

/*
 * EclWho   [$2f522]
 * WHO question: the player picks a member, who becomes the current
 * character.  One question of the scripts is too long for the box and is
 * replaced by a shorter one.
 */
void EclWho(void)
{
    uint8_t saved_7695a;
    char question[81];

    saved_7695a = MenuHasKeys;
    MenuHasKeys = 0;
    NoSuchMember = 0;
    EclReadOperands(1);
    ClearTextArea(1, 17, 38, 22);
    strcpy(question, EclStringBuffer);
    if (StringsEqualNoCase((uint8_t *)question, (uint8_t *)MsgWhoDisarmLong))
        strcpy(question, MsgWhoDisarm);
    ChooseCharacter((int32_t)question, 0, 0, (uint8_t *)&CurrentPlayer);
    MenuHasKeys = saved_7695a;
    CurrentPlayer = (struct Player *)GetChosenPlayer();
}
