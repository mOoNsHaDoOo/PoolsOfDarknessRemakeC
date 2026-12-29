/* test_blitter.c - the custom chips of host/custom.c and host/audio.c on
 * synthetic input (docs/PORTING.md, phases 2, 4 and 7): no game data, no
 * window, no sound card (SDL is linked but only its atomics run; the sound
 * goes to a WAV file).
 *
 * Blitter: known blits (copy, clear with BZERO, shifted copy with masks,
 * the area fill inclusive and exclusive) and a few thousand random ones
 * (channels, minterms, shifts, masks, modulos, ascending and descending)
 * against a reference written here bit by bit from the description of the
 * hardware, with the pointers where the hardware leaves them.
 *
 * Paula: a square wave of 4 bytes played by the DMA of channel 0 straight
 * from the registers (AUDxLC/LEN/PER/VOL, DMACON) with the filters off:
 * the frequency is the colour clock / (period * bytes), the level the
 * sample times the volume, the channel goes to the left only; channel 1 at
 * half volume to the right.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "host.h"
#include "pod_custom.h"

/* ---- what the files under test need of the rest of host/ */
int HostTraceOn;
static uint64_t now_micros;

void HostTrace(const char *fmt, ...)
{
    (void)fmt;
}

void HostFatal(const char *fmt, ...)
{
    fprintf(stderr, "test_blitter: HostFatal: %s\n", fmt);
    exit(3);
}

uint64_t HostMicros(void)
{
    return now_micros;
}

void HostAudioDone(void *request, int error)
{
    (void)request;
    (void)error;
}

/* ---- the reference blitter */

static int bit_of(uint16_t w, int p)            /* p 0: the leftmost bit */
{
    return (w >> (15 - p)) & 1;
}

struct Blit {
    unsigned con0, con1, rows, words;
    uint16_t afwm, alwm, adat, bdat, cdat;
    int16_t amod, bmod, cmod, dmod;
    uint32_t apt, bpt, cpt, dpt;
};

static uint16_t ref_peek(const uint8_t *mem, uint32_t base, uint32_t a)
{
    return (uint16_t)(mem[a - base] << 8 | mem[a - base + 1]);
}

/* mem: a copy of the memory at `base'; the result in mem, the pointers in b */
static int ref_blit(struct Blit *b, uint8_t *mem, uint32_t base)
{
    int desc = (b->con1 >> 1) & 1, fill = (b->con1 & 0x18) != 0, excl = (b->con1 >> 4) & 1;
    int use[4] = { (b->con0 >> 11) & 1, (b->con0 >> 10) & 1,
                   (b->con0 >> 9) & 1, (b->con0 >> 8) & 1 };
    int ash = (int)(b->con0 >> 12), bsh = (int)(b->con1 >> 12), step = desc ? -2 : 2;
    uint16_t aprev = 0, bprev = 0, adat = b->adat, bdat = b->bdat, cdat = b->cdat;
    unsigned r, w;
    int p, any = 0;

    for (r = 0; r < b->rows; r++) {
        uint16_t row[64];
        int carry = (b->con1 >> 2) & 1;

        for (w = 0; w < b->words; w++) {
            uint16_t acur, d = 0;

            if (use[0]) {
                adat = ref_peek(mem, base, b->apt);
                b->apt += (uint32_t)step;
            }
            acur = adat;
            if (w == 0)
                acur &= b->afwm;
            if (w == b->words - 1)
                acur &= b->alwm;
            if (use[1]) {
                bdat = ref_peek(mem, base, b->bpt);
                b->bpt += (uint32_t)step;
            }
            if (use[2]) {
                cdat = ref_peek(mem, base, b->cpt);
                b->cpt += (uint32_t)step;
            }
            /* each bit of the shifted word: from this word or the one before */
            for (p = 0; p < 16; p++) {
                int ab, bb, cb, idx;

                if (!desc) {
                    ab = p - ash >= 0 ? bit_of(acur, p - ash) : bit_of(aprev, p - ash + 16);
                    bb = p - bsh >= 0 ? bit_of(bdat, p - bsh) : bit_of(bprev, p - bsh + 16);
                } else {
                    ab = p + ash < 16 ? bit_of(acur, p + ash) : bit_of(aprev, p + ash - 16);
                    bb = p + bsh < 16 ? bit_of(bdat, p + bsh) : bit_of(bprev, p + bsh - 16);
                }
                cb = bit_of(cdat, p);
                idx = ab << 2 | bb << 1 | cb;           /* the minterm: bit idx of LF */
                if ((b->con0 >> idx) & 1)
                    d |= (uint16_t)(1u << (15 - p));
            }
            aprev = acur;
            bprev = bdat;
            row[w] = d;
        }
        /* the area fill: from the rightmost bit of the row (the first one the
         * descending blit makes) to the left; the edges flip the state */
        if (fill) {
            for (w = 0; w < b->words; w++) {
                uint16_t in = row[w], out = 0;

                for (p = 15; p >= 0; p--) {
                    int e = bit_of(in, p);

                    if (e)
                        carry = !carry;
                    if (carry || (e && !excl))
                        out |= (uint16_t)(1u << (15 - p));
                }
                row[w] = out;
            }
        }
        for (w = 0; w < b->words; w++) {
            any |= row[w];
            if (use[3]) {
                mem[b->dpt - base] = (uint8_t)(row[w] >> 8);
                mem[b->dpt - base + 1] = (uint8_t)row[w];
                b->dpt += (uint32_t)step;
            }
        }
        if (use[0])
            b->apt += (uint32_t)(int32_t)(desc ? -b->amod : b->amod);
        if (use[1])
            b->bpt += (uint32_t)(int32_t)(desc ? -b->bmod : b->bmod);
        if (use[2])
            b->cpt += (uint32_t)(int32_t)(desc ? -b->cmod : b->cmod);
        if (use[3])
            b->dpt += (uint32_t)(int32_t)(desc ? -b->dmod : b->dmod);
    }
    return any != 0;
}

/* the same blit on the emulated blitter */
static void hw_blit(const struct Blit *b)
{
    volatile struct CustomChips *c = CUSTOM;

    c->bltcon0 = (uint16_t)b->con0;
    c->bltcon1 = (uint16_t)b->con1;
    c->bltafwm = b->afwm;
    c->bltalwm = b->alwm;
    c->bltadat = b->adat;
    c->bltbdat = b->bdat;
    c->bltcdat = b->cdat;
    c->bltamod = (uint16_t)b->amod;
    c->bltbmod = (uint16_t)b->bmod;
    c->bltcmod = (uint16_t)b->cmod;
    c->bltdmod = (uint16_t)b->dmod;
    c->bltapt = b->apt;
    c->bltbpt = b->bpt;
    c->bltcpt = b->cpt;
    c->bltdpt = b->dpt;
    c->bltsize = (uint16_t)((b->rows & 0x3ff) << 6 | (b->words & 0x3f));
    HostBlitterRun();
}

#define MEM_SIZE  8192
static uint8_t *chip;                   /* in the arena: in the window */
static uint32_t chip_n;                 /* its 32-bit address */

static void put_words(uint32_t at_off, const uint16_t *w, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        chip[at_off + 2 * i] = (uint8_t)(w[i] >> 8);
        chip[at_off + 2 * i + 1] = (uint8_t)w[i];
    }
}

static uint16_t get_word(uint32_t at_off)
{
    return (uint16_t)(chip[at_off] << 8 | chip[at_off + 1]);
}

static int bzero_flag(void)
{
    return (CUSTOM->dmaconr & 0x2000) != 0;
}

static void test_known(void)
{
    static const uint16_t src[4] = { 0x1234, 0x5678, 0x9abc, 0xdef0 };
    struct Blit b;
    int i;

    /* copy A -> D, 2 rows of 2 words */
    memset(chip, 0, MEM_SIZE);
    put_words(0, src, 4);
    memset(&b, 0, sizeof(b));
    b.con0 = 0x09f0;                    /* A, D, D = A */
    b.rows = 2;
    b.words = 2;
    b.afwm = b.alwm = 0xffff;
    b.apt = chip_n;
    b.dpt = chip_n + 100;
    hw_blit(&b);
    for (i = 0; i < 4; i++)
        CHECK_EQ(get_word(100 + 2 * i), src[i]);
    CHECK_EQ(CUSTOM->bltapt, chip_n + 8);
    CHECK_EQ(CUSTOM->bltdpt, chip_n + 108);
    CHECK_EQ(CUSTOM->bltsize, 0);       /* done */
    CHECK(!bzero_flag());

    /* clear: D only, LF 0, with a modulo; BZERO set */
    b.con0 = 0x0100;
    b.dpt = chip_n + 100;
    b.dmod = 2;
    hw_blit(&b);
    CHECK_EQ(get_word(100), 0);
    CHECK_EQ(get_word(102), 0);
    CHECK_EQ(get_word(104), 0x9abc);    /* skipped by the modulo */
    CHECK_EQ(get_word(106), 0);
    CHECK_EQ(get_word(108), 0);
    CHECK(bzero_flag());

    /* A shifted right by 4, masks on the first and last word */
    memset(chip, 0, MEM_SIZE);
    put_words(0, src, 2);
    b.con0 = 0x49f0;
    b.rows = 1;
    b.words = 2;
    b.afwm = 0x0fff;
    b.alwm = 0xff00;
    b.dmod = 0;
    b.apt = chip_n;
    b.dpt = chip_n + 200;
    hw_blit(&b);
    CHECK_EQ(get_word(200), 0x0023);    /* 0x0234 >> 4 */
    CHECK_EQ(get_word(202), 0x4560);    /* 0x234 << 12 | 0x5600 >> 4 */

    /* area fill of one row of 2 words, descending (from the right) */
    {
        static const uint16_t edges[2] = { 0x0400, 0x0020 };

        memset(chip, 0, MEM_SIZE);
        put_words(0, edges, 2);
        b.con0 = 0x09f0;
        b.con1 = 0x0008 | 0x0002;       /* inclusive fill, descending */
        b.afwm = b.alwm = 0xffff;
        b.apt = chip_n + 2;
        b.dpt = chip_n + 302;
        hw_blit(&b);
        CHECK_EQ(get_word(300), 0x07ff);
        CHECK_EQ(get_word(302), 0xffe0);
        b.con1 = 0x0010 | 0x0002;       /* exclusive: the left edge goes */
        b.apt = chip_n + 2;
        b.dpt = chip_n + 302;
        hw_blit(&b);
        CHECK_EQ(get_word(300), 0x03ff);
        CHECK_EQ(get_word(302), 0xffe0);
    }
}

static void test_random(void)
{
    static uint8_t ref[MEM_SIZE];
    int n, bad = 0;

    for (n = 0; n < 3000; n++) {
        struct Blit b, r;
        int desc = (int)(test_rand() & 1), span, i;
        uint32_t region[4];

        memset(&b, 0, sizeof(b));
        b.rows = 1 + test_rand() % 6;
        b.words = 1 + test_rand() % 8;
        b.con0 = (test_rand() & 0xf000) | (test_rand() & 0x0f00) | (test_rand() & 0xff);
        b.con1 = (test_rand() & 0xf000) | (desc ? 2 : 0);
        if (test_rand() % 4 == 0)
            b.con1 |= (test_rand() % 2 ? 0x08 : 0x10) | (test_rand() & 4);
        b.afwm = (uint16_t)test_rand();
        b.alwm = (uint16_t)test_rand();
        b.adat = (uint16_t)test_rand();
        b.bdat = (uint16_t)test_rand();
        b.cdat = (uint16_t)test_rand();
        b.amod = (int16_t)(2 * (test_rand() % 5));
        b.bmod = (int16_t)(2 * (test_rand() % 5));
        b.cmod = (int16_t)(2 * (test_rand() % 5));
        b.dmod = (int16_t)(2 * (test_rand() % 5));
        /* each channel in its own 2 KB, the first word where the blit
         * starts (the last one when descending) */
        span = (int)(b.rows * (b.words * 2 + 8));
        for (i = 0; i < 4; i++)
            region[i] = chip_n + 2048 * (uint32_t)i + (desc ? (uint32_t)span : 0) + 16;
        b.apt = region[0];
        b.bpt = region[1];
        b.cpt = region[2];
        b.dpt = region[3];
        for (i = 0; i < MEM_SIZE; i++)
            chip[i] = (uint8_t)test_rand();
        memcpy(ref, chip, MEM_SIZE);
        r = b;
        {
            int any = ref_blit(&r, ref, chip_n);

            hw_blit(&b);
            if (memcmp(ref, chip, MEM_SIZE) != 0 || CUSTOM->bltapt != r.apt
                || CUSTOM->bltbpt != r.bpt || CUSTOM->bltcpt != r.cpt
                || CUSTOM->bltdpt != r.dpt || bzero_flag() == any) {
                if (bad++ < 5)
                    fprintf(stderr, "test_blitter: blit %d differs: con0 %04x con1 %04x "
                            "%u rows of %u words\n", n, b.con0, b.con1, b.rows, b.words);
            }
        }
    }
    CHECK_EQ(bad, 0);
    printf("test_blitter: %d random blits against the reference, %d different\n", n, bad);
}

/* ---- Paula */

static long sign_changes(const int16_t *s, int n, int stride, int *peak)
{
    long changes = 0;
    int i, prev = 0;

    *peak = 0;
    for (i = 0; i < n; i++) {
        int v = s[i * stride];

        if (abs(v) > *peak)
            *peak = abs(v);
        if (v != 0) {
            if (prev != 0 && (v > 0) != (prev > 0))
                changes++;
            prev = v;
        }
    }
    return changes;
}

static void test_paula(const char *wav_path)
{
    static char env_wav[1024];
    int8_t *wave = HostAlloc(8);
    FILE *f;
    uint8_t *data;
    long size, frames, changes;
    int peak, right_peak, period = 400;
    double want;

    putenv("POD_MUTE=1");
    putenv("POD_FILTER=off");
    putenv("POD_STEREO=100");
    snprintf(env_wav, sizeof(env_wav), "POD_WAV=%s", wav_path);
    putenv(env_wav);
    wave[0] = wave[1] = 100;
    wave[2] = wave[3] = -100;
    wave[4] = wave[5] = 50;
    wave[6] = wave[7] = -50;
    CUSTOM->aud[0].lc = ADDR_TO_ULONG(wave);
    CUSTOM->aud[0].len = 2;             /* words */
    CUSTOM->aud[0].per = (uint16_t)period;
    CUSTOM->aud[0].vol = 64;
    CUSTOM->aud[1].lc = ADDR_TO_ULONG(wave + 4);
    CUSTOM->aud[1].len = 2;
    CUSTOM->aud[1].per = (uint16_t)(2 * period);
    CUSTOM->aud[1].vol = 32;
    now_micros = 0;
    HostAudioInit();
    CUSTOM->dmacon = 0x8003;            /* audio DMA of channels 0 and 1 on */
    now_micros = 1000000;
    HostAudioUpdate(now_micros);        /* one second */
    HostAudioQuit();

    f = fopen(wav_path, "rb");
    CHECK(f != NULL);
    if (f == NULL)
        return;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = malloc((size_t)size);
    CHECK_EQ(fread(data, 1, (size_t)size, f), size);
    fclose(f);
    CHECK(memcmp(data, "RIFF", 4) == 0 && memcmp(data + 8, "WAVE", 4) == 0);
    frames = (size - 44) / 4;
    CHECK_EQ(frames, 44100);
    {
        int16_t *s = malloc((size_t)frames * 4);
        long i;

        for (i = 0; i < 2 * frames; i++)        /* little-endian in the file */
            s[i] = (int16_t)(data[44 + 2 * i] | data[44 + 2 * i + 1] << 8);
        /* channel 0, left: 100 * 64 * 2 at the top of the wave, a full
         * period every 4 bytes of `period' colour clocks */
        changes = sign_changes(s, (int)frames, 2, &peak);
        want = 2 * 3546895.0 / (4.0 * period);
        printf("test_blitter: Paula left %ld sign changes (expected %.0f), peak %d\n",
               changes, want, peak);
        CHECK(changes > want - 4 && changes < want + 4);
        CHECK_EQ(peak, 100 * 64 * 2);
        /* channel 1, right: 50 * 32 * 2, half the frequency */
        changes = sign_changes(s + 1, (int)frames, 2, &right_peak);
        CHECK(changes > want / 2 - 4 && changes < want / 2 + 4);
        CHECK_EQ(right_peak, 50 * 32 * 2);
        free(s);
    }
    free(data);
}

int main(int argc, char **argv)
{
    HostMemoryInit();
    chip = HostAlloc(MEM_SIZE);
    chip_n = ADDR_TO_ULONG(chip);
    test_known();
    test_random();
    test_paula(argc > 1 ? argv[1] : "test_paula.wav");
    return test_done("test_blitter");
}
