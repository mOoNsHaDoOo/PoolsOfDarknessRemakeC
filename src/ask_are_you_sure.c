/* ask_are_you_sure.c - module m28604 ($28604-$28748) of the original program.
 *
 * Dropping the current party member (an NPC, or a member from the camp
 * menu) for good, after two confirmations.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* AskYesNo is called with a second argument its prototype leaves out */
typedef int8_t (*AskYesNoFn)(uint8_t *question, int16_t flag);
#define ASK_YES_NO(q, flag)  (((AskYesNoFn)AskYesNo)((uint8_t *)(q), (flag)))

extern __far char FmtDropForever[];     /* $286DC */
extern __far char MsgDropSure[];     /* $286EE */
extern __far char FmtDumpedOutBack[];   /* $286FD the member was not active */
extern __far char FmtBidsFarewell[];    /* $28713 */
extern __far char FmtSighOfRelief[];    /* $28729 not dropped */

/*
 * AskAreYouSure   [$28604]
 * The member's file is deleted and he leaves the party; in any case the
 * party list is shown again.
 */
void AskAreYouSure(void)
{
    char question[41];

    if (CurrentPlayer != NULL) {
        strcpy(question, (char *)FormatText((int32_t)FmtDropForever, CurrentPlayer->name));
        if (ASK_YES_NO(question, 0) && ASK_YES_NO(MsgDropSure, 0)) {
            if (!CurrentPlayer->active)
                ShowStatus(FormatText((int32_t)FmtDumpedOutBack, CurrentPlayer->name));
            else
                ShowStatus(FormatText((int32_t)FmtBidsFarewell, CurrentPlayer->name));
            DeleteCharacterFile(CurrentPlayer);
            RemoveCurrentMember(0, 1);
        } else {
            ShowStatus(FormatText((int32_t)FmtSighOfRelief, CurrentPlayer->name));
        }
    }
    ShowPartyList(CurrentPlayer);
}
