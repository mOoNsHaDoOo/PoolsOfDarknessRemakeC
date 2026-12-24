/* pod_custom.h - the Amiga custom chip registers used by the game, as a
 * structure at $DFF000 (same layout as struct Custom of the NDK
 * hardware/custom.h, written with the types of pod_stdint.h so that it
 * does not need exec/types.h). */
#ifndef POD_CUSTOM_H
#define POD_CUSTOM_H

#include "pod_stdint.h"

struct CustomChips {
    uint16_t bltddat;        /* $000 */
    uint16_t dmaconr;        /* $002 DMA control read: bit 14 blitter busy */
    uint16_t vposr;          /* $004 */
    uint16_t vhposr;         /* $006 */
    uint16_t pad_008[28];    /* $008-$03F */
    uint16_t bltcon0;        /* $040 */
    uint16_t bltcon1;        /* $042 */
    uint16_t bltafwm;        /* $044 first word mask of source A */
    uint16_t bltalwm;        /* $046 last word mask of source A */
    uint32_t bltcpt;         /* $048 */
    uint32_t bltbpt;         /* $04C */
    uint32_t bltapt;         /* $050 */
    uint32_t bltdpt;         /* $054 */
    uint16_t bltsize;        /* $058 writing it starts the blitter */
    uint16_t pad_05a[3];     /* $05A-$05F */
    uint16_t bltcmod;        /* $060 */
    uint16_t bltbmod;        /* $062 */
    uint16_t bltamod;        /* $064 */
    uint16_t bltdmod;        /* $066 */
    uint16_t pad_068[4];     /* $068-$06F */
    uint16_t bltcdat;        /* $070 */
    uint16_t bltbdat;        /* $072 */
    uint16_t bltadat;        /* $074 */
    uint16_t pad_076[16];    /* $076-$095 */
    uint16_t dmacon;         /* $096 DMA control write */
    uint16_t pad_098[4];     /* $098-$09F */
    struct {                 /* $0A0 audio channels 0..3 */
        uint32_t lc;         /* sample address */
        uint16_t len;        /* length in words */
        uint16_t per;        /* period */
        uint16_t vol;        /* volume 0..64 */
        uint16_t dat;
        uint16_t pad[2];
    } aud[4];
};

/* the address of the custom chip register at offset `offset' ($DFF000 +
 * offset) and of a register of CIA A ($BFE001 + offset); the host build
 * has no hardware: the registers are fake ones in memory that host/custom.c
 * gives their effect (blitter, beam position, DMACON; docs/PORTING.md) */
#ifdef POD_HOST
extern uint32_t HostCustomRegs[0x80];   /* $DFF000-$DFF1FF */
extern uint8_t HostCiaaRegs[0x10];      /* $BFE001, $BFE101, ... */
#define CUSTOM_ADDR(offset)  ((volatile uint8_t *)HostCustomRegs + (offset))
#define CIAA_ADDR(offset)    ((volatile uint8_t *)&HostCiaaRegs[(offset) >> 8])
#else
#define CUSTOM_ADDR(offset)  ((volatile uint8_t *)0xdff000 + (offset))
#define CIAA_ADDR(offset)    ((volatile uint8_t *)0xbfe001 + (offset))
#endif

#define CUSTOM ((volatile struct CustomChips *)CUSTOM_ADDR(0))

/* high byte of DMACONR, as the original tests it (btst #6 on $DFF002);
 * DMACONR_HIGH(reg): the same through the union of the word and its high
 * byte (struct CustomBlit, blitter.h).  The host is little-endian: the
 * byte at the address of the word is the low one there */
#ifdef POD_HOST
#define DMACONR_HIGH_BYTE  ((uint8_t)(CUSTOM->dmaconr >> 8))
#define DMACONR_HIGH(reg)  ((uint8_t)((reg).word >> 8))
#else
#define DMACONR_HIGH_BYTE  (*(volatile uint8_t *)&CUSTOM->dmaconr)
#define DMACONR_HIGH(reg)  ((reg).high)
#endif
#define BLITTER_BUSY_BIT  0x40

#endif
