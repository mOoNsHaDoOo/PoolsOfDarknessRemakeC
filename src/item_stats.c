/* item_stats.c - module m28748 ($28748-$28CBC) of the original program.
 *
 * What the readied items give a character: the weapon's to-hit and damage
 * figures, the movement allowed by the armour and by the weight carried,
 * the parts of the armour class given by shields, armour, rings and
 * bracers; and the name of an item as the item lists show it (only the
 * identified words, "s" for the plural, "*" when the party detects magic).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct ItemType *ItemTypes;       /* $76968 table of the item types */
extern char *ItemNameWords[];                /* $735AE words the item names are made of */
extern uint8_t ExploreFrameFlag;                  /* $77935 flag of the exploration frame */

/* strings of this module */
extern __far char MsgReadiedYes[];       /* $28C96 column "readied: yes" */
extern __far char MsgReadiedNo[];        /* $28C9C column "readied: no" */
extern __far char MsgMagicMark[];        /* $28CA2 mark of a magic item */
extern __far char MsgQuantitySpace[];    /* $28CA5 after the quantity */
extern __far char FmtItemCount[];        /* $28CA7 "%d" */
extern __far char FmtItemWord1[];        /* $28CAA "%s%s" */
extern __far char FmtItemWord2[];        /* $28CAF "%s%s" */
extern __far char MsgWordSpace1[];       /* $28CB4 after a word (singular) */
extern __far char MsgPluralSpace[];      /* $28CB6 "s" and a space */
extern __far char MsgWordSpace2[];       /* $28CB9 after a word (no plural) */

/* ItemType.weapon_flags */
#define WF_USES_ARROWS      0x01    /* ammunition: readied[RD_ARROWS] */
#define WF_DEX_TO_HIT       0x02    /* missile: dexterity bonus to hit */
#define WF_STRENGTH         0x04    /* strength bonuses apply */
#define WF_USES_BOLTS       0x80    /* ammunition: readied[RD_BOLTS] */

/* Player.readied slots used here */
#define RD_WEAPON           0
#define RD_ARROWS           11
#define RD_BOLTS            12

/* ItemType.slot values used here */
#define SLOT_SHIELD         1
#define SLOT_ARMOR          2
#define SLOT_BRACERS        7
#define SLOT_RING           9

/* ItemType.armor_class: bit 7 the item protects, bits 0-6 its armour value */
#define AC_PROTECTS         0x80
#define AC_VALUE_MASK       0x7f

/* indexes of the armour class parts summed by RecalcStats */
#define ACP_SHIELD          1
#define ACP_MAGIC           2
#define ACP_RING            3
#define ACP_BRACERS         4
#define ACP_ARMOR           5

/* item types named here */
#define IT_SPELL_HOLDER     0x49    /* 'I': a bundle of spell items (quantity is a count) */
#define RACE_ELF            0

/*
 * SetExploreFrameFlag   [$28748]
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
    if (pl->race == RACE_ELF &&
        ((weapon->type > 0x14 && weapon->type < 0x1c) || weapon->type == 0x13 ||
         weapon->type == 0x12))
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
    if (ItemTypes[it->type].slot != SLOT_ARMOR)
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
    if (slot == SLOT_SHIELD) {
        ac[ACP_SHIELD] = (int8_t)(value + it->bonus);
    } else if (value == 0) {
        if (slot == SLOT_RING) {
            if (it->bonus > ac[ACP_RING])
                ac[ACP_RING] = it->bonus;
        } else if (slot == SLOT_BRACERS) {
            ac[ACP_BRACERS] = it->bonus;
        } else {
            ac[ACP_MAGIC] += it->bonus;
        }
        pl->save_bonus += it->save_bonus;
    } else if ((int16_t)(value + it->bonus) > ac[ACP_ARMOR]) {
        ac[ACP_ARMOR] = (int8_t)(value + it->bonus);
        if (it->bonus > 0 && slot == SLOT_ARMOR)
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
 * name starts with the "readied" column.  The words of the name are the
 * identified ones (bit 3-n of ident_flags clear), last word first; a
 * bundle of spell items shows its count as second word.  With more than
 * one piece the noun gets an "s": the only word, the first word of a name
 * with the third, the count word, the second word without the first, or
 * the third word of a few item types.
 * The caller passes a long first (two words) that is not used.
 */
void PrintItemName(int16_t unused_hi, int16_t unused_lo, struct Item *it, int16_t column, int16_t row,
                   int16_t show_readied, int16_t print)
{
    int8_t magic_seen, plural;
    struct Player *pl;
    struct Effect *effect;
    char count[41];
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
        if (FindEffect(pl, EF_DETECTING_MAGIC, (uint8_t *)&effect))
            magic_seen = 1;
    }
    if (magic_seen && (it->bonus > 0 || it->save_bonus > 0 || it->cursed))
        StrCat((int32_t)it->name, (int32_t)MsgMagicMark);

    if (it->quantity > 0 && it->type != IT_SPELL_HOLDER) {
        StrCat((int32_t)it->name, ByteToText(it->quantity));
        StrCat((int32_t)it->name, (int32_t)MsgQuantitySpace);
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
        if (it->type == IT_SPELL_HOLDER && n == 2) {
            strcpy(count, (char *)FormatText((int32_t)FmtItemCount, (uint16_t)it->quantity));
            strcpy(it->name, (char *)FormatText((int32_t)FmtItemWord1, it->name, count));
        } else {
            strcpy(it->name, (char *)FormatText((int32_t)FmtItemWord2, it->name,
                                                ItemNameWords[it->name_word[n - 1]]));
        }
        if (it->quantity < 2 || plural) {
            StrCat((int32_t)it->name, (int32_t)MsgWordSpace1);
        } else if ((1 << (n - 1)) == known ||
                   (n == 1 && known > 4) ||
                   (n == 1 && it->type == IT_SPELL_HOLDER) ||
                   (n == 2 && !IsOdd(known)) ||
                   (n == 3 && (it->type == 0x37 || it->type == 0x1e || it->type == 5 ||
                               it->type == 7 || it->type == 0xc) &&
                    it->name_word[2] != 0x5d)) {
            StrCat((int32_t)it->name, (int32_t)MsgPluralSpace);
            plural = 1;
        } else {
            StrCat((int32_t)it->name, (int32_t)MsgWordSpace2);
        }
    }

    if ((int8_t)print)
        PrintAt((uint8_t)column, (uint8_t)row, 10, 0, (int32_t)it->name);
}
