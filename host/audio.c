/* audio.c - the sound of the Amiga on the host (docs/PORTING.md, phase 4):
 * Paula, the four audio channels of the custom chips, and the part of
 * audio.device that plays the writes.
 *
 * The game makes sound in two ways:
 * - straight on the registers (sound_tone.c: SoundTone, ErrorBuzz,
 *   SoundStopAll): AUDxLC, AUDxLEN, AUDxPER, AUDxVOL and the audio bits of
 *   DMACON, fake registers in memory (host/custom.c);
 * - through audio.device (the MaxTrax music driver, sound_driver.c and
 *   sound_voices.c, and the samples of PlaySample): CMD_WRITE of a block of
 *   samples played `cycles' times (0: until stopped), ADCMD_PERVOL,
 *   CMD_FLUSH, ADCMD_FINISH, CMD_READ.  host/devices.c gives these to the
 *   functions below.
 *
 * Paula is emulated as the hardware works: when the DMA of a channel is
 * switched on it latches AUDxLC and AUDxLEN (words) and plays the block,
 * one signed byte every AUDxPER colour clocks (PAL, 3546895 Hz; periods
 * below 124 are played at 124, the fastest the DMA fetches), at the volume
 * AUDxVOL (0..64) read at that moment; at the end of the block it latches
 * AUDxLC and AUDxLEN again.  audio.device on the Amiga writes the next block
 * in its audio interrupt; here the same is done at the end of the block by
 * the host (the game installs no audio interrupt of its own), so no game
 * code runs in Paula and a write follows the previous one without a gap.
 * A write that ends is replied after the samples are rendered.
 *
 * Everything runs in the main context (or in the music task, when it sends
 * a command), never in the SDL audio thread: HostAudioUpdate renders from
 * the last point to the present at every poll (host/events.c, through
 * HostDevicesPoll) and before every command of audio.device, so a command
 * changes the sound at the sample where it happens; the register writes of
 * the game are seen at the next poll.  The frames go to SDL_QueueAudio
 * with about POD_AUDIO_MS (default 50) milliseconds of latency, and to
 * POD_WAV=file.wav (16-bit stereo, 44100 Hz, the whole time of the game,
 * also with SDL_AUDIODRIVER=dummy or POD_MUTE=1).  When the game does not
 * poll for longer than the latency (a long load) the output runs dry; the
 * emulation stays on time (the frames of the gap are rendered and dropped)
 * and the output starts again with its latency.
 *
 * Output: channels 0 and 3 left, 1 and 2 right, as on the Amiga
 * (POD_STEREO=0..100, default 100: the separation; 0 is mono).  Phase 8:
 * every step of Paula's output goes into the frames as a band-limited step
 * (see "the band-limited resampler" below); POD_RESAMPLE=box gives the way
 * of phase 4, each frame the mean of the channel's output over the frame
 * (the area of the steps, a box filter: some aliasing).  Filters as on an
 * A500: a fixed low-pass of 4.4 kHz (one pole) and the "LED" filter, a
 * two-pole Butterworth at 3.3 kHz switched by bit 1 of CIA A PRA (the music
 * driver switches it, SetAudioFilter).  POD_FILTER=a1200: only the LED
 * filter; POD_FILTER=off: none.
 *
 * Phase 7: POD_VOLUME=0..100 (default 100), the volume of the SDL output
 * (not of POD_WAV, which stays the sound of the Amiga): the amplitude is
 * (volume / 100) squared, so that 50 sounds about half as loud; PageUp and
 * PageDown change it by 10, F12 mutes (host/events.c); POD_FOCUS_MUTE=1
 * mutes while the window has not the focus.  The gain moves to a new value
 * in about 10 ms (no click).  The emulation goes on when muted.
 */
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hostfs.h"
#include "host.h"
#include "pod_amiga.h"
#include "pod_custom.h"

#define OUT_RATE        44100
#define PAULA_CLOCK     3546895.0       /* PAL colour clock */
#define MIN_PERIOD      124             /* the DMA fetches no faster */
#define QUEUE_MAX       32              /* writes waiting on a channel */
#define DONE_MAX        64              /* writes ended in one update */
#define CHUNK           512             /* frames rendered at a time */
#define MAX_CATCH_UP    (5 * OUT_RATE)  /* frames rendered at most in one update */
#define ADJUST_FRAMES   256             /* frames between two corrections of the queue */
#define IOERR_ABORTED   (-2)

struct Channel {
    /* Paula */
    int on;                     /* the DMA plays this channel */
    uint32_t ptr;               /* address of the next byte */
    uint32_t words;             /* words left in the block (with the one playing) */
    int half;                   /* bytes of the current word fetched */
    double until;               /* colour clocks until the next byte */
    int value;                  /* the byte playing, -128..127 */
    int level;                  /* phase 8: value times volume as output (0: off) */
    /* audio.device: queue[0] is the write playing */
    struct PodIOAudio *queue[QUEUE_MAX];
    int count;
    uint32_t cycles_left;       /* of queue[0] (0: for ever) */
};

static struct Channel chans[4];
static int audio_ready;
static uint64_t frames_done;            /* frames rendered since the start */
static double clocks_per_frame;

/* the writes ended during an update, replied at its end */
static struct { void *request; int error; } done_list[DONE_MAX];
static int done_count, updating;

/* output */
static SDL_AudioDeviceID device;
static int latency_frames;
static FILE *wav;
static uint32_t wav_frames;
static double separation = 1.0;
static int fixed_filter = 1, led_filter = 1;
static double fixed_a, fixed_l, fixed_r;
static struct { double b0, b1, b2, a1, a2, x1[2], x2[2], y1[2], y2[2]; } led;
static unsigned long underruns, dropped_frames, adjusted_frames;
static int frames_since_adjust;
static int peak;
static uint64_t longest_gap, last_update;
/* phase 7: the volume of the SDL output */
static int volume = 100, muted, focus_muted;
static double gain = 1.0, gain_target = 1.0;

#define REGS(ch)  (CUSTOM->aud[ch])

/* phase 8: the band-limited resampler (see "Phase 8" below) */
#define BLEP_TAPS       32              /* output frames a step is spread over */
#define BLEP_PHASES     256             /* positions of a step within a frame */
#define BLEP_RING       64              /* (a power of two above BLEP_TAPS) */
#define BLEP_CUTOFF     20500.0         /* Hz: -6 dB; stop band from about 24 kHz */
#define BLEP_BETA       8.0             /* Kaiser window: about -80 dB */
static int resample_box;                /* POD_RESAMPLE=box: the box filter of phase 4 */
static double blep_table[BLEP_PHASES + 1][BLEP_TAPS];
static double blep_ring[BLEP_RING][2];  /* corrections of the frames to come */
static double blep_level[2];            /* the sum of all the steps so far */
static unsigned blep_frame;             /* the frame being rendered (modulo BLEP_RING) */
static double side_weight[4][2];        /* channel to left and right */

/* ---- audio.device: the writes of a channel */

static void reply_later(void *request, int error)
{
    if (!updating) {
        HostAudioDone(request, error);
        return;
    }
    if (done_count == DONE_MAX)
        HostFatal("audio: too many writes ended at once");
    done_list[done_count].request = request;
    done_list[done_count].error = error;
    done_count++;
}

static void flush_done(void)
{
    int i, n = done_count;

    done_count = 0;
    for (i = 0; i < n; i++)
        HostAudioDone(done_list[i].request, done_list[i].error);
}

/* takes the first write out of the queue of a channel */
static struct PodIOAudio *pop_write(struct Channel *c)
{
    struct PodIOAudio *w = c->queue[0];

    memmove(&c->queue[0], &c->queue[1], (size_t)(c->count - 1) * sizeof(c->queue[0]));
    c->count--;
    return w;
}

static void dma_off(int ch)
{
    chans[ch].on = 0;
    chans[ch].value = 0;
    HostCustomSetAudioDma((uint16_t)(1 << ch));
}

/* the block of a write into the registers and into Paula, as audio.device
 * does when a write starts (period and volume with ADIOF_PERVOL); writes
 * too short to play end at once */
static void start_next_write(int ch)
{
    struct Channel *c = &chans[ch];
    struct PodIOAudio *w;

    while (c->count > 0) {
        w = c->queue[0];
        if (w->data == NULL || w->data_length < 2) {
            reply_later(pop_write(c), 0);
            continue;
        }
        c->cycles_left = w->cycles;
        REGS(ch).lc = (uint32_t)ADDR_TO_LONG(w->data);
        REGS(ch).len = (uint16_t)(w->data_length >> 1);
        if (w->flags & ADIOF_PERVOL) {
            REGS(ch).per = w->period;
            REGS(ch).vol = w->volume;
        }
        c->ptr = REGS(ch).lc;
        c->words = w->data_length >> 1;
        c->half = 0;
        if (!c->on) {
            c->on = 1;
            c->until = 0;
            HostCustomSetAudioDma((uint16_t)(DMAF_SETCLR | (1 << ch)));
        }
        return;
    }
    dma_off(ch);
}

/* ---- Paula */

/* the end of a block: the next cycle of the write playing, the next
 * write, or (no write: the game drives the registers) AUDxLC and AUDxLEN
 * latched again */
static void block_end(int ch)
{
    struct Channel *c = &chans[ch];
    struct PodIOAudio *w;

    if (c->count == 0) {
        c->ptr = REGS(ch).lc;
        c->words = REGS(ch).len != 0 ? REGS(ch).len : 0x10000;
        c->half = 0;
        return;
    }
    w = c->queue[0];
    if (w->cycles == 0 || --c->cycles_left != 0) {
        c->ptr = (uint32_t)ADDR_TO_LONG(w->data);
        c->words = w->data_length >> 1;
        c->half = 0;
        return;
    }
    reply_later(pop_write(c), 0);
    start_next_write(ch);
}

/* the next byte of a channel */
static void fetch(int ch)
{
    struct Channel *c = &chans[ch];

    if (c->words == 0) {
        block_end(ch);
        if (!c->on)
            return;
    }
    /* no samples there (address 0, and what follows it up to the program,
     * where a block started at 0 goes on): silence */
    if (c->ptr < 0x1000 || !HostMapped(LONG_TO_ADDR(const void *, c->ptr))) {
        c->value = 0;
    } else {
        c->value = *LONG_TO_ADDR(const int8_t *, c->ptr);
    }
    c->ptr++;
    if (++c->half == 2) {
        c->half = 0;
        c->words--;
    }
}

/* the mean output of a channel over one frame, -128..127 times 0..64 */
static double channel_frame(int ch)
{
    struct Channel *c = &chans[ch];
    double left = clocks_per_frame, acc = 0, step;
    unsigned period, volume;

    if (!c->on)
        return 0;
    while (left > 0) {
        if (c->until <= 0) {
            fetch(ch);
            if (!c->on)
                break;
            period = REGS(ch).per;
            c->until += period < MIN_PERIOD ? MIN_PERIOD : period;
        }
        step = c->until < left ? c->until : left;
        acc += c->value * step;
        c->until -= step;
        left -= step;
    }
    volume = REGS(ch).vol & 0x7f;
    if (volume > 64)
        volume = 64;
    return acc / clocks_per_frame * volume;
}

/* ---- Phase 8: the band-limited resampler
 *
 * Paula holds every byte until the next one: its output is a staircase,
 * whose steps (at sample rates up to 28.6 kHz) have harmonics far above
 * the 22.05 kHz an output at 44100 Hz can carry.  The box filter of phase
 * 4 (the mean of the staircase over each frame) lets part of them fold
 * back as aliases.  Here instead every step of every channel is added to
 * the output as a band-limited step (BLEP): the integral of a windowed
 * sinc (Kaiser, BLEP_TAPS frames, cut-off BLEP_CUTOFF), placed at the
 * exact colour clock of the step.  What the output frames get is then the
 * staircase filtered by a low-pass with its stop band above the Nyquist
 * frequency, sampled: no aliases above about -80 dB, the pass band flat to
 * about 17 kHz.  The output is BLEP_TAPS / 2 + 1 frames late (0.4 ms).
 *
 * The table is made with additions, multiplications and divisions only
 * (our own sine and Bessel function, no libm), so it is the same on every
 * system; with the steps rendered in the same order, POD_WAV stays the
 * same from run to run.  Cost: BLEP_TAPS multiply-adds per side per step;
 * at most about three steps per frame with four channels playing. */

/* sin(x) for |x| <= pi, Taylor series (exact to the last bits or so) */
static double det_sin(double x)
{
    double term, sum, x2;
    int n;

    if (x > M_PI / 2)
        x = M_PI - x;
    else if (x < -M_PI / 2)
        x = -M_PI - x;
    x2 = x * x;
    term = sum = x;
    for (n = 1; n < 14; n++) {
        term *= -x2 / ((2 * n) * (2 * n + 1));
        sum += term;
    }
    return sum;
}

/* the modified Bessel function I0, series */
static double det_i0(double x)
{
    double term = 1, sum = 1, q = x * x / 4;
    int n;

    for (n = 1; n < 60; n++) {
        term *= q / ((double)n * n);
        sum += term;
    }
    return sum;
}

/* blep_table[i][k-1]: the band-limited unit step minus 1 at output frame
 * k (1..BLEP_TAPS) after a step i / BLEP_PHASES of a frame before the end
 * of the frame it is in; the step is centred BLEP_TAPS / 2 frames on */
static void blep_init(void)
{
    static double fine[BLEP_TAPS * BLEP_PHASES + 1];
    const int n = BLEP_TAPS * BLEP_PHASES;
    const double half = BLEP_TAPS / 2.0, fc = BLEP_CUTOFF / OUT_RATE;
    double sum = 0, prev = 0, h, x, r, arg;
    int j, i, k;

    for (j = 0; j <= n; j++) {
        x = (double)j / BLEP_PHASES - half;             /* frames from the centre */
        if (j == n / 2) {
            h = 2 * fc;
        } else {
            /* sin(2 pi fc x) / (pi x): reduce the argument to -pi..pi */
            arg = 2 * fc * x;                           /* in half turns */
            arg -= 2 * (double)(long)(arg / 2);
            if (arg > 1)
                arg -= 2;
            else if (arg < -1)
                arg += 2;
            h = det_sin(arg * M_PI) / (M_PI * x);
        }
        r = x / half;
        r = 1 - r * r;
        h *= det_i0(BLEP_BETA * (r > 0 ? sqrt(r) : 0)) / det_i0(BLEP_BETA);
        if (j > 0)
            sum += (h + prev) / 2;                      /* the integral (trapezoids) */
        fine[j] = sum;
        prev = h;
    }
    for (j = 0; j <= n; j++)
        fine[j] = fine[j] / sum - 1;
    for (i = 0; i <= BLEP_PHASES; i++)
        for (k = 1; k <= BLEP_TAPS; k++)
            blep_table[i][k - 1] = fine[k * BLEP_PHASES - i];
}

/* a step of a channel's output by delta at clock `at' of the frame */
static void blep_step(int ch, double at, int delta)
{
    double pos = at / clocks_per_frame * BLEP_PHASES;
    int i = (int)pos, k;
    double a = pos - i, dl = delta * side_weight[ch][0], dr = delta * side_weight[ch][1];
    const double *t0, *t1;
    unsigned f;

    if (i >= BLEP_PHASES) {             /* (rounding) */
        i = BLEP_PHASES - 1;
        a = 1;
    }
    t0 = blep_table[i];
    t1 = blep_table[i + 1];
    blep_level[0] += dl;
    blep_level[1] += dr;
    for (k = 0; k < BLEP_TAPS; k++) {
        double t = t0[k] + a * (t1[k] - t0[k]);

        f = (blep_frame + 1 + (unsigned)k) & (BLEP_RING - 1);
        blep_ring[f][0] += dl * t;
        blep_ring[f][1] += dr * t;
    }
}

/* the steps of a channel during one frame */
static void channel_steps(int ch)
{
    struct Channel *c = &chans[ch];
    double left = clocks_per_frame, step;
    unsigned period, volume;
    int level;

    volume = REGS(ch).vol & 0x7f;
    if (volume > 64)
        volume = 64;
    level = c->on ? c->value * (int)volume : 0;
    if (level != c->level) {            /* volume, or the DMA switched */
        blep_step(ch, 0, level - c->level);
        c->level = level;
    }
    if (!c->on)
        return;
    while (left > 0) {
        if (c->until <= 0) {
            fetch(ch);
            level = c->on ? c->value * (int)volume : 0;
            if (level != c->level) {
                blep_step(ch, clocks_per_frame - left, level - c->level);
                c->level = level;
            }
            if (!c->on)
                break;
            period = REGS(ch).per;
            c->until += period < MIN_PERIOD ? MIN_PERIOD : period;
        }
        step = c->until < left ? c->until : left;
        c->until -= step;
        left -= step;
    }
}

/* the next output frame (left, right; separation included) */
static void blep_mix(double *l, double *r)
{
    unsigned f;
    int ch;

    for (ch = 0; ch < 4; ch++)
        channel_steps(ch);
    f = (blep_frame + 1) & (BLEP_RING - 1);
    *l = blep_level[0] + blep_ring[f][0];
    *r = blep_level[1] + blep_ring[f][1];
    blep_ring[f][0] = blep_ring[f][1] = 0;
    blep_frame++;
}

/* the DMA bits of the game (DMACON): channels started latch their block */
static void take_dma(void)
{
    uint16_t stopped, on = HostCustomAudioDma(&stopped);
    int ch;

    for (ch = 0; ch < 4; ch++) {
        struct Channel *c = &chans[ch];

        if (c->on && (stopped & (1 << ch))) {
            c->on = 0;
            c->value = 0;
        }
        if ((on & (1 << ch)) && !c->on) {
            c->on = 1;
            c->ptr = REGS(ch).lc;
            c->words = REGS(ch).len != 0 ? REGS(ch).len : 0x10000;
            c->half = 0;
            c->until = 0;
        } else if (!(on & (1 << ch)) && c->on) {
            c->on = 0;
            c->value = 0;
        }
    }
}

/* one biquad step on side s */
static double led_step(int s, double x)
{
    double y = led.b0 * x + led.b1 * led.x1[s] + led.b2 * led.x2[s]
             - led.a1 * led.y1[s] - led.a2 * led.y2[s];

    led.x2[s] = led.x1[s];
    led.x1[s] = x;
    led.y2[s] = led.y1[s];
    led.y1[s] = y;
    return y;
}

static int16_t clip(double v)
{
    if (v > 32767)
        return 32767;
    if (v < -32768)
        return -32768;
    return (int16_t)lrint(v);
}

/* frames of the four channels mixed into out (left, right) */
static void render(int16_t *out, int frames)
{
    int led_on = led_filter && HostCustomFilterOn();
    int i;

    for (i = 0; i < frames; i++) {
        double l, r, ml, mr;

        if (resample_box) {
            double c0 = channel_frame(0), c1 = channel_frame(1);
            double c2 = channel_frame(2), c3 = channel_frame(3);
            double k = (1 - separation) / 2;

            /* two channels at full scale and volume fill the 16 bits */
            l = (c0 + c3) * 2;
            r = (c1 + c2) * 2;
            ml = l * (1 - k) + r * k;
            mr = r * (1 - k) + l * k;
        } else {
            blep_mix(&ml, &mr);         /* (the same scale and separation) */
        }

        if (fixed_filter) {
            fixed_l += fixed_a * (ml - fixed_l);
            fixed_r += fixed_a * (mr - fixed_r);
            ml = fixed_l;
            mr = fixed_r;
        }
        /* the LED filter runs always, so that switching it makes no click */
        l = led_step(0, ml);
        r = led_step(1, mr);
        if (led_on) {
            ml = l;
            mr = r;
        }
        out[2 * i] = clip(ml);
        out[2 * i + 1] = clip(mr);
        if (abs(out[2 * i]) > peak)
            peak = abs(out[2 * i]);
        if (abs(out[2 * i + 1]) > peak)
            peak = abs(out[2 * i + 1]);
    }
}

/* ---- output */

static void put_le(uint8_t *p, uint32_t v, int bytes)
{
    int i;

    for (i = 0; i < bytes; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static void wav_header(uint32_t frames)
{
    uint8_t h[44];
    uint32_t data = frames * 4;

    memcpy(h, "RIFF", 4);
    put_le(h + 4, 36 + data, 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    put_le(h + 16, 16, 4);
    put_le(h + 20, 1, 2);               /* PCM */
    put_le(h + 22, 2, 2);
    put_le(h + 24, OUT_RATE, 4);
    put_le(h + 28, OUT_RATE * 4, 4);
    put_le(h + 32, 4, 2);
    put_le(h + 34, 16, 2);
    memcpy(h + 36, "data", 4);
    put_le(h + 40, data, 4);
    fseek(wav, 0, SEEK_SET);
    fwrite(h, 1, sizeof(h), wav);
    fseek(wav, 0, SEEK_END);
}

static void wav_close(void)
{
    if (wav != NULL) {
        wav_header(wav_frames);
        fclose(wav);
        wav = NULL;
    }
}

static void wav_write(const int16_t *frames, int n)
{
    uint8_t buf[CHUNK * 4];
    int i;

    for (i = 0; i < 2 * n; i++)
        put_le(buf + 2 * i, (uint16_t)frames[i], 2);
    fwrite(buf, 4, (size_t)n, wav);
    wav_frames += (uint32_t)n;
}

/* frames rendered to SDL: the first *skip are dropped (after a gap they
 * are past); adjust: one frame repeated (1) or left out (-1), so that the
 * queue follows the clock of the sound card, which is not the clock of the
 * host */
static void output(const int16_t *frames, int n, int *skip, int adjust)
{
    if (*skip >= n) {
        *skip -= n;
        dropped_frames += (unsigned long)n;
        return;
    }
    frames += 2 * *skip;
    n -= *skip;
    dropped_frames += (unsigned long)*skip;
    *skip = 0;
    if (adjust < 0 && n > 1)
        n--;
    if (gain != 1.0 || gain_target != 1.0) {
        static int16_t scaled[(CHUNK + 1) * 2];
        int i;

        for (i = 0; i < n; i++) {
            gain += (gain_target - gain) * 0.0025;      /* ~10 ms */
            if (gain_target - gain < 1e-4 && gain - gain_target < 1e-4)
                gain = gain_target;
            scaled[2 * i] = (int16_t)lrint(frames[2 * i] * gain);
            scaled[2 * i + 1] = (int16_t)lrint(frames[2 * i + 1] * gain);
        }
        if (adjust > 0) {
            scaled[2 * n] = scaled[2 * n - 2];
            scaled[2 * n + 1] = scaled[2 * n - 1];
            n++;
            adjust = 0;
        }
        SDL_QueueAudio(device, scaled, (Uint32)n * 4);
        return;
    }
    SDL_QueueAudio(device, frames, (Uint32)n * 4);
    if (adjust > 0)
        SDL_QueueAudio(device, frames + 2 * (n - 1), 4);
}

static int env_int(const char *name, int def, int lo, int hi)
{
    const char *v = getenv(name);
    int n;

    if (v == NULL || *v == '\0')
        return def;
    n = atoi(v);
    return n < lo ? lo : n > hi ? hi : n;
}

/* ---- phase 7: the volume */

static void set_gain(void)
{
    gain_target = muted || focus_muted ? 0.0 : (volume / 100.0) * (volume / 100.0);
}

int HostAudioChangeVolume(int delta)
{
    volume += delta;
    volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
    muted = 0;
    set_gain();
    HOST_TRACE("audio: volume %d%%", volume);
    return volume;
}

int HostAudioToggleMute(void)
{
    muted = !muted;
    set_gain();
    HOST_TRACE("audio: %s", muted ? "muted" : "sound on");
    return muted ? -1 : volume;
}

void HostAudioFocusMute(int on)
{
    focus_muted = on;
    set_gain();
}

void HostAudioPause(int paused)
{
    if (device != 0)
        SDL_PauseAudioDevice(device, paused);
}

void HostAudioInit(void)
{
    const char *v;
    double w0, alpha, a0;
    SDL_AudioSpec want, have;

    if (audio_ready)
        return;
    clocks_per_frame = PAULA_CLOCK / OUT_RATE;
    separation = env_int("POD_STEREO", 100, 0, 100) / 100.0;
    latency_frames = env_int("POD_AUDIO_MS", 50, 10, 1000) * OUT_RATE / 1000;
    volume = env_int("POD_VOLUME", 100, 0, 100);
    set_gain();
    gain = gain_target;
    {
        double k = (1 - separation) / 2;
        int ch;

        for (ch = 0; ch < 4; ch++) {    /* 0 and 3 left, 1 and 2 right */
            int left_side = ch == 0 || ch == 3;

            side_weight[ch][0] = 2 * (left_side ? 1 - k : k);
            side_weight[ch][1] = 2 * (left_side ? k : 1 - k);
        }
    }
    v = getenv("POD_RESAMPLE");
    resample_box = v != NULL && strcmp(v, "box") == 0;
    if (!resample_box)
        blep_init();
    memset(blep_ring, 0, sizeof(blep_ring));
    blep_level[0] = blep_level[1] = 0;
    blep_frame = 0;
    {
        int ch;

        for (ch = 0; ch < 4; ch++)
            chans[ch].level = 0;
    }
    v = getenv("POD_FILTER");
    if (v != NULL && strcmp(v, "off") == 0)
        fixed_filter = led_filter = 0;
    else if (v != NULL && strcmp(v, "a1200") == 0)
        fixed_filter = 0;
    fixed_a = 1 - exp(-2 * M_PI * 4420.0 / OUT_RATE);
    /* the LED filter: two poles at 3275 Hz, Q 1/sqrt(2) (RBJ low-pass) */
    w0 = 2 * M_PI * 3275.0 / OUT_RATE;
    alpha = sin(w0) / (2 * M_SQRT1_2);
    a0 = 1 + alpha;
    led.b0 = (1 - cos(w0)) / 2 / a0;
    led.b1 = (1 - cos(w0)) / a0;
    led.b2 = led.b0;
    led.a1 = -2 * cos(w0) / a0;
    led.a2 = (1 - alpha) / a0;

    v = HostFsGetenv("POD_WAV");        /* (UTF-8 also on Windows: hostfs.c) */
    if (v != NULL && *v != '\0') {
        wav = HostFsFopen(v, "wb");
        wav_frames = 0;
        if (wav == NULL)
            HostFatal("POD_WAV: cannot create %s", v);
        wav_header(0);
        atexit(wav_close);
    }
    v = getenv("POD_MUTE");
    if (v == NULL || *v == '\0' || *v == '0') {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            HOST_TRACE("SDL audio: %s", SDL_GetError());
        } else {
            SDL_zero(want);
            want.freq = OUT_RATE;
            want.format = AUDIO_S16SYS;
            want.channels = 2;
            want.samples = 512;
            device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
            if (device == 0) {
                HOST_TRACE("SDL audio device: %s", SDL_GetError());
            } else {
                HOST_TRACE("SDL audio: %s, %d Hz, %d frames of latency",
                           SDL_GetCurrentAudioDriver(), have.freq, latency_frames);
                SDL_PauseAudioDevice(device, 0);
            }
        }
    }
    frames_done = HostMicros() * OUT_RATE / 1000000;
    last_update = HostMicros();
    audio_ready = 1;
}

void HostAudioQuit(void)
{
    if (!audio_ready)
        return;
    HostAudioUpdate(HostMicros());
    HOST_TRACE("audio: %lu underruns, %lu frames dropped, %lu repeated or left out, "
               "longest time without an update %lu ms", underruns, dropped_frames,
               adjusted_frames, (unsigned long)(longest_gap / 1000));
    if (device != 0) {
        SDL_CloseAudioDevice(device);
        device = 0;
    }
    wav_close();
    audio_ready = 0;
}

void HostAudioUpdate(uint64_t now)
{
    int16_t buf[CHUNK * 2];
    uint64_t target = now * OUT_RATE / 1000000;
    int64_t todo;
    int skip = 0, adjust = 0, n;

    if (!audio_ready || updating || target <= frames_done)
        return;
    if (now - last_update > longest_gap)
        longest_gap = now - last_update;
    last_update = now;
    updating = 1;
    take_dma();
    todo = (int64_t)(target - frames_done);
    if (todo > MAX_CATCH_UP) {          /* (a stop in a debugger) */
        frames_done = target - MAX_CATCH_UP;
        todo = MAX_CATCH_UP;
    }
    if (device != 0) {
        int queued = (int)(SDL_GetQueuedAudioSize(device) / 4);
        static const int16_t silence[CHUNK * 2];

        if (queued == 0) {
            /* ran dry (the start, or a long time without a poll): the
             * output starts again with its latency */
            if (frames_done > 0)
                underruns++;
            for (n = latency_frames - (int)todo; n > 0; n -= CHUNK)
                SDL_QueueAudio(device, silence, (Uint32)(n < CHUNK ? n : CHUNK) * 4);
            if (todo > latency_frames)
                skip = (int)todo - latency_frames;
        } else if (queued + todo > 3 * latency_frames) {
            skip = (int)(queued + todo - latency_frames);
        } else if (frames_since_adjust >= ADJUST_FRAMES) {
            /* at most one frame in ADJUST_FRAMES (0.4%) */
            if (queued < latency_frames / 2)
                adjust = 1;
            else if (queued > 2 * latency_frames)
                adjust = -1;
        }
    }
    while (todo > 0) {
        n = todo < CHUNK ? (int)todo : CHUNK;
        render(buf, n);
        if (wav != NULL)
            wav_write(buf, n);
        if (device != 0) {
            output(buf, n, &skip, adjust);
            if (adjust != 0) {
                adjusted_frames++;
                frames_since_adjust = 0;
            }
            adjust = 0;
        }
        todo -= n;
        frames_done += (uint64_t)n;
        frames_since_adjust += n;
    }
    updating = 0;
    flush_done();
}

/* when the write playing first may end: the samples left of its block and
 * of its cycles (only an estimate: the period may change) */
uint64_t HostAudioNextDue(void)
{
    uint64_t due = ~(uint64_t)0, t;
    double clocks;
    int ch;

    for (ch = 0; ch < 4; ch++) {
        struct Channel *c = &chans[ch];
        struct PodIOAudio *w;
        unsigned period;

        if (c->count == 0 || !c->on)
            continue;
        w = c->queue[0];
        if (w->cycles == 0)
            continue;
        period = REGS(ch).per < MIN_PERIOD ? MIN_PERIOD : REGS(ch).per;
        clocks = ((double)c->words * 2 - c->half
                  + (double)(c->cycles_left - 1) * (w->data_length & ~1u)) * period;
        t = frames_done * 1000000 / OUT_RATE + (uint64_t)(clocks * 1e6 / PAULA_CLOCK) + 1;
        if (t < due)
            due = t;
    }
    return due;
}

int HostAudioPeak(void)
{
    int p = peak;

    peak = 0;
    return p;
}

static void sync_now(void)
{
    HostAudioUpdate(HostMicros());
}

void HostAudioWrite(void *request, int channel)
{
    struct Channel *c = &chans[channel & 3];

    sync_now();
    if (c->count == QUEUE_MAX) {
        HOST_TRACE("audio: too many writes on channel %d", channel);
        HostAudioDone(request, IOERR_ABORTED);
        return;
    }
    c->queue[c->count++] = request;
    if (c->count == 1)
        start_next_write(channel & 3);
}

void HostAudioFlush(int mask)
{
    int ch;

    sync_now();
    for (ch = 0; ch < 4; ch++) {
        if (!(mask & (1 << ch)))
            continue;
        while (chans[ch].count > 0)
            HostAudioDone(pop_write(&chans[ch]), IOERR_ABORTED);
        if (chans[ch].on)
            dma_off(ch);
    }
}

void HostAudioFinish(int mask)
{
    int ch;

    sync_now();
    for (ch = 0; ch < 4; ch++) {
        if (!(mask & (1 << ch)) || chans[ch].count == 0)
            continue;
        HostAudioDone(pop_write(&chans[ch]), 0);
        start_next_write(ch);
    }
}

void HostAudioPerVol(int mask, int period, int volume)
{
    int ch;

    sync_now();
    for (ch = 0; ch < 4; ch++)
        if (mask & (1 << ch)) {
            REGS(ch).per = (uint16_t)period;
            REGS(ch).vol = (uint16_t)volume;
        }
}

void *HostAudioPlaying(int channel)
{
    sync_now();
    return chans[channel & 3].count > 0 ? chans[channel & 3].queue[0] : NULL;
}

void HostAudioRemove(void *request)
{
    int ch, i;

    for (ch = 0; ch < 4; ch++) {
        struct Channel *c = &chans[ch];

        for (i = 0; i < c->count; i++) {
            if (c->queue[i] != request)
                continue;
            memmove(&c->queue[i], &c->queue[i + 1],
                    (size_t)(c->count - i - 1) * sizeof(c->queue[0]));
            c->count--;
            if (i == 0) {
                sync_now();
                start_next_write(ch);
            }
            return;
        }
    }
}
