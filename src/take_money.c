/* take_money.c - module m3be9a ($3BE9A-$3C0D2) of the original program.
 *
 * "Take" money from the party's pool (shops, treasure): a list of the
 * coins in the pool; the player picks a kind and types how many the
 * current character takes.  The list is shown again while money is left.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern uint32_t PooledMoney[3];         /* $76C40 coins in the pool, per type */
extern uint8_t ShopVisitFlag;            /* the pool is not empty */
extern char *CoinNames[3];              /* names of the coins */
extern char *TextHowMany;               /* "How many " */
extern char *TextWillYouTake;           /* "... will you take?" */
extern char *TextHowMuch;               /* "How much " */
extern char *TextSelectCoin;           /* title: select the type of coin */
extern char *ChoiceMenuText;            /* menu: "Select Exit" */
extern __far char FmtPoolAmount[];      /* $3C0BA "%ld" */
extern __far char FmtCoinLine3[];        /* $3C0BE "%s %s" */
extern __far char FmtHowMany[];         /* $3C0C4 "%s%s%s" */
extern __far char FmtHowMuch[];         /* $3C0CB "%s%s%s" */

#define COIN_TYPES      3
#define MENU_EXIT       1               /* answer of ListMenu: "Exit" */
#define COLOUR_PROMPT   10

/*
 * TakeMoney   [$3be9a]
 */
void TakeMoney(void)
{
    char text[50];                  /* amount, then the question */
    uint8_t redraw;
    uint16_t top;                      /* first line shown, kept by ListMenu */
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
        for (type = 0; type < COIN_TYPES; type++) {
            if ((int32_t)PooledMoney[type] <= 0)
                continue;
            if (list == NULL) {
                PoolAlloc((uint8_t *)&list, sizeof(struct TextLine), TextListPool);
                list->next = NULL;
            } else {
                selected = list;
                PoolAlloc((uint8_t *)&list, sizeof(struct TextLine), TextListPool);
                list->next = selected;
            }
            FormatTo((int32_t)text, (int32_t)FmtPoolAmount, PooledMoney[type]);
            strcpy(list->text, (char *)FormatText((int32_t)FmtCoinLine3, CoinNames[type], text));
            list->header = 0;
        }
        selected = list;
        first = list;
        MenuInitEntries(1);
        answer = ListMenu((int32_t)TextSelectCoin, (int32_t)ChoiceMenuText, 2, 2, 0x12, 8,
                          (struct Player *)list, 1, 0,
                          &redraw, (uint8_t *)&top, (uint8_t *)&selected);
        if (selected == NULL || answer == MENU_EXIT ||
            (SpecialChoiceFlag && answer == KEY_ESC)) {
            done = 1;                   /* sic: the list is not freed */
        } else {
            done = 0;
            type = ParseCoinType(selected->text, text);
            if (type == COIN_GEMS)
                strcpy(text, (char *)FormatText((int32_t)FmtHowMany, TextHowMany, text, TextWillYouTake));
            else
                strcpy(text, (char *)FormatText((int32_t)FmtHowMuch, TextHowMuch, text, TextWillYouTake));
            amount = InputAmount(PooledMoney[type], (uint8_t *)text, COLOUR_PROMPT);
            TakePooledMoney(CurrentPlayer, amount, type);
            MenuFree((uint8_t *)&first);
            ShopVisitFlag = 0;
            done = 1;
            for (type = 0; type < COIN_TYPES; type++) {
                if ((int32_t)PooledMoney[type] > 0) {
                    ShopVisitFlag = 1;
                    done = 0;
                }
            }
        }
    } while (!done);
}
