/* mirror_image_effect.c - module m245f0 ($245F0-$2471A) of the original program.
 *
 * Effect handlers (see snakes_effect.c): invisibility, a to-hit bonus
 * against some targets, mirror images.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int8_t  HitRollValue;              /* $76952 bonus to the attack roll being made */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
extern uint8_t GameMode;                  /* $75B12 GM_* */
extern uint8_t AreaSpell;                 /* $76C53 the spell being cast hits an area */

extern __far char MsgLostAnImage[];     /* $2470C */

#define CREATURE_BIT7   0x80            /* creature_flags bit 7 */

/* mirror images: the number of images is in the top 3 bits of the
 * effect parameter */
#define IMAGE_SHIFT     5
#define IMAGE_LOW_BITS  0x1f

/*
 * InvisibleEffect   [$245f0]
 * An attacker that cannot see invisible has -4 to hit.
 */
void InvisibleEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Effect *found;

    if (!(uint8_t)removing && !FindEffect(CurrentPlayer, EF_SEES_INVISIBLE, (uint8_t *)&found))
        HitRollValue -= 4;
}

/*
 * EffectToHitPlus1FlagBit7   [$2461a]
 * +1 to hit when the creature's target has bit 7 of creature_flags (only
 * in combat).
 */
void EffectToHitPlus1FlagBit7(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL)
        return;
    if (!(uint8_t)removing) {
        ActionTarget = pl->turn->target;
        if (ActionTarget->creature_flags & CREATURE_BIT7)
            HitRollValue++;
    }
}

/*
 * MirrorImageEffect   [$24654]
 * In combat an attack (or a spell on a single target) hits one of the n
 * images with chance n in n+1: the attack is lost and the image vanishes;
 * with the last image the effect ends.
 */
void MirrorImageEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t images;

    if ((uint8_t)removing || GameMode != GM_COMBAT)
        return;
    if (RollDice(1, ef->param / (1 << IMAGE_SHIFT) + 1) <= 1)
        return;
    if (AreaSpell && !(CastingSpell != 0 && SpellTable[CastingSpell].ai_needs_target == 0))
        return;
    CancelIncomingEffect(0);
    PlayerMessage(pl, (uint8_t *)MsgLostAnImage, 10, 1);
    images = (uint8_t)((ef->param >> IMAGE_SHIFT) - 1);
    if (images == 0)
        RemoveEffect(pl, EF_DUPLICATED, NULL);
    else
        ef->param = (uint8_t)(images << IMAGE_SHIFT) | (ef->param & IMAGE_LOW_BITS);
}
