/* blit_start.c - start of a blitter operation.
 *
 * Hand-written from the original machine code (function $544E8 of module
 * m54424): the converter cannot produce it because the registers are
 * written through an address register with 32-bit moves, so Ghidra gives
 * neither the registers nor the access sizes.  Equivalence is checked by
 * tools/difftest.py and by the boot test in FS-UAE.
 */
#include "pod.h"

/* shadow copy of the blitter registers prepared by the callers */
extern union BlitShadowRegs BlitShadow;         /* $77F5A */

/*
 * BlitStart   [$544e8]
 * Owns the blitter, waits until it is idle, loads all its registers from
 * the shadow copy and starts it by writing BLTSIZE.  keep != 0: the caller
 * starts more blits and disowns the blitter itself.
 */
void BlitStart(int16_t keep)
{
    int16_t i;

    OwnBlitter();
    do {
        WaitBlit();
    } while (CUSTOM_CHIPS.dmaconr.high & 0x40);
    for (i = 0; i < 6; i++)                     /* BLTCON0 ... BLTDPT */
        CUSTOM_CHIPS.blt_regs[i] = BlitShadow.longs[i];
    CUSTOM_CHIPS.blt_mods[0] = BlitShadow.longs[6];
    CUSTOM_CHIPS.blt_mods[1] = BlitShadow.longs[7];
    CUSTOM_CHIPS.blt_cb_data = BlitShadow.longs[8];
    CUSTOM_CHIPS.bltadat = BlitShadow.regs.a_data;
    CUSTOM_CHIPS.bltsize = BlitShadow.regs.size;    /* go */
    if ((int8_t)keep == 0)
        DisownBlitter();
}
