/* sound_voices.c - the voices of the music driver: the part of module
 * m5a8d4 ($5B12A-$5B930) after the runtime library.
 *
 * The driver plays MIDI-like scores on the four Amiga audio channels
 * through audio.device.  Each audio channel is a voice (SndVoices[4]) that
 * plays a note for one of 16 music channels (SndChannels) or for the
 * sound effects (SndSfxChannel).  Every tick of the vertical blank server
 * the voices run their volume envelopes and send period and volume to
 * audio.device; the controllers of the score (volume, pan, pedals, pitch
 * wheel, ...) change the channels.
 *
 * The original is hand-written assembler: arguments travel in registers,
 * so the functions are declared __asm.  Those that touch global data are
 * __saveds as well: they run in the vertical blank interrupt, where A4 is
 * not the base of the near data.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_custom.h"
#include "pod_amiga.h"
#include "sound_voices.h"

#define TOP_PITCH      0x9fd77L     /* log period of pitch 0 (see SndVoicePeriod) */
#define OCTAVE         0x10000L     /* one octave in a log period */
#define BEND_CENTRE    0x2000       /* Channel.bend: the pitch not bent */

/* controllers (first byte of a control change message) */
#define MIDI_CC_GLIDE_TIME      5
#define MIDI_CC_DATA_ENTRY      6       /* value of the registered parameter */
#define MIDI_CC_VOLUME          7
#define MIDI_CC_PAN             10
#define MIDI_CC_GLIDE_TIME_LSB  37
#define MIDI_CC_SUSTAIN         64
#define MIDI_CC_GLIDE           65
#define MIDI_CC_FILTER          81      /* the Amiga low-pass filter */
#define MIDI_CC_RPN_LSB         100
#define MIDI_CC_RPN_MSB         101
#define MIDI_CC_RESET           121     /* reset all controllers */
#define MIDI_CC_NOTES_OFF       123
#define MIDI_CC_MONO            126
#define MIDI_CC_POLY            127


/* the round robin of SndPickVoice: for each side, bit 1 of the audio
 * channel last given (two bytes in the code hunk) */
extern __far uint8_t SndSideRoundRobin[2];      /* $5B16E */
/* 2^(i/256) for i = 0..256, the fraction in 16 bits (the last entry, 2.0,
 * is the zero word that follows the table) */
extern __far uint16_t SndPitchTable[257];       /* $5B930 */

/* BeginIO through the device base the driver keeps (not io_Device) */
void SndBeginIO(struct PodIOAudio *request);
#ifndef POD_HOST
#pragma libcall SndAudioDevice SndBeginIO 1e 901
#endif

/* DIVS.W of the 68000: the low word of the quotient; on overflow the
 * register keeps the dividend, whose low word is then used */
static int16_t divs_w(int32_t dividend, int16_t divisor)
{
    int32_t q = dividend / divisor;

    if (q < -32768L || q > 32767L)
        return (int16_t)dividend;
    return (int16_t)q;
}

/* DIVU.W, likewise */
static uint16_t divu_w(uint32_t dividend, uint16_t divisor)
{
    uint32_t q = dividend / divisor;

    if (q > 0xffffUL)
        return (uint16_t)dividend;
    return (uint16_t)q;
}

/*
 * SndVoiceVolume   [$5b12a]
 * Volume of a voice, 0..64: the master volume scaled by the velocity,
 * the envelope level and the channel volume (each counts when below
 * $80); also kept in the voice.
 */
uint16_t __saveds __asm SndVoiceVolume(register __a0 struct SndVoice *voice)
{
    uint16_t volume = MusicMasterVolume;
    uint16_t level = voice->level >> 8;

    /* the tests are the sign of a 16-bit subtraction */
    if ((int16_t)(voice->velocity - 0x80) < 0)
        volume = (uint16_t)((uint32_t)volume * voice->velocity) >> 7;
    if (level < 0x80)
        volume = (uint16_t)((uint32_t)volume * level) >> 7;
    if (!(voice->channel->volume & 0x80))
        volume = (uint16_t)((uint32_t)volume * voice->channel->volume) >> 7;
    if ((int16_t)(volume - 0x41) >= 0)
        volume = 64;
    voice->volume = (uint8_t)volume;
    return volume;
}

/* the round robin byte of the side of an audio channel: 0 and 3 are one
 * side, 1 and 2 the other */
static uint8_t *side_of(uint16_t hw_channel)
{
    return &SndSideRoundRobin[((hw_channel - 1) & 2) ? 1 : 0];
}

/*
 * SndAllocVoice   [$5b170]
 * A voice for a new note: want is an audio channel (0..3), plus 8 to
 * keep its side; without 8 the other side is taken when all the voices of
 * this side are busy (state above SVS_RELEASE_START) and the other side
 * has one that is not.  The two channels of the side are tried, the less
 * busy first, then the two of the other side; a voice playing a sample
 * or of a higher priority is not taken.  NULL: none.
 * With 8 the voices are looked for at the caller's A0 (sic: the array is
 * loaded only on the other path; no caller passes 8).
 */
struct SndVoice *__saveds __asm SndAllocVoice(register __d0 uint16_t want,
                                              register __d1 uint16_t priority,
                                              register __a0 struct SndVoice *caller_a0)
{
    struct SndVoice *voices = caller_a0;
    struct SndVoice *voice;
    uint16_t hw = want & ~8;
    uint16_t other;
    uint8_t busy, busy_other;
    uint8_t *last;
    int16_t side, k;

    if (!(want & 8)) {
        voices = SndVoices;
        other = hw ^ 1;
        busy = voices[hw].state;
        if (voices[hw ^ 3].state <= busy)
            busy = voices[hw ^ 3].state;
        busy_other = voices[other].state;
        if (voices[other ^ 3].state <= busy_other)
            busy_other = voices[other ^ 3].state;
        if ((int8_t)busy > SVS_RELEASE_START && (int8_t)busy_other <= SVS_RELEASE_START)
            hw = other;
    }
    for (side = 0; side < 2; side++) {
        if (side)
            hw ^= 1;
        last = side_of(hw);
        hw = (uint16_t)SndPickVoice(hw, voices);
        for (k = 0; k < 2; k++) {
            if (k)
                hw ^= 3;
            voice = &voices[hw];
            if (!(voice->flags & SVF_SAMPLE) &&
                (int8_t)((uint8_t)priority - voice->priority) >= 0) {
                *last = hw & 2;
                return voice;
            }
        }
    }
    return NULL;
}

/*
 * SndPickVoice   [$5b258]
 * Of an audio channel and the other one of its side (number ^ 3), the
 * one to try first: the one in the lower state; when they are equal, the
 * one not given last time on this side (the round robin byte of the side
 * is updated by SndAllocVoice).  The high word of the number is kept.
 */
uint32_t __saveds __asm SndPickVoice(register __d0 uint32_t hw_channel,
                                     register __a0 struct SndVoice *voices)
{
    uint8_t *last = side_of((uint16_t)hw_channel);
    int8_t diff = (int8_t)(voices[(uint16_t)hw_channel].state -
                           voices[(uint16_t)hw_channel ^ 3].state);

    if (diff < 0)
        return hw_channel;
    if (diff == 0 && ((uint8_t)hw_channel & 2) != *last)
        return hw_channel;
    return hw_channel ^ 3;
}

/*
 * SndVoicePeriod   [$5b294]
 * The period of a voice from its note, the pitch wheel, the portamento
 * and the fine tune of the instrument.  The pitch becomes a log period
 * (an octave is $10000, larger is lower); the first time the sample is
 * chosen: one octave lower for each step down the chain of samples while
 * the pitch is too high for the current one.  Returns the sample; the
 * period stays 0 when the note is too high to play.
 */
struct SndSample *__saveds __asm SndVoicePeriod(register __a0 struct SndVoice *voice)
{
    struct SndChannel *channel = voice->channel;
    struct SndInstrument *instrument;
    struct SndSample *sample;
    int16_t bend = channel->bend_offset;
    int16_t glide = 0;
    int32_t pitch;

    voice->period = 0;
    if (voice->flags & SVF_GLIDE)
        glide = divs_w(voice->glide_elapsed * (int8_t)(voice->target_note - voice->note),
                       (int16_t)channel->glide_time);
    /* in 1/256 semitone */
    pitch = (int32_t)bend + glide + ((int32_t)voice->note << 8);
    instrument = voice->instrument;
    pitch += divs_w((int32_t)instrument->fine_tune << 8, 24);
    pitch -= 45L << 8;
    pitch = divs_w(pitch * 4, 3);       /* 1/192 octave */
    pitch = TOP_PITCH - (pitch << 4);
    sample = instrument->sample;
    if (!(voice->flags & SVF_OCTAVE_SET)) {
        voice->octave_shift = 0;
        while (pitch > TOP_PITCH - OCTAVE && sample->next != NULL) {
            sample = sample->next;
            voice->octave_shift += OCTAVE;
            pitch -= OCTAVE;
        }
    } else {
        pitch -= voice->octave_shift;
    }
    if (pitch >= 0x6f73dL)
        voice->period = SndPitchToPeriod(pitch);
    return sample;
}

/*
 * SndEnvSlope   [$5b354]
 * Level change per time unit for an envelope segment of delta in time
 * ticks; when the step would exceed the whole change (compared on the low
 * words), or time is 0, the whole change at once.
 */
int32_t __saveds __asm SndEnvSlope(register __d0 int32_t delta, register __d1 uint16_t time)
{
    uint32_t size, slope;

    if (time == 0)
        return delta;
    size = (uint32_t)delta;
    if (delta < 0)
        size = -size;
    slope = ((uint32_t)(uint16_t)size * 1000) / ((uint32_t)time * SndVblankRate);
    if ((int16_t)((uint16_t)size - (uint16_t)slope) < 0)
        return delta;
    return delta < 0 ? -(int32_t)slope : (int32_t)slope;
}

/* one step of the volume envelope of a voice; 0: the voice falls silent
 * (its release is over) */
static int16_t envelope_step(struct SndVoice *voice, int32_t ticks)
{
    struct SndInstrument *instrument = voice->instrument;
    struct SndEnvPoint *env;
    int32_t level;

    if (voice->state == SVS_START) {
        env = instrument->attack;
        voice->env = env;
        if (env == NULL) {
            voice->state = SVS_SUSTAIN;
            voice->level = instrument->sustain_level;
            voice->elapsed = ticks;
            return 1;
        }
        voice->env_left = instrument->attack_points;
        voice->seg_left = (int32_t)BE16U(env->time) << 8;
        voice->state = SVS_ATTACK;
        voice->elapsed = ticks;
        voice->slope = SndEnvSlope((int32_t)BE16U(env->level), BE16U(env->time));
    } else if (voice->state == SVS_RELEASE_START) {
        env = instrument->release;
        voice->env = env;
        if (env == NULL) {
            voice->state = SVS_DONE;
            return 0;
        }
        voice->env_left = instrument->release_points;
        voice->seg_left = (int32_t)BE16U(env->time) << 8;
        voice->state = SVS_RELEASE;
        voice->elapsed = ticks;
        voice->slope = SndEnvSlope((int32_t)BE16U(env->level) - voice->level, BE16U(env->time));
    }
    if (voice->state == SVS_SUSTAIN)
        return 1;
    /* the tests below are signs of 32-bit sums (no overflow check: as a
     * signed comparison, ticks >= seg_left, the C would differ when the
     * difference overflows) */
    if (!NEGATIVE32((uint32_t)ticks - (uint32_t)voice->seg_left)) {
        /* end of the segment: its level, then the next point */
        env = voice->env;
        voice->level = BE16U(env->level);
        if (--voice->env_left == 0) {
            if (voice->state == SVS_RELEASE) {
                voice->state = SVS_DONE;
                return 0;
            }
            voice->state = SVS_SUSTAIN;
            voice->elapsed = ticks;
            return 1;
        }
        env++;
        voice->env = env;
        voice->seg_left = (int32_t)BE16U(env->time) << 8;
        voice->slope = SndEnvSlope((int32_t)BE16U(env->level) - voice->level, BE16U(env->time));
    } else {
        level = (int32_t)((uint32_t)voice->level + (uint32_t)voice->slope);
        if (level < 0)
            level = 0;
        else if (level >= 0x8000L)
            level = 0x8000L;
        voice->level = (uint16_t)level;
        voice->seg_left -= ticks;
    }
    return 1;
}

/* period and volume of a voice to audio.device (silence without a period) */
static void send_period_volume(struct SndVoice *voice, uint16_t volume)
{
    struct PodIOAudio *request = SndPerVolRequest;

    request->flags = IOF_QUICK;
    request->error = 0;
    request->unit = CHANNEL_BIT(voice->hw_channel);
    if (voice->period != 0) {
        request->period = voice->period;
        request->volume = volume;
    } else {
        request->period = 1000;
        request->volume = 0;
    }
    SndBeginIO(request);
}

/*
 * SndUpdateVoice   [$5b386]
 * One tick of a voice: ticks is the time since the last one.  Runs the
 * envelope (attack, sustain, release), the portamento, and sends period
 * and volume when something changed.  A voice whose release ended is
 * freed on the next tick.
 */
void __saveds __asm SndUpdateVoice(register __a2 struct SndVoice *voice,
                                   register __d2 int32_t ticks)
{
    struct SndChannel *channel = voice->channel;
    uint16_t volume;

    if (channel == NULL)
        return;
    voice->elapsed += ticks;
    if (voice->state == SVS_SUSTAIN) {
        if (!(channel->flags & SCF_CHANGED) && !(voice->flags & SVF_GLIDE))
            return;
    } else if (voice->state == SVS_DONE) {
        SndReleaseVoice(voice);
        return;
    } else if (!envelope_step(voice, ticks)) {
        send_period_volume(voice, 0);
        return;
    }
    volume = SndVoiceVolume(voice);
    if (voice->flags & SVF_GLIDE) {
        voice->glide_elapsed += ticks;
        if ((int16_t)((uint16_t)((uint32_t)voice->glide_elapsed >> 8) - channel->glide_time) >= 0) {
            voice->flags &= ~SVF_GLIDE;
            voice->note = voice->target_note;
        }
    } else if (!(channel->flags & SCF_CHANGED)) {
        send_period_volume(voice, volume);
        return;
    }
    voice->flags |= SVF_OCTAVE_SET;
    SndVoicePeriod(voice);
    send_period_volume(voice, volume);
}

/*
 * SndUpdateVoices   [$5b57e]
 * One tick of the four voices; then the changes of the channels have
 * been applied.
 */
void __saveds __asm SndUpdateVoices(register __d0 int32_t ticks)
{
    int16_t i;

    for (i = 0; i < 4; i++)
        SndUpdateVoice(&SndVoices[i], ticks);
    for (i = 0; i < 16; i++)
        SndChannels[i].flags &= ~SCF_CHANGED;
    SndSfxChannel.flags &= ~SCF_CHANGED;
}

/*
 * SndStopChannel   [$5b5bc]
 * Stops an audio channel; before V37 audio.device leaves it sounding, so
 * its period and volume are also written to the hardware.
 */
void __saveds __asm SndStopChannel(register __d0 uint16_t hw_channel)
{
    struct PodIOAudio *request = SndStopRequest;
    int16_t index;

    request->unit = CHANNEL_BIT(hw_channel);
    request->flags = IOF_QUICK;
    SndBeginIO(request);
    if (SndAudioDevice->version < 37) {
        /* one long write in the original; the register offset
         * (16 * channel) is added as a signed word (sic) */
        index = (int16_t)(hw_channel << 4) >> 4;
        CUSTOM->aud[index].per = 1;
        CUSTOM->aud[index].vol = 0;
    }
}

/*
 * SndReleaseVoice   [$5b608]
 * Frees a voice and stops its audio channel.
 */
void __saveds __asm SndReleaseVoice(register __a0 struct SndVoice *voice)
{
    struct SndChannel *channel = voice->channel;

    if (channel->number != EFFECT_CHANNEL) {
        channel->voices--;
        SndVoicesInUse--;
    }
    voice->channel = NULL;
    voice->state = SVS_FREE;
    voice->flags = 0;
    voice->priority = 0;
    voice->sample_handle = 0;
    SndStopChannel(voice->hw_channel);
}

/*
 * SndResetVoice   [$5b63a]
 * Resets the controllers of a channel (the name is older than the
 * structures: it is a channel, not a voice).  Even channels go to audio
 * channels 0/3, odd ones to 1/2.
 */
void __asm SndResetVoice(register __a0 struct SndChannel *channel)
{
    channel->glide_time = 500;
    channel->bend = BEND_CENTRE;
    channel->bend_offset = 0;
    channel->bend_range = 24;
    channel->volume = 0x80;
    if (channel->number & 1)
        channel->flags |= SCF_PAIR_12;
    else
        channel->flags &= ~SCF_PAIR_12;
    channel->flags &= ~SCF_GLIDE;
    channel->flags &= ~SCF_UNUSED_10;
    channel->flags |= SCF_CHANGED;
}

/*
 * SndControlChange   [$5b680]
 * A control change message (controller, value) for a channel.
 * caller_a2 is the caller's A2 (the score pointer): the portamento
 * pedal released marks no last note there instead of in the channel.
 */
void __saveds __asm SndControlChange(register __a0 struct SndChannel *channel,
                                     register __a1 struct SndMidiArgs *msg,
                                     register __a2 struct SndChannel *caller_a2)
{
    struct SndVoice *voice;
    uint16_t diff;
    uint8_t value;
    int16_t i;

    switch (msg->data1) {
    case MIDI_CC_GLIDE_TIME:
        channel->glide_time = (uint16_t)msg->data2 << 7;
        break;
    case MIDI_CC_GLIDE_TIME_LSB:
        channel->glide_time = (channel->glide_time & 0x3f80) | msg->data2;
        break;
    case MIDI_CC_DATA_ENTRY:
        if (channel->rpn_msb != 0 || channel->rpn_lsb != 0)
            break;
        /* parameter 0: the pitch wheel range */
        value = msg->data2;
        if ((int8_t)value > 24)
            value = 24;
        channel->bend_range = value;
        diff = channel->bend - BEND_CENTRE;
        if (diff != 0) {
            /* sic: unsigned, so a wheel below the centre gives a wrong
             * offset until it moves (SndPitchBend is signed) */
#ifdef POD_FIX_BUGS
            /* fixed: signed, as in SndPitchBend */
            channel->bend_offset = divs_w((int32_t)(int16_t)diff
                                          * (int16_t)((uint16_t)value << 8), 0x2000);
#else
            channel->bend_offset = (int16_t)divu_w(((uint32_t)diff * value) << 8, 0x2000);
#endif
            channel->flags |= SCF_CHANGED;
        }
        break;
    case MIDI_CC_VOLUME:
        value = msg->data2;
        if (value != 0)
            value++;
        channel->volume = value;
        break;
    case MIDI_CC_PAN:
        value = msg->data2;
        if ((int8_t)(value - 0x40) < 0 || (value == 0x40 && !(channel->number & 1)))
            channel->flags |= SCF_PAIR_12;
        else
            channel->flags &= ~SCF_PAIR_12;
        break;
    case MIDI_CC_SUSTAIN:
        if (msg->data2 & 0x40) {
            channel->flags |= SCF_SUSTAIN;
        } else {
            /* pedal up: the notes it held start their release */
            channel->flags &= ~SCF_SUSTAIN;
            for (i = 0; i < 4; i++) {
                voice = &SndVoices[i];
                if (voice->channel == channel && (voice->flags & SVF_HELD)) {
                    voice->flags &= ~SVF_HELD;
                    voice->state = SVS_RELEASE_START;
                }
            }
        }
        break;
    case MIDI_CC_GLIDE:
        if (msg->data2 & 0x40) {
            channel->flags |= SCF_GLIDE;
        } else {
            channel->flags &= ~SCF_GLIDE;
            caller_a2->last_note = 0xff;        /* sic: A2, not the channel */
        }
        break;
    case MIDI_CC_FILTER:
        value = msg->data2;
        if (value == 0x40)
            SetAudioFilter(MusicFilterOn);
        else if ((int8_t)(value - 0x40) < 0)
            SetAudioFilter(0);
        else
            SetAudioFilter(1);
        break;
    case MIDI_CC_RPN_LSB:
        channel->rpn_lsb = msg->data2;
        break;
    case MIDI_CC_RPN_MSB:
        channel->rpn_msb = msg->data2;
        break;
    case MIDI_CC_RESET:
        SndResetVoice(channel);
        break;
    case MIDI_CC_NOTES_OFF:
        SndChannelNotesOff(channel);
        break;
    case MIDI_CC_MONO:
        channel->flags |= SCF_MONO;
        SndChannelNotesOff(channel);
        break;
    case MIDI_CC_POLY:
        channel->flags &= ~SCF_MONO;
        SndChannelNotesOff(channel);
        break;
    }
}

/*
 * SndPitchBend   [$5b81e]
 * A pitch wheel message (low 7 bits, high 7 bits) for a channel: the
 * pitch offset is the wheel times the range, in 1/256 semitone.
 */
void __asm SndPitchBend(register __a0 struct SndChannel *channel,
                        register __a1 struct SndMidiArgs *msg)
{
    uint16_t bend = (uint16_t)msg->data2 << 7;

    /* sic: a byte add, the carry is lost (none with MIDI data below $80) */
#ifdef POD_FIX_BUGS
    bend = (uint16_t)(bend + msg->data1);   /* fixed: with the carry */
#else
    bend = (bend & 0xff00) | (uint8_t)(bend + msg->data1);
#endif
    channel->bend = bend;
    channel->bend_offset = divs_w((int32_t)(int16_t)(bend - BEND_CENTRE)
                                  * (int16_t)((uint16_t)channel->bend_range << 8), 0x2000);
    channel->flags |= SCF_CHANGED;
}

/*
 * SndLongDivS   [$5b84a]
 * Signed 32-bit division in registers (the sound driver's own helper).
 */
int32_t __asm SndLongDivS(register __d0 int32_t dividend, register __d1 int32_t divisor)
{
    return dividend / divisor;
}

/*
 * SndLongModU   [$5b86c]
 * Never called.
 */
uint32_t __asm SndLongModU(register __d0 uint32_t dividend, register __d1 uint32_t divisor)
{
    return dividend % divisor;
}

/*
 * SndLongDivU   [$5b872]
 * Unsigned 32-bit division in registers (the sound driver's own helper).
 */
uint32_t __asm SndLongDivU(register __d0 uint32_t dividend, register __d1 uint32_t divisor)
{
    return dividend / divisor;
}

/*
 * SndLongMul   [$5b8c6]
 * 32-bit multiplication in registers (the sound driver's own helper).
 */
int32_t __asm SndLongMul(register __d0 int32_t a, register __d1 int32_t b)
{
    return a * b;
}

/*
 * SndPitchToPeriod   [$5b8ea]
 * Audio period of a log period: the high word is the octave (0: the
 * shortest), the low word the position in the octave, interpolated in
 * SndPitchTable; rounded.  0 from octave 32.
 * The original fills the low 15 bits of the mantissa with the caller's D1
 * (garbage); they reach the result only from octave 16, and the driver
 * uses octaves 6 to 9.
 */
uint16_t __saveds __asm SndPitchToPeriod(register __d0 uint32_t pitch)
{
    uint16_t octave = (uint16_t)(pitch >> 16);
    uint16_t frac = (uint16_t)pitch;
    uint16_t base = SndPitchTable[frac >> 8];
    uint16_t step = SndPitchTable[(frac >> 8) + 1] - base;
    uint16_t interp = (uint16_t)(((uint32_t)step * (uint16_t)((frac << 8) + 0x80)) >> 16);
    uint16_t mantissa = base + interp;
    uint32_t value;
    uint16_t shift;

    if (octave >= 32)
        return 0;
    value = 0x80000000UL | ((uint32_t)mantissa << 15);
    shift = 31 - octave;
    if (shift == 0)     /* the rounding bit is the carry of the addition */
        return (uint16_t)(value + ((uint32_t)base + interp > 0xffffUL));
    return (uint16_t)((value >> shift) + ((value >> (shift - 1)) & 1));
}
