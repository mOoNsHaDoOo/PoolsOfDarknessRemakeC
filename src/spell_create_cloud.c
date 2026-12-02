/* spell_create_cloud.c - module m40f32 ($40F32-$4146E) of the original
 * program.
 *
 * The cloud spells (stinking cloud, cloudkill, and spell $65), strength,
 * curing disease, heal.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in (as <dos.h>, which clashes with pod_types.h): the value
 * a register holds at this point */
extern int32_t __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D4 4
#define REG_D5 5
#define REG_A5 13

/* spells that make a cloud, and the cell code drawn for each */
#define SP_STINKING_CLOUD    0x22
#define SP_CLOUDKILL         0x5b
#define SP_CLOUD_65          0x65
#define CELL_STINKING_CLOUD  0x1d
#define CELL_CLOUDKILL       0x1c
#define CELL_CLOUD_65        0x1b

extern int8_t  TargetX;                    /* $76C50 target cell of the spell */
extern int8_t  TargetY;                    /* $76C51 */
extern int8_t  DirDX[];                    /* $71C2C column step of each direction */
extern int8_t  DirDY[];                    /* $71C35 row step */
extern uint8_t CloudPartDir[];             /* $71DC7 [1..9] direction of each cloud part */
extern struct Cloud *CloudList;            /* $75B8E */
extern struct MemPool CloudPool;           /* $75B92 */
extern struct CombatantSlots Combatants;   /* $75E2A */
extern struct CellType CombatTileInfo[];   /* $71C3A */

#define EF_DISEASE_2B  0x2b         /* the effects cured with disease */
#define EF_DISEASE_2C  0x2c


extern __far char MsgIsCured2[];         /* $41436 */
extern __far char MsgNoLongerBlind[];   /* $4143F */
extern __far char MsgRegainsIntellect[]; /* $41452 */
extern __far char MsgIsHealedSpell[];   /* $41464 */


/*
 * SpellCreateCloud   [$40f32]
 * Puts a cloud of the spell being cast on the target cell: its parts are
 * the centre and the cells around it (4 for stinking cloud and spell $65,
 * whose duration is tripled, 9 for cloudkill).  Each part that falls on
 * the map takes the cell's place; then every combatant under the cloud
 * (counted once) is checked against it.
 *
 * For any other spell the original leaves the number of parts to what
 * its caller had in D5 (sic: getreg) and the list of combatants found
 * can run past its 9 entries into the rest of the frame, up to the
 * caller's frame pointer that LINK saved and the return address; the
 * frame is a structure laid out as in the original, the frame pointer
 * included, so that this happens the same.
 */
void SpellCreateCloud(void)
{
    struct CloudFrame f;
    register uint8_t parts = (uint8_t)getreg(REG_D5);
    register uint8_t part;
    register uint8_t j;
    register uint8_t dir;
    register int16_t x;
    register int16_t y;

    f.caller_frame = getreg(REG_A5);
    ClearMem((int32_t)f.occupant, sizeof(f.occupant));
    PoolAlloc(&f.cloud, sizeof(struct Cloud), &CloudPool);
    ClearMem((int32_t)f.cloud, sizeof(struct Cloud));
    f.cloud->x = TargetX;
    f.cloud->y = TargetY;
    f.cloud->caster = CurrentPlayer;
    f.cloud->caster_level = (uint8_t)SpellCasterLevel(CastingSpell, 1);
    f.cloud->duration = (int8_t)f.cloud->caster_level;
    switch (CastingSpell) {
    case SP_STINKING_CLOUD:
        parts = 4;
        f.cloud->kind = CELL_STINKING_CLOUD;
        break;
    case SP_CLOUDKILL:
        parts = 9;
        f.cloud->kind = CELL_CLOUDKILL;
        break;
    case SP_CLOUD_65:
        parts = 4;
        f.cloud->kind = CELL_CLOUD_65;
        f.cloud->duration = (int8_t)(f.cloud->caster_level * 3);
        break;
    }

    for (part = 1; part <= parts; part++) {
        dir = CloudPartDir[part];
        x = f.cloud->x + DirDX[dir];
        y = f.cloud->y + DirDY[dir];
        if (x < 0 || x > MAP_WIDTH - 1 || y < 0 || y > MAP_HEIGHT - 1) {
            f.cloud->present[part] = 0;
            continue;
        }
        CombatMapCell(x, y, &f.who, &f.cell);
        for (j = 1; (int16_t)j <= (int16_t)part - 1; j++) {
            if (f.occupant[j - 1] == (int16_t)f.who)
                f.who = 0;
        }
        f.occupant[part - 1] = f.who;
        f.cell = (uint8_t)CombatCellWithOverlays(x, y);
        f.cloud->present[part] = (f.cell != 0 && CombatTileInfo[f.cell].kind != 0xff);
        f.cloud->cell[part] = f.cell;
        if (f.cloud->present[part])
            Combatants.map->cell[y][x] = f.cloud->kind;
    }
    f.cloud->next = CloudList;
    CloudList = f.cloud;
    CenterView(TargetX, TargetY, 0xff, 8);
    for (part = 1; part <= parts; part++) {
        if (f.occupant[part - 1] > 0)
            CheckCombatantInCloud(Combatants.number[f.occupant[part - 1] - 1], 1, 0);
    }
}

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
