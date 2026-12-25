/* custom.c - the custom chips and CIA A of the Amiga on the host: fake
 * registers in memory (pod_custom.h, CUSTOM_ADDR and CIAA_ADDR) that are
 * given their effect here.
 *
 * The game writes the registers as plain memory and nothing traps the
 * writes, so the effects come in two ways:
 *
 * - the blitter (HostBlitterRun) is run by the functions the game always
 *   calls around a blit: OwnBlitter, WaitBlit and DisownBlitter
 *   (host/display.c).  BlitStart and BlitPatternRows write BLTSIZE and then
 *   call one of them before they look at the result, so a blit that is
 *   done at that moment looks to the game exactly like one done by the
 *   hardware in the background.  BLTSIZE is write only on the Amiga: the
 *   host clears it to mark the blit done.
 *
 * - the beam position (VPOSR, VHPOSR), DMACON and INTENA/INTREQ are kept
 *   by a thread of their own (beam_thread).  The sound driver waits for the
 *   next raster line in a loop that only reads VHPOSR (sound_driver.c), with
 *   no call the host could use, so something must change the register while
 *   that loop runs; a thread is the simplest way.  It runs every
 *   millisecond: a wait for "the next line" lasts up to 1 ms instead of
 *   64 us, which only delays the restart of a sound a little.
 *
 * Words in the memory of the game (bitplanes, images, masks) are in the
 * byte order of the Amiga, as the game writes them byte by byte: the
 * blitter reads and writes its words high byte first.  The registers
 * themselves are native numbers (the fields of struct CustomChips).
 *
 * What the host does differently:
 * - DMACONR: bit 6 (blitter DMA enabled) stays 0.  The game reads the busy
 *   bit as "the high byte, bit 6" (blitter.h, CUSTOM_CHIPS.dmaconr.high);
 *   on a little-endian machine that byte is the low half of the register,
 *   so with bit 6 always clear the wait loops end.  The blitter is never
 *   busy (bit 14) when the game looks, BZERO (bit 13) is kept as on the
 *   Amiga.
 * - line mode (BLTCON1 bit 0) is not emulated: the game never uses it.
 * - the audio registers, the audio bits of DMACON and the filter bit of
 *   CIA A (PRA bit 1, the power LED) are given their effect by Paula in
 *   host/audio.c (phase 4): it reads AUDxLC/LEN/PER/VOL as the hardware
 *   does, takes the audio DMA bits with HostCustomAudioDma and the filter
 *   with HostCustomFilterOn.
 */
#include <SDL.h>
#include <string.h>
#include "host.h"
#include "pod_custom.h"

uint32_t HostCustomRegs[0x80];          /* $DFF000-$DFF1FF */
uint8_t HostCiaaRegs[0x10];             /* $BFE001 + $100 * n */

/* the custom registers by offset ($DFF000 + offset) */
#define REG(offset)  (((volatile uint16_t *)HostCustomRegs)[(offset) >> 1])
#define R_DMACONR    0x002
#define R_VPOSR      0x004
#define R_VHPOSR     0x006
#define R_INTENAR    0x01c
#define R_INTREQR    0x01e
#define R_DMACON     0x096
#define R_INTENA     0x09a
#define R_INTREQ     0x09c

#define SETCLR       0x8000             /* DMACON, INTENA, INTREQ: set (else clear) */
#define DMAF_BLTEN   0x0040
#define DMAF_BZERO   0x2000

/* PAL: 312 lines of 64 us, 227 colour clocks a line */
#define PAL_LINES        312
#define LINE_MICROS      64
#define LINE_CLOCKS      227
#define FRAME_MICROS     (PAL_LINES * LINE_MICROS)

#define DMAF_AUDIO   0x000f             /* the DMA of the four audio channels */

static SDL_Thread *beam;
static SDL_atomic_t beam_stop;
static Uint64 beam_start;
static uint16_t dmacon_state, intena_state, intreq_state;
/* DMACON is taken by the beam thread and by Paula (host/audio.c, main
 * context): the lock keeps dmacon_state and audio_stopped whole */
static SDL_SpinLock dmacon_lock;
/* the audio channels the game switched off since Paula last looked: a
 * channel switched off and on again between two looks restarts from its
 * AUDxLC, as on the hardware */
static uint16_t audio_stopped;

/* the microseconds since the custom chips started */
static Uint64 beam_micros(void)
{
    Uint64 now = SDL_GetPerformanceCounter() - beam_start;

    return now * 1000000u / SDL_GetPerformanceFrequency();
}

/* the beam position of the PAL display at this moment */
static void update_beam(void)
{
    unsigned in_frame = (unsigned)(beam_micros() % FRAME_MICROS);
    unsigned line = in_frame / LINE_MICROS;
    unsigned clock = (in_frame % LINE_MICROS) * LINE_CLOCKS / LINE_MICROS;

    REG(R_VHPOSR) = (uint16_t)(((line & 0xff) << 8) | (clock & 0xff));
    REG(R_VPOSR) = (uint16_t)(0x8000 | (line >> 8));    /* long frame, V8 */
}

/* a write register with set/clear semantics: what the game wrote since the
 * last look is taken out (0 = no write: bit 15 clear and no bits means
 * "clear nothing") and applied to *state */
static int take_setclr(int offset, uint16_t *state)
{
    uint16_t v = __atomic_exchange_n(&REG(offset), 0, __ATOMIC_SEQ_CST);

    if (v == 0)
        return 0;
    if (v & SETCLR)
        *state |= v & 0x7fff;
    else
        *state &= (uint16_t)~v;
    return 1;
}

/* DMACONR from dmacon_state (with the lock held) */
static void dmaconr_from_state(void)
{
    uint16_t enabled = dmacon_state & 0x07ff & ~DMAF_BLTEN;

    __atomic_and_fetch(&REG(R_DMACONR), (uint16_t)~0x07ff, __ATOMIC_SEQ_CST);
    __atomic_or_fetch(&REG(R_DMACONR), enabled, __ATOMIC_SEQ_CST);
}

/* a DMACON write of the game, if there is one (with the lock held) */
static void take_dmacon(void)
{
    uint16_t before = dmacon_state;

    if (take_setclr(R_DMACON, &dmacon_state)) {
        audio_stopped |= before & ~dmacon_state & DMAF_AUDIO;
        dmaconr_from_state();
    }
}

/* the read registers that follow DMACON, INTENA and INTREQ */
static void update_control(void)
{
    SDL_AtomicLock(&dmacon_lock);
    take_dmacon();
    SDL_AtomicUnlock(&dmacon_lock);
    if (take_setclr(R_INTENA, &intena_state))
        REG(R_INTENAR) = intena_state;
    if (take_setclr(R_INTREQ, &intreq_state))
        REG(R_INTREQR) = intreq_state;
}

static int beam_thread(void *unused)
{
    (void)unused;
    while (!SDL_AtomicGet(&beam_stop)) {
        update_beam();
        update_control();
        SDL_Delay(1);
    }
    return 0;
}

void HostCustomInit(void)
{
    beam_start = SDL_GetPerformanceCounter();
    update_beam();
    if (beam == NULL) {
        SDL_AtomicSet(&beam_stop, 0);
        beam = SDL_CreateThread(beam_thread, "pod beam", NULL);
        if (beam == NULL)
            HostFatal("SDL thread of the beam position: %s", SDL_GetError());
    }
}

/* main context (host/audio.c): the audio DMA bits as they are now, after
 * a DMACON write of the game not yet taken; *stopped: the channels the
 * game switched off since the last call */
uint16_t HostCustomAudioDma(uint16_t *stopped)
{
    uint16_t on;

    SDL_AtomicLock(&dmacon_lock);
    take_dmacon();
    on = dmacon_state & DMAF_AUDIO;
    *stopped = audio_stopped;
    audio_stopped = 0;
    SDL_AtomicUnlock(&dmacon_lock);
    return on;
}

/* main context: a DMACON write of audio.device (host/audio.c), at once */
void HostCustomSetAudioDma(uint16_t value)
{
    SDL_AtomicLock(&dmacon_lock);
    take_dmacon();
    if (value & SETCLR)
        dmacon_state |= value & DMAF_AUDIO;
    else
        dmacon_state &= (uint16_t)~(value & DMAF_AUDIO);
    dmaconr_from_state();
    SDL_AtomicUnlock(&dmacon_lock);
}

/* the audio filter of the Amiga: on while bit 1 of CIA A PRA (the power
 * LED, active low) is clear */
int HostCustomFilterOn(void)
{
    return !(HostCiaaRegs[0] & 0x02);
}

void HostCustomQuit(void)
{
    if (beam != NULL) {
        SDL_AtomicSet(&beam_stop, 1);
        SDL_WaitThread(beam, NULL);
        beam = NULL;
    }
}

/* ---- the blitter */

/* a word of the memory of the game, in the byte order of the Amiga */
static uint16_t peek_word(uint32_t address)
{
    const uint8_t *p = LONG_TO_ADDR(const uint8_t *, address);

    return (uint16_t)((p[0] << 8) | p[1]);
}

static void poke_word(uint32_t address, uint16_t value)
{
    uint8_t *p = LONG_TO_ADDR(uint8_t *, address);

    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

/* the logic function of BLTCON0 on the three sources */
static uint16_t minterm(unsigned lf, uint16_t a, uint16_t b, uint16_t c)
{
    uint16_t d = 0;

    if (lf & 0x80) d |= a & b & c;
    if (lf & 0x40) d |= a & b & ~c;
    if (lf & 0x20) d |= a & ~b & c;
    if (lf & 0x10) d |= a & ~b & ~c;
    if (lf & 0x08) d |= ~a & b & c;
    if (lf & 0x04) d |= ~a & b & ~c;
    if (lf & 0x02) d |= ~a & ~b & c;
    if (lf & 0x01) d |= ~a & ~b & ~c;
    return d;
}

/* area fill of one word, from its right edge to the left (the blit runs
 * descending); *carry is the fill state between the words of a row */
static uint16_t fill_word(uint16_t d, int exclusive, int *carry)
{
    uint16_t out = 0;
    int bit;

    for (bit = 0; bit < 16; bit++) {
        int set = (d >> bit) & 1;

        if (set)
            *carry ^= 1;
        /* inclusive: both edges stay; exclusive: the left edge goes */
        if (*carry || (set && !exclusive))
            out |= (uint16_t)(1u << bit);
    }
    return out;
}

/* runs the blit the game started by writing BLTSIZE, if there is one:
 * channels A, B, C and D, minterms, shifts, first and last word masks,
 * modulos, descending mode and area fill; the pointers end where the
 * hardware leaves them, and DMACONR gets BZERO */
void HostBlitterRun(void)
{
    volatile struct CustomChips *c = CUSTOM;
    unsigned size = c->bltsize, con0, con1, rows, words, row, w;
    int use_a, use_b, use_c, use_d, desc, fill, a_shift, b_shift, carry;
    int32_t step, a_mod, b_mod, c_mod, d_mod;
    uint32_t a_pt, b_pt, c_pt, d_pt;
    uint16_t a_old = 0, b_old = 0, a_word, b_word, c_word, d_word, any = 0;

    if (size == 0)
        return;
    c->bltsize = 0;
    con0 = c->bltcon0;
    con1 = c->bltcon1;
    rows = size >> 6 ? size >> 6 : 1024;
    words = size & 0x3f ? size & 0x3f : 64;
    if (con1 & 1) {
        HOST_TRACE("blitter: line mode (BLTCON1 $%04x) is not emulated", con1);
        return;
    }
    use_a = (con0 >> 11) & 1;
    use_b = (con0 >> 10) & 1;
    use_c = (con0 >> 9) & 1;
    use_d = (con0 >> 8) & 1;
    a_shift = (int)(con0 >> 12);
    b_shift = (int)(con1 >> 12);
    desc = (con1 >> 1) & 1;
    fill = (con1 & 0x18) != 0;
    step = desc ? -2 : 2;
    /* the modulos are signed and in bytes; descending they go backwards too */
    a_mod = (int16_t)c->bltamod;
    b_mod = (int16_t)c->bltbmod;
    c_mod = (int16_t)c->bltcmod;
    d_mod = (int16_t)c->bltdmod;
    if (desc) {
        a_mod = -a_mod;
        b_mod = -b_mod;
        c_mod = -c_mod;
        d_mod = -d_mod;
    }
    a_pt = c->bltapt;
    b_pt = c->bltbpt;
    c_pt = c->bltcpt;
    d_pt = c->bltdpt;
    for (row = 0; row < rows; row++) {
        carry = (con1 >> 2) & 1;        /* FCI: the fill state at the start of a row */
        for (w = 0; w < words; w++) {
            uint16_t a_raw;
            uint32_t a_both, b_both;

            if (use_a) {
                c->bltadat = peek_word(a_pt);
                a_pt += (uint32_t)step;
            }
            a_raw = c->bltadat;
            if (w == 0)
                a_raw &= c->bltafwm;
            if (w == words - 1)
                a_raw &= c->bltalwm;
            if (use_b) {
                c->bltbdat = peek_word(b_pt);
                b_pt += (uint32_t)step;
            }
            /* the shifters: right ascending, left descending, with the bits
             * of the previous word of the same source */
            if (desc) {
                a_both = ((uint32_t)a_raw << 16 | a_old) << a_shift;
                b_both = ((uint32_t)c->bltbdat << 16 | b_old) << b_shift;
                a_word = (uint16_t)(a_both >> 16);
                b_word = (uint16_t)(b_both >> 16);
            } else {
                a_both = ((uint32_t)a_old << 16 | a_raw) >> a_shift;
                b_both = ((uint32_t)b_old << 16 | c->bltbdat) >> b_shift;
                a_word = (uint16_t)a_both;
                b_word = (uint16_t)b_both;
            }
            a_old = a_raw;
            b_old = c->bltbdat;
            if (use_c) {
                c->bltcdat = peek_word(c_pt);
                c_pt += (uint32_t)step;
            }
            c_word = c->bltcdat;
            d_word = minterm(con0 & 0xff, a_word, b_word, c_word);
            if (fill)
                d_word = fill_word(d_word, (con1 >> 4) & 1, &carry);
            any |= d_word;
            c->bltddat = d_word;
            if (use_d) {
                poke_word(d_pt, d_word);
                d_pt += (uint32_t)step;
            }
        }
        if (use_a)
            a_pt += (uint32_t)a_mod;
        if (use_b)
            b_pt += (uint32_t)b_mod;
        if (use_c)
            c_pt += (uint32_t)c_mod;
        if (use_d)
            d_pt += (uint32_t)d_mod;
    }
    c->bltapt = a_pt;
    c->bltbpt = b_pt;
    c->bltcpt = c_pt;
    c->bltdpt = d_pt;
    if (any)
        __atomic_and_fetch(&REG(R_DMACONR), (uint16_t)~DMAF_BZERO, __ATOMIC_SEQ_CST);
    else
        __atomic_or_fetch(&REG(R_DMACONR), (uint16_t)DMAF_BZERO, __ATOMIC_SEQ_CST);
}
