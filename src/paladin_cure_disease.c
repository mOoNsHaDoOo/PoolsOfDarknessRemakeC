/* paladin_cure_disease.c - module m33e7a ($33E7A-$33FC6) of the original program.
 *
 * The paladin's Cure Disease on the character sheet.  The game has no
 * diseases to look for: the target is always "not diseased", and if the
 * player insists, a use is spent and the paladin gets the effect $6E.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"

/* messages of this module (code hunk) */
extern __far char MsgCureWhom[];         /* $33F7A */
extern __far char MsgNotDiseased[];      /* $33F86 */
extern __far char MsgCureAnyway[];       /* $33F96 */
extern __far char FmtIsCured[];          /* $33FA4, never shown */
extern __far char FmtCuresTheHealthy[];  /* $33FB0 */

#define EF_CURE_DISEASE_USED 0x6e
#define CURE_DISEASE_TIME    0x2760

/*
 * PaladinCureDisease   [$33e7a]
 */
void PaladinCureDisease(struct Player *paladin)
{
    struct Player *target;
    int8_t diseased = 0;          /* never set: nothing tells a disease */
    int8_t cure = 1;
    uint8_t found[4];

    RedrawScreen();
    target = PartyList;
    ChooseCharacter((int32_t)MsgCureWhom, 1, 0, (uint8_t *)&target);
    if (target == NULL) {
        ShowCharacterSheet();
        return;
    }
    if (!diseased) {
        PlayerMessage(target, (uint8_t *)MsgNotDiseased, 0, 0);
        /* (the original pushes one more word, 0, that AskYesNo ignores) */
        cure = AskYesNo((uint8_t *)MsgCureAnyway);
        ClearMessageArea();
    }
    if (cure == 1) {
        EffectAddSuppressed = 1;        /* (cleared at once) */
        EffectAddSuppressed = 0;
        if (paladin->cure_disease_uses != 0)
            paladin->cure_disease_uses--;
        if (!FindEffect(paladin, EF_CURE_DISEASE_USED, found))
            AddEffect(paladin, EF_CURE_DISEASE_USED, CURE_DISEASE_TIME, 0, 1);
        if (diseased)
            ShowStatus(FormatText((int32_t)FmtIsCured, target->name));
        else
            ShowStatus(FormatText((int32_t)FmtCuresTheHealthy, paladin->name));
    }
    ShowCharacterSheet();
}
