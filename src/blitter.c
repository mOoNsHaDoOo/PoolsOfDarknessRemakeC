/* blitter.c - module m54424 ($54424-$54CD2) of the original program.
 *
 * The game clock (timer device) and the blitter routines.  A blitter
 * operation is prepared in the shadow copy of the registers (Blit.con0
 * ... Blit.size, $77F5A) and started by BlitStart (src/blit_start.c),
 * always with the drawing position (DrawPosAddr) as destination; widths
 * are in bytes (even), modulos in bytes.  Also the music timer task.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * Custom chip registers are accessed with the sizes of the original.
 */
#include "pod.h"
#include "pod_amiga.h"
#include "pod_vars.h"

/* minterms (BLTCON0: channels used and logic function) */
#define BLT_COPY_A          0x09f0  /* D = A */
#define BLT_FILL            0x01f0  /* D = A data register */
#define BLT_MASKED          0x0fca  /* D = A ? B : C (A mask, B image) */
#define BLT_MASK_XOR        0x036c  /* D = (C & A data) ^ B data */
#define BLT_TEST_AND        0x0aa0  /* A & C, D off: only the zero flag */
#define BLT_SHIFTED         0x0bfa  /* D = A | C */
#define BLT_SHIFT(n)        ((n) << 12)
#define BLT_SIZE(rows, bytes) (((rows) << 6) + ((bytes) >> 1))

#define DMAF_BLTDONE        0x4000  /* DMACONR: blitter busy */
#define DMAF_BLTNZERO       0x2000  /* DMACONR: the result was zero */
#define DMAB_BLTDONE_HI     0x40    /* DMAF_BLTDONE, in the high byte */

#define MUSIC_TICK_MICROS   10000   /* the music task wakes 100 times a second */

/* the blitter registers prepared for BlitStart */
#define Blit BlitShadow.regs

/* set when the display is open: rows of 40 bytes (otherwise 80) */
#define BITMAP_ROW_BYTES  (NarrowRows ? 40 : 80)


extern struct TimeRequest *MusicTimerRequest;   /* $755DC */

extern __far char MusicTimerDeviceName[];       /* $54CC4 */

/*
 * GetTicks   [$54424]
 * The game clock: 72 ticks a second since the timer was opened.
 */
int32_t GetTicks(void)
{
    int32_t ticks;

    DoIO(TimerRequest);
    ticks = (TimerRequest->seconds - TimerBaseSeconds) * TICKS_PER_SEC;
    return ticks + (int32_t)(TimerRequest->micros / 13888);
}

/*
 * CloseTimer   [$54462]
 * Stops the music timer task, then closes timer.device and frees its
 * request and reply port.
 */
void CloseTimer(void)
{
    StopMusicTask();
    CloseDevice(TimerRequest);
    DeletePort(TimerRequest->reply_port);
    FreeMem(TimerRequest, sizeof(struct TimeRequest));
}

/*
 * GetMusicTicks   [$54492]
 * The music clock: 200 ticks a second.
 */
int32_t GetMusicTicks(void)
{
    int32_t ticks;

    DoIO(TimerRequest);
    ticks = (TimerRequest->seconds - TimerBaseSeconds) * 200;
    return ticks + (int32_t)(TimerRequest->micros / 5000);
}

/*
 * GetAudioTimeBase   [$544d4]
 * The constant time base (12000) SongTimeToTicks divides song tempos by.
 */
int16_t GetAudioTimeBase(void)
{
    return 12000;
}

/*
 * TimerSeed   [$544da]
 * A seed for the random numbers from the time the game started.
 */
int32_t TimerSeed(void)
{
#ifdef POD_HOST
    /* POD_SEED fixes the seed (phase 5: the same random numbers as an
     * Amiga build whose TimerSeed returns that number) */
    return HostSeed((int32_t)((TimerBaseSeconds << 10) + TimerBaseMicros));
#else
    return (int32_t)((TimerBaseSeconds << 10) + TimerBaseMicros);
#endif
}

/*
 * BlitCopy   [$5454a]
 * Copies rows x bytes from src (skip bytes after each row) to the
 * drawing position.
 */
void BlitCopy(uint8_t *src, int16_t rows, int16_t bytes, int16_t skip)
{
    Blit.con0 = BLT_COPY_A;
    Blit.con1 = 0;
    Blit.last_mask = 0xffff;
    Blit.first_mask = 0xffff;
    Blit.a_ptr = src;
    Blit.d_ptr = DrawPosAddr();
    Blit.a_mod = skip;
    Blit.d_mod = BITMAP_ROW_BYTES - bytes;
    Blit.size = BLT_SIZE(rows, bytes);
    BlitStart(0);
}

/*
 * BlitMasked   [$545ae]
 * Copies image through mask (both rows x bytes, skip after each row) to
 * the drawing position.
 */
void BlitMasked(uint8_t *image, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip)
{
    Blit.con0 = BLT_MASKED;
    Blit.con1 = 0;
    Blit.last_mask = 0xffff;
    Blit.first_mask = 0xffff;
    Blit.a_ptr = mask;
    Blit.b_ptr = image;
    Blit.d_ptr = Blit.c_ptr = DrawPosAddr();
    Blit.a_mod = Blit.b_mod = skip;
    Blit.c_mod = Blit.d_mod = BITMAP_ROW_BYTES - bytes;
    Blit.size = BLT_SIZE(rows, bytes);
    BlitStart(0);
}

/*
 * BlitMaskedShifted   [$54626]
 * BlitMasked with image and mask shifted right by shift pixels: one more
 * word a row, the last one masked out.
 * Never called by the game (docs/UNUSED.md).
 */
void BlitMaskedShifted(uint8_t *image, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip,
                       int16_t shift)
{
    uint16_t con1 = BLT_SHIFT(shift & 0xf);

    Blit.first_mask = 0xffff;
    Blit.last_mask = 0;
    Blit.con0 = con1 + BLT_MASKED;
    Blit.con1 = con1;
    Blit.a_ptr = mask;
    Blit.b_ptr = image;
    Blit.d_ptr = Blit.c_ptr = DrawPosAddr();
    Blit.a_mod = Blit.b_mod = skip - 2;
    Blit.c_mod = Blit.d_mod = BITMAP_ROW_BYTES - bytes - 2;
    Blit.size = BLT_SIZE(rows, bytes) + 1;
    BlitStart(0);
}

/*
 * FillPlaneWords   [$546b2]
 * Fills rows x bytes at the drawing position with the word pattern.  One
 * row is done by the processor, and the drawing position moves on (sic:
 * by half a row).
 * Never called by the game (docs/UNUSED.md).
 */
void FillPlaneWords(int16_t rows, int16_t bytes, int16_t pattern)
{
    uint16_t *dst;
    int16_t words;

    if (rows <= 1) {
        words = bytes >> 1;
        dst = DrawPosAddr();
        while (--words >= 0)
            *dst++ = pattern;
        DrawAddress += NarrowRows ? 20 : 40;
    } else {
        Blit.con0 = BLT_FILL;
        Blit.con1 = 0;
        Blit.last_mask = 0xffff;
        Blit.first_mask = 0xffff;
        Blit.d_ptr = DrawPosAddr();
        Blit.d_mod = BITMAP_ROW_BYTES - bytes;
        Blit.a_data = pattern;
        Blit.size = BLT_SIZE(rows, bytes);
        BlitStart(0);
    }
}

/*
 * MaskPlaneWords   [$54740]
 * screen = (screen & and_mask) ^ xor_mask for rows x bytes at the drawing
 * position (one row by the processor, as in FillPlaneWords).
 * Never called by the game (docs/UNUSED.md).
 */
void MaskPlaneWords(int16_t xor_mask, int16_t and_mask, int16_t rows, int16_t bytes)
{
    uint16_t *dst;
    int16_t words;

    if (rows <= 1) {
        words = bytes >> 1;
        dst = DrawPosAddr();
        while (--words >= 0) {
            *dst = (*dst & and_mask) ^ xor_mask;
            dst++;
        }
        DrawAddress += NarrowRows ? 20 : 40;
    } else {
        Blit.con0 = BLT_MASK_XOR;
        Blit.con1 = 0;
        Blit.last_mask = 0xffff;
        Blit.first_mask = 0xffff;
        Blit.d_ptr = Blit.c_ptr = DrawPosAddr();
        Blit.c_mod = Blit.d_mod = BITMAP_ROW_BYTES - bytes;
        Blit.a_data = and_mask;
        Blit.b_data = xor_mask;
        Blit.size = BLT_SIZE(rows, bytes);
        BlitStart(0);
    }
}

/*
 * BlitPatternRows   [$547e6]
 * Fills rows rows of bytes at the drawing position, one blit per row,
 * each with the next word of a 16-word pattern table (from index first).
 * Never called by the game (docs/UNUSED.md).
 */
void BlitPatternRows(int16_t rows, int16_t bytes, uint16_t *patterns, int16_t first)
{
    uint16_t size;

    Blit.con0 = BLT_FILL;
    Blit.con1 = 0;
    Blit.last_mask = 0xffff;
    Blit.first_mask = 0xffff;
    Blit.d_ptr = DrawPosAddr();
    Blit.d_mod = BITMAP_ROW_BYTES - bytes;
    Blit.a_data = patterns[first & 0xf];
    Blit.size = size = BLT_SIZE(1, bytes);
    BlitStart(1);                       /* keeps the blitter */
    while (--rows > 0) {
        first++;
        do
            WaitBlit();
        while (DMACONR_HIGH(CUSTOM_CHIPS.dmaconr) & DMAB_BLTDONE_HI);
        CUSTOM_CHIPS.bltadat = patterns[first & 0xf];
        CUSTOM_CHIPS.bltsize = size;          /* the destination goes on by itself */
    }
    DisownBlitter();
}

/*
 * BlitTestOverlap   [$54890]
 * Does the image (rows x bytes, skip after each row, first and last word
 * masks, shifted right by shift pixels) have bits in common with the
 * drawing position?  Only the blitter zero flag is used.  A shifted image
 * needs one more word a row: with last_mask $FFFF the blit is just made
 * wider, otherwise the last column is tested by a second call.
 * Never called by the game (docs/UNUSED.md).
 */
int8_t BlitTestOverlap(uint8_t *image, int16_t rows, int16_t bytes, int16_t skip,
                       int16_t first_mask, int16_t last_mask, int16_t shift)
{
    uint16_t status;
    int8_t hit;

    shift &= 0xf;
    Blit.first_mask = first_mask;
    Blit.last_mask = last_mask;
    Blit.con1 = BLT_SHIFT(shift);
    Blit.con0 = Blit.con1 + BLT_TEST_AND;
    Blit.a_ptr = image;
    Blit.c_ptr = DrawPosAddr();
    Blit.a_mod = skip;
    Blit.c_mod = BITMAP_ROW_BYTES - bytes;
    Blit.size = BLT_SIZE(rows, bytes);
    if (shift) {
        Blit.last_mask = 0;
        if (last_mask == -1) {
            Blit.a_mod -= 2;
            Blit.c_mod -= 2;
            Blit.size++;
            shift = 0;
        }
    }
    BlitStart(1);
    do {
        WaitBlit();
        status = CUSTOM_CHIPS.dmaconr.word;
    } while (status & DMAF_BLTDONE);
    hit = (status & DMAF_BLTNZERO) ? 0 : 1;
    DisownBlitter();
    if (!hit && shift) {
        DrawAddress += bytes - 2;
        hit = BlitTestOverlap(image + (int32_t)(bytes >> 1) * 2 - 2, rows, 2, skip + bytes - 2,
                              last_mask, -1, shift);
        DrawAddress -= bytes - 2;
    }
    return hit;
}

/*
 * BlitShifted   [$549a8]
 * ORs the image (rows x bytes, skip, word masks, shifted right by shift
 * pixels) into the drawing position; for the extra word see
 * BlitTestOverlap.
 * Never called by the game (docs/UNUSED.md).
 */
void BlitShifted(uint8_t *image, int16_t rows, int16_t bytes, int16_t skip, int16_t first_mask,
                 int16_t last_mask, int16_t shift)
{
    shift &= 0xf;
    Blit.first_mask = first_mask;
    Blit.last_mask = last_mask;
    Blit.con1 = BLT_SHIFT(shift);
    Blit.con0 = Blit.con1 + BLT_SHIFTED;
    Blit.a_ptr = image;
    Blit.d_ptr = Blit.c_ptr = DrawPosAddr();
    Blit.a_mod = skip;
    Blit.c_mod = Blit.d_mod = BITMAP_ROW_BYTES - bytes;
    Blit.size = BLT_SIZE(rows, bytes);
    if (shift) {
        Blit.last_mask = 0;
        if (last_mask == -1) {
            Blit.a_mod -= 2;
            Blit.c_mod -= 2;
            Blit.d_mod -= 2;
            Blit.size++;
            shift = 0;
        }
    }
    BlitStart(0);
    if (shift) {
        DrawAddress += bytes - 2;
        BlitShifted(image + (int32_t)(bytes >> 1) * 2 - 2, rows, 2, skip + bytes - 2,
                    last_mask, -1, shift);
        DrawAddress -= bytes - 2;
    }
}

/*
 * BlitMaskedPlanes   [$54a9a]
 * BlitMasked with word masks and a shift (see BlitTestOverlap).
 * Never called by the game (docs/UNUSED.md).
 */
void BlitMaskedPlanes(uint8_t *image, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip,
                      int16_t first_mask, int16_t last_mask, int16_t shift)
{
    shift &= 0xf;
    Blit.first_mask = first_mask;
    Blit.last_mask = last_mask;
    Blit.con1 = BLT_SHIFT(shift);
    Blit.con0 = Blit.con1 + BLT_MASKED;
    Blit.a_ptr = mask;
    Blit.b_ptr = image;
    Blit.d_ptr = Blit.c_ptr = DrawPosAddr();
    Blit.a_mod = Blit.b_mod = skip;
    Blit.c_mod = Blit.d_mod = BITMAP_ROW_BYTES - bytes;
    Blit.size = BLT_SIZE(rows, bytes);
    if (shift) {
        Blit.last_mask = 0;
        if (last_mask == -1) {
            Blit.a_mod -= 2;
            Blit.b_mod -= 2;
            Blit.c_mod -= 2;
            Blit.d_mod -= 2;
            Blit.size++;
            shift = 0;
        }
    }
    BlitStart(0);
    if (shift) {
        DrawAddress += bytes - 2;
        BlitMaskedPlanes(image + (int32_t)(bytes >> 1) * 2 - 2,
                         mask + (int32_t)(bytes >> 1) * 2 - 2,
                         rows, 2, skip + bytes - 2, last_mask, -1, shift);
        DrawAddress -= bytes - 2;
    }
}

/*
 * InitMusicTimer   [$54bae]
 * The music task: opens its own timer request and calls the music player
 * 100 times a second with the music clock, until MusicTaskRun is cleared;
 * then closes the timer, says it is finished and waits to be removed.
 */
void InitMusicTimer(void)
{
    CallSavingA4();
    MusicTimerRequest = AllocMem(sizeof(struct TimeRequest),
                                 MEMF_PUBLIC_CHIP_CLEAR);
    MusicTimerRequest->node_type = NT_MESSAGE;
    MusicTimerRequest->node_pri = 0;
    MusicTimerRequest->reply_port = CreatePort(NULL, 0);
    OpenDevice(MusicTimerDeviceName, 0, MusicTimerRequest, 0);
    while (MusicTaskRun) {
        MusicTimerRequest->command = TR_ADDREQUEST;
        MusicTimerRequest->seconds = 0;
        MusicTimerRequest->micros = MUSIC_TICK_MICROS;
        DoIO(MusicTimerRequest);
        MusicTimerRequest->command = TR_GETSYSTIME;
        DoIO(MusicTimerRequest);
        CallMusicHook((MusicTimerRequest->seconds - TimerBaseSeconds) * 200
                      + MusicTimerRequest->micros / 5000);
    }
    CloseDevice(MusicTimerRequest);
    DeletePort(MusicTimerRequest->reply_port);
    FreeMem(MusicTimerRequest, sizeof(struct TimeRequest));
    MusicTaskAlive = 0;
    SetTaskPri(MusicTask, -1);
    for (;;)
        ;
}
