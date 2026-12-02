/* choose_coin_type.c - module m3362c ($3362C-$339C6) of the original program.
 *
 * Dropping coins (or depositing them in the vault): the list of the kinds
 * of coin the character carries, then how many, until he chooses Exit or
 * has nothing left.  Called from the character sheet (list on the right)
 * and from the vault (list at the bottom).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_keys.h"

/* the program's table of text pointers (DATA $73252-$735AA): the entries
 * without a name of their own are reached from EmptyTextPtr ($7347A) */

/* messages of this module (code hunk) */
extern __far char EmptyCoinText3[];      /* $33946 "" */
extern __far char FmtAddSpace2[];        /* $33947 "%s " */
extern __far char FmtCoinLine2[];        /* $3394B "%s%s%s" */
extern __far char FmtDepositLong[];      /* $33952 */
extern __far char FmtDepositMany[];      /* $3396E */
extern __far char FmtDepositMuch[];      /* $3398C */
extern __far char FmtDrop[];             /* $339AA */

#define COIN_KINDS       3
#define COIN_COLUMN      18     /* the amounts end in this column */
#define ENTRY_EXIT       1      /* answer of the coin menu: exit */

/* the coins of kind n (platinum, gems, jewelry) of the character: the
 * three words Player.platinum, gems, jewelry seen as one array (the
 * original indexes them so, with whatever kind ParseCoinType gives) */
#define COINS(pl, n)     (((struct PlayerCoins *)&(pl)->platinum)->amount[n])

/*
 * ChooseCoinType   [$3362c]
 * from_sheet: non zero on the character sheet (the money is shown again
 * each time).
 */
void ChooseCoinType(int16_t from_sheet)
{
    struct TextLine *list;      /* one line per kind of coin carried */
    struct TextLine *line;      /* also: the line chosen */
    struct TextLine *head;      /* the list, to free it */
    int16_t lines;
    int16_t top;                   /* first line shown, kept by ListMenu */
    uint8_t redraw;
    int8_t n;
    uint8_t pad, i;
    uint8_t left, top_row, right, bottom;
    int8_t coin;
    uint8_t choice;
    uint16_t amount;
    int8_t done;
    char number[17], spaces[17], prompt[41];

    do {
        if ((int8_t)from_sheet)
            ShowMoney();
        list = NULL;
        line = NULL;
        head = NULL;
        lines = 0;
        for (n = COIN_KINDS - 1; n >= 0; n--) {
            if (COINS(CurrentPlayer, n) == 0)
                continue;
            lines++;
            if (list == NULL) {
                PoolAlloc((uint8_t *)&list, sizeof(struct TextLine), TextListPool);
                list->next = NULL;
            } else {
                line = list;
                PoolAlloc((uint8_t *)&list, sizeof(struct TextLine), TextListPool);
                list->next = line;
            }
            strcpy(number, (char *)WordToText(COINS(CurrentPlayer, n)));
            pad = COIN_COLUMN - StrLength((int32_t)CoinNames[n]);
            pad -= StrLength((int32_t)number);
            strcpy(spaces, EmptyCoinText3);
            for (i = 1; i <= pad; i++)
                strcpy(spaces, (char *)FormatText((int32_t)FmtAddSpace2, spaces));
            strcpy(list->text, (char *)FormatText((int32_t)FmtCoinLine2, CoinNames[n], spaces,
                                                  number));
            list->header = 0;
        }
        head = list;
        top = 0;
        redraw = 1;
        MenuInitEntries(1);
        if ((int8_t)from_sheet) {
            left = 0x14; right = 0x26; top_row = 9; bottom = 0xf;
        } else {
            left = 1; right = 0x26; top_row = 0x11; bottom = 0x16;
        }
        choice = ListMenu((int32_t)TextSelectCoin, (int32_t)ChoiceMenuText, left, top_row, right, bottom,
                          (Player *)list, 1, 1, &redraw, (uint8_t *)&top, (uint8_t *)&line);
        if (line == NULL || choice == ENTRY_EXIT || (SpecialChoiceFlag && choice == KEY_ESC)) {
            done = 1;
        } else {
            prompt[0] = '\0';
            coin = ParseCoinType((Player *)line, (uint8_t *)prompt);
            if (GameMode == GM_VAULT) {
                if (StrLength((int32_t)prompt) > 7)
                    strcpy(prompt, (char *)FormatText((int32_t)FmtDepositLong, prompt));
                else if (coin == COIN_GEMS)
                    strcpy(prompt, (char *)FormatText((int32_t)FmtDepositMany, prompt));
                else
                    strcpy(prompt, (char *)FormatText((int32_t)FmtDepositMuch, prompt));
            } else {
                strcpy(prompt, (char *)FormatText((int32_t)FmtDrop, prompt));
            }
            amount = InputAmount((uint32_t)COINS(CurrentPlayer, coin), (uint8_t *)prompt, 10);
            DropMoney(CurrentPlayer, (uint32_t)amount, coin);
            done = 1;
            for (n = 0; n < COIN_KINDS; n++) {
                if (COINS(CurrentPlayer, n) > 0)
                    done = 0;
            }
        }
        if (head != NULL)
            MenuFree((uint8_t *)&head);
    } while (!done);
}
