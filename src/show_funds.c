/* show_funds.c - module m3f49a ($3F49A-$3F560) of the original program.
 *
 * The two lines under the shop list: the platinum of the current
 * character and the money pooled by the party.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char FmtPersonalFundsNum[]; /* $3F536 "%d" */
extern __far char MsgPersonalFunds[];   /* $3F539 */
extern __far char FmtPooledFundsNum[];  /* $3F54B "%ld" */
extern __far char MsgPooledFunds[];     /* $3F54F */

#define FUNDS_WIDTH  10                 /* the amounts are right-aligned */

/*
 * ShowFunds   [$3f49a]
 * Prints, right aligned on rows 20 and 21, the current character's
 * platinum and the platinum in the party pool.
 */
void ShowFunds(void)
{
    char amount[12];

    strcpy(amount, FormatText(FmtPersonalFundsNum, CurrentPlayer->platinum));
    PadLeft(amount, FUNDS_WIDTH);
    PrintAt(1, 20, COLOUR_WHITE, 0, FormatText(MsgPersonalFunds, amount));

    strcpy(amount, FormatText(FmtPooledFundsNum, PooledMoney[COIN_PLATINUM]));
    PadLeft(amount, FUNDS_WIDTH);
    PrintAt(1, 21, COLOUR_WHITE, 0, FormatText(MsgPooledFunds, amount));
}
