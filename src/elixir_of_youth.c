/* elixir_of_youth.c - module m42134 ($42134-$421BC) of the original program.
 *
 * Elixir of youth: the current character is 1d4+1 years younger, not less
 * than 18.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define YOUNGEST_AGE  18

extern __far char MsgNowEighteen[];     /* $42198 */
extern __far char MsgBecomesYounger[];  /* $421AC */

/*
 * ElixirOfYouth   [$42134]
 * Makes the current character 2 to 5 years younger, but not below
 * YOUNGEST_AGE (with a different message when he reaches it).
 */
void ElixirOfYouth(void)
{
    Player *pl = CurrentPlayer;

    pl->age -= RollDice(1, 4) + 1;
    if (pl->age < YOUNGEST_AGE) {
        pl->age = YOUNGEST_AGE;
        PlayerMessage(pl, MsgNowEighteen, PANEL_MESSAGE_ROW, 1);
    } else {
        PlayerMessage(pl, MsgBecomesYounger, PANEL_MESSAGE_ROW, 1);
    }
}
