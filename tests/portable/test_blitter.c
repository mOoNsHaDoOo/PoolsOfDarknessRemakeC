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
 * half volume to the right; with the box filter of phase 4 and with the
 * band-limited steps of phase 8 (POD_RESAMPLE).  Phase 8: the aliases of a
 * sine at the highest Paula rate, box against band-limited.
 */
#include <math.h>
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

/* one second of the channels set up in the registers by `setup' (DMACON
 * bits `dma'), into the WAV file at path; the frames (left, right) are
 * returned, NULL if the file is wrong.  The filters are off; resample is
 * POD_RESAMPLE ("" for the default) */
static int16_t *paula_run(const char *path, const char *resample, uint16_t dma)
{
    static char env_wav[1024], env_resample[64];
    FILE *f;
    uint8_t *data;
    int16_t *s = NULL;
    long size, frames, i;

    putenv("POD_MUTE=1");
    putenv("POD_FILTER=off");
    putenv("POD_STEREO=100");
    snprintf(env_wav, sizeof(env_wav), "POD_WAV=%s", path);
    putenv(env_wav);
    snprintf(env_resample, sizeof(env_resample), "POD_RESAMPLE=%s", resample);
    putenv(env_resample);
    now_micros = 0;
    HostAudioInit();
    CUSTOM->dmacon = (uint16_t)(0x8000 | dma);  /* the audio DMA on */
    now_micros = 1000000;
    HostAudioUpdate(now_micros);        /* one second */
    CUSTOM->dmacon = dma;               /* and off */
    HostAudioQuit();

    f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = malloc((size_t)size);
    CHECK_EQ(fread(data, 1, (size_t)size, f), size);
    fclose(f);
    frames = (size - 44) / 4;
    CHECK(memcmp(data, "RIFF", 4) == 0 && memcmp(data + 8, "WAVE", 4) == 0);
    CHECK_EQ(frames, 44100);
    if (frames == 44100) {
        s = malloc((size_t)frames * 4);
        for (i = 0; i < 2 * frames; i++)        /* little-endian in the file */
            s[i] = (int16_t)(data[44 + 2 * i] | data[44 + 2 * i + 1] << 8);
    }
    free(data);
    return s;
}

/* the sign changes of the samples beyond +-limit (the band-limited
 * resampler rings a little around a step) */
static long sign_changes(const int16_t *s, int n, int stride, int limit, int *peak)
{
    long changes = 0;
    int i, prev = 0;

    *peak = 0;
    for (i = 0; i < n; i++) {
        int v = s[i * stride];

        if (abs(v) > *peak)
            *peak = abs(v);
        if (abs(v) > limit) {
            if (prev != 0 && (v > 0) != (prev > 0))
                changes++;
            prev = v;
        }
    }
    return changes;
}

/* the square waves: channel 0, 100 * 64 * 2 at the top, a full period
 * every 4 bytes of `period' colour clocks, to the left; channel 1, 50 * 32
 * * 2, half the frequency, to the right.  With the box filter the levels
 * are exact; band-limited, a square wave overshoots by up to 9% of its
 * jump (Gibbs) */
static void test_paula_square(const char *path, const char *resample)
{
    int8_t *wave = HostAlloc(8);
    int16_t *s;
    long changes;
    int peak, right_peak, period = 400, box = strcmp(resample, "box") == 0;
    double want;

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
    s = paula_run(path, resample, 0x0003);
    if (s == NULL)
        return;
    changes = sign_changes(s, 44100, 2, box ? 0 : 3000, &peak);
    want = 2 * 3546895.0 / (4.0 * period);
    printf("test_blitter: Paula (%s) left %ld sign changes (expected %.0f), peak %d\n",
           box ? "box" : "band-limited", changes, want, peak);
    CHECK(changes > want - 4 && changes < want + 4);
    if (box)
        CHECK_EQ(peak, 100 * 64 * 2);
    else
        CHECK(peak >= 100 * 64 * 2 && peak <= 100 * 64 * 2 + 100 * 64 * 4 / 10);
    changes = sign_changes(s + 1, 44100, 2, box ? 0 : 1500, &right_peak);
    CHECK(changes > want / 2 - 4 && changes < want / 2 + 4);
    if (box)
        CHECK_EQ(right_peak, 50 * 32 * 2);
    else
        CHECK(right_peak >= 50 * 32 * 2 && right_peak <= 50 * 32 * 2 + 50 * 32 * 4 / 10);
    free(s);
}

/* the amplitude of frequency f (Hz) in one side of one second, Hann window */
static double amplitude(const int16_t *s, int side, double f)
{
    double re = 0, im = 0, wsum = 0, w;
    int i;

    for (i = 0; i < 44100; i++) {
        w = 0.5 - 0.5 * cos(2 * M_PI * i / 44100);
        re += w * s[2 * i + side] * cos(2 * M_PI * f * i / 44100);
        im -= w * s[2 * i + side] * sin(2 * M_PI * f * i / 44100);
        wsum += w;
    }
    return 2 * sqrt(re * re + im * im) / wsum;
}

/* phase 8, aliasing: a sine of 32 bytes at the shortest period (124, a
 * Paula rate of 28604 Hz: 894 Hz).  Paula's staircase has images at 28604
 * -+ 894 Hz, which an output at 44100 Hz folds to 16390 and 14602 Hz.
 * The box filter leaves them about 36 dB under the tone; the band-limited
 * steps must leave them under -80 dB (the pass band at 894 Hz exact) */
static double test_paula_alias(const char *path, const char *resample)
{
    int8_t *wave = HostAlloc(32);
    int16_t *s;
    double rate = 3546895.0 / 124, f0 = rate / 32, a0, a1, a2, db;
    int i;

    for (i = 0; i < 32; i++)
        wave[i] = (int8_t)lrint(127 * sin(2 * M_PI * i / 32));
    CUSTOM->aud[0].lc = ADDR_TO_ULONG(wave);
    CUSTOM->aud[0].len = 16;
    CUSTOM->aud[0].per = 124;
    CUSTOM->aud[0].vol = 64;
    s = paula_run(path, resample, 0x0001);
    if (s == NULL)
        return 0;
    a0 = amplitude(s, 0, f0);
    a1 = amplitude(s, 0, 44100 - (rate - f0));
    a2 = amplitude(s, 0, 44100 - (rate + f0));
    db = 20 * log10((a1 > a2 ? a1 : a2) / a0);
    printf("test_blitter: Paula (%s) sine of %.1f Hz at %.0f: amplitude %.0f, "
           "aliases %.1f dB\n", resample[0] != '\0' ? resample : "band-limited", f0, rate,
           a0, db);
    /* the staircase of a sampled sine is the sine times sinc(f0 / rate) */
    CHECK(fabs(a0 - 127 * 64 * 2 * sin(M_PI * f0 / rate) / (M_PI * f0 / rate)) < 127 * 64 * 2 / 100.0);
    free(s);
    return db;
}

static void test_paula(const char *wav_path)
{
    char path[1100];

    snprintf(path, sizeof(path), "%s", wav_path);
    test_paula_square(path, "box");
    test_paula_square(path, "");
    snprintf(path, sizeof(path), "%s.alias.wav", wav_path);
    CHECK(test_paula_alias(path, "box") > -45);
    CHECK(test_paula_alias(path, "") < -80);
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
