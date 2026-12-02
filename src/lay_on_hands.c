/* lay_on_hands.c - module m33cd2 ($33CD2-$33E7A) of the original program.
 *
 * The paladin powers of the character sheet: can he lay on hands (once a
 * day: the effect $8C marks the use) or cure disease.  A human who was a
 * paladin keeps the powers once his new class has gone beyond the old one.
 * Laying on hands (2 hit points per paladin level) is LayOnHands, kept in
 * assembler (see the end of the file).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


#define CLASS_PALADIN        3      /* Player.char_class */
#define EF_LAID_ON_HANDS     0x8c   /* the power was used today */

/* a paladin, or a former paladin whose old class works again */
static int8_t is_paladin(struct Player *pl)
{
    return pl->char_class == CLASS_PALADIN ||
           (pl->level_former[CL_PALADIN] != 0 && FormerClassActive(pl));
}

/*
 * CanLayOnHands   [$33cd2]
 */
int8_t CanLayOnHands(struct Player *pl)
{
    uint8_t found[4];

    return is_paladin(pl) && GameMode != GM_COMBAT && pl->status == 0 &&
           !FindEffect(pl, EF_LAID_ON_HANDS, found);
}

/*
 * CanCureDisease   [$33d30]
 */
int8_t CanCureDisease(struct Player *pl)
{
    return is_paladin(pl) && GameMode != GM_COMBAT && pl->status == 0 &&
           pl->cure_disease_uses != 0;
}

/* LayOnHands [$33D78] stays in assembler (asm/m33cd2.asm): it is equivalent
 * in C, but tools/difftest.py cannot compare its FormatText call (the
 * character chosen is a pointer half written by the fake ChooseCharacter,
 * and the variable arguments are then cut at the wrong place). */
