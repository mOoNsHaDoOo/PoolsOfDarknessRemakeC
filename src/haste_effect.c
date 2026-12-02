/* haste_effect.c - module m24b36 ($24B36-$24BE8) of the original program.
 *
 * Effect handlers (see snakes_effect.c): the curse of "accursed", blink,
 * haste.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern uint8_t MovementRate;      /* $7791C movement of the creature this round */
extern uint8_t  RoundAttacks;  /* $76ACD attacks of the creature this round */
extern uint8_t  AttackForbidden;  /* $76AD6 the attack misses (set by blink) */
extern uint8_t  StudyState;  /* $75B81 a party member has aged (checked at rest) */
extern __far char MsgAges[];    /* $24BE2 */

#define HASTE_AGED      0x20    /* bit of the haste parameter: ageing done */

/*
 * AccursedEffect   [$24b36]
 * -4 to hit and to the saving throws.
 */
void AccursedEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        HitRollValue -= 4;
        SaveRollValue -= 4;
    }
}

/*
 * BlinkEffect   [$24b4e]
 * In combat, once its turn is over (initiative 0) the blinking creature
 * is not there: attacks against it miss.
 */
void BlinkEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL)
        return;
    if (!(uint8_t)removing && pl->turn->initiative == 0) {
        AttackForbidden = 1;
        HitRollValue = -1;
    }
}

/*
 * HasteEffect   [$24b80]
 * Doubles movement and attacks; the first time the hasted creature
 * ages a year.
 */
void HasteEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (!(ef->param & HASTE_AGED)) {
        ef->param += HASTE_AGED;
        PlayerMessage(pl, (uint8_t *)MsgAges, 10, 1);
        pl->age++;
        StudyState = 1;
    }
    MovementRate *= 2;
    RoundAttacks *= 2;
}
