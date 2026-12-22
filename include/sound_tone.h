/* sound_tone.h - module m5709C ($5709C-$574F8): tones played straight on
 * the audio hardware (music voices, beeps, the error buzz) and the
 * audio.device set-up.  Hand-written interface of src/sound_tone.c. */
#ifndef POD_SOUND_TONE_H
#define POD_SOUND_TONE_H

#include "audio_mouse.h"            /* struct PodIOAudio */

/* the registers of one audio channel ($DFF0A0 + 16 * n); the same layout
 * as the aud[] array of struct CustomChips (include/pod_custom.h) */
struct AudioRegs {
    uint8_t *location;                    /* AUDxLC (32 bit) */
    uint16_t length;                       /* AUDxLEN, in words */
    uint16_t period;                       /* AUDxPER */
    uint16_t volume;                       /* AUDxVOL */
    uint16_t data;                         /* AUDxDAT (not used) */
    uint16_t pad[2];
};

void InitSound(void);
void CloseAudio(void);
void CloseSound(void);
void MusicHookNop(void);
void SoundStopAll(void);
void SetSoundEnabled(int16_t enabled);
int8_t SoundEnabled(void);
void SetVoiceInstrument(int16_t voice, int16_t instrument);
void SoundTone(int16_t voice, int16_t period, int16_t volume);
void SoundNote(int16_t voice, int16_t note, int16_t volume);
void StartAudioIO(struct PodIOAudio *request, uint8_t *data, int32_t length, int16_t period,
                  int16_t volume, int16_t cycles);
void ErrorBuzz(void);

#endif
