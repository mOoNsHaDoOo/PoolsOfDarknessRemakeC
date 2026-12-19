/* paladin_cure_disease.c - module m33e7a ($33E7A-$33FC6) of the original program.
 *
 * The paladin's Cure Disease on the character sheet.  The game has no
 * diseases to look for: the target is always reported free of disease,
 * and if the player insists, a use is spent and the paladin gets EF_CURE_DISEASE_USED.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "inventory_vars.h"

/* messages of this module (code hunk) */
extern __far char MsgCureWhom[];         /* $33F7A */
extern __far char MsgNotDiseased[];      /* $33F86 */
extern __far char MsgCureAnyway[];       /* $33F96 */
extern __far char FmtIsCured[];          /* $33FA4, never shown */
extern __far char FmtCuresTheHealthy[];  /* $33FB0 */

#define CURE_DISEASE_TIME    0x2760     /* minutes: one week */

/*
 * PaladinCureDisease   [$33e7a]
 * The paladin's cure disease on a character he chooses.  The original
 * never looks for a disease (sic): it always says the target is not
 * diseased, and if the player insists only uses up a cure of the paladin.
 */
void PaladinCureDisease(struct Player *paladin)
{
    struct Player *target;
    int8_t diseased = 0;          /* never set: nothing tells a disease */
    int8_t cure = 1;
    struct Effect *found;

    RedrawScreen();
    target = PartyList;
    ChooseCharacter(MsgCureWhom, 1, 0, &target);
    if (target == NULL) {
        ShowCharacterSheet();
        return;
    }
#ifdef POD_FIX_BUGS
    /* fix: look for the diseases that cure disease removes */
    diseased = FindEffect(target, EF_DISEASED, &found) ||
               FindEffect(target, EF_STRENGTH_DRAIN, &found);
#endif
    if (!diseased) {
        PlayerMessage(target, MsgNotDiseased, 0, 0);
        /* (the original pushes one more word, 0, that AskYesNo ignores) */
        cure = AskYesNo(MsgCureAnyway);
        ClearMessageArea();
    }
    if (cure == 1) {
#ifdef POD_FIX_BUGS
        if (diseased) {                 /* fix: the disease is cured */
            Player *saved = FirstSpellTarget;

            FirstSpellTarget = target;
            CureDiseaseEffects();
            FirstSpellTarget = saved;
        }
#else
        EffectAddSuppressed = 1;        /* (cleared at once) */
        EffectAddSuppressed = 0;
#endif
        if (paladin->cure_disease_uses != 0)
            paladin->cure_disease_uses--;
        if (!FindEffect(paladin, EF_CURE_DISEASE_USED, &found))
            AddEffect(paladin, EF_CURE_DISEASE_USED, CURE_DISEASE_TIME, 0, 1);
        if (diseased)
            ShowStatus(FormatText(FmtIsCured, target->name));
        else
            ShowStatus(FormatText(FmtCuresTheHealthy, paladin->name));
    }
    ShowCharacterSheet();
}
