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
#include "pod_amiga.h"

extern uint8_t AudioChannelMap;                  /* $73E6E channel combinations to allocate */

extern __far char StrAudioDevice[];      /* $5708E */

#define ADCMD_ALLOCATE   0x20
#define ADIOF_NOWAIT     0x40

/*
 * InputMouseClick   [$56eb6]
 * buttons (low byte): 1 left, 2 right; y, x: where the click was (pixel
 * row and column).
 */
int16_t InputMouseClick(int16_t buttons, int16_t *y, int16_t *x)
{
    return GetMouseClick((int8_t)buttons, y, x);
}

/*
 * InputMouseRelease   [$56ed0]
 * Input layer: GetMouseRelease (1 and where the button was released, else
 * 0 and the pointer position).
 */
int8_t InputMouseRelease(int16_t *y, int16_t *x)
{
    return GetMouseRelease(y, x);
}

/*
 * InputMousePos   [$56ee2]
 * Input layer: the pointer position in *y, *x (pixel row and column).
 */
void InputMousePos(int16_t *y, int16_t *x)
{
    GetMousePos(y, x);
}

/*
 * InputClickPending   [$56ef2]
 * Input layer: true when a mouse click has not been taken yet.
 */
int8_t InputClickPending(void)
{
    return MouseClickPending();
}

/*
 * InputKeyPressed   [$56efa]
 * Input layer: true when a key is waiting.
 */
int8_t InputKeyPressed(void)
{
    return KeyPressed();
}

/*
 * InputGetKey   [$56f02]
 * Input layer: the next key.
 */
int16_t InputGetKey(void)
{
    return GetKey();
}

/*
 * InputJoyButton   [$56f08]
 * Input layer: true while the joystick fire button is down.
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
                AllocMem(sizeof(struct PodIOAudio), MEMF_PUBLIC_CHIP_CLEAR);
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
    OpenDevice(StrAudioDevice, 0, AudioRequest, 0);
    InitAudioRequests();
}
