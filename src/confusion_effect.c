/* confusion_effect.c - module m24876 ($24876-$24B36) of the original program.
 *
 * Effect handlers (see snakes_effect.c): blindness, disease, confusion.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */

extern __far char MsgRunsAway[];        /* $24B08 */
extern __far char MsgIsConfused[];      /* $24B12 */
extern __far char MsgGoesBerserk[];     /* $24B1E */
extern __far char MsgIsEnraged[];       /* $24B2B */

#define CONTROL_NPC         0x80        /* Player.control: not a player character */
#define CONTROL_CHARMED     0xb3
#define SAVE_VS_SPELL       4

/* the two effects a disease is made of */
#define EF_DISEASE_PART1    0x2b
#define EF_DISEASE_PART2    0x2c

/*
 * BlindnessEffect   [$24876]
 * -4 to hit, to the armour class and to the saving throws.
 */
void BlindnessEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        HitRollValue -= 4;
        pl->armor_class -= 4;
        pl->armor_class_rear -= 4;
        SaveRollValue -= 4;
    }
}

/*
 * DiseaseEffect   [$248b2]
 * Acts as the two effects of the disease.
 */
void DiseaseEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        CallEffectHandler(EF_DISEASE_PART1, pl, (struct Player *)ef, 0);
        CallEffectHandler(EF_DISEASE_PART2, pl, (struct Player *)ef, 0);
    }
}

/*
 * ConfusionEffect   [$248f4]
 * Each round in combat the confused creature (d100): 1-10 stops being
 * confused but flees in fear, under computer control; 11-60 loses its
 * turn; 61-80 goes berserk against everyone; 81-100 only rages.  Then a
 * saving throw against spells (-2) ends the confusion.
 */
void ConfusionEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t roll;

    if (pl->turn == NULL)
        return;
    if ((uint8_t)removing)
        return;

    roll = (uint8_t)RollDice(1, 100);
    if (roll >= 1 && roll <= 10) {
        RemoveEffect(pl, EF_CONFUSED, NULL);
        pl->turn->forced_flee = 1;
        pl->auto_control = 1;
        if (!(pl->control & CONTROL_NPC))
            pl->control = CONTROL_CHARMED;
        pl->turn->target = NULL;
        /* frightened for 10 rounds, removed through its handler */
        ApplySpellEffect(pl, EF_FRIGHTENED, 10, 0, 1, 1, 0, (uint8_t *)MsgRunsAway);
    } else if (roll >= 11 && roll <= 60) {
        ShowCombatHit(pl, 1, (uint8_t *)MsgIsConfused);
        ClearMessageArea();
        EndTurnEffect(pl, ef, 0);
    } else if (roll >= 61 && roll <= 80) {
        /* berserk for 1 round, its parameter the creature's side */
        ApplySpellEffect(pl, EF_CONFUSED_4D, 1, (int8_t)pl->combat_side, 1, 1, 0, (uint8_t *)MsgGoesBerserk);
        CallEffectHandler(EF_CONFUSED_4D, pl, NULL, 0);
    } else if (roll >= 81 && roll <= 100) {
        ShowCombatHit(pl, 1, (uint8_t *)MsgIsEnraged);
        ClearMessageArea();
    }

    if (SavingThrow(pl, SAVE_VS_SPELL, -2))
        RemoveEffect(pl, EF_CONFUSED, NULL);
}
