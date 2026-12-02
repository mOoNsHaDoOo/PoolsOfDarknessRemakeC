/* sound_driver_init.c - module m5bb32 ($5BB32-$5BCB0) of the original
 * program: start and end of the music driver.
 *
 * SndInit allocates the driver's memory (the three audio.device requests
 * and two message ports), works out the tick time from the vertical blank
 * rate and the timer clock, resets the sound effects channel and installs
 * the vertical blank server that plays the music.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "sound_driver_init.h"

#define MEMF_PUBLIC_CLEAR  0x10001
#define INTB_VERTB         5
#define NT_MSGPORT         4
#define PA_IGNORE          2
#define GFXF_PAL           4
#define NTSC_CLOCK         3579546L     /* colour clock, Hz */
#define PAL_CLOCK          3546895L

extern struct SndChannel SndSfxChannel;         /* $74748 */
extern struct SndScore SndScores[8];          /* $7475C the scores */
extern uint8_t MusicTargetVolume;               /* $7479E */
extern uint32_t SndNextSampleHandle;             /* $747A2 handle of the next sample played */
extern int32_t SndTimerClock;                   /* $747A6 */
extern int32_t SndTickTime;                     /* $747B2 time of a tick (x256 ms) */
extern int32_t SndTempoRampTime;                /* $747B6 */
extern struct SndScore *SndCurrentScore;      /* $747CA the score played */
extern uint16_t SndVblankRate;                  /* $747FA */
extern uint16_t MusicMasterVolume;              /* $747FE */
extern uint8_t SndFlags;                        /* $74811 */
extern struct PodInterrupt SndVblankInterrupt;  /* $7482A */
extern struct SndMemory *SndMemBlock;           /* $7486E */
extern struct PodIOAudio *SndOpenRequest;       /* $74872 */
extern struct PodIOAudio *SndStopRequest;       /* $74876 */
extern struct PodIOAudio *SndPerVolRequest;     /* $7487A */
extern struct SndMsgPort *SndReplyPort;         /* $7487E */
extern struct SndMsgPort *SndReplyPort2;        /* $74882 */

#define EXEC  ((struct SndExecBase *)SysBase)
#define GFX   ((struct SndGfxBase *)GfxBase)

/*
 * SndInit   [$5bb32]
 * 0: ready (also when it already was), 1: no memory.
 */
int32_t SndInit(void)
{
    struct SndMemory *mem;
    uint16_t rate;

    if (SndTickTime != 0)
        return 0;
    mem = (struct SndMemory *)AllocMem(sizeof(struct SndMemory), MEMF_PUBLIC_CLEAR);
    SndMemBlock = mem;
    if (mem == NULL) {
        SndShutdown();
        return 1;
    }
    SndOpenRequest = &mem->open_request;
    SndStopRequest = &mem->stop_request;
    SndPerVolRequest = &mem->pervol_request;
    mem->reply_port.type = NT_MSGPORT;
    mem->reply_port.flags = PA_IGNORE;
    SndReplyPort = &mem->reply_port;
    mem->reply_port2.type = NT_MSGPORT;
    mem->reply_port2.flags = PA_IGNORE;
    SndReplyPort2 = &mem->reply_port2;

    rate = EXEC->vblank_frequency;
    SndVblankRate = rate;
    SndTickTime = 256000UL / rate;
    SndCurrentScore = SndScores;
    MusicMasterVolume = 64;
    MusicTargetVolume = 64;
    SndTempoRampTime = 0;
    SndNextSampleHandle = 0;
    SndFlags = 0;
    if (EXEC->version < 36) {
        SndTimerClock = NTSC_CLOCK;
        if (GFX->display_flags & GFXF_PAL) {
            SndTimerClock = PAL_CLOCK;
            /* sic: the branch meant to skip the next line tests the
             * value just stored, never 0: on a PAL machine the clock is
             * taken from a field exec has only from V36 */
            SndTimerClock = EXEC->eclock_frequency * 5;
        }
    } else {
        SndTimerClock = EXEC->eclock_frequency * 5;
    }

    SndSfxChannel.number = 16;
    SndSfxChannel.flags = 0;
    SndSfxChannel.voices = 1;
    SndResetVoice(&SndSfxChannel);
    AddIntServer(INTB_VERTB, (int32_t)&SndVblankInterrupt);
    return 0;
}

/*
 * SndShutdown   [$5bc58]
 * Stops the music, frees the samples, removes the server and frees the
 * memory.
 */
void SndShutdown(void)
{
    SndStop();
    SndFreeAllSamples(0);
    if (SndTickTime != 0) {
        RemIntServer(INTB_VERTB, (int32_t)&SndVblankInterrupt);
        SndTickTime = 0;
    }
    if (SndMemBlock != NULL) {
        FreeMem((int32_t)SndMemBlock, sizeof(struct SndMemory));
        SndMemBlock = NULL;
    }
}
