/* blit_start.c - start of a blitter operation.
 *
 * Hand-written from the original machine code (function $544E8 of module
 * m54424): the converter cannot produce it because the registers are
 * written through an address register with 32-bit moves, so Ghidra gives
 * neither the registers nor the access sizes.  Equivalence is checked by
 * tools/difftest.py and by the boot test in FS-UAE.
 */
#include "pod.h"

/* BlitShadow (pod_vars.h): the shadow copy of the blitter registers that
 * the callers prepare */

/*
 * BlitStart   [$544e8]
 * Owns the blitter, waits until it is idle, loads all its registers from
 * the shadow copy and starts it by writing BLTSIZE.  keep != 0: the caller
 * starts more blits and disowns the blitter itself.
 */
void BlitStart(int16_t keep)
{
#ifndef POD_HOST
    int16_t i;
#endif

    OwnBlitter();
    do {
        WaitBlit();
    } while (DMACONR_HIGH(CUSTOM_CHIPS.dmaconr) & 0x40);
#ifdef POD_HOST
    /* host: the pointers of struct BlitRegs have 8 bytes, so the shadow
     * copy is no image of the registers to copy by longs; each register is
     * written by itself, the pointers as 32-bit addresses (all the memory
     * of the game is low), and the blit is done by the next call of the
     * blitter functions (host/custom.c) */
    CUSTOM->bltcon0 = BlitShadow.regs.con0;
    CUSTOM->bltcon1 = BlitShadow.regs.con1;
    CUSTOM->bltafwm = BlitShadow.regs.first_mask;
    CUSTOM->bltalwm = BlitShadow.regs.last_mask;
    CUSTOM->bltcpt = ADDR_TO_ULONG(BlitShadow.regs.c_ptr);
    CUSTOM->bltbpt = ADDR_TO_ULONG(BlitShadow.regs.b_ptr);
    CUSTOM->bltapt = ADDR_TO_ULONG(BlitShadow.regs.a_ptr);
    CUSTOM->bltdpt = ADDR_TO_ULONG(BlitShadow.regs.d_ptr);
    CUSTOM->bltcmod = (uint16_t)BlitShadow.regs.c_mod;
    CUSTOM->bltbmod = (uint16_t)BlitShadow.regs.b_mod;
    CUSTOM->bltamod = (uint16_t)BlitShadow.regs.a_mod;
    CUSTOM->bltdmod = (uint16_t)BlitShadow.regs.d_mod;
    CUSTOM->bltcdat = BlitShadow.regs.c_data;
    CUSTOM->bltbdat = BlitShadow.regs.b_data;
#else
    for (i = 0; i < 6; i++)                     /* BLTCON0 ... BLTDPT */
        CUSTOM_CHIPS.blt_regs[i] = BlitShadow.longs[i];
    CUSTOM_CHIPS.blt_mods[0] = BlitShadow.longs[6];
    CUSTOM_CHIPS.blt_mods[1] = BlitShadow.longs[7];
    CUSTOM_CHIPS.blt_cb_data = BlitShadow.longs[8];
#endif
    CUSTOM_CHIPS.bltadat = BlitShadow.regs.a_data;
    CUSTOM_CHIPS.bltsize = BlitShadow.regs.size;    /* go */
    if ((int8_t)keep == 0)
        DisownBlitter();
}
