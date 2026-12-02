/* show_funds.c - module m3f49a ($3F49A-$3F560) of the original program.
 *
 * The two lines under the shop list: the platinum of the current
 * character and the money pooled by the party.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int32_t PooledMoney;             /* $76C40 */

extern __far char FmtPersonalFundsNum[]; /* $3F536 "%d" */
extern __far char MsgPersonalFunds[];   /* $3F539 */
extern __far char FmtPooledFundsNum[];  /* $3F54B "%ld" */
extern __far char MsgPooledFunds[];     /* $3F54F */

#define FUNDS_WIDTH  10                 /* the amounts are right-aligned */

/*
 * ShowFunds   [$3f49a]
 */
void ShowFunds(void)
{
    char amount[12];

    strcpy(amount, (char *)FormatText((int32_t)FmtPersonalFundsNum, CurrentPlayer->platinum));
    PadLeft((uint8_t *)amount, FUNDS_WIDTH);
    PrintAt(1, 20, 15, 0, FormatText((int32_t)MsgPersonalFunds, (int32_t)amount));

    strcpy(amount, (char *)FormatText((int32_t)FmtPooledFundsNum, PooledMoney));
    PadLeft((uint8_t *)amount, FUNDS_WIDTH);
    PrintAt(1, 21, 15, 0, FormatText((int32_t)MsgPooledFunds, (int32_t)amount));
}
