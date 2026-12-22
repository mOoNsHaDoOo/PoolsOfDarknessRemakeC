/* ask_are_you_sure.c - module m28604 ($28604-$28748) of the original program.
 *
 * Dropping the current party member (an NPC, or a member from the camp
 * menu) for good, after two confirmations.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtDropForever[];     /* $286DC */
extern __far char MsgDropSure[];     /* $286EE */
extern __far char FmtDumpedOutBack[];   /* $286FD the member was not active */
extern __far char FmtBidsFarewell[];    /* $28713 */
extern __far char FmtSighOfRelief[];    /* $28729 not dropped */

/*
 * DropCharacter   [$28604]
 * The member's file is deleted and he leaves the party; in any case the
 * party list is shown again.  (Formerly named AskAreYouSure: it is the
 * drop_character of Champions and Death Knights of Krynn, which have the
 * same two questions and messages.)
 */
void DropCharacter(void)
{
    char question[41];

    if (CurrentPlayer != NULL) {
        strcpy(question, FormatText(FmtDropForever, CurrentPlayer->name));
        /* (the original pushes one more word, 0, that AskYesNo ignores) */
        if (AskYesNo(question) && AskYesNo(MsgDropSure)) {
            if (!CurrentPlayer->active)
                ShowStatus(FormatText(FmtDumpedOutBack, CurrentPlayer->name));
            else
                ShowStatus(FormatText(FmtBidsFarewell, CurrentPlayer->name));
            DeleteCharacterFile(CurrentPlayer);
            RemoveCurrentMember(0, 1);
        } else {
            ShowStatus(FormatText(FmtSighOfRelief, CurrentPlayer->name));
        }
    }
    ShowPartyList(CurrentPlayer);
}
