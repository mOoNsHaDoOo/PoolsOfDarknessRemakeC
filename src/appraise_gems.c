/* appraise_gems.c - module m3c0d2 ($3C0D2-$3C81C) of the original program.
 *
 * Whether the treasure has money or items, and the "Appraise" command:
 * a gem or a piece of jewelry is valued at random, then sold (its value
 * in platinum) or kept as an item worth twice as much.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

/* SAS/C built-in: reads a register (dos.h) */
extern long __builtin_getreg(int);
#define REG_D2  2

extern uint32_t PooledMoney[3];         /* $76C40 coins in the pool, per type */
extern struct Item *TreasureItems;      /* items of the treasure */
extern char *TextGemsLabel;             /* "gems: " */
extern char *TextJewelryLabel;          /* "jewelry: " */
extern char *TextFineCollection;        /* you have a fine collection of... */
extern char *TextGemValued;             /* the gem is valued at */
extern char *TextJewelValued;           /* the jewel is valued at */
extern char *AppraiseTitle;             /* title "Appraise" */
extern uint8_t *AppraiseMenuText;       /* menu: gems, jewelry, exit */
extern uint8_t *SellKeepMenuText;       /* menu: sell, keep */
extern __far char MsgNoGemsOrJewelry[]; /* $3C7DA */
extern __far char FmtGemsLine[];        /* $3C7ED "%s%s" */
extern __far char FmtJewelryLine[];     /* $3C7F2 "%s%s" */
extern __far char FmtGemValue[];        /* $3C7F7 "%s%s%s" */
extern __far char TextPlatinumDot[];    /* $3C7FE " platinum." */
extern __far char FmtJewelValue[];      /* $3C809 "%s%s%s" */
extern __far char TextPlatinumDot2[];   /* $3C810 " platinum." */

enum { APPRAISE_GEM, APPRAISE_JEWELRY, APPRAISE_EXIT };
enum { SELL, KEEP };

#define ITEM_GEM           0x2f         /* Item.type of a gem or a jewel kept */
#define NAME_WORD_GEM      0x7a
#define NAME_WORD_JEWELRY  0x7b
#define MAX_ITEMS          16

/*
 * TreasureAvailable   [$3c0d2]
 * *money: the pool has coins; *items: the treasure has items.
 */
void TreasureAvailable(uint8_t *money, uint8_t *items)
{
    int8_t type;

    *money = 0;
    *items = 0;
    for (type = 0; type < 3; type++) {
        if (PooledMoney[type] != 0)
            *money = 1;
    }
    if (TreasureItems != NULL)
        *items = 1;
}

/* AppraiseGems [$3c114] stays in assembler: the test compares the stack words after the
 * arguments of the variadic PrintAt, i.e. the arguments of the earlier
 * calls left on the stack, and SAS/C reuses those slots differently
 * The C below is equivalent and documents it; enable it once the
 * test can compare it. */
#if 0
/* value in platinum of a gem: 1d100 on the table */
static int16_t gem_value(uint8_t roll, int16_t value)
{
    if (roll == 0 || roll > 100)
        return value;               /* not on the table: unchanged */
    if (roll <= 25) return 5;
    if (roll <= 50) return 25;
    if (roll <= 70) return 50;
    if (roll <= 90) return 250;
    if (roll <= 99) return 500;
    return 2500;
}

/* value of a piece of jewelry: 1d100 picks a range */
static int16_t jewel_value(uint8_t roll, int16_t value)
{
    if (roll == 0 || roll > 100)
        return value;               /* not on the table: unchanged */
    if (roll <= 10) return Random(450) + 50;
    if (roll <= 20) return Random(500) + 100;
    if (roll <= 40) return Random(750) + 150;
    if (roll <= 50) return Random(1500) + 250;
    if (roll <= 70) return Random(2500) + 500;
    if (roll <= 90) return Random(3000) + 1000;
    return Random(5000) + 1000;
}

/* "Sell" or "Keep": keep only when the character can carry one more
 * thing and has room for another item */
static int8_t ask_sell_or_keep(int8_t *cannot_keep)
{
    uint32_t room;
    int8_t answer;

    SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
    MenuEntries[0] = SELL;
    if (!WouldBeOverloaded(CurrentPlayer, 1, &room) && CurrentPlayer->item_count < MAX_ITEMS) {
        MenuEntries[2] = KEEP;
        *cannot_keep = 0;
    } else {
        *cannot_keep = 1;
    }
    answer = ChooseMenu((int32_t)EmptyTextPtr, SellKeepMenuText, 0, 0);
    ClearStatusLine();
    return answer;
}

/* a new item for the gem or jewel kept, worth twice its value */
static struct Item *new_gem_item(uint8_t name_word, int16_t value)
{
    struct Item *it = (struct Item *)NewItem();

    SetMem((uint8_t *)it, sizeof(struct Item), 0);
    it->next = NULL;
    it->readied = 0;
    it->name_word[2] = name_word;
    it->name_word[1] = 0;
    it->name_word[0] = 0;
    it->type = ITEM_GEM;
    it->value = value * 2;
    it->weight = 1;
    it->ident_flags = 0;
    return it;
}

/*
 * AppraiseGems (kept in assembler)   [$3c114]
 * *acted is set when the character has gems or jewelry to appraise.
 * The menu comes back until "Exit" or nothing is left.  A value not on
 * the table (a roll outside 1..100, impossible) would keep the previous
 * one; the first time that is whatever the caller left in register D2
 * (sic: the original never sets it).
 */
void AppraiseGems(uint8_t *acted)
{
    int16_t value = (int16_t)__builtin_getreg(REG_D2);   /* sic: undefined */
    char gems_text[41], jewelry_text[41];
    uint8_t count;
    int8_t choice, cannot_keep, done;
    struct Item *it, *last;

    *acted = 1;
    if (CurrentPlayer->gems == 0 && CurrentPlayer->jewelry == 0) {
        ShowStatus((int32_t)MsgNoGemsOrJewelry);
        *acted = 0;
        return;
    }

    do {
        if (CurrentPlayer->gems == 0 && CurrentPlayer->jewelry == 0) {
            done = 1;
            continue;
        }
        done = 0;
        IntToText(CurrentPlayer->gems, (int32_t)gems_text);
        IntToText(CurrentPlayer->jewelry, (int32_t)jewelry_text);
        strcpy(gems_text, (char *)FormatText((int32_t)FmtGemsLine, TextGemsLabel, gems_text));
        strcpy(jewelry_text, (char *)FormatText((int32_t)FmtJewelryLine, TextJewelryLabel, jewelry_text));
        DrawPlainFrame();
        PrintPlayerName(CurrentPlayer, 1, 1, 0);
        PrintAt(1, 7, 15, 0, (int32_t)TextFineCollection);
        PrintAt(1, 9, 15, 0, (int32_t)gems_text);
        PrintAt(1, 10, 15, 0, (int32_t)jewelry_text);

        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        count = 0;
        if (CurrentPlayer->gems != 0)
            MenuAddEntry(APPRAISE_GEM, &count);
        if (CurrentPlayer->jewelry != 0)
            MenuAddEntry(APPRAISE_JEWELRY, &count);
        MenuAddEntry(APPRAISE_EXIT, &count);
        choice = ChooseMenu((int32_t)AppraiseTitle, AppraiseMenuText, 1, 0);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = APPRAISE_EXIT;

        switch ((uint8_t)choice) {
        case APPRAISE_GEM:
            if (CurrentPlayer->gems == 0)
                break;
            CurrentPlayer->gems--;
            value = gem_value((uint8_t)RollDice(1, 100), value);
            IntToText(value, (int32_t)gems_text);
            strcpy(gems_text, (char *)FormatText((int32_t)FmtGemValue, TextGemValued, gems_text,
                                                 TextPlatinumDot));
            PrintAt(1, 12, 15, 0, (int32_t)gems_text);
            if (ask_sell_or_keep(&cannot_keep) != KEEP || cannot_keep) {
                AddPlatinum(value);
            } else {
                it = new_gem_item(NAME_WORD_GEM, value);
                last = CurrentPlayer->items;
                if (last == NULL) {
                    CurrentPlayer->items = it;
                } else {
                    while (last->next != NULL)
                        last = last->next;
                    last->next = it;
                }
            }
            break;
        case APPRAISE_JEWELRY:
            if (CurrentPlayer->jewelry == 0)
                break;
            CurrentPlayer->jewelry--;
            value = jewel_value((uint8_t)RollDice(1, 100), value);
            IntToText(value, (int32_t)jewelry_text);
            strcpy(gems_text, (char *)FormatText((int32_t)FmtJewelValue, TextJewelValued, jewelry_text,
                                                 TextPlatinumDot2));
            PrintAt(1, 12, 15, 0, (int32_t)gems_text);
            if (ask_sell_or_keep(&cannot_keep) != KEEP || cannot_keep) {
                AddPlatinum(value);
            } else {
                it = new_gem_item(NAME_WORD_JEWELRY, value);
                /* sic: a character without items does not get the jewel */
                last = CurrentPlayer->items;
                if (last != NULL) {
                    while (last->next != NULL)
                        last = last->next;
                    last->next = it;
                }
            }
            break;
        case APPRAISE_EXIT:
            done = 1;
            break;
        }
        RecalcStats(CurrentPlayer);
    } while (!done);
}
#endif
