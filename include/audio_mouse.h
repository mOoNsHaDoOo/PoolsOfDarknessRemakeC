/* audio_mouse.h - module m56eb6 ($56EB6-$5709C): the input front end used
 * by the menus (mouse clicks, keys, joystick) and the set-up of the audio
 * device requests.  Hand-written interface of src/audio_mouse.c. */
#ifndef POD_AUDIO_MOUSE_H
#define POD_AUDIO_MOUSE_H

/* struct IOAudio of audio.device ($44 bytes), shared by the sound modules */
struct PodIOAudio {
    int32_t  succ, pred;                   /* message node */
    uint8_t type;
    int8_t  pri;                          /* $09 */
    char *name;
    void *reply_port;                   /* $0E mn_ReplyPort */
    uint16_t length;
    void *device;                       /* $14 io_Device */
    int32_t  unit;                         /* $18 io_Unit: channel mask */
    uint16_t command;                      /* $1C */
    uint8_t flags;                        /* $1E */
    int8_t  error;
    uint16_t alloc_key;                    /* $20 */
    uint8_t *data;                        /* $22 */
    uint32_t data_length;                  /* $26 */
    uint16_t period;                       /* $2A */
    uint16_t volume;                       /* $2C */
    uint16_t cycles;                       /* $2E */
    uint8_t write_msg[0x14];              /* $30 */
};

/* an audio request per channel (AudioChannelRequests, 8 bytes each) */
struct AudioChannel {
    struct PodIOAudio *request;
    int32_t unused;
};

int16_t InputMouseClick(int16_t buttons, int16_t *x, int16_t *y);
int8_t InputMouseRelease(int16_t *x, int16_t *y);
void InputMousePos(int16_t *x, int16_t *y);
int8_t InputClickPending(void);
int8_t InputKeyPressed(void);
int16_t InputGetKey(void);
int8_t InputJoyButton(void);
void InitAudioRequests(void);
void OpenAudio(void);

#endif
