/* blit_start.c - start of a blitter operation.
 *
 * Hand-written from the original machine code (function $544E8 of module
 * m54424): the converter cannot produce it because the registers are
 * written through an address register with 32-bit moves, so Ghidra gives
 * neither the registers nor the access sizes.  Equivalence is checked by
 * tools/difftest.py and by the boot test in FS-UAE.
 */
#include "pod.h"

/* shadow copy of the blitter registers prepared by the callers ($77F5A):
 * BLTCON0/1, AFWM/ALWM, BLTCPT, BLTBPT, BLTAPT, BLTDPT, BLTCMOD/BMOD,
 * BLTAMOD/DMOD, BLTCDAT/BDAT, BLTADAT, BLTSIZE */
extern UWORD BlitCon0;

#define CUSTOM_DMACONR_HI  (*(volatile UBYTE *)0xdff002)  /* bit 6 = BBUSY */

/*
 * BlitStart   [$544e8]
 * Owns the blitter, waits until it is idle, loads all its registers from
 * the shadow copy and starts it by writing BLTSIZE.  keep != 0: the caller
 * starts more blits and disowns the blitter itself.
 */
void BlitStart(WORD keep)
{
    const ULONG *src = (const ULONG *)&BlitCon0;
    volatile ULONG *dst = (volatile ULONG *)0xdff040;    /* BLTCON0 */
    int i;

    OwnBlitter();
    do {
        WaitBlit();
    } while (CUSTOM_DMACONR_HI & 0x40);
    for (i = 0; i < 6; i++)                    /* $040-$057 */
        dst[i] = src[i];
    dst = (volatile ULONG *)0xdff060;           /* BLTCMOD..BLTDMOD */
    dst[0] = src[6];
    dst[1] = src[7];
    *(volatile ULONG *)0xdff070 = src[8];       /* BLTCDAT, BLTBDAT */
    *(volatile UWORD *)0xdff074 = ((const UWORD *)src)[18];  /* BLTADAT */
    *(volatile UWORD *)0xdff058 = ((const UWORD *)src)[19];  /* BLTSIZE: go */
    if ((BYTE)keep == 0)
        DisownBlitter();
}
