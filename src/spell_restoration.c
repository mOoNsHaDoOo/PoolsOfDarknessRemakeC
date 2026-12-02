/* spell_restoration.c - module m42f7e ($42F7E-$43200) of the original program.
 *
 * Bestow curse (second handler), restoration, energy drain and
 * destruction.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define NO_CLASS        17      /* restoration: no drained class found */
#define STATUS_GONE     8       /* Player.status given by destruction */
#define CREATURE2_UNDESTROYABLE 0x08 /* Player.creature_flags2 */
#define EVENT_ATTACKED  9       /* TriggerEvent: the target is attacked */
#define NUM_CLASSES     7

extern int16_t DamageType;              /* $76AD2 */
extern int16_t DamageAmount;            /* $76AD0 the event may set it to 0 */
extern uint8_t MaxHitDiceLevels[];      /* $71E91 per class: levels that roll hit dice */
extern void (*AttackHandler)(Player *attacker, Player *target, int16_t flag); /* $77894 */

/* ExperienceForLevel takes a character, a level and a class */
#define EXPERIENCE_FOR(pl, level, cls) \
    ((int32_t (*)(Player *, int16_t, int16_t))ExperienceForLevel)((pl), (level), (cls))

extern __far char NoMsgBestowCurse[];   /* $42F9C "" */
extern __far char MsgIsDestroyed2[];     /* $431E4 */
extern __far char MsgDestroyUnaffected[];/* $431F1 */

/*
 * SpellBestowCurseAlt   [$42f7e]
 */
void SpellBestowCurseAlt(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)NoMsgBestowCurse);
}

/*
 * SpellRestoration   [$42f9e]
 * Gives back one drained level: of the class whose next level needs the
 * least experience.  The maximum hit points lost are given back in
 * proportion (minus the constitution bonus shared between the classes,
 * while the class still rolls hit dice); the experience becomes what
 * that level needs, or all of it back with only one level drained.
 */
void SpellRestoration(void)
{
    Player *target;
    uint8_t drained = 0;      /* levels drained, all classes */
    int8_t best = NO_CLASS;
    int32_t best_experience = 0x7fffffffL;
    uint8_t classes = 0;      /* classes the character has */
    uint8_t lost;
    int8_t cls;
    int8_t hp_gain, con_bonus;

    target = FirstSpellTarget;
    for (cls = 0; cls < NUM_CLASSES; cls++) {
        if (target->level_max[cls] != 0)
            classes++;
    }
    for (cls = 0; cls < NUM_CLASSES; cls++) {
        if (target->level[cls] >= target->level_max[cls])
            continue;
        lost = target->level_max[cls] - target->level[cls];
        drained += lost;
        if (EXPERIENCE_FOR(target, target->level[cls] + 1, cls) <= best_experience) {
            best_experience = EXPERIENCE_FOR(target, target->level[cls] + 1, cls);
            best = cls;
        }
    }

    if (best != NO_CLASS) {
        if (target->hp_max < target->hp_max_prev) {
            hp_gain = (int8_t)((int16_t)(target->hp_max_prev - target->hp_max) / (int16_t)drained);
            if (target->level[best] + 1 < (int16_t)MaxHitDiceLevels[best])
                con_bonus = (int8_t)((int16_t)ConHitPointBonus(target, best) / (int16_t)classes);
            else
                con_bonus = 0;
            target->hp += hp_gain;
            target->hp_base += (uint8_t)hp_gain - (uint8_t)con_bonus;
            target->hp_max += hp_gain;
        }
        target->level[best]++;
        UpdateClassAbilities(target);
        if (drained == 1 && (int32_t)target->experience < (int32_t)target->experience_max)
            target->experience = target->experience_max;
        else
            target->experience = best_experience;
    }
    target->can_advance_level = CanAdvanceLevel(target);
}

/*
 * SpellEnergyDrain   [$43156]
 * The caster attacks the target (the drain is done by the attack).
 */
void SpellEnergyDrain(void)
{
    CurrentPlayer->turn->target = FirstSpellTarget;
    AttackHandler(CurrentPlayer, NULL, 0);
}

/*
 * SpellDestruction   [$43178]
 * The target is gone, unless his event stops it or he cannot be
 * destroyed.
 */
void SpellDestruction(void)
{
    Player *target = FirstSpellTarget;

    DamageType = 0x48;
    DamageAmount = 0xff;
    TriggerEvent(EVENT_ATTACKED, (uint8_t *)&target);
    if (!(target->creature_flags2 & CREATURE2_UNDESTROYABLE) && DamageAmount != 0)
        KnockOut(target, STATUS_GONE, (int32_t)MsgIsDestroyed2);
    else
        PlayerMessage(target, (uint8_t *)MsgDestroyUnaffected, 10, 1);
}
