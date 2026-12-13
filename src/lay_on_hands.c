/* lay_on_hands.c - module m33cd2 ($33CD2-$33E7A) of the original program.
 *
 * The paladin powers of the character sheet: can he lay on hands (once a
 * day: the effect $8C marks the use) or cure disease.  A human who was a
 * paladin keeps the powers once his new class has gone beyond the old one.
 * Laying on hands heals 2 hit points per paladin level.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "inventory_vars.h"


#define EF_LAID_ON_HANDS     0x8c   /* the power was used today */
#define LAID_ON_HANDS_TIME   0x5a0  /* minutes: one day */
#define HEAL_PER_LEVEL       2

/* messages of this module (code hunk) */
extern __far char MsgHealWhom[];         /* $33E4A */
extern __far char FmtTwoStrings32[];     /* $33E56 */
extern __far char MsgFeelsBetter[];      /* $33E5B */
extern __far char FmtUnaffected[];       /* $33E69 */

/* a paladin, or a former paladin whose old class works again */
static int8_t is_paladin(struct Player *pl)
{
    return (int8_t)(pl->char_class == CC_PALADIN ||
                    (pl->level_former[CL_PALADIN] != 0 && FormerClassActive(pl)));
}

/*
 * CanLayOnHands   [$33cd2]
 * True when the character can lay on hands now: a paladin whose status
 * is okay, outside combat, without the effect left by the last laying on
 * of hands.
 */
int8_t CanLayOnHands(struct Player *pl)
{
    struct Effect *found;

    return (int8_t)(is_paladin(pl) && GameMode != GM_COMBAT && pl->status == STATUS_OKAY &&
                    !FindEffect(pl, EF_LAID_ON_HANDS, &found));
}

/*
 * CanCureDisease   [$33d30]
 * True when the character can cure disease now: a paladin whose status
 * is okay, outside combat, with uses of the cure left.
 */
int8_t CanCureDisease(struct Player *pl)
{
    return (int8_t)(is_paladin(pl) && GameMode != GM_COMBAT && pl->status == STATUS_OKAY &&
                    pl->cure_disease_uses != 0);
}

/*
 * LayOnHands   [$33d78]
 * The paladin heals a character of his choice by 2 hit points per paladin
 * level, once a day (the effect lasts 1440 minutes).  The use is spent
 * even when the character was not hurt.
 */
void LayOnHands(struct Player *paladin)
{
    struct Player *chosen;

    RedrawScreen();
    chosen = PartyList;
    ChooseCharacter(MsgHealWhom, 1, 0, &chosen);
    if (chosen == NULL) {
        ShowCharacterSheet();
        return;
    }
    if (HealPlayer(chosen, (uint8_t)ClassLevel(paladin, CL_PALADIN) * HEAL_PER_LEVEL, 0)) {
        PrintPartyRow(chosen, 1);
        ShowStatus(FormatText(FmtTwoStrings32, chosen->name, MsgFeelsBetter));
    } else {
        ShowStatus(FormatText(FmtUnaffected, chosen->name));
    }
    AddEffect(paladin, EF_LAID_ON_HANDS, LAID_ON_HANDS_TIME, 0, 0);
    ShowCharacterSheet();
}
