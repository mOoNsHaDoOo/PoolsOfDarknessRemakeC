/* spell_create_cloud.c - module m40f32 ($40F32-$4146E) of the original
 * program.
 *
 * The cloud spells (stinking cloud, cloudkill, and spell $65: kept in
 * assembler, see below), strength, curing disease, heal.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in (as <dos.h>, which clashes with pod_types.h): the value
 * a register holds at this point */
extern int32_t __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D4 4

#define EF_DISEASE_2B  0x2b         /* the effects cured with disease */
#define EF_DISEASE_2C  0x2c


extern __far char MsgIsCured2[];         /* $41436 */
extern __far char MsgNoLongerBlind[];   /* $4143F */
extern __far char MsgRegainsIntellect[]; /* $41452 */
extern __far char MsgIsHealedSpell[];   /* $41464 */


/* SpellCreateCloud [$40F32] stays in assembler (asm/m40f32.asm): when the
 * spell is not one of the three clouds, the original loops over a part
 * count left in register D5 and writes past its local array into its own
 * stack frame; that cannot be reproduced in C. */

/*
 * SpellStrength   [$411ce]
 * Adds 1d4 (magic-user), 1d6 (cleric, thief) or 1d8 (fighter, knight,
 * paladin, ranger: the last class the character has decides) to the
 * strength; only the warrior classes go beyond 18, into exceptional
 * strength (10 points per point above 18, at most 18/100).  The
 * parameter of the effect is 100 + the roll.  A character of no class
 * gets whatever the original's register D4 held (sic): getreg().
 */
void SpellStrength(void)
{
    Player *target;
    uint8_t roll = (uint8_t)getreg(REG_D4);
    uint8_t strength;
    uint8_t exc = 0;
    uint8_t param;

    target = FirstSpellTarget;
    if (target->level[CL_MAGE] != 0)
        roll = (uint8_t)RollDice(1, 4);
    if (target->level[CL_CLERIC] != 0 || target->level[CL_THIEF] != 0)
        roll = (uint8_t)RollDice(1, 6);
    if (target->level[CL_FIGHTER] != 0 || target->level[CL_PALADIN] != 0 ||
        target->level[CL_KNIGHT] != 0 || target->level[CL_RANGER] != 0)
        roll = (uint8_t)RollDice(1, 8);

    strength = target->ability[AB_STR].current + roll;
    if (strength > 18) {
        if (target->level[CL_FIGHTER] != 0 || target->level[CL_PALADIN] != 0 ||
            target->level[CL_KNIGHT] != 0 || target->level[CL_RANGER] != 0) {
            exc = (uint8_t)(target->exc_strength + strength * 10 - 180);
            if (exc > 100)
                exc = 100;
        }
        strength = 18;
    }
    if (StrengthRaises(target, strength, exc, &param)) {
        param = roll + 100;
        AddEffect(target, EF_STRENGTHENED, SpellDuration(CastingSpell), param, 1);
        RecomputeStat(target, AB_STR);
    }
}

/*
 * CureDiseaseEffects   [$412e0]
 * Removes the diseases from the target; the second one also takes the
 * effects $2C and $1F (helpless) with it.  Always returns 1.
 */
int8_t CureDiseaseEffects(void)
{
    EffectAddSuppressed = 1;
    CureEffect(FirstSpellTarget, EF_DISEASED);
    if (CureEffect(FirstSpellTarget, EF_DISEASE_2B)) {
        RemoveEffect(FirstSpellTarget, EF_DISEASE_2C, NULL);
        RemoveEffect(FirstSpellTarget, EF_HELPLESS, NULL);
        RecomputeStat(FirstSpellTarget, AB_STR);
    }
    EffectAddSuppressed = 0;
    return 1;
}

/*
 * SpellHeal   [$4134a]
 * Cures disease, blindness and feeblemind, and heals all the hit points
 * but 1d4.
 */
void SpellHeal(void)
{
    Player *target = FirstSpellTarget;
    uint8_t roll, heal;

    if (CureDiseaseEffects())
        PlayerMessage(target, (uint8_t *)MsgIsCured2, 10, 0);
    if (CureEffect(target, EF_BLIND))
        PlayerMessage(target, (uint8_t *)MsgNoLongerBlind, 10, 0);
    if (CureEffect(target, EF_MENTALLY_ENFEEBLED)) {
        PlayerMessage(target, (uint8_t *)MsgRegainsIntellect, 10, 0);
        RecomputeStat(target, AB_INT);
        RecomputeStat(target, AB_WIS);
    }
    roll = (uint8_t)RollDice(1, 4);
    if ((int16_t)target->hp + roll > (int16_t)target->hp_max)
        heal = 0;
    else
        heal = target->hp_max - target->hp - roll;
    if (HealPlayer(target, heal, 0))
        PlayerMessage(target, (uint8_t *)MsgIsHealedSpell, 10, 0);
}
