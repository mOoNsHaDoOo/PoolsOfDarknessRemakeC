/* audio_mouse.h - module m56eb6 ($56EB6-$5709C): the input front end used
 * by the menus (mouse clicks, keys, joystick) and the set-up of the audio
 * device requests.  Hand-written interface of src/audio_mouse.c. */
#ifndef POD_AUDIO_MOUSE_H
#define POD_AUDIO_MOUSE_H

/* struct IOAudio of audio.device ($44 bytes), shared by the sound modules */
struct PodIOAudio {
    int32_t  succ, pred;                   /* message node */
    uint8_t type;                         /* $08 ln_Type */
    int8_t  pri;                          /* $09 ln_Pri (allocation precedence) */
    char *name;                           /* $0A ln_Name */
    void *reply_port;                   /* $0E mn_ReplyPort */
    uint16_t length;                       /* $12 mn_Length */
    void *device;                       /* $14 io_Device */
#ifdef POD_HOST
    intptr_t unit;                         /* (host: the size of the pointer of the other
                                            * requests, see PodIOStdReq) */
#else
    int32_t  unit;                         /* $18 io_Unit: channel mask */
#endif
    uint16_t command;                      /* $1C io_Command */
    uint8_t flags;                        /* $1E io_Flags (IOF_QUICK, ADIOF_PERVOL) */
    int8_t  error;                        /* $1F io_Error */
    uint16_t alloc_key;                    /* $20 ioa_AllocKey */
    uint8_t *data;                        /* $22 ioa_Data: waveform (chip memory) */
    uint32_t data_length;                  /* $26 ioa_Length, bytes */
    uint16_t period;                       /* $2A ioa_Period */
    uint16_t volume;                       /* $2C ioa_Volume 0..64 */
    uint16_t cycles;                       /* $2E ioa_Cycles (0: until stopped) */
    uint8_t write_msg[0x14];              /* $30 ioa_WriteMsg (not used) */
};

/* an audio request per channel (AudioChannelRequests, 8 bytes each) */
struct AudioChannel {
    struct PodIOAudio *request;            /* +$00 allocated by InitAudioRequests, freed
                                            * by CloseSound (sound_tone.c) */
    int32_t unused;                        /* +$04 never used */
};

int16_t InputMouseClick(int16_t buttons, int16_t *y, int16_t *x);
int8_t InputMouseRelease(int16_t *y, int16_t *x);
void InputMousePos(int16_t *y, int16_t *x);
int8_t InputClickPending(void);
int8_t InputKeyPressed(void);
int16_t InputGetKey(void);
int8_t InputJoyButton(void);
void InitAudioRequests(void);
void OpenAudio(void);

#endif
