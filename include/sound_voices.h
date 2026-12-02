/* sound_voices.h - the voices of the music driver: the part of module
 * m5a8d4 ($5B12A-$5B930) that follows the runtime library.  Hand-written
 * interface of src/sound_voices.c.
 *
 * The driver is hand-written assembler: its functions take their
 * arguments in registers (SAS/C __asm).  The records (SndVoice,
 * SndChannel, SndInstrument) are in pod_shared.h.
 *
 * SndLongDivModU ($5B876) stays in assembler: it returns two values, the
 * quotient in D0 and the remainder in D1 (in C: "q = a / b; r = a % b");
 * the other arithmetic helpers are written with the C operators.
 */
#ifndef POD_SOUND_VOICES_H
#define POD_SOUND_VOICES_H

#include "pod_shared.h"

/* the start of a library or device base (struct Library) */
struct SndLibrary {
    uint8_t  node[0x14];
    uint16_t version;                   /* +$14 lib_Version */
};

/* voices */
uint16_t __asm SndVoiceVolume(register __a0 struct SndVoice *voice);
struct SndVoice *__asm SndAllocVoice(register __d0 uint16_t want, register __d1 uint16_t priority,
                                     register __a0 struct SndVoice *caller_a0);
uint32_t __asm SndPickVoice(register __d0 uint32_t hw_channel, register __a0 struct SndVoice *voices);
struct SndSample *__asm SndVoicePeriod(register __a0 struct SndVoice *voice);
int32_t __asm SndEnvSlope(register __d0 int32_t delta, register __d1 uint16_t time);
void __asm SndUpdateVoice(register __a2 struct SndVoice *voice, register __d2 int32_t ticks);
void __asm SndUpdateVoices(register __d0 int32_t ticks);
void __asm SndStopChannel(register __d0 uint16_t hw_channel);
void __asm SndReleaseVoice(register __a0 struct SndVoice *voice);
void __asm SndResetVoice(register __a0 struct SndChannel *channel);
void __asm SndControlChange(register __a0 struct SndChannel *channel, register __a1 uint8_t *msg,
                            register __a2 struct SndChannel *caller_a2);
void __asm SndPitchBend(register __a0 struct SndChannel *channel, register __a1 uint8_t *msg);
uint16_t __asm SndPitchToPeriod(register __d0 uint32_t pitch);

/* arithmetic of the driver (arguments in D0/D1) */
int32_t __asm SndLongDivS(register __d0 int32_t a, register __d1 int32_t b);
uint32_t __asm SndLongModU(register __d0 uint32_t a, register __d1 uint32_t b);
uint32_t __asm SndLongDivU(register __d0 uint32_t a, register __d1 uint32_t b);
int32_t __asm SndLongMul(register __d0 int32_t a, register __d1 int32_t b);
/* in assembler: quotient in D0, remainder in D1 */
void SndLongDivModU(void);

/* functions of module m5bcb0 (assembler) called from here */
void __asm SndChannelNotesOff(register __a0 struct SndChannel *channel);
void __asm SetAudioFilter(register __d0 int16_t on);
void __asm SndFreeAllSamples(register __d0 int16_t mode);

#endif
