/* sound_tone.c - module m5709c ($5709C-$574F8) of the original program.
 *
 * Tones played by writing the audio registers of the custom chips: the
 * voices of the music, beeps, the error buzz.  Three looped waveforms of
 * different lengths cover the range of periods.  Also the opening and
 * closing of audio.device and its requests (used for sampled sounds).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_amiga.h"
#include "pod_custom.h"

#define AUDIO     ((volatile struct AudioRegs *)CUSTOM_ADDR(0xa0))
#define DMACON    (*(volatile uint16_t *)CUSTOM_ADDR(0x96))
#define DMAF_AUDIO   0x000f             /* the four channels */

extern uint8_t SoundOn;                   /* $7570E */
extern uint8_t *ToneWaveMid;              /* $75718 54 bytes */
extern uint8_t *ToneWaveLong;             /* $75714 108 bytes: low notes */
extern uint8_t *NoiseWave;                /* $75710 512 random bytes */
extern uint8_t VoiceInstrument[4];              /* $7570A instrument of each voice */
extern uint8_t ToneWaveShortData[];               /* $73E70 the three waveforms (DATA) */
extern uint8_t ToneWaveMidData[];               /* $73E82 */
extern uint8_t ToneWaveLongData[];               /* $73EB8 */
extern uint16_t NotePeriods[12];             /* $73E56 periods of the 12 notes of an octave */

#define SHORT_WAVE   0x12
#define MID_WAVE     0x36
#define LONG_WAVE    0x6c
#define NOISE_SIZE   0x200

/*
 * InitSound   [$5709c]
 * Allocates the sample buffer, the audio.device request (with its reply
 * port) and opens the device; copies the waveforms to chip memory, fills
 * the noise table and silences the four channels.
 */
void InitSound(void)
{
    int16_t i;

    AllocSampleBuffer();
    AudioRequest = AllocMem(sizeof(struct PodIOAudio),
                            MEMF_PUBLIC_CHIP_CLEAR);
    AudioRequest->reply_port = CreatePort(NULL, 0);
    OpenAudio();
    ToneWaveform = AllocMem(SHORT_WAVE, MEMF_PUBLIC_CHIP_CLEAR);
    MoveMem(ToneWaveShortData, ToneWaveform, SHORT_WAVE);
    ToneWaveMid = AllocMem(MID_WAVE, MEMF_PUBLIC_CHIP_CLEAR);
    MoveMem(ToneWaveMidData, ToneWaveMid, MID_WAVE);
    ToneWaveLong = AllocMem(LONG_WAVE, MEMF_PUBLIC_CHIP_CLEAR);
    MoveMem(ToneWaveLongData, ToneWaveLong, LONG_WAVE);
    NoiseWave = AllocMem(NOISE_SIZE, MEMF_PUBLIC_CHIP_CLEAR);
    for (i = 0; i < NOISE_SIZE; i++)
        NoiseWave[i] = RandomBelow(0x100);
    for (i = 0; i < 4; i++) {
        AUDIO[i].volume = 0;
        AUDIO[i].length = SHORT_WAVE / 2;
        AUDIO[i].location = AUDIO_LOCATION(ToneWaveform);
        AUDIO[i].period = 250;
        VoiceInstrument[i] = 0;
    }
    SoundOn = 1;
}

/*
 * CloseAudio   [$571ca]
 * Silences all channels and closes audio.device.
 */
void CloseAudio(void)
{
    SoundStopAll();
    CloseDevice(AudioRequest);
}

/*
 * CloseSound   [$571da]
 * Frees everything InitSound and InitAudioRequests allocated.
 */
void CloseSound(void)
{
    int16_t ch;

    FreeSampleBuffer();
    for (ch = 0; ch <= 3; ch++) {
        if (AudioChannelRequests[ch].request != NULL)
            FreeMem(AudioChannelRequests[ch].request, sizeof(struct PodIOAudio));
    }
    CloseAudio();
    FreeMem(ToneWaveform, SHORT_WAVE);
    FreeMem(ToneWaveMid, MID_WAVE);
    FreeMem(ToneWaveLong, LONG_WAVE);
    FreeMem(NoiseWave, NOISE_SIZE);
    DeletePort(AudioRequest->reply_port);
    FreeMem(AudioRequest, sizeof(struct PodIOAudio));
    SoundOn = 0;
}

/*
 * MusicHookNop   [$5726c]
 * Empty (a hook of the PC version's music).
 */
void MusicHookNop(void)
{
}

/*
 * SoundStopAll   [$5726e]
 * Volume 0 and audio DMA off on all channels.
 */
void SoundStopAll(void)
{
    int16_t ch;

    for (ch = 0; ch < 4; ch++)
        AUDIO[ch].volume = 0;
    DMACON = DMAF_AUDIO;
}

/*
 * SetSoundEnabled   [$5729a]
 * Turns sound on or off; off silences all channels at once.
 */
void SetSoundEnabled(int16_t enabled)
{
    SoundOn = (uint8_t)enabled;
    if (SoundOn == 0)
        SoundStopAll();
}

/*
 * SoundEnabled   [$572a6]
 * Whether sound is on.
 */
int8_t SoundEnabled(void)
{
    return (int8_t)SoundOn;
}

/*
 * SetVoiceInstrument   [$572ae]
 * Records the instrument of a voice (0..3; others ignored).  Nothing
 * reads VoiceInstrument.
 */
void SetVoiceInstrument(int16_t voice, int16_t instrument)
{
    if (voice >= 0 && voice <= 3)
        VoiceInstrument[voice] = (uint8_t)instrument;
}

/*
 * SoundTone   [$572d0]
 * Plays a tone on a channel: period 0 or volume 0 stops it.  The longer
 * waveforms are used for the longer periods (the period is divided by the
 * same factor the waveform is longer), so the pitch stays right.  Volume
 * 0..255 becomes 3..34.
 */
void SoundTone(int16_t voice, int16_t period, int16_t volume)
{
    if (SoundOn == 0 || voice < 0 || voice > 3)
        return;
    if (period == 0 || volume == 0) {
        AUDIO[voice].volume = 0;
        DMACON = 1 << voice;
        return;
    }
    if ((uint16_t)period < 375) {
        AUDIO[voice].location = AUDIO_LOCATION(ToneWaveform);
        AUDIO[voice].length = SHORT_WAVE / 2;
        AUDIO[voice].period = period;
    } else if ((uint16_t)period < 750) {
        AUDIO[voice].location = AUDIO_LOCATION(ToneWaveMid);
        AUDIO[voice].length = MID_WAVE / 2;
        AUDIO[voice].period = (uint16_t)(period + 1) / 3;
    } else {
        AUDIO[voice].location = AUDIO_LOCATION(ToneWaveLong);
        AUDIO[voice].length = LONG_WAVE / 2;
        AUDIO[voice].period = (uint16_t)(period + 3) / 6;
    }
    AUDIO[voice].volume = (volume >> 3) + 3;
    DMACON = (1 << voice) | DMAF_SETCLR;
}

/*
 * SoundNote   [$57410]
 * Plays a note (12 per octave; octave 5 uses the table as it is, each
 * octave above or below halves or doubles the period, at most twice).
 * A negative volume stops the voice.
 */
void SoundNote(int16_t voice, int16_t note, int16_t volume)
{
    uint16_t period;
    int16_t octave;

    if (volume < 0) {
        volume = 0;
        period = 0;
    } else {
        period = NotePeriods[note % 12];
        octave = note / 12 - 5;
        if (octave < 0)
            period <<= MinWord(2, -octave);
        else if (octave != 0)
            period >>= MinWord(2, octave);
    }
    SoundTone(voice, period, volume);
}

/*
 * StartAudioIO   [$57486]
 * Starts an audio.device write of the given sample.
 */
void StartAudioIO(struct PodIOAudio *request, uint8_t *data, int32_t length, int16_t period,
                  int16_t volume, int16_t cycles)
{
    request->data = data;
    request->data_length = length;
    request->period = period;
    request->volume = volume;
    request->cycles = cycles;
    DoBeginIO(request);
}

/*
 * ErrorBuzz   [$574ba]
 * A low tone on channel 0 for 8 ticks.
 */
void ErrorBuzz(void)
{
    int32_t start;

    SoundStopAll();
    SoundTone(0, 0x2f8, 0x7f);
    start = GetTicks();
    while (GetTicks() < start + 8)
        InputPollNop();
    SoundStopAll();
}
