/* dual_class.c - module m4be16 ($4BE16-$4CE6A) of the original program.
 *
 * What the classes and levels of a character give: spell slots per class
 * and level (with the bonus for wisdom and the limits of intelligence),
 * the spells clerics, paladins and rangers know at once, attacks per
 * round, THAC0, usable weapons, saving throws and thief skills.  Also the
 * dual-class menu, where a human character starts a new class.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"

#define CLASS_COUNT         7           /* CL_CLERIC .. CL_THIEF */
#define CLASS_NONE          0x11        /* HumanFormerClass: never changed class */
#define SPELL_COUNT         127         /* spells 1..126 */
#define MAX_SPELL_LEVEL     29          /* rows of the spell progression tables */
#define MAX_THAC0_LEVEL     21
#define MAX_SAVE_LEVEL      21
#define MAX_THIEF_LEVEL     18
#define SAVE_KINDS          5
#define THIEF_SKILLS        8
#define DEX_SKILLS          5           /* skills with a dexterity adjustment */
#define READIED_SLOTS       13
#define NO_SPELLS           0xff        /* ClassSpellTable: the class casts no spells */

/* Item.spell_slot[3] of a magic item: passive effect | $80 */
#define PASSIVE_EFFECT      0x80
#define EFFECT_CON_SAVES    6           /* adds the constitution bonus to saves */
#define ITEM_DOUBLE_MAGE5   0x41        /* doubles the 5th level magic-user spells */


extern ItemType *ItemTypes;             /* $76968 */
extern struct RaceClasses RaceClassLists[];     /* $710A0 by race */
extern struct ClassAbilityMins ClassMinAbilities[];  /* $711D8 by class */
extern struct ClassAlignments ClassAlignmentTable[]; /* $7123E by class */
extern uint8_t ClassSpellTable[];       /* $71324 [class]: its spell progression ($FF: none) */
extern struct SpellProgression SpellSlotTable[];  /* $7147C */
extern struct ClassSaves ClassSaveTable[];      /* $7189E by class */
extern struct ClassThac0 ClassThac0Table[];     /* $71DE0 by class */
extern uint8_t ClassWeaponMasks[];      /* $71E7A */
extern struct ThiefSkills ThiefSkillTable[];    /* $71EAC by thief level - 1 */
extern struct RaceThiefSkills RaceThiefAdjust[];  /* $71F3C by race */
extern struct DexThiefSkills DexThiefAdjust[];  /* $71F6C by dexterity - 9 */
extern char *ClassNames[];              /* $731C2 */
extern uint8_t *DualClassMenuList;      /* $77D82 the menu of the new classes */
extern uint8_t DualClassCount;          /* $77D80 classes of the race */
extern TextLine *DualClassLine;         /* $77D86 line of the menu */
extern int16_t DualClassEntries;        /* $77D8A lines; then the entry chosen */
extern int8_t DualClassFirst;           /* $77D8C first entry ListMenu may select */
extern int8_t DualClassRedraw;          /* $77D8D */
extern uint8_t DualClassChoice;         /* $77D8E */
extern Item *DualClassItem;             /* $77D90 */

extern __far char MsgOnlyConsciousHumans[];   /* $4CE6A */
extern __far char FmtDualClassName[];         /* $4CE8B "%s%s" */
extern __far char MsgDualClassNotQualified[]; /* $4CE90 */
extern __far char MsgPickNewClass[];          /* $4CEA2 */
extern __far char FmtDualClassName2[];        /* $4CEB1 "%s%s" */
extern __far char MsgDualClassNotQualified2[];/* $4CEB6, same text */
extern __far char TextDualClassTitle[];       /* $4CEC8 "" */
extern __far char TextDualClassExit[];        /* $4CEC9 */
extern __far char FmtDualClassBecomes[];      /* $4CED5 "%s%s%s." */
extern __far char MsgBecomesA[];              /* $4CEDD */

/* starting spells of a new magic-user: bits of known_spells[1] and [2] */
#define MAGE_SPELLS_A       2           /* in known_spells[1] */
#define MAGE_SPELLS_B       1           /* in known_spells[2] */
#define MAGE_SPELLS_C       3           /* in known_spells[1] */
#define MAGE_SPELLS_D       4           /* in known_spells[2] */

/* spells of a spell level the class's table gives at a class level */
static uint8_t progression(uint8_t table, uint8_t level, uint8_t spell_level)
{
    return SpellSlotTable[table].per_level[level - 1][spell_level - 1];
}

/* the character knows spell n from now on */
static void learn_spell(Player *pl, uint8_t spell)
{
    pl->known_spells[(spell - 1) / 8] |= BitMasks[(spell - 1) % 8];
}

/*
 * LimitSpellsByInt   [$4be16]
 * Magic-user spells of levels 6..9 need intelligence 12, 14, 16, 18.
 */
void LimitSpellsByInt(Player *pl)
{
    if (pl->ability[AB_INT].current < 12)
        pl->spells_per_level[SLOTS(SPELLS_MAGE, 6)] = 0;
    if (pl->ability[AB_INT].current < 14)
        pl->spells_per_level[SLOTS(SPELLS_MAGE, 7)] = 0;
    if (pl->ability[AB_INT].current < 16)
        pl->spells_per_level[SLOTS(SPELLS_MAGE, 8)] = 0;
    if (pl->ability[AB_INT].current < 18)
        pl->spells_per_level[SLOTS(SPELLS_MAGE, 9)] = 0;
}

/*
 * ComputeSpellSlots   [$4be54]
 * Spells per level of every class the character has: clerics (and
 * paladins from level 9) know all the cleric spells of the levels they
 * can cast; rangers from level 8 get druid and magic-user spells and know
 * the druid ones (the original tests the druid slots for the magic-user
 * spells too).  A readied item of effect $41 doubles the 5th level
 * magic-user spells.
 */
void ComputeSpellSlots(Player *pl)
{
    int8_t cls;
    uint8_t level, i, spell, sl;
    Item *it;

    SetMem(pl->spells_per_level, sizeof(pl->spells_per_level), 0);
    for (cls = 0; cls <= 7; cls++) {
        level = (uint8_t)ClassLevel(pl, cls);
        if (level > MAX_SPELL_LEVEL)
            level = MAX_SPELL_LEVEL;
        if (level == 0)
            continue;
        switch (cls) {
        case CL_CLERIC:
            ComputeClericSpells(pl);
            for (spell = 1; spell < SPELL_COUNT; spell++) {
                if (SpellTable[spell].spell_class == SPELLS_CLERIC &&
                    pl->spells_per_level[SLOTS(SPELLS_CLERIC, SpellTable[spell].spell_level)] != 0)
                    learn_spell(pl, spell);
            }
            break;
        case CL_PALADIN:
            if (level <= 8)
                break;
            for (i = 1; i <= 4; i++)
                pl->spells_per_level[SLOTS(SPELLS_CLERIC, i)] +=
                    progression(ClassSpellTable[CL_PALADIN], level, i);
            for (spell = 1; spell < SPELL_COUNT; spell++) {
                if (SpellTable[spell].spell_class == SPELLS_CLERIC &&
                    pl->spells_per_level[SLOTS(SPELLS_CLERIC, SpellTable[spell].spell_level)] != 0)
                    learn_spell(pl, spell);
            }
            break;
        case CL_RANGER:
            if (level > 7) {
                for (i = 1; i <= 4; i++)
                    pl->spells_per_level[SLOTS(SPELLS_DRUID, i)] +=
                        progression(ClassSpellTable[CL_RANGER], level, i);
                for (i = 5; i <= 8; i++)
                    pl->spells_per_level[SLOTS(SPELLS_MAGE, i - 4)] +=
                        progression(ClassSpellTable[CL_RANGER], level, i);
            }
            for (spell = 1; spell < SPELL_COUNT; spell++) {
                sl = SpellTable[spell].spell_level;
                if (((SpellTable[spell].spell_class == SPELLS_DRUID &&
                      pl->spells_per_level[SLOTS(SPELLS_DRUID, sl)] != 0) ||
                     (SpellTable[spell].spell_class == SPELLS_MAGE &&
                      pl->spells_per_level[SLOTS(SPELLS_MAGE, sl)] != 0)) &&
                    pl->spells_per_level[SLOTS(SPELLS_DRUID, sl)] != 0)
                    learn_spell(pl, spell);
            }
            break;
        case CL_MAGE:
            for (i = 1; i <= 9; i++) {
                pl->spells_per_level[SLOTS(SPELLS_MAGE, i)] +=
                    progression(ClassSpellTable[CL_MAGE], level, i);
                LimitSpellsByInt(pl);
            }
            break;
        }
    }
    for (it = pl->items; it != NULL; it = it->next) {
        if (it->spell_slot[3] == ITEM_DOUBLE_MAGE5 && it->readied)
            pl->spells_per_level[SLOTS(SPELLS_MAGE, 5)] += pl->spells_per_level[SLOTS(SPELLS_MAGE, 5)];
    }
}

/*
 * UpdateClassAbilities   [$4c210]
 * Recomputes what the classes give after a change of level or class.
 * Readied items the classes cannot use any more are put away (with the
 * character as CurrentPlayer for ToggleReadyItem).
 */
void UpdateClassAbilities(Player *pl)
{
    int8_t cls, slot;
    uint8_t level, capped, former;
    Item *it;
    Player *saved;

    pl->thac0_base = 0;
    for (cls = 0; cls < CLASS_COUNT; cls++) {
        level = (uint8_t)ClassLevel(pl, cls);
        capped = (level > MAX_THAC0_LEVEL) ? MAX_THAC0_LEVEL : level;
        if (ClassThac0Table[cls].level[capped] > pl->thac0_base)
            pl->thac0_base = ClassThac0Table[cls].level[capped];
        if (pl->highest_level < level)
            pl->highest_level = level;
        switch (cls) {
        case CL_KNIGHT:
        case CL_FIGHTER:
        case CL_PALADIN:
            if (level > 6)
                pl->attacks_base[0] = 3;
            if (level > 12)
                pl->attacks_base[0] = 4;
            break;
        case CL_RANGER:
            if (level > 7)
                pl->attacks_base[0] = 3;
            if (level > 14)
                pl->attacks_base[0] = 4;
            break;
        }
    }
    ComputeSpellSlots(pl);
    ComputeSavingThrows(pl);
    if (pl->level[CL_THIEF] != 0)
        ComputeThiefSkills(pl);

    pl->weapon_mask = 0;
    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (pl->level[cls] != 0 ||
            (pl->level_former[cls] != 0 && pl->level_former[cls] < pl->highest_level))
            pl->weapon_mask += ClassWeaponMasks[cls];
    }
    for (slot = 0; slot < READIED_SLOTS; slot++) {
        it = pl->readied[slot];
        if (it != NULL && (pl->weapon_mask & ItemTypes[it->type].class_mask) == 0 &&
            !it->cursed && it->readied) {
            saved = CurrentPlayer;
            CurrentPlayer = pl;
            ToggleReadyItem((Player *)pl->readied[slot]);
            CurrentPlayer = saved;
        }
    }

    /* the former class works again: its attacks and thief skills */
    if (FormerClassActive(pl)) {
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            former = pl->level_former[cls];
            switch (cls) {
            case CL_FIGHTER:
            case CL_PALADIN:
                if (former >= 13)
                    pl->attacks_base[0] = 4;
                else if (former >= 7)
                    pl->attacks_base[0] = 3;
                break;
            case CL_RANGER:
                if (former >= 15)
                    pl->attacks_base[0] = 4;
                else if (former >= 8)
                    pl->attacks_base[0] = 3;
                break;
            case CL_THIEF:
                if (former != 0)
                    ComputeThiefSkills(pl);
                break;
            }
        }
    }
}

/*
 * ComputeClericSpells   [$4c462]
 * Cleric spells per level (none when the class has no table), one more
 * first level spell for wisdom 13 and 14, second level for 15 and 16,
 * third for 17, fourth for 18; sixth and seventh level need wisdom 17
 * and 18.
 */
void ComputeClericSpells(Player *pl)
{
    uint8_t level, sl;
    uint8_t *slots = pl->spells_per_level;

    level = (uint8_t)ClassLevel(pl, CL_CLERIC);
    if (level == 0)
        return;
    if (level > MAX_SPELL_LEVEL)
        level = MAX_SPELL_LEVEL;
    for (sl = 1; sl <= 7; sl++) {
        if (ClassSpellTable[CL_CLERIC] == NO_SPELLS)
            slots[SLOTS(SPELLS_CLERIC, sl)] = 0;
        else
            slots[SLOTS(SPELLS_CLERIC, sl)] = progression(ClassSpellTable[CL_CLERIC], level, sl);
    }
    if (pl->ability[AB_WIS].current > 12 && slots[SLOTS(SPELLS_CLERIC, 1)] != 0)
        slots[SLOTS(SPELLS_CLERIC, 1)]++;
    if (pl->ability[AB_WIS].current > 13 && slots[SLOTS(SPELLS_CLERIC, 1)] != 0)
        slots[SLOTS(SPELLS_CLERIC, 1)]++;
    if (pl->ability[AB_WIS].current > 14 && slots[SLOTS(SPELLS_CLERIC, 2)] != 0)
        slots[SLOTS(SPELLS_CLERIC, 2)]++;
    if (pl->ability[AB_WIS].current > 15 && slots[SLOTS(SPELLS_CLERIC, 2)] != 0)
        slots[SLOTS(SPELLS_CLERIC, 2)]++;
    if (pl->ability[AB_WIS].current > 16 && slots[SLOTS(SPELLS_CLERIC, 3)] != 0)
        slots[SLOTS(SPELLS_CLERIC, 3)]++;
    if (pl->ability[AB_WIS].current > 17 && slots[SLOTS(SPELLS_CLERIC, 4)] != 0)
        slots[SLOTS(SPELLS_CLERIC, 4)]++;
    if (pl->ability[AB_WIS].current < 17)
        slots[SLOTS(SPELLS_CLERIC, 6)] = 0;
    if (pl->ability[AB_WIS].current < 18)
        slots[SLOTS(SPELLS_CLERIC, 7)] = 0;
}

/*
 * ComputeSavingThrows   [$4c584]
 * The best saving throw of the classes, per kind.  For the first kind a
 * readied item of passive effect 6 adds the constitution bonus (+1 to +5
 * for constitution 4..18), and constitution 19..25 adds +1 to +4; both
 * are added once per class the character has (sic).
 */
void ComputeSavingThrows(Player *pl)
{
    Item *it;
    int8_t con_item = 0;
    int8_t kind, cls;
    uint8_t level, capped;
    uint8_t *save;

    for (it = pl->items; it != NULL && !con_item; it = it->next) {
        if (it->spell_slot[3] > PASSIVE_EFFECT && it->readied)
            con_item = (it->spell_slot[3] & 0x7f) == EFFECT_CON_SAVES;
    }
    for (kind = 0; kind < SAVE_KINDS; kind++) {
        save = &pl->saving_throw[kind];
        *save = 20;
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            level = (uint8_t)ClassLevel(pl, cls);
            if (level == 0)
                continue;
            capped = (level > MAX_SAVE_LEVEL) ? MAX_SAVE_LEVEL : level;
            if (ClassSaveTable[cls].level[capped][kind] < *save)
                *save = ClassSaveTable[cls].level[capped][kind];
            if (kind == 0 && con_item) {
                switch (pl->ability[AB_CON].current) {
                case 4: case 5: case 6:
                    *save += 1;
                    break;
                case 7: case 8: case 9: case 10:
                    *save += 2;
                    break;
                case 11: case 12: case 13:
                    *save += 3;
                    break;
                case 14: case 15: case 16: case 17:
                    *save += 4;
                    break;
                case 18:
                    *save += 5;
                    break;
                }
            }
            if (kind == 0) {
                switch (pl->ability[AB_CON].current) {
                case 19: case 20:
                    *save += 1;
                    break;
                case 21: case 22:
                    *save += 2;
                    break;
                case 23: case 24:
                    *save += 3;
                    break;
                case 25:
                    *save += 4;
                    break;
                }
            }
        }
    }
}

/*
 * ComputeThiefSkills   [$4c7b6]
 * The eight thief skills of the thief level (up to 18) with the racial
 * adjustment (a negative adjustment larger than the skill gives 0) and,
 * for the first five, the dexterity adjustment.
 */
void ComputeThiefSkills(Player *pl)
{
    uint8_t level, skill;
    int8_t race_adjust;
    int16_t size_of_adjust;
    uint8_t base;

    level = (uint8_t)ClassLevel(pl, CL_THIEF);
    if (level > MAX_THIEF_LEVEL)
        level = MAX_THIEF_LEVEL;
    for (skill = 1; skill <= THIEF_SKILLS; skill++) {
        race_adjust = RaceThiefAdjust[(int8_t)pl->race].skill[skill - 1];
        size_of_adjust = Abs(race_adjust);
        base = ThiefSkillTable[level - 1].skill[skill - 1];
        if (size_of_adjust > base && race_adjust < 0) {
            pl->thief_skill[skill - 1] = 0;
        } else {
            pl->thief_skill[skill - 1] = base + race_adjust;
            if (skill < 6)
                pl->thief_skill[skill - 1] +=
                    DexThiefAdjust[pl->ability[AB_DEX].current - 9].skill[skill - 1];
        }
    }
}

/*
 * CanDualClassTo   [$4c92e]
 * A human can take up 'new_class' if it is not the class he has now (the
 * original compares with the class of the race's list at LoopCounter),
 * he has 15 or more in every ability his class requires, 17 or more in
 * those the new class requires, and his alignment suits the new class.
 */
int8_t CanDualClassTo(int16_t new_class, Player *pl)
{
    int8_t cls = (int8_t)new_class;
    int8_t current, ability;
    int8_t ok;
    uint8_t n;

    current = HumanCurrentClass(pl);
    ok = (uint8_t)current != RaceClassLists[(int8_t)pl->race].cls[LoopCounter - 1];
    for (ability = 0; ability <= 5; ability++) {
        if (ClassMinAbilities[HumanCurrentClass(pl)].ability[ability] >= 9 &&
            pl->ability[ability].base <= 14)
            break;
    }
    ok = ok && ability > 5;
    for (ability = 0; ability <= 5; ability++) {
        if (ClassMinAbilities[cls].ability[ability] >= 9 && pl->ability[ability].base <= 16)
            break;
    }
    ok = ok && ability > 5;
    for (n = 0; ClassAlignmentTable[cls].count > n && ClassAlignmentTable[cls].alignment[n] != pl->alignment; n++)
        ;
    ok = ok && ClassAlignmentTable[cls].count > n;
    return ok;
}

/*
 * DualClassMenu   [$4ca76]
 * A conscious human who never changed class picks a new class among
 * those of his race he qualifies for: he starts it at level 1 with no
 * experience, keeping the levels of the old class (which works again
 * once the new one goes beyond them).  Returns the new class, or $11.
 */
int8_t DualClassMenu(Player *pl)
{
    int8_t new_class;
    uint8_t cls;
    uint8_t former_level;

    if (CurrentPlayer->status != STATUS_OKAY) {
        ShowMessageLine((int32_t)MsgOnlyConsciousHumans, 4, 0);
        return CLASS_NONE;
    }
    if (!IsHuman(CurrentPlayer) || HumanFormerClass(CurrentPlayer) != CLASS_NONE) {
        ShowMessageLine((int32_t)FmtDualClassName, 4, 0, pl->name, MsgDualClassNotQualified);
        return CLASS_NONE;
    }

    /* the menu: a title line, then the classes he qualifies for */
    DualClassCount = RaceClassLists[(int8_t)pl->race].count;
    PoolAlloc((uint8_t *)&DualClassMenuList, sizeof(TextLine), TextListPool);
    DualClassLine = (TextLine *)DualClassMenuList;
    DualClassLine->next = NULL;
    DualClassLine->header = 1;
    strcpy(DualClassLine->text, MsgPickNewClass);
    DualClassEntries = 1;
    for (LoopCounter = 1; LoopCounter <= DualClassCount; LoopCounter++) {
        cls = RaceClassLists[(int8_t)pl->race].cls[LoopCounter - 1];
        if (CanDualClassTo((int8_t)cls, pl)) {
            PoolAlloc((uint8_t *)&DualClassLine->next, sizeof(TextLine), TextListPool);
            DualClassLine = DualClassLine->next;
            DualClassLine->next = NULL;
            DualClassLine->header = 0;
            strcpy(DualClassLine->text, ClassNames[(int8_t)cls]);
            DualClassEntries++;
        }
    }
    if (DualClassEntries == 1) {
        ShowMessageLine((int32_t)FmtDualClassName2, 4, 6, pl->name, MsgDualClassNotQualified2);
        MenuFree((uint8_t *)&DualClassMenuList);
        return CLASS_NONE;
    }

    DualClassLine = (TextLine *)DualClassMenuList;
    DualClassEntries = 0;
    DualClassFirst = 1;
    DualClassRedraw = 1;
    for (;;) {
        MenuInitEntries(1);
        DualClassChoice = ListMenu((int32_t)TextDualClassTitle, (int32_t)TextDualClassExit, 1, 2, 0x26,
                                   0x16, (Player *)DualClassMenuList, DualClassFirst, 0,
                                   (uint8_t *)&DualClassRedraw, (uint8_t *)&DualClassEntries,
                                   (uint8_t *)&DualClassLine);
        if ((SpecialChoiceFlag && DualClassChoice == KEY_ESC) || DualClassChoice == 1)
            return CLASS_NONE;
        if (DualClassChoice == 0)
            break;
    }

    /* the class picked */
    pl->experience = 0;
    pl->attacks_base[0] = 2;
    for (new_class = 0; new_class <= 6; new_class++) {
        if (StringsEqualNoCase((uint8_t *)ClassNames[new_class], (uint8_t *)DualClassLine->text))
            break;
    }
    MenuFree((uint8_t *)&DualClassMenuList);
    former_level = DualClassLevel(pl);
    pl->level_former[HumanCurrentClass(pl)] = former_level;
    pl->dual_class_level = pl->highest_level;
    pl->highest_level = 1;
    pl->level[HumanCurrentClass(pl)] = 0;
    pl->level[new_class] = 1;
    SetMem(pl->spells_per_level, sizeof(pl->spells_per_level), 0);
    ClearMem((int32_t)pl->level_max, sizeof(pl->level_max));
    ClearMem((int32_t)pl->memorized, sizeof(pl->memorized));
    switch (new_class) {
    case CL_CLERIC:
        pl->spells_per_level[SLOTS(SPELLS_CLERIC, 1)] = 1;
        break;
    case CL_MAGE:
        pl->spells_per_level[SLOTS(SPELLS_MAGE, 1)] = 1;
        pl->known_spells[1] |= BitMasks[MAGE_SPELLS_A];
        pl->known_spells[2] |= BitMasks[MAGE_SPELLS_B];
        pl->known_spells[1] |= BitMasks[MAGE_SPELLS_C];
        pl->known_spells[2] |= BitMasks[MAGE_SPELLS_D];
        break;
    }
    pl->char_class = new_class;
    ClearStatusLine();
    ShowMessageLine((int32_t)FmtDualClassBecomes, 10, 0, pl->name, MsgBecomesA, ClassNames[new_class]);
    SetMem(pl->memorized, sizeof(pl->memorized), 0);
    UpdateClassAbilities(pl);
    ComputeClericSpells(pl);
    LimitSpellsByInt(pl);
    ComputeSavingThrows(pl);
    ComputeThiefSkills(pl);
    for (DualClassItem = pl->items; DualClassItem != NULL; DualClassItem = DualClassItem->next) {
        if ((pl->weapon_mask & ItemTypes[DualClassItem->type].class_mask) == 0 &&
            !DualClassItem->cursed && DualClassItem->readied)
            ToggleReadyItem((Player *)DualClassItem);
    }
    RecalcStats(pl);
    return new_class;
}
