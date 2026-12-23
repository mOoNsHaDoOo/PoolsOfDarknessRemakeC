/* toggle_ready_item.c - module m31fb6 ($31FB6-$3237A) of the original program.
 *
 * The ready entry of the item screen: readies an item or puts it away (not if it
 * is cursed).  An item needs a free slot and free hands and must be usable
 * by the character's class.  Some magic items do something while they are
 * readied (bit 7 of the effect byte): their power is switched on and off.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_game.h"

/* ClassSpellTable (inventory_vars.h): the table of SpellSlotTable used
 * by each class (CL_*; $FF: no spells) */

/* messages of this module (code hunk) */
extern __far char MsgItemIsCursed[];     /* $322FC */
extern __far char MsgWrongClass[];       /* $32309 */
extern __far char FmtAlreadyUsing[];     /* $32315 */
extern __far char MsgHandsFull[];        /* $32326 */
extern __far char MsgWrongMagicalOrder[]; /* $3233B, never shown */
extern __far char MsgOnlyKender[];       /* $3234F, never shown */
extern __far char MsgThiefLevelTooLow[]; /* $32365, never shown */

#define MAGE_LEVEL_5        SLOTS(SPELLS_MAGE, 5)

/* why an item cannot be readied */
enum { READY_OK, READY_WRONG_CLASS, READY_SLOT_USED, READY_HANDS_FULL };

/*
 * ApplyItemSpecial   [$31fb6]
 * Switches the power of a readied item on (readying non zero) or off.
 */
void ApplyItemSpecial(struct Item *item, int16_t readying)
{
    struct Player *pl = CurrentPlayer;
    uint8_t level, count, i;
    uint8_t spell;

    count = 0;
    switch (item->spell_slot[3] & EFFECT_MASK) {
    case POWER_EFFECT:
        ItemPowerCall = 1;
        /* the item takes the place of the effect record */
        CallEffectHandler(item->spell_slot[2], pl, (struct Effect *)item, (int8_t)readying == 0);
        break;
    case POWER_WIZARDRY:
        if ((int8_t)readying) {
            pl->spells_per_level[MAGE_LEVEL_5] *= 2;
            break;
        }
        /* put away: the slots of the magic-user level come back, and the
         * 5th level spells memorized beyond them are forgotten */
        level = (uint8_t)ClassLevel(pl, CL_MAGE);
        pl->spells_per_level[MAGE_LEVEL_5] = 0;
        if (level > CLASS_LEVELS_MAX)
            level = CLASS_LEVELS_MAX;
        else if (level < 2)
            level = 2;
        pl->spells_per_level[MAGE_LEVEL_5] +=
            SpellSlotTable[ClassSpellTable[CL_MAGE]][level - 1].per_spell_level[4];
        count = 0;
        for (i = 0; i < MEMORIZED_SIZE; i++) {
            spell = pl->memorized[i];
            if (spell != 0 && SpellTable[spell].spell_class == SPELLS_MAGE &&
                SpellTable[spell].spell_level == 5) {
                count++;
                if (count > pl->spells_per_level[MAGE_LEVEL_5])
                    pl->memorized[i] = 0;
            }
        }
        break;
    case POWER_STR_18_100:
        RecomputeStat(pl, 0);
        break;
    case POWER_STR_GIANT:
        RecomputeStat(pl, 0);
        break;
    case POWER_HAMMER:
        if (!(int8_t)readying)
            RemoveEffect(pl, EF_CARRIES_SPIRITUAL_HAMMER, NULL);
        break;
    }
}

/*
 * ToggleReadyItem   [$3212a]
 * Readies the item, or puts it away.  The original also has messages for
 * a wrong order of magic, a kender-only item and too few thief levels (reasons
 * 4..6), but nothing gives those reasons.
 */
void ToggleReadyItem(struct Item *item)
{
    uint8_t passive = item->spell_slot[3] & EFFECT_PASSIVE;
    struct Player *pl = CurrentPlayer;
    uint8_t why;
    int8_t slot;

    if (item->readied) {
        if (item->cursed) {
            ShowStatus(MsgItemIsCursed);
        } else {
            item->readied = 0;
            if (passive)
                ApplyItemSpecial(item, 0);
        }
        return;
    }

    why = READY_OK;
    if ((int16_t)(pl->hands_used + ItemTypes[item->type].hands) > 2)
        why = READY_HANDS_FULL;
    slot = ItemTypes[item->type].slot;
    if ((uint8_t)slot < RD_RING1) {
        if (pl->readied[slot] != NULL)
            why = READY_SLOT_USED;
    } else if (slot == RD_RING1) {
        /* the second ring finger */
        if (pl->readied[RD_RING2] != NULL)
            why = READY_SLOT_USED;
    }
    if (item->type == IT_ARROWS && pl->readied[RD_ARROWS] != NULL) {
        why = READY_SLOT_USED;
        slot = RD_ARROWS;
    }
    if ((item->type == IT_BOLTS || item->type == IT_BOLTS_BLESSED) &&
        pl->readied[RD_BOLTS] != NULL) {
        why = READY_SLOT_USED;
        slot = RD_BOLTS;
    }
    if ((ItemTypes[item->type].class_mask & pl->weapon_mask) == 0)
        why = READY_WRONG_CLASS;

    switch (why) {
    case READY_OK:
        item->readied = 1;
        if (passive)
            ApplyItemSpecial(item, 1);
        break;
    case READY_WRONG_CLASS:
        ShowStatus(MsgWrongClass);
        break;
    case READY_SLOT_USED:
        PrintItemName((int16_t)(ADDR_TO_ULONG(pl) >> 16), (int16_t)ADDR_TO_ULONG(pl),
                      pl->readied[slot], 0, 0, 0, 0);
        ShowStatus(FormatText(FmtAlreadyUsing, pl->readied[slot]));
        break;
    case READY_HANDS_FULL:
        /* (not shown for a character the computer moves in combat) */
        if (GameMode != GM_COMBAT || !pl->auto_control)
            ShowStatus(MsgHandsFull);
        break;
    }
}
