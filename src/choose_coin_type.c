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

/* the title and entries of the list (TextSelectCoin, ChoiceMenuText) are
 * in the program's table of text pointers (DATA $73252-$735AA), declared
 * in inventory_vars.h and pod_vars.h */

/* messages of this module (code hunk) */
extern __far char EmptyCoinText3[];      /* $33946 "" */
extern __far char FmtAddSpace2[];        /* $33947 "%s " */
extern __far char FmtCoinLine2[];        /* $3394B "%s%s%s" */
extern __far char FmtDepositLong[];      /* $33952 */
extern __far char FmtDepositMany[];      /* $3396E */
extern __far char FmtDepositMuch[];      /* $3398C */
extern __far char FmtDrop[];             /* $339AA */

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
    int8_t kind;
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
        for (kind = COIN_KINDS - 1; kind >= 0; kind--) {
            if (COINS(CurrentPlayer, kind) == 0)
                continue;
            lines++;
            if (list == NULL) {
                PoolAlloc(&list, sizeof(struct TextLine), TextListPool);
                list->next = NULL;
            } else {
                line = list;
                PoolAlloc(&list, sizeof(struct TextLine), TextListPool);
                list->next = line;
            }
            strcpy(number, WordToText(COINS(CurrentPlayer, kind)));
            pad = COIN_COLUMN - StrLength(CoinNames[kind]);
            pad -= StrLength(number);
            strcpy(spaces, EmptyCoinText3);
            for (i = 1; i <= pad; i++)
                strcpy(spaces, FormatText(FmtAddSpace2, spaces));
            strcpy(list->text, FormatText(FmtCoinLine2, CoinNames[kind], spaces,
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
            left = TEXT_BOX_LEFT; right = BOX_RIGHT;
            top_row = TEXT_BOX_TOP; bottom = TEXT_BOX_BOTTOM;
        }
        choice = ListMenu(TextSelectCoin, ChoiceMenuText, left, top_row, right, bottom,
                          list, 1, 1, &redraw, &top, &line);
        if (line == NULL || choice == ENTRY_EXIT || (SpecialChoiceFlag && choice == KEY_ESC)) {
            done = 1;
        } else {
            prompt[0] = '\0';
            coin = ParseCoinType(line->text, prompt);
            if (GameMode == GM_VAULT) {
                if (StrLength(prompt) > 7)
                    strcpy(prompt, FormatText(FmtDepositLong, prompt));
                else if (coin == COIN_GEMS)
                    strcpy(prompt, FormatText(FmtDepositMany, prompt));
                else
                    strcpy(prompt, FormatText(FmtDepositMuch, prompt));
            } else {
                strcpy(prompt, FormatText(FmtDrop, prompt));
            }
            amount = InputAmount((uint32_t)COINS(CurrentPlayer, coin), prompt, COLOUR_NORMAL);
            DropMoney(CurrentPlayer, (uint32_t)amount, coin);
            done = 1;
            for (kind = 0; kind < COIN_KINDS; kind++) {
                if (COINS(CurrentPlayer, kind) > 0)
                    done = 0;
            }
        }
        if (head != NULL)
            MenuFree(&head);
    } while (!done);
}
