/* spell_targets.c - module m45728 ($45728-$46142) of the original program.
 *
 * Lists of spells for the menus (memorized, known, learnable, on scrolls
 * and wands), range and duration of a spell, applying a spell to its
 * targets and choosing the targets outside combat.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define SPELL_SELECTED   0x80
#define SPELL_ID_MASK    0x7f
#define MEMORIZED_SIZE   0x8d
#define LAST_SPELL       0x7e
#define ITEM_CONTAINER   'I'
#define SLOT_WAND        0x0c   /* ItemType.slot of wands and staves */
#define MAX_ITEM_SPELLS  0x33   /* entries of SpellMenuItems */
#define RANGE_TOUCH      0xff   /* SpellInfo.range_base of the touch spells */

/* the character knows spell n */
#define KNOWS(pl, n)  ((int8_t)(pl)->known_spells[((n) - 1) >> 3] & BitMasks[((n) - 1) & 7])

extern struct TextLine *SpellMenuList;   /* $77B7C lines of the spell menu */
extern uint8_t SpellMenuIds[];             /* $77B80 spell of each line */
extern struct Item *SpellMenuItems[];    /* $77C14 item holding each spell */
extern uint8_t ItemSpellCount;             /* $77D77 entries of SpellMenuItems */
extern struct ItemType *ItemTypes;       /* $76968 */
extern struct Item *ScrollBeingRead;
#define SpellItem  ScrollBeingRead             /* $77A3E item whose spells are listed / used */
extern struct Player *LastTradePartner;
#define LastSpellTarget  LastTradePartner       /* $77A6E target chosen last time */
/* $72FE6 header line of each spell level, 41 characters each (a table of
 * strings: a struct of 41 bytes would be padded to 42 by SAS/C) */
extern char SpellLevelHeaders[][41];
extern uint8_t SpellFromItem;              /* $779BE the spell comes from an item */
extern uint16_t DamageType;
extern uint8_t SpellTargetCount;
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */

extern __far char MsgCastOnWhom[];       /* $4612E */

/* AttackRoll(attacker, defender, armour class): the generated prototype
 * splits the defender pointer into two words */
#define ATTACK_ROLL(att, def, ac) \
    AttackRoll((att), (int16_t)((uint32_t)(def) >> 16), (int16_t)(uint32_t)(def), (ac))

/* kinds of list for BuildSpellList */
enum { LIST_MEMORIZED, LIST_KNOWN, LIST_ITEM, LIST_SCROLLS, LIST_LEARNABLE,
       LIST_SELECTED, LIST_SCROLLS_SELECTED, LIST_CONTAINER };

/*
 * AddItemSpells   [$45728]
 * Adds the spells of SpellItem to the menu (only those selected for
 * scribing when selected_only), unless skip_wands and it is a wand.
 * Reading magic, or a cleric with a wand, identifies the item first; the
 * spells of an unidentified item are not listed.
 */
void AddItemSpells(int16_t selected_only, int16_t skip_wands)
{
    struct Effect *found;
    uint8_t slot, entry;

    if ((int8_t)skip_wands && ItemTypes[SpellItem->type].slot == SLOT_WAND)
        return;
    if (FindEffect(CurrentPlayer, EF_READING_MAGIC, (uint8_t *)&found) ||
        ((uint8_t)ClassLevel(CurrentPlayer, CL_CLERIC) != 0 &&
         ItemTypes[SpellItem->type].slot == SLOT_WAND))
        SpellItem->ident_flags &= 0xf8;
    if (SpellItem->ident_flags & 7)
        return;
    for (slot = 1; slot <= 3; slot++) {
        entry = SpellItem->spell_slot[slot];
        if ((int8_t)selected_only ? entry > SPELL_SELECTED : entry != 0) {
            if (CanUseSpellClass(CurrentPlayer, SpellItem->spell_slot[slot], 1)) {
                AddSpellMenuEntry(SpellItem->spell_slot[slot]);
                SpellMenuItems[ItemSpellCount] = SpellItem;
                ItemSpellCount++;
            }
        }
    }
}

static void clear_item_spells(void)
{
    int16_t i;

    for (i = 0; i < MAX_ITEM_SPELLS; i++)
        SpellMenuItems[i] = NULL;
    ItemSpellCount = 0;
}

/*
 * GatherItemSpells   [$45842]
 * The spells of the items inside the container SpellItem.
 */
void GatherItemSpells(int16_t selected_only)
{
    clear_item_spells();
    for (SpellItem = SpellItem->contents; SpellItem != NULL; SpellItem = SpellItem->contents)
        AddItemSpells((int8_t)selected_only, 0);
}

/*
 * CollectItemSpells   [$45896]
 * The spells of every spell item the current character carries.
 */
void CollectItemSpells(int16_t selected_only, int16_t skip_wands)
{
    struct Item *container;

    clear_item_spells();
    for (SpellItem = CurrentPlayer->items; SpellItem != NULL; SpellItem = SpellItem->next) {
        if (!ItemHoldsSpells(SpellItem))
            continue;
        if (SpellItem->type == ITEM_CONTAINER) {
            container = SpellItem;
            for (SpellItem = SpellItem->contents; SpellItem != NULL;
                 SpellItem = SpellItem->contents)
                AddItemSpells((int8_t)selected_only, (int8_t)skip_wands);
            SpellItem = container;
        } else {
            AddItemSpells((int8_t)selected_only, (int8_t)skip_wands);
        }
    }
}

/* puts a header line before the spells of each level */
static void add_level_headers(void)
{
    struct TextLine *line, *added;
    uint16_t i = 0;
    uint8_t level, prev_level;

    level = SpellTable[SpellMenuIds[i]].spell_level;
    PoolAlloc((uint8_t *)&added, sizeof(struct TextLine), TextListPool);
    added->next = SpellMenuList;
    SpellMenuList = added;
    strcpy(SpellMenuList->text, SpellLevelHeaders[SpellTable[SpellMenuIds[i]].spell_level]);
    SpellMenuList->header = 1;
    line = SpellMenuList;
    do {
        prev_level = level;
        if (SpellMenuIds[i] != 0)
            level = SpellTable[SpellMenuIds[i]].spell_level;
        if (prev_level < level) {
            PoolAlloc((uint8_t *)&added, sizeof(struct TextLine), TextListPool);
            added->next = line->next;
            line->next = added;
            line = line->next;
            strcpy(line->text, SpellLevelHeaders[level]);
            line->header = 1;
        }
        i++;
        line = line->next;
    } while (line != NULL);
}

/*
 * BuildSpellList   [$45944]
 * Builds SpellMenuList for the current character: 0 memorized spells,
 * 1 known spells that can be memorized, 2 the spells of SpellItem, 3 those
 * of all his scrolls, 4 magic-user spells he could learn, 5 spells
 * selected for memorizing, 6 scroll spells selected for scribing, 7 the
 * spells inside the container SpellItem.  Sorted lists (0, 1, 4, 5) get
 * a header line per level.  True when the list is not empty.
 */
int8_t BuildSpellList(int16_t kind)
{
    struct Player *pl = CurrentPlayer;
    uint16_t i;
    uint8_t n, entry;
    int8_t sorted = 1;
    int8_t found = 0;

    SpellMenuList = NULL;
    ClearMem((int32_t)SpellMenuIds, 0x93);
    switch ((uint8_t)kind) {
    case LIST_MEMORIZED:
        for (i = 0; i < MEMORIZED_SIZE; i++) {
            if (pl->memorized[i] != 0 &&
                CanUseSpellClass(pl, pl->memorized[i] & SPELL_ID_MASK, 0) &&
                pl->memorized[i] < SPELL_SELECTED)
                InsertSpellEntry(pl->memorized[i]);
        }
        break;
    case LIST_SELECTED:
        for (i = 0; i < MEMORIZED_SIZE; i++) {
            if ((pl->memorized[i] & SPELL_SELECTED) &&
                CanUseSpellClass(pl, pl->memorized[i] & SPELL_ID_MASK, 0))
                InsertSpellEntry(pl->memorized[i]);
        }
        break;
    case LIST_KNOWN:
        for (i = 1; i <= LAST_SPELL; i++) {
            if (KNOWS(pl, i) &&
                pl->spells_per_level[(int8_t)SpellTable[i].spell_class * 9 +
                                     (SpellTable[i].spell_level - 1)] != 0 &&
                CanUseSpellClass(pl, i, 0))
                InsertSpellEntry(i);
        }
        break;
    case LIST_LEARNABLE:
        for (n = 1; n <= LAST_SPELL; n++) {
            entry = SpellTable[n].spell_level;
            if (pl->spells_per_level[SLOTS(SPELLS_MAGE, entry)] != 0 &&
                SpellTable[n].spell_class == SPELLS_MAGE &&
                !((int8_t)pl->known_spells[(n - 1) / 8] & BitMasks[(n - 1) % 8]))
                InsertSpellEntry(n);
        }
        break;
    case LIST_ITEM:
        ItemSpellCount = 0;
        AddItemSpells(0, 0);
        sorted = 0;
        break;
    case LIST_SCROLLS:
        CollectItemSpells(0, 1);
        sorted = 0;
        break;
    case LIST_SCROLLS_SELECTED:
        CollectItemSpells(1, 1);
        sorted = 0;
        break;
    case LIST_CONTAINER:
        GatherItemSpells(0);
        sorted = 0;
        break;
    }
    if (SpellMenuList != NULL) {
        if (sorted)
            add_level_headers();
        found = 1;
    }
    return found;
}

/*
 * SpellRange   [$45cf0]
 * Range in squares: base + per level x caster level (level 6 for a spell
 * from an item); a quarter for spell $7D; 1 for touch spells and for a
 * targeted spell of range 0.
 */
int8_t SpellRange(int16_t spell)
{
    struct SpellInfo *si = &SpellTable[(uint8_t)spell];
    uint8_t range;
    uint8_t level;

    if (!SpellFromItem) {
        level = (uint8_t)SpellCasterLevel((uint8_t)spell, 0);
        range = (uint8_t)(si->range_base + level * si->range_per_level);
    } else {
        range = (uint8_t)(si->range_base + si->range_per_level * 6);
    }
    if ((uint8_t)spell == 0x7d)
        range /= 4;
    if (range == 0 && si->targeting != 0)
        range = 1;
    if (range == RANGE_TOUCH)
        range = 1;
    return (int8_t)range;
}

/*
 * SpellDuration   [$45db4]
 * Duration in rounds: base + per level x caster level, except for a few
 * spells with a fixed or rolled duration.
 */
int16_t SpellDuration(int16_t spell)
{
    struct SpellInfo *si;
    uint8_t level;

    switch ((uint8_t)spell) {
    case 0x1a:
        return 0xec4;
    case 0x79:
        return RollDice(1, 4) + 1;
    case 0x7a:
        return 0x5a0;
    case 0x7f:
    case 0x82:
        return RollDice(5, 4);
    case 0x80:
        return RollDice(1, 4) * 10 + 40;
    default:
        level = (uint8_t)SpellCasterLevel((uint8_t)spell, 0);
        si = &SpellTable[(uint8_t)spell];
        return (int16_t)(level * si->duration_per_level + si->duration_base);
    }
}

/*
 * ApplySpellToTargets   [$45e88]
 * Damage and effect of the spell on every target: damage (if any, with
 * DamageType) halved or avoided by a saving throw when the spell allows
 * one; the spell's effect for its duration with level (the caster's when
 * 0) and param as parameters.  A touch spell (the spell being cast)
 * needs an attack roll; a miss cancels the damage, for the following
 * targets too (sic), and counts as a saving throw.
 */
void ApplySpellToTargets(int16_t spell, int16_t level, int16_t param, int16_t damage, int16_t damage_type,
                         int32_t text)
{
    struct SpellInfo *si = &SpellTable[(uint8_t)spell];
    uint8_t dmg = (uint8_t)damage;
    uint8_t lvl;
    uint8_t i;
    int8_t saved;
    int16_t duration;

    DamageType = dmg ? damage_type : 0;
    if (SpellTargetCount == 0)
        return;
    lvl = (uint8_t)level ? (uint8_t)level : (uint8_t)SpellCasterLevel((uint8_t)spell, 1);
    for (i = 1; i <= SpellTargetCount; i++) {
        if (SpellTargets[i] == NULL)
            continue;
        if (si->save_kind == 0)
            saved = 0;
        else
            saved = SavingThrow(SpellTargets[i], (int8_t)si->save_type, 0);
        if (SpellTable[CastingSpell].range_base == RANGE_TOUCH) {
            RecalcStats(SpellTargets[i]);
            TriggerEvent(11, (uint8_t *)&SpellTargets[i]);
            if (!ATTACK_ROLL(CurrentPlayer, SpellTargets[i], SpellTargets[i]->armor_class)) {
                dmg = 0;
                saved = 1;
            }
        }
        if (dmg != 0)
            DamagePlayer(SpellTargets[i], dmg, (int8_t)si->save_kind, saved);
        if (si->effect != 0) {
            duration = SpellDuration((uint8_t)spell);
            ApplySpellEffect(SpellTargets[i], si->effect, duration, lvl, (int8_t)param,
                             (int8_t)si->save_kind, saved, (uint8_t *)text);
        }
    }
    DamageType = 0;
}

/*
 * ChooseSpellTargets   [$46052]
 * Targets of a spell cast outside combat (SpellInfo.target_choice): 1 the
 * caster, 2 a party member chosen by the player, 3 the whole party.
 * *ok is cleared when there is no target.
 */
void ChooseSpellTargets(int16_t spell, int16_t unused, uint8_t *ok)
{
    FirstSpellTarget = CurrentPlayer;
    SpellTargetCount = 1;
    *ok = 1;
    switch ((int8_t)SpellTable[(uint8_t)spell].target_choice) {
    case 1:
        break;
    case 2:
        RedrawScreen();
        if (LastSpellTarget != NULL)
            FirstSpellTarget = LastSpellTarget;
        ChooseCharacter((int32_t)MsgCastOnWhom, 1, 1, (uint8_t *)&FirstSpellTarget);
        LastSpellTarget = FirstSpellTarget;
        if (FirstSpellTarget == NULL) {
            SpellTargetCount = 0;
            *ok = 0;
        }
        break;
    case 3:
        SpellTargets[SpellTargetCount] = PartyList;
        while (SpellTargets[SpellTargetCount]->next != NULL) {
            SpellTargets[SpellTargetCount + 1] = SpellTargets[SpellTargetCount]->next;
            SpellTargetCount++;
        }
        break;
    default:
        *ok = 0;
        break;
    }
}
