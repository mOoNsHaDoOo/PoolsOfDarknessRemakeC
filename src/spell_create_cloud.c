/* spell_create_cloud.c - module m40f32 ($40F32-$4146E) of the original
 * program.
 *
 * The cloud spells (stinking cloud, cloudkill, blade barrier), strength,
 * curing disease, heal.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgIsCured2[];         /* $41436 */
extern __far char MsgNoLongerBlind[];   /* $4143F */
extern __far char MsgRegainsIntellect[]; /* $41452 */
extern __far char MsgIsHealedSpell[];   /* $41464 */

/*
 * SpellCreateCloud   [$40f32]
 * Puts a cloud of the spell being cast on the target cell: its parts are
 * the centre and the cells around it (4 for stinking cloud and blade
 * barrier, whose duration is tripled, 9 for cloudkill).  Each part that falls on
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
    ClearMem(f.occupant, sizeof(f.occupant));
    PoolAlloc(&f.cloud, sizeof(struct Cloud), &CloudPool);
    ClearMem(f.cloud, sizeof(struct Cloud));
    f.cloud->x = TargetX;
    f.cloud->y = TargetY;
    f.cloud->caster = CurrentPlayer;
    f.cloud->caster_level = (uint8_t)SpellCasterLevel(CastingSpell, 1);
    f.cloud->duration = (int8_t)f.cloud->caster_level;
    switch (CastingSpell) {
    case SP_STINKING_CLOUD:
        parts = 4;
        f.cloud->kind = CLOUD_STINKING;
        break;
    case SP_CLOUD_KILL:
        parts = 9;
        f.cloud->kind = CLOUD_CLOUDKILL;
        break;
    case SP_BLADE_BARRIER:
        parts = 4;
        f.cloud->kind = CLOUD_BLADE_BARRIER;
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
        f.cloud->present[part] = (f.cell != 0 && CombatTileInfo[f.cell].move_cost != IMPASSABLE);
        f.cloud->cell[part] = f.cell;
        if (f.cloud->present[part])
            Combatants.map->cell[y][x] = f.cloud->kind;
    }
    f.cloud->next = CloudList;
    CloudList = f.cloud;
    CenterView(TargetX, TargetY, 0xff, 8);
    for (part = 1; part <= parts; part++) {
        if (f.occupant[part - 1] > 0)
            CheckCombatantInCloud(COMBATANT(f.occupant[part - 1]), 1, 0);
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
 * Cures EF_DISEASED and EF_STRENGTH_DRAIN on the first target (effects
 * added meanwhile are suppressed); curing the second also removes
 * EF_HP_DRAIN and EF_HELPLESS and recomputes the strength.  Always
 * returns 1, whether anything was cured or not.
 */
int8_t CureDiseaseEffects(void)
{
    EffectAddSuppressed = 1;
    CureEffect(FirstSpellTarget, EF_DISEASED);
    if (CureEffect(FirstSpellTarget, EF_STRENGTH_DRAIN)) {
        RemoveEffect(FirstSpellTarget, EF_HP_DRAIN, NULL);
        RemoveEffect(FirstSpellTarget, EF_HELPLESS, NULL);
        RecomputeStat(FirstSpellTarget, AB_STR);
    }
    EffectAddSuppressed = 0;
    return 1;
}

/*
 * SpellHeal   [$4134a]
 * Cures disease, blindness and feeblemind, and heals all the hit points
 * but 1d4 (nothing when fewer than 1d4 are missing).  The message of the
 * cured disease is shown every time, since CureDiseaseEffects always
 * returns 1 (sic).
 */
void SpellHeal(void)
{
    Player *target = FirstSpellTarget;
    uint8_t roll, heal;
#ifdef POD_FIX_BUGS
    struct Effect *found;
    int8_t diseased;

    /* fix: the message only when there was a disease to cure */
    diseased = FindEffect(target, EF_DISEASED, &found) ||
               FindEffect(target, EF_STRENGTH_DRAIN, &found);
    CureDiseaseEffects();
    if (diseased)
        PlayerMessage(target, MsgIsCured2, PANEL_MESSAGE_ROW, 0);
#else

    if (CureDiseaseEffects())
        PlayerMessage(target, MsgIsCured2, PANEL_MESSAGE_ROW, 0);
#endif
    if (CureEffect(target, EF_BLIND))
        PlayerMessage(target, MsgNoLongerBlind, PANEL_MESSAGE_ROW, 0);
    if (CureEffect(target, EF_MENTALLY_ENFEEBLED)) {
        PlayerMessage(target, MsgRegainsIntellect, PANEL_MESSAGE_ROW, 0);
        RecomputeStat(target, AB_INT);
        RecomputeStat(target, AB_WIS);
    }
    roll = (uint8_t)RollDice(1, 4);
    if ((int16_t)target->hp + roll > (int16_t)target->hp_max)
        heal = 0;
    else
        heal = target->hp_max - target->hp - roll;
    if (HealPlayer(target, heal, 0))
        PlayerMessage(target, MsgIsHealedSpell, PANEL_MESSAGE_ROW, 0);
}
