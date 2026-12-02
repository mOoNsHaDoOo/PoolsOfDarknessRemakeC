/* sound_driver_init.h - module m5bb32 ($5BB32-$5BCB0): start and end of
 * the music driver.  Hand-written interface of src/sound_driver_init.c. */
#ifndef POD_SOUND_DRIVER_INIT_H
#define POD_SOUND_DRIVER_INIT_H

#include "sound_voices.h"

/* the parts of the system bases read by SndInit */
struct SndExecBase {
    uint8_t  node[0x14];
    uint16_t version;                   /* +$014 lib_Version */
    uint8_t  pad_016[0x212 - 0x16];
    uint8_t  vblank_frequency;          /* +$212 VBlankFrequency */
    uint8_t  power_frequency;           /* +$213 */
    uint8_t  pad_214[0x238 - 0x214];
    uint32_t eclock_frequency;          /* +$238 ex_EClockFrequency (V36) */
};

struct SndGfxBase {
    uint8_t  pad[0xce];
    uint16_t display_flags;             /* +$CE DisplayFlags: 4 = PAL */
};

/* struct MsgPort */
struct SndMsgPort {
    int32_t  succ, pred;
    uint8_t  type;                      /* +$08 ln_Type */
    int8_t   pri;
    char    *name;
    uint8_t  flags;                     /* +$0E mp_Flags */
    uint8_t  sig_bit;
    void    *sig_task;
    uint8_t  msg_list[14];              /* +$14 */
};

/* SndSampleSlots[8] ($7475C): the samples loaded (count in 6-byte units) */
struct SndSampleSlot {
    uint8_t *data;
    int32_t  count;
};

/* the memory of the driver (SndMemBlock, $440 bytes) */
struct SndMemory {
    uint8_t  unk_000[0x330];
    struct PodIOAudio open_request;     /* +$330 */
    struct PodIOAudio stop_request;     /* +$374 */
    struct PodIOAudio pervol_request;   /* +$3B8 */
    struct SndMsgPort reply_port;       /* +$3FC */
    struct SndMsgPort reply_port2;      /* +$41E */
};

int32_t SndInit(void);
void SndShutdown(void);

#endif
