/* blitter.h - module m54424 ($54424-$54CD2): the game clock, the blitter
 * routines, the music timer task.  Hand-written interface of
 * src/blitter.c and src/blit_start.c (BlitStart). */
#ifndef POD_BLITTER_H
#define POD_BLITTER_H

#include "pod_custom.h"

/* the blitter registers as the callers prepare them ($77F5A), in the
 * order of the custom chip registers; BlitStart copies them by longs */
struct BlitRegs {
    uint16_t con0, con1;            /* BLTCON0/1 */
    uint16_t first_mask, last_mask; /* BLTAFWM/ALWM */
    uint8_t *c_ptr, *b_ptr, *a_ptr, *d_ptr; /* BLTCPT ... BLTDPT */
    int16_t  c_mod, b_mod, a_mod, d_mod;    /* BLTCMOD ... BLTDMOD, bytes */
    uint16_t c_data, b_data, a_data;        /* BLTCDAT ... BLTADAT */
    uint16_t size;                  /* BLTSIZE: written last, starts the blit */
};
union BlitShadowRegs {
    struct BlitRegs regs;
    uint32_t longs[10];
};

/* the custom chip registers used ($DFF000) */
struct CustomBlit {
    uint16_t bltddat;               /* $000 */
    union {
        uint16_t word;
        uint8_t  high;              /* bits 8-15: bit 6 = blitter busy */
    } dmaconr;                      /* $002 */
    uint8_t  unused1[0x40 - 0x04];
    uint32_t blt_regs[6];           /* $040 BLTCON0 ... BLTDPT, by longs */
    uint16_t bltsize;               /* $058 */
    uint8_t  unused2[0x60 - 0x5a];
    uint32_t blt_mods[2];           /* $060 BLTCMOD ... BLTDMOD */
    uint8_t  unused3[0x70 - 0x68];
    uint32_t blt_cb_data;           /* $070 BLTCDAT, BLTBDAT */
    uint16_t bltadat;               /* $074 */
};
#define CUSTOM_CHIPS  (*(volatile struct CustomBlit *)CUSTOM_ADDR(0))

/* exec timerequest (timer.device) */
struct TimeRequest {
    uint8_t  node_links[8];         /* ln_Succ, ln_Pred */
    uint8_t  node_type;             /* NT_MESSAGE */
    int8_t   node_pri;
    char    *node_name;
    void    *reply_port;            /* +$0E */
    uint16_t length;
    void    *device;
    void    *unit;
    uint16_t command;               /* +$1C */
    uint8_t  flags;
    int8_t   error;
    uint32_t seconds;               /* +$20 tr_time */
    uint32_t micros;
};
#define NT_MESSAGE          5
#ifndef TR_ADDREQUEST               /* as in devices/timer.h */
#define TR_ADDREQUEST       9
#define TR_GETSYSTIME       10
#endif

#define TICKS_PER_SEC       72      /* GetTicks() units per second */

int32_t GetTicks(void);
void CloseTimer(void);
int32_t GetMusicTicks(void);
int16_t GetAudioTimeBase(void);
int32_t TimerSeed(void);
void BlitStart(int16_t keep);
void BlitCopy(uint8_t *src, int16_t rows, int16_t bytes, int16_t skip);
void BlitMasked(uint8_t *image, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip);
void BlitMaskedShifted(uint8_t *image, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip,
                       int16_t shift);
void FillPlaneWords(int16_t rows, int16_t bytes, int16_t pattern);
void MaskPlaneWords(int16_t xor_mask, int16_t and_mask, int16_t rows, int16_t bytes);
void BlitPatternRows(int16_t rows, int16_t bytes, uint16_t *patterns, int16_t first);
int8_t BlitTestOverlap(uint8_t *image, int16_t rows, int16_t bytes, int16_t skip,
                       int16_t first_mask, int16_t last_mask, int16_t shift);
void BlitShifted(uint8_t *image, int16_t rows, int16_t bytes, int16_t skip, int16_t first_mask,
                 int16_t last_mask, int16_t shift);
void BlitMaskedPlanes(uint8_t *image, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip,
                      int16_t first_mask, int16_t last_mask, int16_t shift);
void InitMusicTimer(void);

#endif
