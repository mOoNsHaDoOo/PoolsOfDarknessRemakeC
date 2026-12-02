/* audio_mouse.c - module m56eb6 ($56EB6-$5709C) of the original program.
 *
 * Thin wrappers between the menus and the input code of console_input.c
 * (mouse clicks and pointer, keys, the joystick button), and the set-up of
 * the audio.device requests: one for the allocation of the channels and
 * one per channel to play sampled sounds.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern struct AudioChannel AudioChannelRequests[4];   /* $73F24 */
extern struct PodIOAudio *AudioRequest;  /* $77F86 the allocation request */
extern uint8_t *ToneWaveform;              /* $7571C short waveform in chip memory */
extern uint8_t AudioChannelMap;                  /* $73E6E channel combinations to allocate */

extern __far char StrAudioDevice[];      /* $5708E */

#define MEMF_PUBLIC_CHIP_CLEAR  0x10003

#define CMD_WRITE           3
#define ADCMD_ALLOCATE   0x20
#define ADIOF_PERVOL     0x10
#define ADIOF_NOWAIT     0x40

/*
 * InputMouseClick   [$56eb6]
 * buttons (low byte): 1 left, 2 right; x, y: where the click was.
 */
int16_t InputMouseClick(int16_t buttons, int32_t x, int32_t y)
{
    return GetMouseClick((int8_t)buttons, (uint8_t *)x, (uint8_t *)y);
}

/*
 * InputMouseRelease   [$56ed0]
 */
int8_t InputMouseRelease(int32_t x, int32_t y)
{
    return GetMouseRelease((uint8_t *)x, (uint8_t *)y);
}

/*
 * InputMousePos   [$56ee2]
 */
void InputMousePos(int32_t x, int32_t y)
{
    GetMousePos((uint8_t *)x, (uint8_t *)y);
}

/*
 * InputClickPending   [$56ef2]
 */
int8_t InputClickPending(void)
{
    return MouseClickPending();
}

/*
 * InputKeyPressed   [$56efa]
 */
int8_t InputKeyPressed(void)
{
    return KeyPressed();
}

/*
 * InputGetKey   [$56f02]
 */
int16_t InputGetKey(void)
{
    return GetKey();
}

/*
 * InputJoyButton   [$56f08]
 */
int8_t InputJoyButton(void)
{
    return JoystickButton();
}

/*
 * InitAudioRequests   [$56f10]
 * Prepares the four channel requests (allocated once) as copies of the
 * allocation request: write to channel n, the short tone waveform, period
 * 200, volume 0.
 */
void InitAudioRequests(void)
{
    int16_t ch;
    struct PodIOAudio *req;

    for (ch = 0; ch <= 3; ch++) {
        if (AudioChannelRequests[ch].request == NULL)
            AudioChannelRequests[ch].request =
                (struct PodIOAudio *)AllocMem(sizeof(struct PodIOAudio), MEMF_PUBLIC_CHIP_CLEAR);
        req = AudioChannelRequests[ch].request;
        req->reply_port = AudioRequest->reply_port;
        req->device = AudioRequest->device;
        req->unit = (int16_t)(1 << ch);
        req->command = CMD_WRITE;
        req->flags = ADIOF_PERVOL;
        req->alloc_key = AudioRequest->alloc_key;
        req->data = ToneWaveform;
        req->data_length = 2;
        req->period = 200;
        req->volume = 0;
        req->cycles = 0;
    }
}

/*
 * OpenAudio   [$5703e]
 * Opens audio.device allocating the channels at the highest priority
 * (without waiting), then prepares the channel requests.
 */
void OpenAudio(void)
{
    AudioRequest->pri = 0x7f;
    AudioRequest->command = ADCMD_ALLOCATE;
    AudioRequest->flags = ADIOF_NOWAIT;
    AudioRequest->data = &AudioChannelMap;
    AudioRequest->data_length = 1;
    OpenDevice((int32_t)StrAudioDevice, 0, (int32_t)AudioRequest, 0);
    InitAudioRequests();
}
