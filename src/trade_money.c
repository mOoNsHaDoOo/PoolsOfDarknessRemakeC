/* trade_money.c - module m3335c ($3335C-$3362C) of the original program.
 *
 * "Trade" of coins on the character sheet: the player picks the member
 * who receives, then the kind of coin (platinum, gems, jewelry) and how
 * many, as long as there is something left to give.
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
extern __far char EmptyCoinText[];       /* $33618 "" */
extern __far char FmtAddSpace[];         /* $33619 "%s " */
extern __far char FmtCoinLine[];         /* $3361D "%s%s%s" */
extern __far char EmptyCoinText2[];      /* $33624 "" */
extern __far char FmtCoinPrompt[];       /* $33625 "%s%s%s" */

#define COIN_KINDS       3
#define COIN_COLUMN      18     /* the amounts end in this column */
#define ENTRY_EXIT       1      /* answer of the coin menu: exit */

/* the coins of kind n (platinum, gems, jewelry) of the character: the
 * three words Player.platinum, gems, jewelry seen as one array (the
 * original indexes them so, with whatever kind ParseCoinType gives) */
#define COINS(pl, n)     (((struct PlayerCoins *)&(pl)->platinum)->amount[n])

/*
 * TradeMoney   [$3335c]
 */
void TradeMoney(void)
{
    struct Player *to;
    struct TextLine *list;      /* one line per kind of coin carried */
    struct TextLine *line;      /* also: the line chosen */
    struct TextLine *head;      /* the list, to free it */
    int16_t lines;
    int16_t top;                   /* first line shown, kept by ListMenu */
    uint8_t redraw;
    int8_t n;
    uint8_t pad, i;
    int8_t coin;
    uint8_t choice;
    uint16_t amount;
    int8_t list_done;
    /* the original leaves this register uninitialised when the player
     * leaves the coin list at once: taken here as "stop" */
    int8_t all_given = 1;
    char number[24], spaces[24], prompt[41];

    do {
        to = LastTradePartner;
        RedrawScreen();
        ChooseCharacter((int32_t)TextTradeTo, 1, 1, (uint8_t *)&to);
        if (to == NULL) {
            all_given = 1;
            break;
        }
        ShowCharacterSheet();
        do {
            ShowMoney();
            LastTradePartner = to;
            list = NULL;
            line = NULL;
            head = NULL;
            lines = 0;
            /* the list is built from the last kind, each line in front */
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
                pad = COIN_COLUMN - strlen(CoinNames[n]);
                pad -= strlen(number);
                strcpy(spaces, EmptyCoinText);
                for (i = 1; i <= pad; i++)
                    strcpy(spaces, (char *)FormatText((int32_t)FmtAddSpace, spaces));
                strcpy(list->text, (char *)FormatText((int32_t)FmtCoinLine, CoinNames[n], spaces,
                                                      number, 0L));
                list->header = 0;
            }
            head = list;
            top = 0;
            redraw = 1;
            MenuInitEntries(1);
            choice = ListMenu((int32_t)TextSelectCoin, (int32_t)ChoiceMenuText, 0x14, 9, 0x26, 0xf,
                              (Player *)list, 1, 1, &redraw, (uint8_t *)&top, (uint8_t *)&line);
            if (choice == ENTRY_EXIT || (SpecialChoiceFlag && choice == KEY_ESC))
                line = NULL;
            if (line == NULL) {
                list_done = 1;
            } else {
                strcpy(prompt, EmptyCoinText2);
                coin = ParseCoinType((Player *)line, (uint8_t *)prompt);
                strcpy(prompt, (char *)FormatText((int32_t)FmtCoinPrompt, TextHowMuch, prompt,
                                                  TextWillYouTrade));
                amount = InputAmount((uint32_t)COINS(CurrentPlayer, coin), (uint8_t *)prompt, 10);
                GiveMoney((uint8_t *)&CurrentPlayer, (uint8_t *)&to, (uint32_t)amount, coin);
                list_done = 1;
                all_given = 1;
                for (n = 0; n < COIN_KINDS; n++) {
                    if (COINS(CurrentPlayer, n) > 0) {
                        all_given = 0;
                        list_done = 0;
                    }
                }
            }
            if (head != NULL)
                MenuFree((uint8_t *)&head);
        } while (!list_done);
    } while (!all_given);
}
