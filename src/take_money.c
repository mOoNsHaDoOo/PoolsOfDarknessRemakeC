/* take_money.c - module m3be9a ($3BE9A-$3C0D2) of the original program.
 *
 * The take command for money in the party's pool (shops, treasure): a list
 * of the coins in the pool; the player picks a kind and types how many the
 * current character takes.  The list is shown again while money is left.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern char *TextHowMany;               /* quantity question, start + space */
extern char *TextWillYouTake;           /* quantity question, end */
extern __far char FmtPoolAmount[];      /* $3C0BA "%ld" */
extern __far char FmtCoinLine3[];        /* $3C0BE "%s %s" */
extern __far char FmtHowMany[];         /* $3C0C4 "%s%s%s" */
extern __far char FmtHowMuch[];         /* $3C0CB "%s%s%s" */

/*
 * TakeMoney   [$3be9a]
 * The current character takes coins from the party pool: a list of the
 * kinds of coins in the pool, then the amount; again while the pool is not
 * empty.  PoolMoneyLeft ends up set when money is left in the pool.
 */
void TakeMoney(void)
{
    char text[50];                  /* amount, then the question */
    uint8_t redraw;
    int16_t top;                       /* first line shown, kept by ListMenu */
    struct TextLine *list, *selected, *first;
    uint16_t amount;
    int8_t type, answer, done;

    DrawPlainFrame();
    top = 0;
    do {
        /* one line per kind of coin in the pool, linked in reverse */
        redraw = 1;
        list = NULL;
        selected = NULL;
        for (type = 0; type < COIN_KINDS; type++) {
            if (PooledMoney[type] <= 0)
                continue;
            if (list == NULL) {
                PoolAlloc(&list, sizeof(struct TextLine), TextListPool);
                list->next = NULL;
            } else {
                selected = list;
                PoolAlloc(&list, sizeof(struct TextLine), TextListPool);
                list->next = selected;
            }
            FormatTo(text, FmtPoolAmount, PooledMoney[type]);
            strcpy(list->text, FormatText(FmtCoinLine3, CoinNames[type], text));
            list->header = 0;
        }
        selected = list;
        first = list;
        MenuInitEntries(1);
        answer = ListMenu(TextSelectCoin, ChoiceMenuText, 2, 2, 0x12, 8,
                          list, 1, 0,
                          &redraw, &top, &selected);
        if (selected == NULL || answer == ENTRY_EXIT ||
            (SpecialChoiceFlag && answer == KEY_ESC)) {
            done = 1;                   /* sic: the list is not freed */
        } else {
            done = 0;
            type = ParseCoinType(selected->text, text);
            if (type == COIN_GEMS)
                strcpy(text, FormatText(FmtHowMany, TextHowMany, text, TextWillYouTake));
            else
                strcpy(text, FormatText(FmtHowMuch, TextHowMuch, text, TextWillYouTake));
            amount = InputAmount(PooledMoney[type], text, COLOUR_NORMAL);
            TakePooledMoney(CurrentPlayer, amount, type);
            MenuFree(&first);
            PoolMoneyLeft = 0;
            done = 1;
            for (type = 0; type < COIN_KINDS; type++) {
                if (PooledMoney[type] > 0) {
                    PoolMoneyLeft = 1;
                    done = 0;
                }
            }
        }
    } while (!done);
}
