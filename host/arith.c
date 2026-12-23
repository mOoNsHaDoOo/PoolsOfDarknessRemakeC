/* arith.c - the 32-bit arithmetic helpers that stay in assembler in the
 * Amiga build (asm/m5a8d4.asm), in C for the host (docs/PORTING.md).
 *
 * LongMul [$5A91A], LongDivS [$5AAC2], LongModS [$5AAEA], LongModU
 * [$5AB04], LongDivU [$5AB10], LongDivModU [$5AB1A] of the Lattice
 * runtime and SndLongDivModU [$5B876] of the music driver.  The
 * originals take the operands in D0/D1 and return the result in D0
 * (LongDivModU: the remainder in D1); only the code of the original that
 * is still assembler called them, so the game's C never does: they are
 * here so that nothing of the original is missing on the host.
 * The division is the unsigned long division of the 68000 routine
 * (two DIVU.W, or 16 steps of shift and subtract when the divisor needs
 * more than 16 bits), which gives the exact quotient and remainder; the
 * signed ones work on the magnitudes: the quotient negative when the
 * signs differ, the remainder with the sign of the dividend.  A divisor
 * of 0 is a "division by zero" trap of the 68000 (a guru on the Amiga).
 */
#include <stdio.h>
#include "host.h"
#include "sound_voices.h"

static void divide_by_zero(const char *who)
{
    HostFatal("%s: division by zero (68000 trap)", who);
}

int32_t LongMul(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a * (uint32_t)b);    /* the low 32 bits */
}

uint32_t LongDivModU(uint32_t dividend, uint32_t divisor, uint32_t *remainder)
{
    if (divisor == 0)
        divide_by_zero("LongDivModU");
    *remainder = dividend % divisor;
    return dividend / divisor;
}

uint32_t SndLongDivModU(uint32_t dividend, uint32_t divisor, uint32_t *remainder)
{
    if (divisor == 0)
        divide_by_zero("SndLongDivModU");
    *remainder = dividend % divisor;
    return dividend / divisor;
}

static uint32_t magnitude(int32_t v)
{
    return v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
}

int32_t LongDivS(int32_t dividend, int32_t divisor)
{
    uint32_t rem, q = LongDivModU(magnitude(dividend), magnitude(divisor), &rem);

    return (int32_t)((dividend < 0) != (divisor < 0) ? 0u - q : q);
}

int32_t LongModS(int32_t dividend, int32_t divisor)
{
    uint32_t rem;

    LongDivModU(magnitude(dividend), magnitude(divisor), &rem);
    return (int32_t)(dividend < 0 ? 0u - rem : rem);
}

uint32_t LongModU(uint32_t dividend, uint32_t divisor)
{
    uint32_t rem;

    LongDivModU(dividend, divisor, &rem);
    return rem;
}

uint32_t LongDivU(uint32_t dividend, uint32_t divisor)
{
    uint32_t rem;

    return LongDivModU(dividend, divisor, &rem);
}
