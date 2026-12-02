/* spell_meteor_swarm.c - module m43CEA ($43CEA-$4417A) of the original program.
 *
 * The magic-user spells Meteor Swarm and Power Word, Kill.
 * Meteor Swarm throws four meteors at the squares diagonally around the
 * target; each one burns what it crosses on its way (no saving throw) and
 * bursts where it lands (saving throw for half damage).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define METEORS          4
#define DAMAGE_FIRE      9        /* DamageType */
#define SAVE_VS_SPELL    4
#define MISSILE_METEOR   0x20     /* missile frames of the meteor */

extern uint8_t AreaSpell;
extern uint16_t DamageType;
extern int16_t  DamageAmount;
extern uint8_t SpellTargetCount;
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */
extern struct Player *Combatants[];      /* $75E2A combatants by number */
extern uint8_t AreaCount;                  /* $76D44 combatants FindInArea found */
extern int8_t TargetX, TargetY;            /* $76C50 aimed square */
extern struct AreaHit AreaFound[];        /* $76C54 FindInArea's results */
extern uint8_t TurnIsVisible;
#define CombatViewChanged  TurnIsVisible     /* $75E25 the combat view must be redrawn */
extern int16_t MeteorDX[], MeteorDY[];      /* $72FD6, $72FDE offset of meteor n from the target */

extern __far char MsgIsSlain3[];          /* $44168 */
extern __far char MsgIsSlain22[];         /* $44171, same text */

/*
 * MeteorLineOfSight   [$43cea]
 * Where meteor number meteor (1..4) lands, at the given attempt: 1 the
 * square diagonal to the target, 2 straight above or below it, 3 beside
 * it, 4 the target column again (attempts 2 and 4 change only x and keep
 * the y of the previous attempt).  True when the caster sees it;
 * *distance is half the length of the path.
 */
int8_t MeteorLineOfSight(int16_t attempt, int16_t meteor, int8_t *from_y, int8_t *from_x,
                       int8_t *target_y, int8_t *end_y, int8_t *target_x, int8_t *end_x,
                       uint16_t *distance)
{
    int8_t seen;
    int16_t n = (uint8_t)meteor - 1;

    *distance = 0xff;
    switch ((uint8_t)attempt) {
    case 1:
        *end_x = *target_x + MeteorDX[n];
        *end_y = *target_y + MeteorDY[n];
        break;
    case 2:
        *end_x = *target_x;
        break;
    case 3:
        *end_x = *target_x + MeteorDX[n];
        *end_y = *target_y;
        break;
    case 4:
        *end_x = *target_x;
        break;
    }
    seen = LineOfSight(*from_x, *from_y, (uint8_t *)end_x, (int32_t)end_y, (uint8_t *)distance);
    *distance >>= 1;
    return seen;
}

/* the burning meteor hits all along its path, the burst saves for half */
static void meteor_damage(uint8_t path_targets)
{
    uint8_t i;
    int8_t saved;
    int16_t damage;

    for (i = 1; i <= SpellTargetCount; i++) {
        if (SpellTargets[i] == NULL || !SpellTargets[i]->active)
            continue;
        if (i <= path_targets) {
            damage = RollDamageDice(10, 4);
            DamagePlayer(SpellTargets[i], damage, 0, 0);
        } else {
            saved = SavingThrow(SpellTargets[i], SAVE_VS_SPELL, 0);
            damage = RollDamageDice(10, 4);
            DamagePlayer(SpellTargets[i], damage, 2, saved);
        }
    }
}

/*
 * SpellMeteorSwarm   [$43dc4]
 */
void SpellMeteorSwarm(void)
{
    struct Player *caster = CurrentPlayer;
    uint16_t distance;                 /* half the length of the meteor's path */
    struct MapPos end;              /* where the meteor lands */
    struct MapPos from;             /* the caster */
    struct MapPos target;
    uint8_t meteor, attempt, dir, i;
    uint8_t path_targets;
    int8_t seen;

    AreaSpell = 1;
    DamageType = DAMAGE_FIRE;
    from.x = CombatantX(caster);
    from.y = CombatantY(caster);
    target.x = TargetX;
    target.y = TargetY;

    for (meteor = 1; meteor <= METEORS; meteor++) {
        ClearMem((int32_t)SpellTargets, 4);            /* entry 0 */
        attempt = 1;
        do {
            seen = MeteorLineOfSight(attempt, meteor, &from.y, &from.x, &target.y, &end.y,
                                     &target.x, &end.x, &distance);
            attempt++;
        } while (attempt <= 4 && !seen);

        /* turn the caster towards the target and throw */
        for (dir = 0; !InFrontArc(from.x, from.y, TargetX, TargetY, dir); dir++)
            ;
        CombatViewChanged = 1;
        CenterOnCombatant(caster, dir, 1, 0);
        LoadMissileFrames(MISSILE_METEOR);
        LoadMissileFrameForDir(dir, MISSILE_METEOR);
        AnimateMissile(from.x, from.y, end.x, end.y, 1, 30);
        TargetX = end.x;
        TargetY = end.y;
        AnimateSpellBurst(1, 25, 12);

        /* targets: those on the path, then those around the landing square */
        FindConeTargets(from.x, from.y, end.x, end.y, 1, distance);
        path_targets = SpellTargetCount;
        FindInArea(end.x, end.y, 1, 0xff, 1);
        for (i = 1; i <= AreaCount; i++) {
            SpellTargetCount++;
            SpellTargets[SpellTargetCount] = Combatants[AreaFound[i - 1].combatant];
        }
        meteor_damage(path_targets);

        if (CombatantVisible(caster, 0)) {
            CenterOnCombatant(caster, caster->turn->facing, 1, 1);
            CenterOnCombatant(caster, caster->turn->facing, 0, 0);
        }
    }
}

/*
 * SpellPowerWordKill   [$4408e]
 * Kills one target with 11 to 60 hit points (maximum), or else every
 * target with 10 or less.  Event 9 may cancel the damage.
 */
void SpellPowerWordKill(void)
{
    uint8_t i;

    AreaSpell = 1;
    if (SpellTargetCount == 0)
        return;
    if (FirstSpellTarget != NULL && FirstSpellTarget->hp_max <= 60 &&
        FirstSpellTarget->hp_max > 10) {
        DamageAmount = 0xff;
        TriggerEvent(9, (uint8_t *)&FirstSpellTarget);
        if (DamageAmount != 0)
            KnockOut(FirstSpellTarget, STATUS_DEAD, (int32_t)MsgIsSlain3);
        return;
    }
    for (i = 1; i <= SpellTargetCount; i++) {
        if (SpellTargets[i] != NULL && SpellTargets[i]->hp_max <= 10) {
            DamageAmount = 0xff;
            TriggerEvent(9, (uint8_t *)&SpellTargets[i]);
            if (DamageAmount != 0)
                KnockOut(SpellTargets[i], STATUS_DEAD, (int32_t)MsgIsSlain22);
        }
    }
}
