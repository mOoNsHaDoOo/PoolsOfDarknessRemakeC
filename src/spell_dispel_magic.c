/* spell_dispel_magic.c - module m41552 ($41552-$41828) of the original
 * program.
 *
 * Dispel magic: every spell effect on the targets and every cloud around
 * the cell aimed at may be dispelled; the chance depends on the levels.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define CLOUD_STINKING   0x1d       /* map cell values of the clouds */
#define CLOUD_KILL       0x1c
#define PERMANENT_EFFECT 0xff       /* Effect.param: cannot be dispelled */
#define EFFECT_LEVEL     0x1f       /* Effect.param: level of the caster */
#define CLOUD_DISPELLED  0xff       /* Cloud.duration: gone at the next ageing */


extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 */
extern uint8_t GameMode;                /* $75B12 */
extern struct Cloud *CloudList;         /* $75B8E */
extern int8_t TargetX, TargetY;         /* $76C50/1 cell aimed at */
extern int8_t DirDX[], DirDY[];         /* $71C2C/$71C35 step of each direction */
extern uint8_t CloudPartDir[];          /* $71DC7 [1..9]: directions of the cloud parts */
extern uint8_t SpellWorkA, SpellWorkB;  /* $77B7A/B work bytes of the spells */
#define DispelChance  SpellWorkA         /* in % */
#define EffectLevel   SpellWorkB

extern __far char MsgDispelAffected[];  /* $4181C */


/*
 * DispelRoll   [$41552]
 * Chance to dispel a cloud of the given level: 50%, plus 5% per level the
 * caster has more, minus 2% per level less.  The original computes the
 * last case with the level of the last effect tried (EffectLevel) instead
 * of the cloud's (sic).
 */
int8_t DispelRoll(int16_t target_level, uint8_t *caster_level)
{
    uint8_t level = (uint8_t)target_level;

    if (*caster_level > level)
        DispelChance = (*caster_level - level) * 5 + 50;
    else if (*caster_level < level)
        DispelChance = 50 - (EffectLevel - *caster_level) * 2;   /* sic */
    else
        DispelChance = 50;
    return (int8_t)(RollDice(1, 100) <= (int16_t)DispelChance);
}

/*
 * SpellDispelMagic   [$415ce]
 * Effects: the same chance as DispelRoll against the level kept in the
 * effect parameter (permanent effects are never dispelled).
 * In combat, also the clouds on the 9 cells around the cell aimed at.
 */
void SpellDispelMagic(void)
{
    struct DispelFrame f;
    uint8_t i;
    int8_t dispelled;
    int8_t x, y;
    Player *target;
    Effect *ef, *next;
    struct Cloud *cloud;
    uint8_t dir;

    AreaSpell = 1;
    f.caster_level = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    for (i = 1; i <= SpellTargetCount; i++) {
        dispelled = 0;
        target = SpellTargets[i];
        for (ef = target->effects; ef != NULL; ef = next) {
            next = ef->next;
            if (ef->param >= PERMANENT_EFFECT)
                continue;
            EffectLevel = ef->param & EFFECT_LEVEL;
            if (f.caster_level > EffectLevel)
                DispelChance = (f.caster_level - EffectLevel) * 5 + 50;
            else if (f.caster_level < EffectLevel)
                DispelChance = 50 - (EffectLevel - f.caster_level) * 2;
            else
                DispelChance = 50;
            if (RollDice(1, 100) <= (int16_t)DispelChance) {
                RemoveEffect(target, ef->type, (Player *)ef);
                dispelled = 1;
            }
        }
        if (dispelled)
            ShowCombatHit(target, 1, (uint8_t *)MsgDispelAffected);
    }

    if (GameMode != GM_COMBAT)
        return;
    for (LoopCounter = 0; LoopCounter <= 8; LoopCounter++) {
        x = TargetX + DirDX[LoopCounter];
        y = TargetY + DirDY[LoopCounter];
        CombatMapCell(x, y, &f.parts, &f.cell);
        if (f.cell != CLOUD_STINKING && f.cell != CLOUD_KILL)
            continue;
        f.parts = (f.cell == CLOUD_STINKING) ? 4 : 9;
        for (cloud = CloudList; cloud != NULL; cloud = cloud->next) {
            for (i = 1; i <= f.parts; i++) {
                dir = CloudPartDir[i];
                if (cloud->x + DirDX[dir] == x && cloud->y + DirDY[dir] == y &&
                    DispelRoll(cloud->caster_level, &f.caster_level))
                    cloud->duration = CLOUD_DISPELLED;
            }
        }
        CenterView(TargetX, TargetY, 3, 8);
    }
    AgeClouds(1);
}
