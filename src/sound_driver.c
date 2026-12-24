/* sound_driver.c - module m5bcb0 ($5BCB0-$5D2E0) of the original program.
 *
 * The main part of the music driver linked into the game (MaxTrax: its
 * name is on the vertical blank interrupt): opening audio.device, the
 * score player run by a software interrupt at every vertical blank, the
 * notes and sampled sounds the game asks for (passed to a second software
 * interrupt, so that they are handled like the score, never in the middle
 * of a tick), loading and freeing a performance file (scores and patches).
 * The voices themselves (envelopes, periods, voice allocation) are in the
 * module before this one.
 *
 * Most functions take their arguments in registers (the driver was
 * written in assembler); the ones with stack arguments are its C
 * interface.  Every function of the original that is entered both from
 * the stack and in registers was one piece of code: here the stack
 * version calls the register one.  The functions that run in the vertical
 * blank and command interrupts are __saveds: there A4 is not the
 * program's.  The records of the driver are in pod_shared.h (shared with
 * src/sound_voices.c); a patch is an instrument of the performance file.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_amiga.h"
#include "pod_custom.h"
#include "sound_voices.h"

extern struct SndPatch SndInstruments[64];      /* $73FB8 */
extern uint16_t MusicScoreCount;                /* $7479C scores loaded (for the game) */
extern uint8_t MusicSyncValue;                  /* $7479F value of the last sync event */
extern uint32_t SndSongTime;                    /* $747AA (ticks << 8) since the start */
extern uint32_t SndTempoStep;                   /* $747AE (ticks << 8) per vertical blank */
extern uint32_t SndTempoRampElapsed;            /* $747BA */
extern void *MusicSyncTask;                     /* $747BE task signalled by sync events */
extern int32_t MusicSyncSignal;                 /* $747C2 */
extern uint32_t SndEventTime;                   /* $747C6 tick of the last event played */
extern struct SndEvent *SndNextEvent;           /* $747CE */
extern struct SndEvent *SndRepeatEvents[4];     /* $747D2 */
extern struct SndPendingOff SndPendingOffs[4];  /* $747E2 */
extern uint16_t SndScoresLoaded;                /* $747FC */
extern uint16_t MusicInitialTempo;              /* $74802 */
extern uint16_t SndTempo;                       /* $74804 (beats per minute) << 4 */
extern uint16_t SndTempoRampStart;              /* $74806 */
extern uint16_t SndTempoRampDelta;              /* $74808 */
extern uint8_t SndRepeatCounts[4];              /* $7480A */
extern uint8_t SndRepeatDepth;                  /* $7480E */
extern uint8_t SndLastVoice;                    /* $74810 voice of the last note started */
extern uint8_t SndSavedFilter;                  /* $74812 audio filter before SndStart */
extern volatile int16_t SndCommand;             /* $74814 SC_*, 0 when done */
extern volatile int32_t SndCommandArg;          /* $74816 argument, then result */
extern struct PodInterrupt SndTickInterrupt;    /* $74840 runs SndTickServer */
extern struct PodInterrupt SndCommandInterrupt; /* $74856 runs SndCommandServer */
extern struct SndSample *SndInstrumentSamples[64]; /* $7488A samples allocated for each
                                                      instrument */

extern __far char AudioDeviceName[];            /* $5BCA2 */

/* BeginIO of audio.device, through the device base kept by the driver */
void SndBeginIO(struct PodIOAudio *request);
#ifndef POD_HOST
#pragma libcall SndAudioDevice SndBeginIO 1e 901
#endif

/* SndFlags (bits 0, 2 and 4, SNDF_PUBLIC, are copied to MusicStatus for
 * the game at every tick; bit 3 goes the other way: SndTick takes it from
 * MusicStatus when the volume changed) */
#define SNDF_PLAYING    0x01
#define SNDF_NOTE_ON    0x02    /* the last SndNoteOn started a voice */
#define SNDF_SILENT     0x04    /* no voice busy */
#define SNDF_VELOCITY   0x08    /* notes use their velocity */
#define SNDF_LOOP       0x10    /* the score restarts at its end */
#define SNDF_PUBLIC     (SNDF_PLAYING | SNDF_SILENT | SNDF_LOOP)

#define CIAA_PRA        (*CIAA_ADDR(0))
#define CIAF_LED        0x02    /* off: audio filter on */

#define CMD_FLUSH       8
#define ADCMD_PERVOL    12
#define MEMF_CLEAR      0x10000

#define SVF_REUSED      0x01    /* the voice was taken from a note still sounding */

/* a channel points at its instrument record (pod_shared.h types the
 * field as a pointer to the record's first word) */
#define CHANNEL_INSTRUMENT(channel)  ((struct SndInstrument *)(channel)->program)
#define INSTRUMENT_SLOT(patch)       ((struct SndInstrument **)(patch))
#define MAX_SCORES      8
#define PERF_MAGIC      0x4d585458   /* "MXTX" */

/* element n of a table as the original addresses it: the byte offset is
 * a 16-bit product added as a signed word (mulu.w + adda.w), so an index
 * out of range wraps like in the original */
#define WORD_INDEX(table, n) \
    ((void *)((uint8_t *)(table) + (int16_t)((uint16_t)(n) * sizeof (table)[0])))

/*
 * SndStart   [$5bcb0]
 * Opens audio.device (once) and resets channels, patches and voices.
 * Returns 0 when open, 2 when the device could not be opened.
 */
int32_t __saveds SndStart(void)
{
    int16_t i;
    struct SndChannel *channel;
    struct SndVoice *voice;
    struct SndMsgList *list;
    struct PodIOAudio *open, *flush, *request;
    uint8_t channel_map[2];     /* the allocation map: any channel pair */

    if (SndAudioDevice != NULL)
        return 0;
    SndSavedFilter = GetAudioFilter();
    SndFlags &= ~SNDF_PLAYING;
    MusicStatus &= ~SNDF_PLAYING;
    SndVoicesInUse = 0;
    for (i = 15; i >= 0; i--) {
        channel = &SndChannels[i];
        channel->program = INSTRUMENT_SLOT(&SndInstruments[i]);
        channel->number = i;
        channel->rpn_msb = 0;
        channel->rpn_lsb = 0;
        SndResetVoice(channel);
    }
    for (i = 63; i >= 0; i--)
        SndInstruments[i].number = i;
    for (i = 3; i >= 0; i--) {
        voice = &SndVoices[i];
        voice->channel = NULL;
        voice->state = SVS_FREE;
        voice->hw_channel = i;
    }
    /* empty message lists of the two ports */
    list = &SndReplyPort->msg_list;
    list->tail_pred = list;
    list->tail = NULL;
    list->head = &list->tail;
    list = &SndQuickReplyPort->msg_list;
    list->tail_pred = list;
    list->tail = NULL;
    list->head = &list->tail;

    open = SndOpenRequest;
    open->pri = 127;
    open->reply_port = SndReplyPort;
    channel_map[0] = 0x0f;
    channel_map[1] = 0x0f;
    open->data = channel_map;
    open->data_length = 1;
    if (OpenDevice(AudioDeviceName, 0, open, 0) != 0)
        return 2;
    open = SndOpenRequest;
    SndAudioDevice = open->device;
    flush = SndStopRequest;
    flush->reply_port = SndReplyPort;
    flush->device = SndAudioDevice;
    flush->command = CMD_FLUSH;
    flush->flags = IOF_QUICK;
    flush->alloc_key = open->alloc_key;
    /* the write requests, made from the flush one, start in the free port */
    request = SndMemBlock->write_request;
    for (i = 11; i >= 0; i--) {
        CopyMem(flush, request, sizeof (struct PodIOAudio));
        request->command = CMD_WRITE;
        ReplyMsg(request);
        request++;
    }
    request = SndPerVolRequest;
    CopyMem(flush, request, sizeof (struct PodIOAudio));
    request->command = ADCMD_PERVOL;
    flush->reply_port = SndQuickReplyPort;
    request->reply_port = SndQuickReplyPort;
    return 0;
}

/*
 * SndStop   [$5be28]
 * Stops everything, restores the audio filter and closes audio.device.
 */
void SndStop(void)
{
    int16_t i;
    struct SndVoice *voice;

    if (SndAudioDevice == NULL)
        return;
    SndFlags &= ~SNDF_PLAYING;
    MusicStatus &= ~SNDF_PLAYING;
    SndReleaseAllVoices();
    voice = SndVoices;
    for (i = 3; i >= 0; i--) {
        /* sic: stops channel 3 - n for voice n (the counter runs down
         * while the voices are walked up) */
#ifdef POD_FIX_BUGS
        /* fixed: the channel of this voice */
        if (voice->flags & SVF_SAMPLE)
            SndStopChannel(voice->hw_channel);
#else
        if (voice->flags & SVF_SAMPLE)
            SndStopChannel(i);
#endif
        voice->flags = 0;
        voice++;
    }
    SetAudioFilter(SndSavedFilter);
    CloseDevice(SndOpenRequest);
    SndAudioDevice = NULL;
}

/* the volume of a new note: its velocity + 1 (a byte: 255 gives 0) when
 * the performance uses velocities, else full */
static uint16_t note_volume(struct SndMidiArgs *note)
{
    if (SndFlags & SNDF_VELOCITY)
        return (uint8_t)(note->data2 + 1);
    return 0x80;
}

/*
 * SndNoteOn   [$5be94]
 * Starts a note (data1: note, data2: velocity) on a channel: takes a voice
 * (or, on a mono channel already playing, slides the playing one to the
 * new note) and queues the samples of the patch on the voice's audio
 * channel.  priority: of the voice, against later notes.
 */
void __saveds __asm SndNoteOn(register __a0 struct SndChannel *channel,
                              register __a1 struct SndMidiArgs *note,
                              register __d0 int16_t priority)
{
    struct SndVoice *voice;
    struct SndSample *sample;
    struct PodIOAudio *request;
    uint16_t period;
    uint16_t volume;
    int16_t i;
    int8_t last;
    uint8_t sliding;

    if (note->data2 == 0)
        return;
    if (CHANNEL_INSTRUMENT(channel)->sample == NULL)
        return;
    if ((channel->flags & SCF_MONO) && channel->voices != 0) {
        voice = SndVoices;
        for (i = 3; i >= 0; i--) {
            if (voice->channel == channel)
                break;
            voice++;
        }
        if (i < 0)
            return;
        if (!NEGATIVE8(voice->state - SVS_SUSTAIN) && (channel->flags & SCF_GLIDE)) {
            /* the voice is still sounding: slide it to the new note */
            voice->glide_elapsed = 0;
            sliding = voice->flags & SVF_GLIDE;
            voice->flags |= SVF_GLIDE;
            if (sliding)
                voice->note = voice->target_note;
            voice->target_note = note->data1;
            channel->last_note = note->data1;
            volume = note_volume(note);
            voice->velocity = volume;
            SndFlags |= SNDF_NOTE_ON;
            SndLastVoice = voice->hw_channel;
            return;
        }
    } else {
        /* (the last argument is only used with bit 3 of want) */
        voice = SndAllocVoice((channel->flags & SCF_PAIR_12) ? 1 : 0, priority, SndVoices);
        if (voice == NULL)
            return;
    }
    if (voice->channel != NULL) {
        SndReleaseVoice(voice);
        voice->flags = SVF_REUSED;
    } else {
        voice->flags = 0;
    }
    voice->channel = channel;
    voice->instrument = CHANNEL_INSTRUMENT(channel);
    voice->note = note->data1;
    sample = SndVoicePeriod(voice);
    voice->priority = priority;
    voice->state = SVS_START;
    volume = note_volume(note);
    voice->velocity = volume;
    voice->level = 0;
    voice->elapsed = 0;
    period = voice->period;
    if (period == 0)
        period = 1000;
    if (sample->length != 0) {
        /* the attack part, played once */
        request = GetMsg(SndReplyPort);
        if (request == NULL)
            goto failed;
        request->command = CMD_WRITE;
        request->flags = ADIOF_PERVOL | IOF_QUICK;
        request->error = 0;
        request->cycles = 1;
        request->volume = 0;
        request->period = period;
        request->unit = CHANNEL_BIT(voice->hw_channel);
        request->data = sample->data;
        request->data_length = sample->length;
        SndBeginIO(request);
        if (request->error != 0) {
            ReplyMsg(request);
            goto failed;
        }
        SndWaitAudioDma(request);
    }
    if (sample->loop_length != 0) {
        /* the looped part (cycles 0: for ever), after the attack */
        request = GetMsg(SndReplyPort);
        if (request == NULL)
            goto failed;
        request->command = CMD_WRITE;
        request->flags = IOF_QUICK;
        request->error = 0;
        request->cycles = 0;
        request->unit = CHANNEL_BIT(voice->hw_channel);
        request->data_length = sample->loop_length;
        request->data = sample->data + sample->length;
        if (sample->length == 0) {
            request->flags = ADIOF_PERVOL | IOF_QUICK;
            request->volume = 0;
            request->period = period;
        }
        SndBeginIO(request);
        if (request->error != 0) {
            ReplyMsg(request);
            if (sample->length == 0)
                goto failed;
        } else {
            SndWaitAudioDma(request);
        }
    }
    if (channel->number != EFFECT_CHANNEL) {
        channel->voices++;
        SndVoicesInUse++;
        if ((channel->flags & SCF_MONO) && (channel->flags & SCF_GLIDE)) {
            last = (int8_t)channel->last_note;
            if (last >= 0 && last != (int8_t)voice->note) {
                voice->glide_elapsed = 0;
                voice->target_note = voice->note;
                voice->note = last;
                voice->flags |= SVF_GLIDE;
            }
        }
        if (channel->flags & SCF_GLIDE)
            channel->last_note = note->data1;
    }
    SndFlags |= SNDF_NOTE_ON;
    SndLastVoice = voice->hw_channel;
    return;

failed:
    voice->channel = NULL;
    voice->state = SVS_FREE;
    voice->flags = 0;
    voice->priority = 0;
    voice->sample_handle = 0;
}

/*
 * SndWaitAudioDma   [$5c134]
 * With audio.device V36 or later: waits for the next raster line and a
 * little more, then switches on the DMA of the request's channels (the
 * request was sent with IOF_QUICK).
 */
void __saveds __asm SndWaitAudioDma(register __a1 struct PodIOAudio *request)
{
    uint16_t line;
    int16_t n;

    if (NEGATIVE16(SndAudioDevice->version - 36))
        return;
    line = CUSTOM->vhposr & 0xff00;
    while ((CUSTOM->vhposr & 0xff00) == line)
        ;
    for (n = 0x8b; n >= 0; n--)
        (void)CUSTOM->vhposr;
    CUSTOM->dmacon = (uint16_t)request->unit | DMAF_SETCLR;
}

/*
 * SndNoteOff   [$5c17c]
 * Note off (data1: note) on a channel: only the voice of the last note
 * started is looked at.  The voice goes to its release, or is held while
 * the damper pedal is down.
 */
void __saveds __asm SndNoteOff(register __a0 struct SndChannel *channel,
                               register __a1 struct SndMidiArgs *note)
{
    struct SndVoice *voice;

    if (channel->voices == 0)
        return;
    voice = &SndVoices[SndLastVoice];
    if (voice->channel != channel)
        return;
    if ((int8_t)voice->state <= SVS_RELEASE_START)
        return;
    if (voice->flags & SVF_GLIDE) {
        if (note->data1 != voice->target_note)
            return;
    } else {
        if (note->data1 != voice->note)
            return;
    }
    if (channel->flags & SCF_SUSTAIN)
        voice->flags |= SVF_HELD;
    else
        voice->state = SVS_RELEASE_START;
}

/*
 * SndChannelNotesOff   [$5c1d6]
 * Note off for every voice of a channel (controllers "all notes off",
 * mono and poly mode).
 */
void __saveds __asm SndChannelNotesOff(register __a0 struct SndChannel *channel)
{
    struct SndVoice *voice;
    int16_t i;

    if (channel->voices == 0)
        return;
    voice = SndVoices;
    for (i = 3; i >= 0; i--) {
        if (voice->channel == channel) {
            if (channel->flags & SCF_SUSTAIN)
                voice->flags |= SVF_HELD;
            else
                voice->state = SVS_RELEASE_START;
        }
        voice++;
    }
}

/*
 * SndReleaseAllVoices   [$5c208]
 * Frees the voices and resets the 16 channels of the score.
 */
void __saveds SndReleaseAllVoices(void)
{
    struct SndVoice *voice;
    struct SndChannel *channel;
    int16_t i;

    voice = SndVoices;
    for (i = 3; i >= 0; i--) {
        if (voice->channel != NULL)
            SndReleaseVoice(voice);
        voice++;
    }
    channel = SndChannels;
    for (i = 15; i >= 0; i--) {
        SndResetVoice(channel);
        channel->flags &= ~SCF_MONO;
        channel->last_note = 0xff;
        channel++;
    }
}

/*
 * SndGetInstrument   [$5c24e]
 * Program change: data1 (modulo 64) is the new patch of the channel.
 */
void __saveds __asm SndGetInstrument(register __a0 struct SndChannel *channel,
                                     register __a1 struct SndMidiArgs *program)
{
    channel->program = INSTRUMENT_SLOT(&SndInstruments[program->data1 & 0x3f]);
}

/*
 * MusicSetTempo   [$5c266]
 * C entry of SndSetTempo (tempo: beats per minute << 4).
 * Never called by the game (docs/UNUSED.md).
 */
void MusicSetTempo(int32_t tempo)
{
    SndSetTempo((uint16_t)tempo);
}

/*
 * SndSetTempo   [$5c26a]
 * tempo: beats per minute << 4.  The score advances by
 * (tempo / 16) * 3/4 * 65536 / (60 * vertical blanks per second) per
 * vertical blank (ticks << 8: 192 ticks per beat).
 */
void __saveds __asm SndSetTempo(register __d0 uint16_t tempo)
{
    SndTempo = tempo;
    SndTempoStep = SndLongDivU((uint32_t)(uint16_t)(tempo >> 4) * 0xc000,
                               (uint32_t)SndVblankRate * 60);
}

/*
 * SndGetTempo   [$5c290]
 * The current tempo (beats per minute << 4).
 * Never called by the game (docs/UNUSED.md).
 */
int32_t SndGetTempo(void)
{
    return SndTempo;
}

/*
 * MusicSyncSong   [$5c29e]
 * The task to signal (with signals) at the sync events of the score.
 * Never called by the game (docs/UNUSED.md).
 */
void MusicSyncSong(void *task, int32_t signals)
{
    MusicSyncTask = task;
    MusicSyncSignal = signals;
}

/*
 * MusicSetFilter   [$5c2b6]
 * C entry of SetAudioFilter.
 * Never called by the game (docs/UNUSED.md).
 */
void MusicSetFilter(int32_t on)
{
    SetAudioFilter((int16_t)on);
}

/*
 * SetAudioFilter   [$5c2ba]
 * Switches the low-pass filter of the audio output (the power LED).  The
 * current state is read first and not used.
 */
void __saveds __asm SetAudioFilter(register __d0 int16_t on)
{
    GetAudioFilter();
    if (on == 0)
        CIAA_PRA |= CIAF_LED;
    else
        CIAA_PRA &= ~CIAF_LED;
}

/*
 * GetAudioFilter   [$5c2d6]
 * 1: the audio filter is on.
 */
int8_t __saveds GetAudioFilter(void)
{
    if (CIAA_PRA & CIAF_LED)
        return 0;
    return 1;
}

/*
 * SndTick   [$5c2ea]
 * Run at every vertical blank (software interrupt): new master volume,
 * notes off that are due, the events of the score that are due, the
 * tempo slide, then the voices (envelopes and periods).
 */
void __saveds SndTick(void)
{
    struct SndMidiArgs args;
    struct SndVoice *voice;
    struct SndPendingOff *off;
    struct SndEvent *event;
    struct SndChannel *channel;
    uint32_t now, step, time;
    uint16_t voice_number;
    uint8_t command, value, depth;
    int16_t i;

    if (MusicVolumeChanged) {
        MusicMasterVolume = MusicTargetVolume;
        SndFlags = (SndFlags & ~SNDF_VELOCITY) | (MusicStatus & SNDF_VELOCITY);
        voice = SndVoices;
        for (i = 3; i >= 0; i--) {
            if (voice->channel != NULL)
                voice->channel->flags |= SCF_CHANGED;
            voice++;
        }
        MusicVolumeChanged = 0;
    }
    SndSongTime += SndTempoStep;
    now = SndSongTime >> 8;

    /* notes off due (those of the game's channel count in real time) */
    voice_number = 0;
    off = SndPendingOffs;
    voice = SndVoices;
    for (i = 3; i >= 0; i--) {
        SndLastVoice = voice_number;
        if (voice->channel != NULL && off->note >= 0) {
            if (off->channel != EFFECT_CHANNEL) {
                step = SndTempoStep;
                channel = &SndChannels[off->channel];
            } else {
                step = SndTickTime;
                channel = &SndSfxChannel;
            }
            if (NEGATIVE32(step - off->time)) {
                off->time -= step;
            } else {
                args.data1 = off->note;
                args.data2 = 0;
                SndNoteOff(channel, &args);
                off->note = -1;
            }
        }
        voice_number++;
        off++;
        voice++;
    }

    if (SndFlags & SNDF_PLAYING) {
        event = SndNextEvent;
        for (;;) {
            time = BE16U(event->delta) + SndEventTime;
            if (NEGATIVE32(now - time))
                break;
            SndEventTime = time;
            command = event->command;
            if ((int8_t)command >= 0) {
                /* a note */
                SndFlags &= ~SNDF_NOTE_ON;
                args.data1 = command;
                value = event->data;
                args.data2 = (value >> 1) & 0x78;
                SndNoteOn(&SndChannels[value & 0x0f], &args, 0);
                if (SndFlags & SNDF_NOTE_ON) {
                    off = &SndPendingOffs[SndLastVoice];
                    off->note = args.data1;
                    off->channel = event->data & 0x0f;
                    off->time = (uint32_t)BE16U(event->u.duration) << 8;
                }
            } else if (command == SCORE_EV_TEMPO) {
                if (!NEGATIVE16((uint16_t)(SndTempoStep >> 8) - BE16U(event->u.duration))) {
                    SndSetTempo(event->data << 4);
                    SndTempoRampTime = 0;
                } else {
                    SndTempoRampStart = SndTempo;
                    SndTempoRampDelta = (event->data << 4) - SndTempo;
                    SndTempoRampTime = (uint32_t)BE16U(event->u.duration) << 8;
                    SndTempoRampElapsed = 0;
                }
            } else if (command == SCORE_EV_END) {
                if (SndFlags & SNDF_LOOP) {
                    event = SndCurrentScore->events;
                    SndSongTime = 0;
                    SndEventTime = 0;
                } else {
                    SndFlags &= ~SNDF_PLAYING;
                }
                break;
            } else if (command == SCORE_EV_BEND) {
                args.data1 = event->u.param[1] & 0x7f;
                args.data2 = event->u.param[0] & 0x7f;
                SndPitchBend(&SndChannels[event->data & 0x0f], &args);
            } else if (command == SCORE_EV_CONTROL) {
                args.data1 = event->u.param[0];
                args.data2 = event->u.param[1];
                /* the event goes along in A2: SndControlChange writes through it
                 * (controller $41 off: a byte $11 past the event, sic) */
                SndControlChange(&SndChannels[event->data & 0x0f], &args,
                                 (struct SndChannel *)event);
            } else if (command == SCORE_EV_PROGRAM) {
                args.data1 = event->u.param[1];
                SndGetInstrument(&SndChannels[event->data & 0x0f], &args);
            } else if (command == SCORE_EV_SPECIAL) {
                value = event->u.param[1];
                if (event->u.param[0] == SPEC_SYNC) {
                    if (MusicSyncTask != NULL) {
                        MusicSyncValue = value;
                        Signal(MusicSyncTask, MusicSyncSignal);
                    }
                } else if (event->u.param[0] == SPEC_REPEAT) {
                    depth = SndRepeatDepth;
                    if (depth != 4) {
                        SndRepeatDepth++;
                        SndRepeatCounts[depth] = value;
                        SndRepeatEvents[depth] = event + 1;
                    }
                } else if (event->u.param[0] == SPEC_REPEAT_END) {
                    depth = SndRepeatDepth;
                    if (depth != 0) {
                        depth--;
                        if (SndRepeatCounts[depth] != 0) {
                            SndRepeatCounts[depth]--;
                            event = SndRepeatEvents[depth];
                            SndSongTime = 0;
                            SndEventTime = 0;
                            break;
                        }
                        SndRepeatDepth = depth;
                    }
                }
            }
            event++;
        }
        SndNextEvent = event;
    }

    if (SndTempoRampTime != 0) {
        time = SndTempoRampElapsed + SndTempoStep;
        SndTempoRampElapsed = time;
        if (!NEGATIVE32(time - SndTempoRampTime)) {
            SndSetTempo(SndTempoRampStart + SndTempoRampDelta);
            SndTempoRampTime = 0;
        } else {
            /* sic: the delta is taken unsigned, a slide to a slower tempo
             * goes wrong */
#ifdef POD_FIX_BUGS
            /* fixed: a signed delta, slides to a slower tempo too */
            step = SndLongMul((int16_t)SndTempoRampDelta, time);
#else
            step = SndLongMul((uint32_t)SndTempoRampDelta, time);
#endif
            step = SndLongDivS(step, SndTempoRampTime);
            SndSetTempo((uint16_t)step + SndTempoRampStart);
        }
    }

    SndUpdateVoices(SndTickTime);
    SndFlags |= SNDF_SILENT;
    voice = SndVoices;
    for (i = 3; i >= 0; i--) {
        if (voice->channel != NULL)
            SndFlags &= ~SNDF_SILENT;
        else if (voice->flags & SVF_SAMPLE)
            SndCheckSample(voice);
        voice++;
    }
    MusicStatus = (MusicStatus & ~SNDF_PUBLIC) | (SndFlags & SNDF_PUBLIC);
}

/*
 * SndAdvanceSong   [$5c71a]
 * Moves the score forward to after the marks-th mark (the end of the
 * score goes back to its start).
 */
void __saveds __asm SndAdvanceSong(register __d0 uint16_t marks)
{
    struct SndEvent *event, *start;

    start = SndNextEvent;
    event = start;
    while (marks-- != 0) {
        for (;;) {
            if (event->command == SCORE_EV_END) {
                event = SndCurrentScore->events;
                start = event;
                break;
            }
            if (event->command == SCORE_EV_SPECIAL && event->u.param[0] == SPEC_MARK) {
                event++;
                start = event;
                break;
            }
            event++;
        }
    }
    SndNextEvent = start;
}

/* passes a command to SndCommandServer and waits until it is done */
static int32_t send_command(int16_t command, int32_t argument)
{
    SndCommand = command;
    SndCommandArg = argument;
    Cause(&SndCommandInterrupt);
    while (SndCommand != 0)
        ;
    return SndCommandArg;
}

/*
 * MusicAdvanceSong   [$5c75e]
 * Returns 1 when the score is playing (and was moved).
 * Never called by the game (docs/UNUSED.md).
 */
int32_t MusicAdvanceSong(int32_t marks)
{
    return send_command(SC_ADVANCE, (int16_t)marks);
}

/*
 * MusicPlaySong   [$5c796]
 * C entry of SndPlaySong.
 */
int32_t MusicPlaySong(int32_t song)
{
    return SndPlaySong((int16_t)song);
}

/*
 * SndPlaySong   [$5c79a]
 * Plays the current score from the song-th mark.  1: playing, 0: the
 * device could not be opened.
 */
int32_t __asm SndPlaySong(register __d0 int16_t song)
{
    if (SndStart() != 0)
        return 0;
    SndFlags &= ~SNDF_PLAYING;
    MusicStatus &= ~SNDF_PLAYING;
    SndFlags &= ~SNDF_LOOP;
    SndReleaseAllVoices();
    SndNextEvent = SndCurrentScore->events;
    SndAdvanceSong(song);
    SndPendingOffs[0].note = -1;
    SndPendingOffs[1].note = -1;
    SndPendingOffs[2].note = -1;
    SndPendingOffs[3].note = -1;
    SndSetTempo(MusicInitialTempo << 4);
    SetAudioFilter(MusicFilterOn);
    SndRepeatDepth = 0;
    SndEventTime = 0;
    SndTempoRampTime = 0;
    SndSongTime = 0;
    SndFlags |= SNDF_PLAYING;
    MusicStatus |= SNDF_PLAYING;
    return 1;
}

/*
 * MusicLoopSong   [$5c83a]
 * Like MusicPlaySong, the score restarting at its end.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t MusicLoopSong(int32_t song)
{
    int32_t playing;

    playing = SndPlaySong((int16_t)song);
    if (playing != 0)
        SndFlags |= SNDF_LOOP;
    return playing;
}

/*
 * MusicStopSong   [$5c84e]
 * Stops the score and releases the voices it was using; the score stays
 * where it was (MusicContinueSong).
 */
void MusicStopSong(void)
{
    struct SndVoice *voice;
    int16_t i;

    SndFlags &= ~SNDF_PLAYING;
    MusicStatus &= ~SNDF_PLAYING;
    voice = SndVoices;
    for (i = 3; i >= 0; i--) {
        if (voice->channel != NULL)
            SndReleaseVoice(voice);
        voice++;
    }
}

/*
 * MusicContinueSong   [$5c882]
 * Lets the score stopped by MusicStopSong play on.
 * Never called by the game (docs/UNUSED.md).
 */
void MusicContinueSong(void)
{
    SndFlags |= SNDF_PLAYING;
    MusicStatus |= SNDF_PLAYING;
}

/*
 * MusicSelectScore   [$5c894]
 * 0: no such score.
 */
int8_t MusicSelectScore(int32_t score)
{
    if (!NEGATIVE16((uint16_t)score - SndScoresLoaded))
        return 0;
    SndFlags &= ~SNDF_PLAYING;
    MusicStatus &= ~SNDF_PLAYING;
    SndCurrentScore = WORD_INDEX(SndScores, score);
    SndReleaseAllVoices();
    return 1;
}

/*
 * MusicPlayNote   [$5c8cc]
 * C entry of SndPlayNote.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t MusicPlayNote(int32_t note, int32_t patch, int32_t duration, int32_t volume, int32_t pan)
{
    return SndPlayNote((int16_t)note, (int16_t)patch, (int16_t)duration, (int16_t)volume,
                       (int16_t)pan);
}

/*
 * SndPlayNote   [$5c8e6]
 * Plays a note on the game's channel.  1: started.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t __asm SndPlayNote(register __d0 int16_t note, register __d1 int16_t patch,
                          register __d2 int16_t duration, register __d3 int16_t volume,
                          register __d4 int16_t pan)
{
    struct SndNoteCmd cmd;

    cmd.note = note;
    cmd.patch = patch;
    cmd.duration = duration;
    cmd.volume = volume;
    cmd.pan = pan;
    return send_command(SC_PLAY_NOTE, ADDR_TO_LONG(&cmd));    /* argument: a pointer or a handle */
}

/*
 * MusicPlaySample   [$5c936]
 * C entry of SndPlaySample.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t MusicPlaySample(int8_t *data, int32_t length, int32_t volume, int32_t period, int32_t flags)
{
    return SndPlaySample(data, length, (int16_t)volume, (int16_t)period, (int16_t)flags);
}

/*
 * SndPlaySample   [$5c950]
 * Plays a sample once.  Returns its handle (0: not played).
 * Never called by the game (docs/UNUSED.md).
 */
int32_t __asm SndPlaySample(register __a0 int8_t *data, register __d0 uint32_t length,
                            register __d1 int16_t volume, register __d2 int16_t period,
                            register __d3 int16_t flags)
{
    struct SndSampleCmd cmd;

    cmd.data = data;
    cmd.length = length;
    cmd.volume = volume;
    cmd.period = period;
    cmd.flags = flags;
    return send_command(SC_PLAY_SAMPLE, ADDR_TO_LONG(&cmd));
}

/*
 * MusicStopSample   [$5c9a0]
 * Stops the sample with that handle (from SndPlaySample), through the
 * command interrupt.
 * Never called by the game (docs/UNUSED.md).
 */
void MusicStopSample(int32_t handle)
{
    send_command(SC_STOP_SAMPLE, handle);
}

/*
 * SndCheckSample   [$5c9d0]
 * For a voice playing a sample: asks audio.device whether the channel is
 * still busy (1).  When it is not the voice is freed, and its stereo
 * partner checked too.
 */
int32_t __saveds __asm SndCheckSample(register __a0 struct SndVoice *voice)
{
    struct PodIOAudio *request;
    int32_t playing = 0;

    if (!(voice->flags & SVF_SAMPLE))
        return playing;
    request = GetMsg(SndReplyPort);
    if (request == NULL)
        return playing;
    request->command = CMD_READ;
    request->flags = 0;
    request->error = 0;
    request->unit = CHANNEL_BIT(voice->hw_channel);
    SndBeginIO(request);
    if (request->error == 0 && request->data != NULL) {
        playing = 1;
    } else {
        voice->flags &= ~SVF_SAMPLE;
        voice->priority = 0;
        voice->sample_handle = 0;
        if (voice->link != voice->hw_channel)
            SndCheckSample(&SndVoices[voice->link]);
    }
    return playing;
}

/*
 * MusicCheckSample   [$5ca60]
 * 1: the sample is still playing.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t MusicCheckSample(int32_t handle)
{
    return send_command(SC_CHECK_SAMPLE, handle);
}

/* a sample request for a voice: once, with its own period and volume */
static void fill_sample_request(struct PodIOAudio *request, struct SndSampleCmd *cmd,
                                struct SndVoice *voice)
{
    request->command = CMD_WRITE;
    request->flags = ADIOF_PERVOL | IOF_QUICK;
    request->error = 0;
    request->cycles = 1;
    request->volume = cmd->volume;
    request->period = cmd->period;
    request->unit = CHANNEL_BIT(voice->hw_channel);
    request->data = (uint8_t *)cmd->data;
    request->data_length = cmd->length;
}

/* stops a voice playing a sample */
static void stop_sample_voice(struct SndVoice *voice)
{
    SndStopChannel(voice->hw_channel);
    voice->state = SVS_FREE;
    voice->flags = 0;
    voice->priority = 0;
    voice->sample_handle = 0;
}

/* SC_PLAY_NOTE: the note is stopped by SndTick after its duration */
static void command_play_note(struct SndNoteCmd *cmd)
{
    struct SndChannel *channel;
    struct SndPendingOff *off;
    struct SndMidiArgs args;

    if (SndStart() != 0)
        return;
    channel = &SndSfxChannel;
    channel->flags = 0;
    if (cmd->pan != 0)
        channel->flags = SCF_PAIR_12;
    channel->program = INSTRUMENT_SLOT(WORD_INDEX(SndInstruments, cmd->patch));
    args.data1 = cmd->note & ~0x80;
    args.data2 = (uint8_t)cmd->volume;
    SndFlags &= ~SNDF_NOTE_ON;
    SndNoteOn(channel, &args, 1);
    if (SndFlags & SNDF_NOTE_ON) {
        off = &SndPendingOffs[SndLastVoice];
        off->note = args.data1;
        off->channel = EFFECT_CHANNEL;
        off->time = (uint32_t)(uint16_t)cmd->duration << 8;
        SndCommandArg = 1;
    }
}

/* SC_PLAY_SAMPLE: on one voice, or on two (one per side) for a stereo
 * pair; the result is the handle */
static void command_play_sample(struct SndSampleCmd *cmd)
{
    struct SndVoice *voice, *voice2;
    struct PodIOAudio *request, *request2;
    struct SndVoice *found;
    uint16_t line;

    if (SndStart() != 0)
        return;
    voice = SndAllocVoice((cmd->flags & 2) ? 1 : 0, (cmd->flags & 8) | 2, SndVoices);
    if (voice == NULL)
        return;
    request2 = NULL;
    voice2 = NULL;
    request = GetMsg(SndReplyPort);
    if (request == NULL)
        return;
    fill_sample_request(request, cmd, voice);
    if ((cmd->flags & 3) == 3 && !((uint8_t)(voice->hw_channel - 1) & 2)) {
        /* stereo: a second voice on the other side */
        found = SndAllocVoice(0, (cmd->flags & 8) | 2, SndVoices);
        if (found != NULL) {
            voice2 = found;
            if ((uint8_t)(found->hw_channel - 1) & 2) {
                request2 = GetMsg(SndReplyPort);
                if (request2 != NULL) {
                    fill_sample_request(request2, cmd, found);
                    if (found->channel != NULL)
                        SndReleaseVoice(found);
                    found->flags |= SVF_SAMPLE;
                }
            }
        }
    }
    if (voice->channel != NULL)
        SndReleaseVoice(voice);
    voice->flags |= SVF_SAMPLE;
    SndBeginIO(request);
    if (request2 != NULL)
        SndBeginIO(request2);
    if (request->error == 0) {
        SndWaitAudioDma(request);
    } else {
        ReplyMsg(request);
        request = NULL;
        voice->flags &= ~SVF_SAMPLE;
    }
    if (request2 != NULL) {
        if (request2->error == 0) {
            /* (no version test and no delay here) */
            line = CUSTOM->vhposr & 0xff00;
            while ((CUSTOM->vhposr & 0xff00) == line)
                ;
            CUSTOM->dmacon = (uint16_t)request2->unit | DMAF_SETCLR;
            voice2->priority = 2;
            voice2->link = voice2->hw_channel;
        } else {
            ReplyMsg(request2);
            request2 = NULL;
            voice2->flags &= ~SVF_SAMPLE;
        }
    }
    if (request == NULL && request2 == NULL)
        return;
    voice->priority = 2;
    voice->link = voice->hw_channel;
    if (request2 != NULL)
        voice->link = voice2->hw_channel;
    voice->sample_handle = (SndNextSampleHandle | voice->hw_channel) | 0x80000000;
    SndCommandArg = voice->sample_handle;
    SndNextSampleHandle = (SndNextSampleHandle + 4) & ~3;
}

/*
 * SndCommandHandler   [$5ca96]
 * Runs the command passed in SndCommand (software interrupt) and clears
 * it; the result is left in SndCommandArg.
 */
void __saveds SndCommandHandler(void)
{
    struct SndVoice *voice;
    int32_t handle;
    int16_t command;

    command = SndCommand;
    SndCommand = 0;
    if (command == SC_PLAY_NOTE) {
        struct SndNoteCmd *cmd = LONG_TO_ADDR(struct SndNoteCmd *, SndCommandArg);

        SndCommandArg = 0;
        command_play_note(cmd);
    } else if (command == SC_PLAY_SAMPLE) {
        struct SndSampleCmd *cmd = LONG_TO_ADDR(struct SndSampleCmd *, SndCommandArg);

        SndCommandArg = 0;
        command_play_sample(cmd);
    } else if (command == SC_STOP_SAMPLE) {
        handle = SndCommandArg;
        voice = &SndVoices[handle & 3];
        if (voice->sample_handle == handle) {
            if (voice->flags & SVF_SAMPLE)
                stop_sample_voice(voice);
            if (voice->link != voice->hw_channel) {
                voice = &SndVoices[voice->link];
                if (voice->flags & SVF_SAMPLE)
                    stop_sample_voice(voice);
            }
        }
        SndCommandArg = 0;
    } else if (command == SC_CHECK_SAMPLE) {
        handle = SndCommandArg;
        voice = &SndVoices[handle & 3];
        if (voice->sample_handle == handle && SndCheckSample(voice) != 0)
            SndCommandArg = 1;
        else
            SndCommandArg = 0;
    } else if (command == SC_ADVANCE) {
        handle = SndCommandArg;
        SndCommandArg = 0;
        if (SndFlags & SNDF_PLAYING) {
            SndAdvanceSong(handle);
            SndCommandArg = 1;
        }
    }
}

/*
 * SndAllocSample   [$5ce70]
 * A sample with its waveform in chip memory, chained after previous
 * (when given).  NULL: out of memory.
 */
struct SndSample *__asm SndAllocSample(register __a0 struct SndSample *previous,
                                       register __d0 uint32_t attack_size,
                                       register __d1 uint32_t sustain_size)
{
    struct SndSample *sample;

    sample = AllocMem(sizeof (struct SndSample), MEMF_CLEAR);
    if (sample == NULL)
        return NULL;
    sample->data = AllocMem(attack_size + sustain_size, MEMF_CHIP);
    if (sample->data == NULL) {
        FreeMem(sample, sizeof (struct SndSample));
        return NULL;
    }
    sample->length = attack_size;
    sample->loop_length = sustain_size;
    if (previous != NULL)
        previous->next = sample;
    return sample;
}

/*
 * SndFreeSampleSlot   [$5cec4]
 * Frees the samples loaded for a patch.
 */
void __asm SndFreeSampleSlot(register __d0 int16_t patch)
{
    struct SndSample **slot;
    struct SndSample *sample, *next;
    uint8_t *waveform;
    uint32_t size;

    slot = WORD_INDEX(SndInstrumentSamples, patch);
    sample = *slot;
    *slot = NULL;
    while (sample != NULL) {
        waveform = sample->data;
        size = sample->length + sample->loop_length;
        FreeMem(waveform, size);
        next = sample->next;
        FreeMem(sample, sizeof (struct SndSample));
        sample = next;
    }
}

/*
 * SndFreeInstrument   [$5cf04]
 * Frees the envelopes of a patch.
 */
void __asm SndFreeInstrument(register __d0 int16_t patch)
{
    struct SndPatch *p;

    p = WORD_INDEX(SndInstruments, patch);
    if (p->inst.attack != NULL) {
        FreeMem(p->inst.attack, (uint32_t)p->inst.attack_points * sizeof (struct SndEnvPoint));
        p->inst.attack = NULL;
    }
    if (p->inst.release != NULL) {
        FreeMem(p->inst.release, (uint32_t)p->inst.release_points * sizeof (struct SndEnvPoint));
        p->inst.release = NULL;
    }
    p->inst.sample = NULL;
}

/*
 * MusicUnloadPerf   [$5cf52]
 * C entry of SndFreeAllSamples (what: 0 all, 1 the scores, 2 the
 * instruments).
 * Never called by the game (docs/UNUSED.md).
 */
void MusicUnloadPerf(int32_t what)
{
    SndFreeAllSamples((int16_t)what);
}

/* frees the scores (SndFreeAllSamples).  The parameter is the exec base
 * the FreeMem calls use: read once before the loop, as the original keeps
 * it in A6 (with a count out of range the loop clears memory past the
 * table, SysBase too) */
static void free_scores(void *SysBase)
{
    struct SndScore *score;
    uint16_t n;
    uint32_t size;

    score = SndScores;
    SndCurrentScore = score;
    n = SndScoresLoaded;
    while (n-- != 0) {
        if (score->count != 0) {
            size = SndLongMul(score->count, sizeof (struct SndEvent));
            FreeMem(score->events, size);
            score->events = NULL;
            score->count = 0;
        }
        score++;
    }
    SndScoresLoaded = 0;
    MusicScoreCount = 0;
    MusicInitialTempo = 120;
    MusicFilterOn = 1;
}

/*
 * SndFreeAllSamples   [$5cf56]
 * Frees the performance: mode 0 all, 1 the scores only, 2 the instruments
 * only.  Without scores the tempo and the filter are back to their
 * defaults.
 */
void __asm SndFreeAllSamples(register __d0 int16_t mode)
{
    int16_t i;

    if (mode != 1) {
        for (i = 63; i >= 0; i--)
            SndFreeSampleSlot(i);
        for (i = 63; i >= 0; i--)
            SndFreeInstrument(i);
    }
    if (mode != 2)
        free_scores(SysBase);
}

/* what is read from a performance file at each step */
union SndLoadBuffer {
    uint32_t magic;             /* PERF_MAGIC */
    struct {
        uint16_t tempo;         /* MusicInitialTempo */
        uint16_t flags;         /* bit 0: filter, bit 1: velocities, bit 15: 256 bytes follow */
    } header;
    uint16_t count;             /* scores, then patches, that follow */
    struct {
        uint32_t events;        /* events of the score */
        int32_t size;           /* (not read: computed) */
    } score;
    struct SndPatchRecord patch;
    uint8_t raw[0x1c];          /* never used: the size of the buffer in the frame */
};

/* SND_PATCH_SWAP(record): a patch record just read, in the order of the
 * CPU (the file is big-endian, pod_endian.h); nothing on the Amiga */
#ifdef POD_HOST
static void snd_patch_swap(struct SndPatchRecord *record)
{
    BE_SWAP16(record->number);
    BE_SWAP16(record->tune);
    BE_SWAP16(record->volume);
    BE_SWAP16(record->sample_count);
    BE_SWAP32(record->attack_size);
    BE_SWAP32(record->sustain_size);
    BE_SWAP16(record->attack_count);
    BE_SWAP16(record->release_count);
}
#define SND_PATCH_SWAP(record)  snd_patch_swap(&(record))
#else
#define SND_PATCH_SWAP(record)
#endif

/*
 * MusicLoadPerf   [$5cfd8]
 * Loads a performance file ("MXTX": tempo and flags, the scores, the
 * patches with their envelopes and samples), from the file name or, when
 * name is NULL, from the open file.  what: 0 everything, 1 the scores
 * only, 2 the patches only.  1: loaded with at least one patch.
 */
int8_t MusicLoadPerf(char *name, int32_t what, int32_t file)
{
    union SndLoadBuffer buf;
    struct SndScore *score;
    struct SndPatch *patch;
    struct SndSample **slot;
    struct SndSample *sample;
    int32_t size;
    int32_t fh, result;
    void *mem;
    uint16_t header_flags;      /* (not set when what == 2: see below) */
    uint16_t n;
    int16_t i;

    SndStop();
    SndFreeAllSamples((int16_t)what);
    if (name != NULL) {
        file = 0;               /* the file is ours: closed at the end */
        fh = Open(name, MODE_OLDFILE);
        if (fh == 0)
            return 0;
    } else {
        fh = file;
    }
    if (Read(fh, &buf, 4) != 4)
        goto failed;
    if (BE32U(buf.magic) != PERF_MAGIC)
        goto failed;
    if (Read(fh, &buf, 4) != 4)
        goto failed;
    if ((int16_t)what != 2) {
        MusicInitialTempo = BE16U(buf.header.tempo);
        header_flags = BE16U(buf.header.flags);
        MusicFilterOn = header_flags & 1;
        SndFlags &= ~SNDF_VELOCITY;
        MusicStatus &= ~SNDF_VELOCITY;
        if (header_flags & 2) {
            SndFlags |= SNDF_VELOCITY;
            MusicStatus |= SNDF_VELOCITY;
        }
    }
    /* sic: with what == 2 the original tests a register left over by
     * dos.library Read instead of the header flags */
    if (header_flags & 0x8000)
        Seek(fh, 0x100, OFFSET_CURRENT);
    result = Read(fh, &buf, 2);
    if (result != 2)
        goto failed;
    n = BE16U(buf.count);
    score = SndScores;
    while (n-- != 0) {
        if (Read(fh, &buf, 4) != 4)
            goto failed;
        BE_SWAP32(buf.score.events);
        size = SndLongMul(buf.score.events, sizeof (struct SndEvent));
        buf.score.size = size;
        if ((int16_t)what == 2 || SndScoresLoaded == MAX_SCORES) {
            result = Seek(fh, size, OFFSET_CURRENT);
            continue;
        }
        mem = AllocMem(size, MEMF_CLEAR);
        if (mem == NULL)
            goto failed;
        score->events = mem;
        score->count = buf.score.events;
        SndScoresLoaded++;
        MusicScoreCount++;
        result = Read(fh, mem, buf.score.size);
        if (result != buf.score.size)
            goto failed;
        score++;
    }
    if ((int16_t)what == 1)
        return (int8_t)result;  /* sic: the last DOS result, the file not closed */
    if (Read(fh, &buf, 2) != 2)
        goto failed;
    n = BE16U(buf.count);
    while (n-- != 0) {
        if (Read(fh, &buf, sizeof (struct SndPatchRecord)) != sizeof (struct SndPatchRecord))
            goto failed;
        SND_PATCH_SWAP(buf.patch);
        slot = WORD_INDEX(SndInstrumentSamples, buf.patch.number);
        patch = WORD_INDEX(SndInstruments, buf.patch.number);
        patch->inst.fine_tune = buf.patch.tune;
        patch->inst.sustain_level = buf.patch.volume;
        size = (uint32_t)buf.patch.attack_count * sizeof (struct SndEnvPoint);
        mem = AllocMem(size, 0);
        if (mem == NULL)
            goto failed;
        patch->inst.attack = mem;
        patch->inst.attack_points = buf.patch.attack_count;
        if (Read(fh, mem, size) != size)
            goto failed;
        size = (uint32_t)buf.patch.release_count * sizeof (struct SndEnvPoint);
        mem = AllocMem(size, 0);
        if (mem == NULL)
            goto failed;
        patch->inst.release = mem;
        patch->inst.release_points = buf.patch.release_count;
        if (Read(fh, mem, size) != size)
            goto failed;
        sample = NULL;
        while (buf.patch.sample_count != 0) {
            sample = SndAllocSample(sample, buf.patch.attack_size, buf.patch.sustain_size);
            if (sample == NULL)
                goto failed;
            if (*slot == NULL) {
                *slot = sample;
                patch->inst.sample = sample;
            }
            size = buf.patch.attack_size + buf.patch.sustain_size;
            if (Read(fh, sample->data, size) != size)
                goto failed;
            /* the next octave has twice the samples */
            buf.patch.attack_size += buf.patch.attack_size;
            buf.patch.sustain_size += buf.patch.sustain_size;
            buf.patch.sample_count--;
        }
    }
    if (file == 0)
        Close(fh);
    for (i = 63, patch = SndInstruments; i >= 0; i--, patch++)
        if (patch->inst.sample != NULL)
            break;
    return (int8_t)(i >= 0);

failed:
    if (file == 0)
        Close(fh);
    return 0;
}

/*
 * SndVblankServer   [$5d2a8]
 * Vertical blank interrupt server: runs SndTick (software interrupt)
 * while audio.device is open.  (The original takes the exec base from
 * address 4, the same as SysBase.)
 */
int32_t __saveds SndVblankServer(void)
{
    if (SndAudioDevice != NULL)
        Cause(&SndTickInterrupt);
    return 0;
}

/*
 * SndTickServer   [$5d2c6]
 * Software interrupt caused by SndVblankServer: runs SndTick.
 */
int32_t __saveds SndTickServer(void)
{
    SndTick();
    return 0;
}

/*
 * SndCommandServer   [$5d2d2]
 * Software interrupt caused by send_command: runs SndCommandHandler.
 */
int32_t __saveds SndCommandServer(void)
{
    SndCommandHandler();
    return 0;
}
