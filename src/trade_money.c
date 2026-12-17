/* trade_money.c - module m3335c ($3335C-$3362C) of the original program.
 *
 * The trade command for coins on the character sheet: the player picks the
 * member who receives, then the kind of coin (platinum, gems, jewelry) and
 * how many, as long as there is something left to give.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_keys.h"

/* the questions, the title and the entries (TextTradeTo, TextSelectCoin,
 * ChoiceMenuText, TextHowMuch, TextWillYouTrade) are in the program's
 * table of text pointers (DATA $73252-$735AA), declared in
 * inventory_vars.h and pod_vars.h */

/* messages of this module (code hunk) */
extern __far char EmptyCoinText[];       /* $33618 "" */
extern __far char FmtAddSpace[];         /* $33619 "%s " */
extern __far char FmtCoinLine[];         /* $3361D "%s%s%s" */
extern __far char EmptyCoinText2[];      /* $33624 "" */
extern __far char FmtCoinPrompt[];       /* $33625 "%s%s%s" */

/*
 * TradeMoney   [$3335c]
 * Gives coins of the current character to another member: after each
 * gift the coin list comes back while the giver has coins left, and
 * leaving it asks for another receiver.  Ends when no receiver is chosen,
 * nothing is left, or the coin list is left before the first gift of the
 * command (later, leaving it without a gift keeps the result of the last
 * gift: coins left, so another receiver is asked).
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
    int8_t kind;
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
        ChooseCharacter(TextTradeTo, 1, 1, &to);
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
                pad = COIN_COLUMN - strlen(CoinNames[kind]);
                pad -= strlen(number);
                strcpy(spaces, EmptyCoinText);
                for (i = 1; i <= pad; i++)
                    strcpy(spaces, FormatText(FmtAddSpace, spaces));
                strcpy(list->text, FormatText(FmtCoinLine, CoinNames[kind], spaces,
                                              number, 0L));
                list->header = 0;
            }
            head = list;
            top = 0;
            redraw = 1;
            MenuInitEntries(1);
            choice = ListMenu(TextSelectCoin, ChoiceMenuText, 0x14, 9, 0x26, 0xf,
                              list, 1, 1, &redraw, &top, &line);
            if (choice == ENTRY_EXIT || (SpecialChoiceFlag && choice == KEY_ESC))
                line = NULL;
            if (line == NULL) {
                list_done = 1;
            } else {
                strcpy(prompt, EmptyCoinText2);
                coin = ParseCoinType(line->text, prompt);
                strcpy(prompt, FormatText(FmtCoinPrompt, TextHowMuch, prompt,
                                          TextWillYouTrade));
                amount = InputAmount((uint32_t)COINS(CurrentPlayer, coin), prompt, COLOUR_NORMAL);
                GiveMoney(&CurrentPlayer, &to, (uint32_t)amount, coin);
                list_done = 1;
                all_given = 1;
                for (kind = 0; kind < COIN_KINDS; kind++) {
                    if (COINS(CurrentPlayer, kind) > 0) {
                        all_given = 0;
                        list_done = 0;
                    }
                }
            }
            if (head != NULL)
                MenuFree(&head);
        } while (!list_done);
    } while (!all_given);
}
