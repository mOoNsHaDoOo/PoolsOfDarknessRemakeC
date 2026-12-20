/* appraise_gems.c - module m3c0d2 ($3C0D2-$3C81C) of the original program.
 *
 * Whether the treasure has money or items, and the appraise command:
 * a gem or a piece of jewelry is valued at random, then sold (its value
 * in platinum) or kept as an item worth twice as much.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern char *TextGemsLabel;             /* label of the gem count (ends with a space) */
extern char *TextJewelryLabel;          /* label of the jewelry count (ends with a space) */
extern char *TextFineCollection;        /* heading of the list of gems and jewelry */
extern char *TextGemValued;             /* start of the value of a gem */
extern char *TextJewelValued;           /* start of the value of a piece of jewelry */
extern char *AppraiseTitle;             /* title of the appraise menu */
extern char *AppraiseMenuText;          /* menu: gems, jewelry, exit */
extern char *SellKeepMenuText;          /* menu: sell, keep */
extern __far char MsgNoGemsOrJewelry[]; /* $3C7DA */
extern __far char FmtGemsLine[];        /* $3C7ED "%s%s" */
extern __far char FmtJewelryLine[];     /* $3C7F2 "%s%s" */
extern __far char FmtGemValue[];        /* $3C7F7 "%s%s%s" */
extern __far char TextPlatinumDot[];    /* $3C7FE unit of the value (leading space, final dot) */
extern __far char FmtJewelValue[];      /* $3C809 "%s%s%s" */
extern __far char TextPlatinumDot2[];   /* $3C810 unit of the value (leading space, final dot) */

enum { APPRAISE_GEM, APPRAISE_JEWELRY, APPRAISE_EXIT };
enum { SELL, KEEP };

#define NAME_WORD_GEM      0x7a
#define NAME_WORD_JEWELRY  0x7b

/*
 * TreasureAvailable   [$3c0d2]
 * *money: the pool has coins; *items: the treasure has items.
 */
void TreasureAvailable(uint8_t *money, uint8_t *items)
{
    int8_t type;

    *money = 0;
    *items = 0;
    for (type = 0; type < COIN_KINDS; type++) {
        if (PooledMoney[type] != 0)
            *money = 1;
    }
    if (TreasureItems != NULL)
        *items = 1;
}

/* value in platinum of a gem: 1d100 on the table; previous is returned
 * for a roll not on it */
static int16_t gem_value(uint8_t roll, int16_t previous)
{
    if (roll == 0 || roll > 100)
        return previous;            /* not on the table: unchanged */
    if (roll <= 25) return 5;
    if (roll <= 50) return 25;
    if (roll <= 70) return 50;
    if (roll <= 90) return 250;
    if (roll <= 99) return 500;
    return 2500;
}

/* value of a piece of jewelry: 1d100 picks a range */
static int16_t jewel_value(uint8_t roll, int16_t previous)
{
    if (roll == 0 || roll > 100)
        return previous;            /* not on the table: unchanged */
    if (roll <= 10) return Random(450) + 50;
    if (roll <= 20) return Random(500) + 100;
    if (roll <= 40) return Random(750) + 150;
    if (roll <= 50) return Random(1500) + 250;
    if (roll <= 70) return Random(2500) + 500;
    if (roll <= 90) return Random(3000) + 1000;
    return Random(5000) + 1000;
}

/* sell or keep: keep only when the character can carry one more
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
    answer = ChooseMenu(EmptyTextPtr, SellKeepMenuText, 0, 0);
    ClearStatusLine();
    return answer;
}

/* a new item for the gem or jewel kept, worth twice its value */
static struct Item *new_gem_item(uint8_t name_word, int16_t value)
{
    struct Item *it = NewItem();

    SetMem(it, sizeof(struct Item), 0);
    it->next = NULL;
    it->readied = 0;
    it->name_word[2] = name_word;
    it->name_word[1] = 0;
    it->name_word[0] = 0;
    it->type = IT_MISC_ITEM;
    it->value = value * 2;
    it->weight = 1;
    it->ident_flags = 0;
    return it;
}

/*
 * AppraiseGems   [$3c114]
 * *acted is set when the character has gems or jewelry to appraise.
 * The menu comes back until exit or nothing is left.  A value not on
 * the table (a roll outside 1..100, impossible) would keep the previous
 * one; the first time that is whatever the caller left in register D2
 * (sic: the original never sets it).
 */
void AppraiseGems(uint8_t *acted)
{
#ifdef POD_FIX_BUGS
    int16_t value = 0;      /* fixed: no undefined start value */
#else
    int16_t value = (int16_t)__builtin_getreg(REG_D2);   /* sic: undefined */
#endif
    char gems_text[41], jewelry_text[41];
    uint8_t count;
    int8_t choice, cannot_keep, done;
    struct Item *it, *last;

    *acted = 1;
    if (CurrentPlayer->gems == 0 && CurrentPlayer->jewelry == 0) {
        ShowStatus(MsgNoGemsOrJewelry);
        *acted = 0;
        return;
    }

    do {
        if (CurrentPlayer->gems == 0 && CurrentPlayer->jewelry == 0) {
            done = 1;
            continue;
        }
        done = 0;
        IntToText(CurrentPlayer->gems, gems_text);
        IntToText(CurrentPlayer->jewelry, jewelry_text);
        strcpy(gems_text, FormatText(FmtGemsLine, TextGemsLabel, gems_text));
        strcpy(jewelry_text, FormatText(FmtJewelryLine, TextJewelryLabel, jewelry_text));
        DrawPlainFrame();
        PrintPlayerName(CurrentPlayer, 1, 1, 0);
        PrintAt(1, 7, COLOUR_WHITE, 0, TextFineCollection);
        PrintAt(1, 9, COLOUR_WHITE, 0, gems_text);
        PrintAt(1, 10, COLOUR_WHITE, 0, jewelry_text);

        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        count = 0;
        if (CurrentPlayer->gems != 0)
            MenuAddEntry(APPRAISE_GEM, &count);
        if (CurrentPlayer->jewelry != 0)
            MenuAddEntry(APPRAISE_JEWELRY, &count);
        MenuAddEntry(APPRAISE_EXIT, &count);
        choice = ChooseMenu(AppraiseTitle, AppraiseMenuText, 1, 0);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = APPRAISE_EXIT;

        switch ((uint8_t)choice) {
        case APPRAISE_GEM:
            if (CurrentPlayer->gems == 0)
                break;
            CurrentPlayer->gems--;
            value = gem_value((uint8_t)RollDice(1, 100), value);
            IntToText(value, gems_text);
            strcpy(gems_text, FormatText(FmtGemValue, TextGemValued, gems_text,
                                                 TextPlatinumDot));
            PrintAt(1, 12, COLOUR_WHITE, 0, gems_text);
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
            IntToText(value, jewelry_text);
            strcpy(gems_text, FormatText(FmtJewelValue, TextJewelValued, jewelry_text,
                                                 TextPlatinumDot2));
            PrintAt(1, 12, COLOUR_WHITE, 0, gems_text);
            if (ask_sell_or_keep(&cannot_keep) != KEEP || cannot_keep) {
                AddPlatinum(value);
            } else {
                it = new_gem_item(NAME_WORD_JEWELRY, value);
                last = CurrentPlayer->items;
#ifdef POD_FIX_BUGS
                /* fixed: a character without items gets the jewel too,
                 * as with a gem */
                if (last == NULL) {
                    CurrentPlayer->items = it;
                } else {
                    while (last->next != NULL)
                        last = last->next;
                    last->next = it;
                }
#else
                /* sic: a character without items does not get the jewel */
                if (last != NULL) {
                    while (last->next != NULL)
                        last = last->next;
                    last->next = it;
                }
#endif
            }
            break;
        case APPRAISE_EXIT:
            done = 1;
            break;
        }
        RecalcStats(CurrentPlayer);
    } while (!done);
}
