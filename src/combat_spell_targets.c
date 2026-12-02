/* combat_spell_targets.c - module m1b466 ($1B466-$1C450) of the original program.
 *
 * Combat: moving the aiming cursor, how the computer judges where to cast
 * a spell (worth of a spell on one combatant, best centre of an area
 * spell), the paladins' leadership over the NPCs of the party, and the
 * rays a monster can fire (disintegrate, flesh to stone, death, cause
 * serious wounds, then fear, slow and sleep).
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct CombatantTable Combatants;    /* $75E2A */
extern struct TargetEntry TargetX[];     /* $76C50 */
extern uint8_t  AreaCount;                  /* $76D44 results of FindInArea (1-based) */
extern int16_t  TargetCursorX;              /* $76D46 aiming cursor on the combat map */
extern int16_t  TargetCursorY;              /* $76D48 */
extern uint8_t  MouseMovedCursor;             /* $76D4A the cursor has moved: redraw it */
extern uint8_t  MouseChoseTarget;          /* $76D4B the cursor is already on the target */
extern int8_t   DirDX[];                    /* $71C2C x step of the 8 directions */
extern int8_t   DirDY[];                    /* $71C35 y step of the 8 directions */
extern struct AreaGridColumn *AreaTargetGrid;   /* $76E68 */
extern struct AreaShapeRow AreaShapeHalfWidth[7];   /* $70D6C */
extern uint16_t DamageType;                 /* $76AD2 kind of the damage being done */

/* texts of the rays (module m1c450, right after this one) */
extern __far char MsgDisintegrateRay[];  /* $1C450 */
extern __far char MsgIsDisintegrated[];  /* $1C469 */
extern __far char MsgFleshToStoneRay[];  /* $1C47A */
extern __far char MsgIsStoned[];         /* $1C495 */
extern __far char MsgDeathRay[];         /* $1C49F */
extern __far char MsgIsKilled6[];         /* $1C4B1 */
extern __far char MsgCausesSeriousWounds[]; /* $1C4BB */

#define COMBAT_MAP        (Combatants.map)
#define AREA_TARGET(i)    (Combatants.combatant[TargetX[i].combatant - 1])
#define AREA_SHAPE(dy, r) (AreaShapeHalfWidth[(dy) + 3].half_width[(r) - 1])

/* the area grid: centre offsets -18..18 around the centre of the spell */
#define GRID_HALF         18
#define GRID_SIDE         37
#define GRID(dx, dy)      (AreaTargetGrid[(dx) + GRID_HALF].worth[(dy) + GRID_HALF])

#define MAP_LAST_COLUMN   49
#define MAP_LAST_ROW      24
#define MAP_ROWS          24     /* CombatSpellTargets wants a row below this */

/* directions (index of DirDX/DirDY) */
#define DIR_NORTH         0
#define DIR_NORTHEAST     1
#define DIR_EAST          2
#define DIR_SOUTHEAST     3
#define DIR_SOUTH         4
#define DIR_SOUTHWEST     5
#define DIR_WEST          6
#define DIR_NORTHWEST     7

/* modes of MoveAimCursorTo */
#define AIM_TO_LEFT       1
#define AIM_TO_TOP        2
#define AIM_TO_COLUMN     3
#define AIM_TO_ROW        4
#define AIM_TO_SQUARE     5

/* spells looked at by name (SpellNames) */
#define SP_BLESS                  0x01
#define SP_CURE_LIGHT_WOUNDS      0x03
#define SP_CHARM_PERSON           0x0a
#define SP_MAGIC_MISSILE          0x0f
#define SP_SLEEP                  0x15
#define SP_HOLD_PERSON            0x17
#define SP_STINKING_CLOUD         0x22
#define SP_HEAL                   0x24
#define SP_CURE_BLINDNESS         0x25
#define SP_PRAYER                 0x2a
#define SP_REMOVE_CURSE           0x2b
#define SP_FIREBALL               0x2f
#define SP_HOLD_PERSON_2          0x31
#define SP_LIGHTNING_BOLT         0x33
#define SP_SLOW                   0x37
#define SP_CURE_SERIOUS_WOUNDS    0x3a
#define SP_CAUSE_SERIOUS_WOUNDS   0x42
#define SP_POISON                 0x44
#define SP_CURE_CRITICAL_WOUNDS   0x47
#define SP_FLAME_STRIKE           0x4a
#define SP_SLAY_LIVING            0x4c
#define SP_CHARM_MONSTERS         0x51
#define SP_CONFUSION              0x52
#define SP_FEAR                   0x54
#define SP_CLOUD_KILL             0x5b
#define SP_HOLD_MONSTERS          0x5e
#define SP_CHARM_PERSON_OR_MAMMAL 0x60
#define SP_BLADE_BARRIER          0x65
#define SP_DEATH_SPELL            0x6e
#define SP_DELAYED_BLAST_FIREBALL 0x73
#define SP_MASS_CHARM             0x78
#define SP_WAND_OF_PARALYZATION   0x82
#define SP_NECKLACE_OF_MISSILES   0x85
#define SP_WAND_OF_MAGIC_MISSILES 0x86

/* Player.creature_flags2 bits tested here */
#define CF2_PERSON        0x02   /* can be charmed or held as a person */
#define CF2_UNDEAD        0x08   /* death magic does not work */
#define CF2_NO_POISON     0x10

/* Player.creature_flags */
#define CF_MAMMAL         0x02

#define RACE_MONSTER      6

#define NPC_CONTROL       0x80   /* Player.control: NPC */

/* missile picture of the rays */
#define MISSILE_RAY       0x13

/* one step of the aiming cursor towards dir, recentering the view */
#define STEP_CURSOR(dir)                                          \
    do {                                                          \
        CenterView(TargetCursorX, TargetCursorY, 3, (dir));       \
        TargetCursorX += DirDX[dir];                              \
        TargetCursorY += DirDY[dir];                              \
    } while (0)

/*
 * StepAimCursor   [$1b466]
 * Moves the aiming cursor one square in the direction given.
 */
void StepAimCursor(int16_t dir)
{
    CenterView(TargetCursorX, TargetCursorY, 3, dir);
    TargetCursorX += DirDX[dir];
    TargetCursorY += DirDY[dir];
}

/*
 * MoveAimCursorTo   [$1b4a4]
 * Moves the aiming cursor (the position is relative to the view):
 * beyond the left or top edge, to a column, to a row, or square by square
 * (diagonals first) to (column, row).  Asked to go to the square it is
 * already on, it only notes that.  The cursor stays on the 50 x 25 map.
 */
void MoveAimCursorTo(int16_t mode, int16_t row, int16_t column)
{
    int16_t cur_row = TargetCursorY - COMBAT_MAP->view_y;
    int16_t cur_col = TargetCursorX - COMBAT_MAP->view_x;
    int16_t n;
    int16_t dir;

    if (mode == AIM_TO_SQUARE && row == cur_row && column == cur_col) {
        MouseChoseTarget = 1;
        return;
    }

    switch ((uint16_t)mode) {
    case AIM_TO_LEFT:
        for (n = cur_col; n >= 0; n--)
            STEP_CURSOR(DIR_WEST);
        break;
    case AIM_TO_TOP:
        for (n = cur_row; n >= 0; n--)
            STEP_CURSOR(DIR_NORTH);
        break;
    case AIM_TO_COLUMN:
        for (n = cur_col; n <= column; n++)
            STEP_CURSOR(DIR_EAST);
        break;
    case AIM_TO_ROW:
        for (n = cur_row; n <= row; n++)
            STEP_CURSOR(DIR_SOUTH);
        break;
    case AIM_TO_SQUARE:
        while (row != cur_row || column != cur_col) {
            if (cur_col < column) {
                cur_col++;
                if (cur_row < row) {
                    cur_row++;
                    dir = DIR_SOUTHEAST;
                } else if (cur_row > row) {
                    cur_row--;
                    dir = DIR_NORTHEAST;
                } else {
                    dir = DIR_EAST;
                }
            } else if (cur_col > column) {
                cur_col--;
                if (cur_row < row) {
                    cur_row++;
                    dir = DIR_SOUTHWEST;
                } else if (cur_row > row) {
                    cur_row--;
                    dir = DIR_NORTHWEST;
                } else {
                    dir = DIR_WEST;
                }
            } else if (cur_row < row) {
                cur_row++;
                dir = DIR_SOUTH;
            } else if (cur_row > row) {
                cur_row--;
                dir = DIR_NORTH;
            }
            StepAimCursor(dir);
        }
        break;
    }

    if (TargetCursorX < 0)
        TargetCursorX = 0;
    if (TargetCursorY < 0)
        TargetCursorY = 0;
    if (TargetCursorX > MAP_LAST_COLUMN)
        TargetCursorX = MAP_LAST_COLUMN;
    if (TargetCursorY > MAP_LAST_ROW)
        TargetCursorY = MAP_LAST_ROW;
    MouseMovedCursor = 1;
}

/* the combatant has the effect */
#define HAS(pl, ef)  FindEffect((pl), (ef), found)

/*
 * AiSpellWorth   [$1b680]
 * What a spell cast by the computer is worth on one combatant: -10 when
 * he is not on the side the spell is meant for, 1 when it would do
 * something (a cure on the wounded, a charm on a person not charmed yet,
 * an effect he does not have), 0 otherwise.  A globe of invulnerability
 * or more than 100% magic resistance makes it worthless.
 */
int8_t AiSpellWorth(Player *pl, int16_t spell_w, int16_t side)
{
    uint8_t spell = (uint8_t)spell_w;
    uint8_t effect, level;
    int8_t worth = 0;
    uint8_t found[4];

    if (pl->combat_side != (uint8_t)side)
        return -10;

    effect = SpellTable[spell].effect;
    switch (spell) {
    case SP_BLESS:
        if (!HAS(pl, EF_BLESSED) && !CombatantsNear(pl, 1, 0))
            worth = 1;
        break;
    case SP_PRAYER:
        if (!FindEffect(CurrentPlayer, EF_AFFECTED_BY_PRAYER, found))
            worth = 1;
        break;
    case SP_CURE_LIGHT_WOUNDS:
    case SP_HEAL:
    case SP_CURE_SERIOUS_WOUNDS:
    case SP_CURE_CRITICAL_WOUNDS:
        if (pl->hp < pl->hp_max)
            worth = 1;
        break;
    case SP_CHARM_PERSON_OR_MAMMAL:
        if ((int8_t)pl->race < RACE_MONSTER || (pl->creature_flags & CF_MAMMAL))
            worth = 1;
        break;
    case SP_CHARM_PERSON:
        if ((pl->creature_flags2 & CF2_PERSON) && pl->combat_size == 1)
            worth = 1;
        break;
    case SP_MAGIC_MISSILE:
    case SP_WAND_OF_MAGIC_MISSILES:
        if (!HAS(pl, EF_SHIELDED))
            worth = 1;
        break;
    case SP_SLEEP:
        if (pl->highest_level < 5 && !HAS(pl, EF_ASLEEP))
            worth = 1;
        break;
    case SP_HOLD_PERSON:
    case SP_HOLD_PERSON_2:
        if ((int8_t)pl->race < RACE_MONSTER && (pl->creature_flags2 & CF2_PERSON) &&
            !HAS(pl, EF_HELD))
            worth = 1;
        break;
    case SP_CURE_BLINDNESS:
        if (HAS(pl, EF_BLIND))
            worth = 1;
        break;
    case SP_REMOVE_CURSE:
        if (HAS(pl, EF_ACCURSED))
            worth = 1;
        break;
    case SP_FIREBALL:
    case SP_FLAME_STRIKE:
    case SP_DELAYED_BLAST_FIREBALL:
    case SP_NECKLACE_OF_MISSILES:
        if (!HAS(pl, EF_IMMUNE_TO_FIRE))
            worth = 1;
        break;
    case SP_LIGHTNING_BOLT:
        if (!HAS(pl, EF_IMMUNE_TO_ELECTRICITY))
            worth = 1;
        break;
    case SP_SLAY_LIVING:
    case SP_DEATH_SPELL:
        if (!(pl->creature_flags2 & CF2_UNDEAD))
            worth = 1;
        break;
    case SP_CONFUSION:
    case SP_WAND_OF_PARALYZATION:
        worth = 1;
        break;
    case SP_POISON:
        if (!(pl->creature_flags2 & CF2_NO_POISON))
            worth = 1;
        break;
    case SP_CHARM_MONSTERS:
    case SP_HOLD_MONSTERS:
    case SP_MASS_CHARM:
        if (pl->creature_flags2 & CF2_PERSON)
            worth = 1;
        break;
    case SP_FEAR:
        if (!HAS(pl, EF_IMMUNE_TO_FEAR))
            worth = 1;
        break;
    case SP_CLOUD_KILL:
        if (pl->highest_level < 6)
            worth = 1;
        break;
    default:
        /* any other spell: worth casting if he does not have its effect */
        if (effect == 0)
            worth = 1;
        else if (!HAS(pl, effect))
            worth = 1;
        break;
    }

    level = SpellTable[spell].spell_level;
    if (worth > 0) {
        if (level < 5 && HAS(pl, EF_WITHIN_GLOBE_OF_INVULNERABILITY))
            worth = 0;
        if (level < 4 && HAS(pl, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY))
            worth = 0;
        if (pl->magic_resistance > 100)
            worth = 0;
    }
    return worth;
}

/*
 * AiSpellTargetScore   [$1ba16]
 * Whether the spell is worth casting for the caster: on himself, or for a
 * spell with targets on anyone within its range (the first one found
 * where it is worth something).
 */
int8_t AiSpellTargetScore(Player *caster, int16_t spell_w)
{
    uint8_t spell = (uint8_t)spell_w;
    int8_t side;
    int8_t worth;
    uint8_t range, size, count, i;
    int8_t x, y;

    if (SpellTable[spell].ai_needs_target == 0)
        side = caster->combat_side;
    else
        side = IsPartySide(caster);

    if (SpellTable[spell].targeting == 0)
        return AiSpellWorth(caster, spell, side);

    range = SpellRange(spell);
    size = CombatantSize(caster);
    y = CombatantY(caster);
    x = CombatantX(caster);
    FindInArea(x, y, range, 0xff, size);
    count = AreaCount;
    worth = 0;
    for (i = 1; count != 0 && i <= count && worth <= 0; i++)
        worth = AiSpellWorth(AREA_TARGET(i), spell, side);
    return worth;
}

/*
 * CombatSpellTargets   [$1bb10]
 * The computer picks the centre of an area spell (radius from the low
 * part of SpellInfo.targeting, one less for the fireballs outdoors): every
 * combatant in reach adds the worth of the spell to each centre whose
 * area would cover him; the best centre in range and in sight of the
 * caster wins (a tie goes to a later one at 25%).  Stinking cloud and
 * cloud kill only spread downwards from the centre.  Returns 1 with the
 * square in *aim, 0 when no centre is worth anything.
 */
int8_t CombatSpellTargets(int16_t spell_w, struct SpellAim *aim)
{
    uint8_t spell = (uint8_t)spell_w;
    int8_t side;
    int8_t found = 0;
    int16_t radius, reach, span;
    Player *centre_pl = NULL;
    Player *pl;
    int16_t cx, cy;                    /* centre of the grid */
    int8_t min_x, min_y, max_x, max_y;            /* combatants looked at */
    int8_t in_min_x, in_min_y, in_max_x, in_max_y; /* centres allowed */
    int8_t px, py;
    int16_t worth, best;
    int16_t dx, dy, dy_end, x, x_end;
    int16_t from_x, from_y, best_dx, best_dy;
    int16_t range;

    if (SpellTable[spell].ai_needs_target == 0)
        side = CurrentPlayer->combat_side;
    else
        side = IsPartySide(CurrentPlayer);

    radius = SpellTable[spell].targeting - 8;
    if ((spell == SP_FIREBALL || spell == SP_DELAYED_BLAST_FIREBALL) &&
        GameVars->dungeon_area == 0)
        radius--;

    reach = (uint8_t)SpellRange(spell) + radius;
    if (reach > GRID_HALF) {
        /* too far for the grid: centre it on the caster's target */
        reach = GRID_HALF;
        centre_pl = CurrentPlayer->turn->target;
    }
    span = reach - radius;
    if (centre_pl == NULL)
        centre_pl = CurrentPlayer;
    cx = CombatantX(centre_pl);
    cy = CombatantY(centre_pl);

    if (spell == SP_STINKING_CLOUD || spell == SP_BLADE_BARRIER) {
        min_x = cx - span;
        min_y = cy - span;
    } else {
        min_x = cx - reach;
        min_y = cy - reach;
    }
    in_min_x = cx - span;
    in_min_y = cy - span;
    max_x = cx + reach;
    max_y = cy + reach;
    in_max_x = cx + span;
    in_max_y = cy + span;

    ClearMem((int32_t)AreaTargetGrid, (int16_t)(GRID_SIDE * sizeof(struct AreaGridColumn)));

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        px = CombatantX(pl);
        py = CombatantY(pl);
        if (!pl->active || px < min_x || px > max_x || py < min_y || py > max_y)
            continue;
        worth = AiSpellWorth(pl, spell, side);

        /* the rows of the area around a centre: dy is the offset of the
         * centre from this combatant */
        if (spell == SP_STINKING_CLOUD || spell == SP_CLOUD_KILL)
            dy = 0;
        else
            dy = -radius;
        dy_end = radius;
        if (py + dy < in_min_y)
            dy = in_min_y - py;
        if (py + dy_end > in_max_y)
            dy_end = in_max_y - py;
        for (; dy <= dy_end; dy++) {
            if (spell == SP_STINKING_CLOUD || spell == SP_CLOUD_KILL)
                x = px;
            else
                x = px - AREA_SHAPE(dy, radius);
            x_end = px + AREA_SHAPE(dy, radius);
            if (x < in_min_x)
                x = in_min_x;
            if (x_end > in_max_x)
                x_end = in_max_x;
            for (; x <= x_end; x++)
                GRID(x - cx, py + dy - cy) += worth;
        }
    }

    from_x = CombatantX(CurrentPlayer);
    from_y = CombatantY(CurrentPlayer);
    best = 0;
    for (dx = -span; dx <= span; dx++) {
        for (dy = -span; dy <= span; dy++) {
            worth = GRID(dx, dy);
            if (worth <= best &&
                (worth != best || worth <= 0 || !PercentChance(25)))
                continue;
            px = (int8_t)from_x;
            py = (int8_t)from_y;
            range = (uint8_t)SpellRange(spell);
            if (cx + dx < 0 || cx + dx > MAP_LAST_COLUMN ||
                cy + dy < 0 || cy + dy >= MAP_ROWS)
                continue;
            if (LineOfSight(cx + dx, cy + dy, (uint8_t *)&px, (int32_t)&py, (uint8_t *)&range)) {
                best_dx = dx;
                best_dy = dy;
                best = worth;
            }
        }
    }

    aim->target = NULL;
    if (best > 0) {
        found = 1;
        aim->x = best_dx + cx;
        aim->y = best_dy + cy;
    } else {
        found = 0;
        aim->target = NULL;
    }
    return found;
}

/*
 * PaladinLeadershipRoll   [$1bf74]
 * A paladin keeps an NPC under the player's control with a d100 below
 * 20/40/80 for paladin level 1/2/3+, plus 5 per point of charisma above
 * 13.
 */
int8_t PaladinLeadershipRoll(Player *paladin)
{
    uint8_t level_chance;
    uint8_t cha_chance;
    uint8_t cha;

    switch ((uint8_t)ClassLevel(paladin, CL_PALADIN)) {
    case 0:  level_chance = 0;  break;
    case 1:  level_chance = 20; break;
    case 2:  level_chance = 40; break;
    default: level_chance = 80; break;
    }
    cha = paladin->ability[AB_CHA].current;
    if (cha > 13)
        cha_chance = (uint8_t)(cha * 5 - 65);
    else
        cha_chance = 0;
    return (int8_t)(RollDice(1, 100) < (int16_t)(level_chance + cha_chance));
}

/*
 * SetCombatControl   [$1bffc]
 * At the start of a combat: the player characters are controlled by the
 * player (NPCs and the other side by the computer); every paladin in good
 * shape may bring each NPC with some intelligence under the player's
 * control.
 */
void SetCombatControl(void)
{
    Player *pl, *npc;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->combat_side == 0)
            pl->auto_control = pl->control & NPC_CONTROL;
        else
            pl->auto_control = 1;
    }
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->combat_side != 0 || (pl->control & NPC_CONTROL))
            continue;
        if ((uint8_t)ClassLevel(pl, CL_PALADIN) == 0 || pl->status != 0)
            continue;
        for (npc = PartyList; npc != NULL; npc = npc->next) {
            if (npc->combat_side == 0 && (npc->control & NPC_CONTROL) &&
                npc->auto_control && npc->status == 0 &&
                npc->ability[AB_INT].current > 3 &&
                PaladinLeadershipRoll(pl))
                npc->auto_control = 0;
        }
    }
}

/*
 * AnimateRay   [$1c09e]
 * Shows the missile picture flying from the attacker to the target.
 */
void AnimateRay(int16_t missile, Player *target, Player *attacker)
{
    int8_t tx, ty, ax, ay;

    LoadMissileFrames((uint8_t)missile);
    ty = CombatantY(target);
    tx = CombatantX(target);
    ay = CombatantY(attacker);
    ax = CombatantX(attacker);
    AnimateMissile(ax, ay, tx, ty, 1, 30);
}

/*
 * AiPickRayTarget   [$1c0fc]
 * Chooses the target of the next ray (first: the first ray of the turn);
 * *no_target stays 1 unless one is found in sight.
 */
void AiPickRayTarget(int16_t first, uint16_t *distance, Player *attacker, uint8_t *no_target)
{
    int8_t tx, ty, ay, ax;

    *no_target = 1;
    if (!AiPickTarget(attacker, 0xff, 0, (int8_t)first, 0))
        return;
    tx = CombatantX(attacker->turn->target);
    ty = CombatantY(attacker->turn->target);
    ay = CombatantY(attacker);
    ax = CombatantX(attacker);
    if (LineOfSight(ax, ay, (uint8_t *)&tx, (int32_t)&ty, (uint8_t *)distance))
        *no_target = 0;
}

/* rays already fired in this turn */
#define RAY_DISINTEGRATE   0x01
#define RAY_FLESH_TO_STONE 0x02
#define RAY_DEATH          0x04
#define RAY_CAUSE_WOUNDS   0x08
#define RAY_FEAR           0x10
#define RAY_SLOW           0x20
#define RAY_SLEEP          0x40

/*
 * MonsterRayAttack   [$1c188]
 * A monster with many eyes fires up to four rays a turn, each kind once:
 * at a target within 2 squares disintegrate, within 3 flesh to stone,
 * within 4 death, within 5 cause serious wounds (2d8+1); otherwise it
 * casts fear, slow, sleep.  After each ray it picks a new target.
 */
void MonsterRayAttack(Player *monster)
{
    uint8_t used = 0;
    uint8_t rays_left = 4;
    uint8_t no_target = 0;
    uint16_t distance;
    Player *target;

    monster->turn->target = NULL;
    AiPickRayTarget(1, &distance, monster, &no_target);
    do {
        DamageType = 8;
        target = monster->turn->target;
        distance = (uint8_t)CombatantDistance(monster, target);
        rays_left--;
        if (target == NULL)
            continue;
        if (distance <= 2 && !(used & RAY_DISINTEGRATE)) {
            used |= RAY_DISINTEGRATE;
            PlayerMessage(monster, (uint8_t *)MsgDisintegrateRay, 10, 1);
            AnimateRay(MISSILE_RAY, target, monster);
            if (!SavingThrow(target, 3, 0))
                KnockOut(target, 8, (int32_t)MsgIsDisintegrated);
            AiPickRayTarget(0, &distance, monster, &no_target);
        } else if (distance <= 3 && !(used & RAY_FLESH_TO_STONE)) {
            used |= RAY_FLESH_TO_STONE;
            PlayerMessage(monster, (uint8_t *)MsgFleshToStoneRay, 10, 1);
            AnimateRay(MISSILE_RAY, target, monster);
            if (!SavingThrow(target, 1, 0))
                KnockOut(target, 7, (int32_t)MsgIsStoned);
            AiPickRayTarget(0, &distance, monster, &no_target);
        } else if (distance <= 4 && !(used & RAY_DEATH)) {
            DamageType = 0x48;
            used |= RAY_DEATH;
            PlayerMessage(monster, (uint8_t *)MsgDeathRay, 10, 1);
            AnimateRay(MISSILE_RAY, target, monster);
            if (!SavingThrow(target, 0, 0))
                KnockOut(target, 6, (int32_t)MsgIsKilled6);
            AiPickRayTarget(0, &distance, monster, &no_target);
        } else if (distance <= 5 && !(used & RAY_CAUSE_WOUNDS)) {
            used |= RAY_CAUSE_WOUNDS;
            PlayerMessage(monster, (uint8_t *)MsgCausesSeriousWounds, 10, 1);
            AnimateRay(MISSILE_RAY, target, monster);
            CastingSpell = SP_CAUSE_SERIOUS_WOUNDS;
            DamagePlayer(target, RollDamageDice(2, 8) + 1, 0, 0);
            AiPickRayTarget(0, &distance, monster, &no_target);
        } else if (!(used & RAY_FEAR)) {
            CastingSpell = SP_FEAR;
            CastSpell(SP_FEAR, 1, 1, &no_target);
            used |= RAY_FEAR;
        } else if (!(used & RAY_SLOW)) {
            CastingSpell = SP_SLOW;
            CastSpell(SP_SLOW, 1, 1, &no_target);
            used |= RAY_SLOW;
        } else if (!(used & RAY_SLEEP)) {
            CastingSpell = SP_SLEEP;
            CastSpell(SP_SLEEP, 1, 1, &no_target);
            used |= RAY_SLEEP;
        }
    } while (rays_left != 0 && monster->turn->target != NULL);
}
