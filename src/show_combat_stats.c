/* show_combat_stats.c - module m30f18 ($30F18-$312D2) of the original program.
 *
 * Two parts of the character sheet: the money of the current character
 * and his combat values (hit points, armour class, encumbrance, THAC0,
 * movement, damage).  (The module starts with the last bytes of a string
 * of the previous one, $30F18.)
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char LabelHitPoints[];     /* $31284 */
extern __far char LabelArmorClass[];    /* $31290 */
extern __far char LabelEncumbrance[];   /* $3129C */
extern __far char LabelThac0[];         /* $312A8 */
extern __far char LabelMovement[];      /* $312B0 */
extern __far char FmtDamageDice[];      /* $312B9 "%dd%s": dice, sides */
extern __far char FmtPlusBonus[];       /* $312BF "%s+%s" */
extern __far char FmtMinusBonus[];      /* $312C5 "%s-%s" */
extern __far char LabelDamage[];        /* $312CB */

#define MoneyNames  CoinNames

#define THAC0_BASE  60                 /* Player.thac0 holds 60 - THAC0 */

/* the amount of one kind of money (0 platinum, 1 gems, 2 jewelry) */
static uint16_t money_amount(struct Player *pl, int8_t kind)
{
    switch (kind) {
    case 0:  return pl->platinum;
    case 1:  return pl->gems;
    default: return pl->jewelry;
    }
}

/*
 * ShowMoney   [$30f1c]
 * The kinds of money the character has, one per row from row 9, the
 * amount right-aligned at column 38.
 */
void ShowMoney(void)
{
    char text[41];
    int8_t kind;
    uint8_t row;

    ClearTextArea(20, 9, BOX_RIGHT, 15);
    row = 9;
    for (kind = 0; kind < COIN_KINDS; kind++) {
        if (money_amount(CurrentPlayer, kind) == 0)
            continue;
        strcpy(text, MoneyNames[kind]);
        PrintAt(20, row, COLOUR_NORMAL, 0, text);
        strcpy(text, WordToText(money_amount(CurrentPlayer, kind)));
        PrintAt(BOX_RIGHT - StrLength(text), row, COLOUR_NORMAL, 0, text);
        row++;
    }
}

/*
 * ShowCombatStats   [$30fe0]
 * The values are computed again first.  The armour class moves one column
 * to the left or right with the width of its value.
 */
void ShowCombatStats(void)
{
    struct Player *pl = CurrentPlayer;
    char text[41];
    char *sides;
    uint8_t ac_column;

    RecalcStats(pl);
    PrintAt(20, 3, COLOUR_WHITE, 0, LabelHitPoints);
    ClearTextArea(31, 3, 37, 3);
    PrintHitPoints(pl, 31, 3, 0, 1);

    PrintAt(1, 17, COLOUR_WHITE, 0, LabelArmorClass);
    if (pl->armor_class >= 1 && pl->armor_class <= 50)
        ac_column = 16;
    else if (pl->armor_class >= 51 && pl->armor_class <= 60)
        ac_column = 17;
    else if (pl->armor_class >= 61 && pl->armor_class <= 69)
        ac_column = 16;
    else
        ac_column = 15;
    ClearTextArea(15, 17, 17, 17);
    PrintArmorClass(pl, ac_column, 17);

    PrintAt(20, 17, COLOUR_WHITE, 0, LabelEncumbrance);
    strcpy(text, WordToText(pl->encumbrance));
    PadLeft(text, 5);
    PrintAt(33, 17, COLOUR_NORMAL, 0, text);

    PrintAt(1, 18, COLOUR_WHITE, 0, LabelThac0);
    IntToText(THAC0_BASE - pl->thac0, text);
    PadLeft(text, 2);
    PrintAt(16, 18, COLOUR_NORMAL, 0, text);

    PrintAt(20, 18, COLOUR_WHITE, 0, LabelMovement);
    ComputeMovement(pl);
    strcpy(text, ByteToText(pl->movement));
    PadLeft(text, 3);
    PrintAt(35, 18, COLOUR_NORMAL, 0, text);

    /* damage of the first attack: dice d sides +/- bonus */
    sides = ByteToText(pl->damage_sides[0]);
    strcpy(text, FormatText(FmtDamageDice, (uint16_t)pl->damage_dice[0], sides));
    if (pl->damage_bonus[0] > 0)
        strcpy(text, FormatText(FmtPlusBonus, text, ByteToText(pl->damage_bonus[0])));
    if (pl->damage_bonus[0] < 0)
        strcpy(text, FormatText(FmtMinusBonus, text,
                                        ByteToText(Abs(pl->damage_bonus[0]))));
    PrintAt(1, 19, COLOUR_WHITE, 0, LabelDamage);
    PadLeft(text, 7);
    /* the words after the text (format arguments, never used by a damage
     * text) are what the original leaves on its stack: the arguments of
     * PadLeft and of the PrintAt of the label */
    PrintAt(11, 19, COLOUR_NORMAL, 0, text, text, 7, 1, 19, COLOUR_WHITE, 0, LabelDamage);
}
