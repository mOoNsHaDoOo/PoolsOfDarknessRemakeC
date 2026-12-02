/* spell_burst.c - module m2b408 ($2B408-$2BDD6) of the original program.
 *
 * Odds and ends of the party and of combat: removing the current member,
 * whether a character can train to the next level (racial limits), the
 * animation of an area spell bursting on the combat map, the hit point
 * bonus of constitution, the missile frame for a direction, the pools of
 * records allocated at start-up, the cheat code.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct MemPool PlayerPool;        /* $772D2 */
extern struct MemPool ItemPool;          /* $76AE0 */
extern struct MemPool EffectPool;        /* $775A2 */
extern struct MemPool CloudPool;         /* $75B92 */
extern struct MemPool CombatTurnPool;    /* $75F30 */
extern struct MemPool EclStackPool;      /* $7743E */
extern char CheatCode[];                 /* $76E52 */
extern char *DefaultCheatCode;                  /* $73796 the cheat code at start */
extern uint8_t UndeadMonsterCount;         /* $75E27 */
extern uint8_t LoadedMonsterCount;         /* $775A1 */
extern uint8_t MonstersLoaded;             /* $779CC */
extern uint8_t NextMonsterIconSlot;        /* $772BA */
extern struct AreaHit TargetX[];        /* $76C50 [0]: cell of the spell's target (column, row) */
extern int8_t TargetY;                   /* $76C51 the same row, TargetX[0].distance */
extern int32_t CombatIconPic;               /* $77942 picture of the combat icons and missiles */
extern int8_t SineTable[180];              /* $70E80 sine * 100, 2 degrees a step */
extern struct RaceMaxLevels RaceLevelLimits[];  /* $71BA0 by race */

/* SAS/C built-in: the value of a register (dos.h) */
extern long __builtin_getreg(int reg);
#define REG_D2  2

#define MISSILE_FRAME     0x95
#define FIRST_MONSTER_ICON 8
#define MAX_LEVEL         40

/* Player.race */
enum { RACE_ELF, RACE_HALF_ELF, RACE_DWARF, RACE_GNOME, RACE_HALFLING };

/*
 * RemoveCurrentMember   [$2b408]
 * Takes the current member out of the party list and frees him; the
 * member before him (or the new first one) becomes current.  The party
 * count goes down unless keep_count; with free_icon his combat icon slot
 * is freed too.
 */
void RemoveCurrentMember(int16_t keep_count, int16_t free_icon)
{
    struct Player *prev, *next;

    if (PartyList == NULL)
        return;
    prev = PartyList;
    if (PartyList == CurrentPlayer) {
        if ((int8_t)free_icon)
            FreeCombatIcon(CurrentPlayer->icon_slot);
        PartyList = CurrentPlayer->next;
        next = CurrentPlayer->next;
        FreePlayer(&CurrentPlayer);
        CurrentPlayer = next;
        if (!(int8_t)keep_count)
            GameVars->party_count--;
    } else {
        while (prev->next != CurrentPlayer && prev->next != NULL)
            prev = prev->next;
        if (prev->next != NULL) {
            if ((int8_t)free_icon)
                FreeCombatIcon(CurrentPlayer->icon_slot);
            prev->next = CurrentPlayer->next;
            FreePlayer(&CurrentPlayer);
            CurrentPlayer = prev;
            if (!(int8_t)keep_count)
                GameVars->party_count--;
        }
    }
    if (CurrentPlayer == NULL)
        CurrentPlayer = PartyList;
}

/* the demi-human level limits that depend on strength or intelligence
 * (17 or less) */
static int8_t limited_by_ability(struct Player *pl, int8_t cls, uint8_t level)
{
    uint8_t str = pl->ability[AB_STR].current;
    uint8_t intl = pl->ability[AB_INT].current;
    int8_t limited = 0;

    switch ((int8_t)pl->race) {
    case RACE_ELF:
        if (cls == CL_FIGHTER &&
            ((level == 6 && str == 17) || (level == 5 && str < 17)))
            limited = 1;
        if (cls == CL_MAGE &&
            ((level == 9 && intl < 17) || (level == 10 && intl == 17)))
            limited = 1;
        break;
    case RACE_HALF_ELF:
        if ((cls == CL_FIGHTER || cls == CL_RANGER) &&
            ((level == 7 && str == 17) || (level == 6 && str < 17)))
            limited = 1;
        if (cls == CL_MAGE &&
            ((level == 7 && intl == 17) || (level == 6 && intl < 17)))
            limited = 1;
        break;
    case RACE_DWARF:
        if (cls == CL_FIGHTER &&
            ((level == 8 && str == 17) || (level == 7 && str < 17)))
            limited = 1;
        break;
    case RACE_GNOME:
        if (cls == CL_FIGHTER && level == 5 && str < 18)
            limited = 1;
        if (cls == CL_CLERIC && level > 6)
            limited = 1;
        break;
    case RACE_HALFLING:
        if (cls == CL_FIGHTER &&
            ((level == 5 && str == 17) || (level == 4 && str < 17)))
            limited = 1;
        break;
    }
    return limited;
}

/*
 * CanAdvanceLevel   [$2b4d8]
 * True when the character has the experience for the next level in one
 * of his classes (below level 40) and his race may reach it.  Only the
 * last class looked at counts: the search stops at the first success.
 */
int8_t CanAdvanceLevel(struct Player *pl)
{
    int8_t can = 0;
    int8_t limited;
    int8_t cls;
    uint8_t level;
    int32_t needed;

    for (cls = 0; cls < 7 && !can; cls++) {
        if (pl->level[cls] == 0 || pl->level[cls] >= MAX_LEVEL)
            continue;
        level = pl->level[cls];
        /* the character is passed as a long, in two words */
        needed = ExperienceForLevel(pl, level + 1, cls);
        limited = RaceLevelLimits[(int8_t)pl->race].max_level[cls] <= level;
        if (!limited)
            limited = limited_by_ability(pl, cls, level);
        can = !((int32_t)pl->experience < needed || needed <= 0 || limited);
    }
    return can;
}

/*
 * AnimateSpellBurst   [$2b6c6]
 * An area spell bursts around its target cell: missile frames at random
 * angles on rings growing out to the radius (in cells), drawn on the
 * combat view centred on the target (where the view stops at the edge of
 * the map, the centre is moved accordingly).
 */
void AnimateSpellBurst(int16_t radius, int16_t missile, int16_t sound)
{
    int8_t centre_x, centre_y;            /* target cell from the centre of the view */
    int8_t cell_x, cell_y;
    int8_t x, y;
    uint8_t ring, rings, frame;
    int16_t ring_word, count, angle;

    CenterView((int8_t)TargetX[0].combatant, TargetY, 0xff, 8);
    cell_x = (int8_t)TargetX[0].combatant;
    cell_y = TargetY;
    PlaySound((uint8_t)sound);
    CopyMissileFrame((uint8_t)missile, 0, 0, 0);
    CopyMissileFrame((uint8_t)missile, 0, 1, 1);
    CopyMissileFrame((uint8_t)missile, 1, 2, 0);
    CopyMissileFrame((uint8_t)missile, 1, 3, 1);

    centre_x = 0;
    centre_y = 0;
    if (cell_x < 3)
        centre_x = cell_x * 3 - 9;
    else if (cell_x > 46)
        centre_x = cell_x * 3 - 138;
    if (cell_y < 3)
        centre_y = cell_y * 3 - 9;
    else if (cell_y > 21)
        centre_y = cell_y * 3 - 63;

    rings = (uint8_t)radius * 3 + 1;
    for (ring = 1; ring <= rings; ring++) {
        ring_word = ring;
        for (count = ring * 2 - 2; count >= 0; count--) {
            angle = RandomBelow(180);
            x = centre_x + (SineTable[(angle + 45) % 180] * ring_word + 50) / 100;
            y = centre_y + (SineTable[angle] * ring_word + 50) / 100;
            if (x >= -9 && x <= 9 && y >= -9 && y <= 9) {
                frame = (uint8_t)Random(4);
                DrawMissileFrame(x + 9, y + 9, frame + MISSILE_FRAME, 4, CombatIconPic);
            }
        }
        UpdateScreen();
    }
    CenterView((int8_t)TargetX[0].combatant, TargetY, 0xff, 8);
}

/*
 * ConHitPointBonus   [$2b8f0]
 * Hit points per level given by constitution: -2 at 3, -1 at 4-6, +1 at
 * 15, +2 at 16, and from 17 to 19 constitution - 14 for the fighting
 * classes (2 for the others).  Outside 3..19 the original returns what
 * the caller left in register d2 (read the same way here).
 */
int8_t ConHitPointBonus(struct Player *pl, int16_t cls)
{
    int8_t bonus = (int8_t)__builtin_getreg(REG_D2);
    uint8_t con = pl->ability[AB_CON].current;

    if (con == 3)
        bonus = -2;
    else if (con >= 4 && con <= 6)
        bonus = -1;
    else if (con >= 7 && con <= 14)
        bonus = 0;
    else if (con == 15)
        bonus = 1;
    else if (con == 16)
        bonus = 2;
    else if (con >= 17 && con <= 19) {
        if ((int8_t)cls == CL_FIGHTER || (int8_t)cls == CL_RANGER ||
            (int8_t)cls == CL_PALADIN || (int8_t)cls == CL_KNIGHT)
            bonus = pl->ability[AB_CON].current - 14;
        else
            bonus = 2;
    }
    return bonus;
}

/*
 * ClearLoadedMonsters   [$2b982]
 */
void ClearLoadedMonsters(void)
{
    UndeadMonsterCount = 0;
    LoadedMonsterCount = 0;
    MonstersLoaded = 0;
    NextMonsterIconSlot = FIRST_MONSTER_ICON;
    FreeVaultItems();
}

/*
 * LoadMissileFrameForDir   [$2b99a]
 * Frame 0 of the missile pictures for a direction (0..7): the straight
 * directions from the pictures of the column, the diagonals from the
 * next column, mirrored for 5 and 7.
 */
void LoadMissileFrameForDir(int16_t dir, int16_t column)
{
    uint8_t d = (uint8_t)dir;

    if (!IsOdd(d))
        CopyMissileFrame((uint8_t)column + d % 4, d / 4, 0, 0);
    else if (d == 3 || d == 5)
        CopyMissileFrame((uint8_t)column + 1, 1, 0, d == 5);
    else
        CopyMissileFrame((uint8_t)column + 1, 0, 0, d == 7);
}

/*
 * PercentChance   [$2ba3c]
 */
int8_t PercentChance(int16_t percent)
{
    return (int8_t)((uint16_t)Random(100) < (uint8_t)percent);
}

/* the pools of records, allocated at start-up */
static void init_pool(struct MemPool *pool, int16_t count, uint16_t size)
{
    pool->blocks = count;
    pool->block_size = size;
    pool->base = (uint8_t *)AllocBlockShort(count * size);
}

/*
 * InitPlayerPool   [$2ba66]
 */
void InitPlayerPool(int16_t count)
{
    init_pool(&PlayerPool, count, sizeof(struct Player));
}

/*
 * InitItemPool   [$2ba90]
 */
void InitItemPool(int16_t count)
{
    init_pool(&ItemPool, count, sizeof(struct Item));
}

/*
 * InitTextListPool   [$2baba]
 * The lines of the text lists come from the item pool.
 */
void InitTextListPool(void)
{
    TextListPool = (uint8_t *)&ItemPool;
}

/*
 * InitEffectPool   [$2bac4]
 */
void InitEffectPool(int16_t count)
{
    init_pool(&EffectPool, count, sizeof(struct Effect));
}

/*
 * InitCloudPool   [$2baee]
 */
void InitCloudPool(int16_t count)
{
    init_pool(&CloudPool, count, 0x22);
}

/*
 * InitCombatTurnPool   [$2bb18]
 */
void InitCombatTurnPool(int16_t count)
{
    init_pool(&CombatTurnPool, count, sizeof(struct CombatTurn));
}

/*
 * InitEclStackPool   [$2bb42]
 */
void InitEclStackPool(int16_t count)
{
    init_pool(&EclStackPool, count, 6);
}

/*
 * InitCheatCode   [$2bb72]
 */
void InitCheatCode(void)
{
    strcpy(CheatCode, DefaultCheatCode);
}
