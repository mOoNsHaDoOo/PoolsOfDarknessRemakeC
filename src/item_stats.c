/* item_stats.c - module m28748 ($28748-$28CBC) of the original program.
 *
 * What the readied items give a character: the weapon's to-hit and damage
 * figures, the movement allowed by the armour and by the weight carried,
 * the parts of the armour class given by shields, armour, rings and
 * bracers; and the name of an item as the item lists show it (only the
 * identified words, the plural ending, "*" when the party detects magic).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern char *ItemNameWords[];                /* $735AE words the item names are made of */
extern uint8_t ExploreFrameFlag;                  /* $77935 flag of the exploration frame */

/* strings of this module */
extern __far char MsgReadiedYes[];       /* $28C96 readied column: yes */
extern __far char MsgReadiedNo[];        /* $28C9C readied column: no */
extern __far char MsgMagicMark[];        /* $28CA2 mark of a magic item */
extern __far char MsgQuantitySpace[];    /* $28CA5 after the quantity */
extern __far char FmtItemCount[];        /* $28CA7 "%d" */
extern __far char FmtItemWord1[];        /* $28CAA "%s%s" */
extern __far char FmtItemWord2[];        /* $28CAF "%s%s" */
extern __far char MsgWordSpace1[];       /* $28CB4 after a word (singular) */
extern __far char MsgPluralSpace[];      /* $28CB6 plural ending, a space */
extern __far char MsgWordSpace2[];       /* $28CB9 after a word (no plural) */

/* ItemType.armor_class: bit 7 the item protects, bits 0-6 its armour value */
#define AC_PROTECTS         0x80
#define AC_VALUE_MASK       0x7f

/*
 * SetExploreFrameFlag   [$28748]
 * Sets ExploreFrameFlag (only the vault sets it, to 1; nothing reads it).
 */
void SetExploreFrameFlag(int16_t flag)
{
    ExploreFrameFlag = (uint8_t)flag;
}

/*
 * ApplyWeaponStats   [$28750]
 * THAC0 and damage of the first attack from the readied weapon: base
 * THAC0, dexterity for missile weapons, strength where it applies, the
 * magic bonus of the weapon plus that of its arrows or bolts; elves get
 * +1 to hit with bows and long/short swords (types $12, $13, $15-$1B).
 */
void ApplyWeaponStats(struct Player *pl)
{
    struct Item *weapon = pl->readied[RD_WEAPON];
    struct ItemType *kind;
    uint8_t type;
    int8_t bonus;

    if (weapon == NULL)
        return;
    type = weapon->type;
    kind = &ItemTypes[type];
    pl->thac0 = pl->thac0_base;
    if (kind->weapon_flags & WF_DEX_TO_HIT)
        pl->thac0 += DexterityMissileBonus(pl);
    pl->damage_bonus[0] = kind->damage_bonus;
    if (ItemTypes[type].weapon_flags & WF_STRENGTH) {
        pl->thac0 += StrengthHitBonus(pl);
        pl->damage_bonus[0] += StrengthDamageBonus(pl);
    }
    bonus = weapon->bonus;
    if ((ItemTypes[type].weapon_flags & WF_USES_BOLTS) && pl->readied[RD_BOLTS] != NULL)
        bonus += pl->readied[RD_BOLTS]->bonus;
    if ((ItemTypes[type].weapon_flags & WF_USES_ARROWS) && pl->readied[RD_ARROWS] != NULL)
        bonus += pl->readied[RD_ARROWS]->bonus;
    pl->damage_bonus[0] += bonus;
    /* elves: +1 with the bows and the long and short swords (the range
     * also takes the trident and the light crossbow) */
    if (pl->race == RACE_ELF &&
        ((weapon->type > IT_TWO_HANDED_SWORD && weapon->type < IT_SLING) ||
         weapon->type == IT_SHORT_SWORD || weapon->type == IT_LONG_SWORD))
        bonus++;
    pl->thac0 += bonus;
    pl->damage_dice[0] = ItemTypes[type].dice_count;
    pl->damage_sides[0] = ItemTypes[type].dice_sides;
}

/*
 * ApplyArmorMovement   [$2888c]
 * A readied body armour limits the movement by its weight: 6 from 400,
 * 9 from 151, otherwise the base movement; a magic armour gives 3 more
 * (up to 12).
 */
void ApplyArmorMovement(struct Player *pl, struct Item *it)
{
    if (ItemTypes[it->type].slot != RD_ARMOR)
        return;
    if (it->weight >= 400)
        pl->movement = 6;
    else if (it->weight >= 151)
        pl->movement = 9;
    else
        pl->movement = pl->movement_base;
    if (it->bonus != 0 && pl->movement < 10)
        pl->movement += 3;
}

/*
 * ApplyItemProtection   [$288f6]
 * Adds a readied item to the parts of the armour class (ac[], see
 * RecalcStats): a shield sets its part; an item with no armour value of
 * its own (rings, bracers, cloaks...) gives its magic bonus, the best ring
 * counting alone, and its saving throw bonus; an armour keeps the best
 * value worn and sets *magic_armor when it is a magic body armour.
 */
void ApplyItemProtection(struct Player *pl, struct Item *it, int8_t *ac, int8_t *magic_armor)
{
    uint8_t value, slot;

    value = ItemTypes[it->type].armor_class;
    if (!(value & AC_PROTECTS))
        return;
    value &= AC_VALUE_MASK;
    slot = ItemTypes[it->type].slot;
    if (slot == RD_SHIELD) {
        ac[ACP_SHIELD] = (int8_t)(value + it->bonus);
    } else if (value == 0) {
        if (slot == RD_RING1) {
            if (it->bonus > ac[ACP_RING])
                ac[ACP_RING] = it->bonus;
        } else if (slot == RD_CLOAK) {
            ac[ACP_CLOAK] = it->bonus;
        } else {
            ac[ACP_MAGIC] += it->bonus;
        }
        pl->save_bonus += it->save_bonus;
    } else if ((int16_t)(value + it->bonus) > ac[ACP_ARMOR]) {
        ac[ACP_ARMOR] = (int8_t)(value + it->bonus);
        if (it->bonus > 0 && slot == RD_ARMOR)
            *magic_armor = 1;
    }
}

/*
 * ApplyEncumbranceMovement   [$289d6]
 * The weight carried beyond the strength allowance limits the movement:
 * over 1024 to 3, over 768 to 6, over 512 to 9.
 */
void ApplyEncumbranceMovement(struct Player *pl)
{
    int16_t excess;
    uint8_t limit;

    excess = pl->encumbrance - StrengthWeightAllowance(pl);
    if (excess < 0)
        excess = 0;
    if (excess < 0 || excess > 0x400)
        limit = 3;
    else if (excess <= 0x200)
        limit = pl->movement;
    else if (excess <= 0x300)
        limit = 9;
    else
        limit = 6;
    if (limit < pl->movement)
        pl->movement = limit;
}

/*
 * PrintItemName   [$28a28]
 * Builds in it->name the name of the item as the lists show it, and
 * prints it at (column, row) when print is set.  With show_readied the
 * name starts with the readied column.  The words of the name are the
 * identified ones (bit 3-n of ident_flags clear), last word first; a
 * bundle of spell items shows its count as second word.  With more than
 * one piece the noun gets the plural ending, once: the only word known,
 * word 1 when word 3 is known too, word 1 of a bundle, word 2 when word 1
 * is not known, or word 3 of a few missile item types.
 * The caller passes a long first (two words) that is not used.
 */
void PrintItemName(int16_t unused_hi, int16_t unused_lo, struct Item *it, int16_t column,
                   int16_t row, int16_t show_readied, int16_t print)
{
    int8_t magic_seen, plural;
    struct Player *pl;
    struct Effect *effect;
    char count_text[41];
    uint8_t n, known;

    it->name[0] = '\0';
    if ((int8_t)show_readied) {
        if (it->readied)
            strcpy(it->name, MsgReadiedYes);
        else
            strcpy(it->name, MsgReadiedNo);
    }

    /* a party member detecting magic marks the magic and cursed items */
    magic_seen = 0;
    for (pl = PartyList; pl != NULL && !magic_seen; pl = pl->next) {
        if (FindEffect(pl, EF_DETECTING_MAGIC, &effect))
            magic_seen = 1;
    }
    if (magic_seen && (it->bonus > 0 || it->save_bonus > 0 || it->cursed))
        StrCat(it->name, MsgMagicMark);

    if (it->quantity > 0 && it->type != IT_BUNDLE) {
        StrCat(it->name, ByteToText(it->quantity));
        StrCat(it->name, MsgQuantitySpace);
    }

    /* bit n-1 of known: word n is present and identified */
    known = 0;
    for (n = 1; n <= 3; n++) {
        if (it->name_word[n - 1] != 0 && !((it->ident_flags >> (3 - n)) & 1))
            known += 1 << (n - 1);
    }

    plural = 0;
    for (n = 3; n >= 1; n--) {
        if (!((known >> (n - 1)) & 1))
            continue;
        if (it->type == IT_BUNDLE && n == 2) {
            strcpy(count_text, FormatText(FmtItemCount, (uint16_t)it->quantity));
            strcpy(it->name, FormatText(FmtItemWord1, it->name, count_text));
        } else {
            strcpy(it->name, FormatText(FmtItemWord2, it->name,
                                                ItemNameWords[it->name_word[n - 1]]));
        }
        if (it->quantity < 2 || plural) {
            StrCat(it->name, MsgWordSpace1);
        } else if ((1 << (n - 1)) == known ||
                   (n == 1 && known > 4) ||
                   (n == 1 && it->type == IT_BUNDLE) ||
                   (n == 2 && !IsOdd(known)) ||
                   (n == 3 && (it->type == 0x37 || it->type == IT_ARROWS || it->type == IT_DART ||
                               it->type == IT_JAVELIN || it->type == IT_BOLTS) &&
                    it->name_word[2] != 0x5d)) {
            StrCat(it->name, MsgPluralSpace);
            plural = 1;
        } else {
            StrCat(it->name, MsgWordSpace2);
        }
    }

    if ((int8_t)print)
        PrintAt((uint8_t)column, (uint8_t)row, COLOUR_NORMAL, 0, it->name);
}
