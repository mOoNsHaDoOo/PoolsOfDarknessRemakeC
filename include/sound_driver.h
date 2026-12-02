/* sound_driver.h - module m5bcb0 ($5BCB0-$5D2E0): the music and sampled
 * sound driver (the MaxTrax player linked into the game), main part.
 *
 * The driver keeps 17 MIDI-like channels (16 for the score, one for
 * the notes and samples played by the game), 4 voices (the hardware audio
 * channels, driven through audio.device requests) and 64 patches
 * (instruments: samples and volume envelopes).
 */
#ifndef POD_SOUND_DRIVER_H
#define POD_SOUND_DRIVER_H

#include "pod_stdint.h"

/* the records of the driver (SndVoice, SndChannel, SndInstrument,
 * SndSample, SndEnvPoint) are in pod_shared.h */
#include "pod_shared.h"

/* an element of the instrument table (64 at $73FB8, 22 bytes): the
 * instrument and its own index */
struct SndPatch {
    struct SndInstrument inst;  /* $00 */
    uint8_t number;             /* $14 */
    uint8_t pad;                /* $15 */
};

/* the two data bytes of a channel message: note and velocity, controller
 * and value, program, pitch bend (low, high) */
struct SndMidiArgs {
    uint8_t data1;
    uint8_t data2;
};

/* commands of the score */
#define EV_TEMPO        0x80    /* data: tempo / 16; duration: slide time */
#define EV_SPECIAL      0xa0    /* param[0]: kind (SP_*), param[1]: value */
#define EV_CONTROL      0xb0    /* param[0]: controller, param[1]: value */
#define EV_PROGRAM      0xc0    /* param[1]: patch */
#define EV_BEND         0xe0    /* param[1]: low 7 bits, param[0]: high 7 bits */
#define EV_END          0xff
#define SP_MARK         0       /* place to start from (SndAdvanceSong) */
#define SP_SYNC         1       /* signal the synchronised task */
#define SP_REPEAT       2       /* start of a repeated part; value: times */
#define SP_REPEAT_END   3

/* an event of a score (6 bytes); a command below $80 is a note */
struct SndEvent {
    uint8_t command;            /* $00 note number or EV_* */
    uint8_t data;               /* $01 note: velocity (high nibble), channel (low) */
    uint16_t delta;             /* $02 ticks after the previous event */
    union {
        uint16_t duration;      /* $04 note: ticks it lasts */
        uint8_t param[2];
    } u;
};

/* a score: 8 at $7475C */
struct SndScore {
    struct SndEvent *events;
    uint32_t count;
};

/* a note to stop later, one per voice (4 at $747E2, 6 bytes each) */
struct SndPendingOff {
    int8_t note;                /* $00 -1: none */
    uint8_t channel;            /* $01 */
    uint32_t time;              /* $02 (ticks << 8) still to wait */
};

/* the commands passed to the command interrupt (SndCommand) */
#define SC_PLAY_NOTE    1
#define SC_PLAY_SAMPLE  2
#define SC_STOP_SAMPLE  3
#define SC_CHECK_SAMPLE 4
#define SC_ADVANCE      5

/* argument block of SC_PLAY_NOTE (on the caller's stack) */
struct SndNoteCmd {
    int16_t note;
    int16_t patch;
    int16_t duration;
    int16_t volume;             /* low byte: velocity */
    int16_t pan;                /* non zero: right */
};

/* argument block of SC_PLAY_SAMPLE */
struct SndSampleCmd {
    int8_t *data;
    uint32_t length;
    uint16_t volume;
    uint16_t period;
    uint16_t flags;             /* bit 0: right, bit 1: stereo pair, bit 3: priority */
};

/* the head of the audio.device base */
struct SndDeviceBase {
    uint8_t lib_node[20];
    uint16_t version;           /* $14 */
};

/* the record of a patch in a performance file (20 bytes) */
struct SndPatchRecord {
    uint16_t number;
    int16_t tune;
    int16_t volume;
    uint16_t sample_count;      /* octaves */
    uint32_t attack_size;       /* of the lowest octave, doubled for each next one */
    uint32_t sustain_size;
    uint16_t attack_count;
    uint16_t release_count;
};

/* functions of the voices of the driver ($5B12A-$5B930, src/sound_voices.c)
 * called from here, as declared in sound_voices.h */
struct SndVoice *__asm SndAllocVoice(register __d0 uint16_t want, register __d1 uint16_t priority,
                                     register __a0 struct SndVoice *caller_a0);
struct SndSample *__asm SndVoicePeriod(register __a0 struct SndVoice *voice);
void __asm SndUpdateVoices(register __d0 int32_t ticks);
void __asm SndStopChannel(register __d0 uint16_t hw_channel);
void __asm SndReleaseVoice(register __a0 struct SndVoice *voice);
void __asm SndResetVoice(register __a0 struct SndChannel *channel);
void __asm SndControlChange(register __a0 struct SndChannel *channel, register __a1 uint8_t *msg,
                            register __a2 struct SndChannel *caller_a2);
void __asm SndPitchBend(register __a0 struct SndChannel *channel, register __a1 uint8_t *msg);
int32_t __asm SndLongDivS(register __d0 int32_t a, register __d1 int32_t b);
uint32_t __asm SndLongDivU(register __d0 uint32_t a, register __d1 uint32_t b);
int32_t __asm SndLongMul(register __d0 int32_t a, register __d1 int32_t b);

/* this module */
int32_t SndStart(void);
void SndStop(void);
void __asm SndNoteOn(register __a0 struct SndChannel *channel, register __a1 struct SndMidiArgs *note,
                     register __d0 int16_t priority);
void __asm SndWaitAudioDma(register __a1 struct PodIOAudio *request);
void __asm SndNoteOff(register __a0 struct SndChannel *channel, register __a1 struct SndMidiArgs *note);
void __asm SndChannelNotesOff(register __a0 struct SndChannel *channel);
void SndReleaseAllVoices(void);
void __asm SndGetInstrument(register __a0 struct SndChannel *channel, register __a1 struct SndMidiArgs *program);
void MusicSetTempo(int32_t tempo);
void __asm SndSetTempo(register __d0 uint16_t tempo);
int32_t SndGetTempo(void);
void MusicSyncSong(void *task, int32_t signals);
void MusicSetFilter(int32_t on);
void __asm SetAudioFilter(register __d0 int16_t on);
int8_t GetAudioFilter(void);
void SndTick(void);
void __asm SndAdvanceSong(register __d0 uint16_t marks);
int32_t MusicAdvanceSong(int32_t marks);
int32_t MusicPlaySong(int32_t song);
int32_t __asm SndPlaySong(register __d0 int16_t song);
int32_t MusicLoopSong(int32_t song);
void MusicStopSong(void);
void MusicContinueSong(void);
int8_t MusicSelectScore(int32_t score);
int32_t MusicPlayNote(int32_t note, int32_t patch, int32_t duration, int32_t volume, int32_t pan);
int32_t __asm SndPlayNote(register __d0 int16_t note, register __d1 int16_t patch,
                          register __d2 int16_t duration, register __d3 int16_t volume,
                          register __d4 int16_t pan);
int32_t MusicPlaySample(int8_t *data, int32_t length, int32_t volume, int32_t period, int32_t flags);
int32_t __asm SndPlaySample(register __a0 int8_t *data, register __d0 uint32_t length,
                            register __d1 int16_t volume, register __d2 int16_t period,
                            register __d3 int16_t flags);
void MusicStopSample(int32_t handle);
int32_t __asm SndCheckSample(register __a0 struct SndVoice *voice);
int32_t MusicCheckSample(int32_t handle);
void SndCommandHandler(void);
struct SndSample *__asm SndAllocSample(register __a0 struct SndSample *previous,
                                       register __d0 uint32_t attack_size,
                                       register __d1 uint32_t sustain_size);
void __asm SndFreeSampleSlot(register __d0 int16_t patch);
void __asm SndFreeInstrument(register __d0 int16_t patch);
void MusicUnloadPerf(int32_t what);
void __asm SndFreeAllSamples(register __d0 int16_t mode);
int8_t MusicLoadPerf(char *name, int32_t what, int32_t file);
int32_t __saveds SndVblankServer(void);
int32_t __saveds SndTickServer(void);
int32_t __saveds SndCommandServer(void);

#endif
