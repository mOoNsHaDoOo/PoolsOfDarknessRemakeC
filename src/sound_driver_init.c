/* sound_driver_init.c - module m5bb32 ($5BB32-$5BCB0) of the original
 * program: start and end of the music driver.
 *
 * SndInit allocates the driver's memory (the three audio.device requests
 * and two message ports), works out the tick time from the vertical blank
 * rate and the timer clock of the machine (PAL or NTSC), resets the sound
 * effects channel and installs the vertical blank server that plays the
 * music.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "sound_driver_init.h"

#define MEMF_PUBLIC_CLEAR  0x10001     /* MEMF_PUBLIC | MEMF_CLEAR */
#define INTB_VERTB         5
#define NT_MSGPORT         4
#define PA_IGNORE          2
#define GFXF_PAL           4
#define NTSC_CLOCK         3579546L     /* colour clock, Hz */
#define PAL_CLOCK          3546895L     /* colour clock, Hz */

extern int32_t SndTimerClock;                   /* $747A6 */
extern struct PodInterrupt SndVblankInterrupt;  /* $7482A */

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
    mem = AllocMem(sizeof(struct SndMemory), MEMF_PUBLIC_CLEAR);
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
    SndQuickReplyPort = &mem->reply_port2;

    rate = EXEC->vblank_frequency;
    SndVblankRate = rate;
    SndTickTime = 256000UL / rate;
    SndCurrentScore = SndScores;
    MusicMasterVolume = MUSIC_FULL_VOLUME;
    MusicTargetVolume = MUSIC_FULL_VOLUME;
    SndTempoRampTime = 0;
    SndNextSampleHandle = 0;
    SndFlags = 0;
    if (EXEC->version < 36) {
        SndTimerClock = NTSC_CLOCK;
#ifdef POD_HOST
        /* GfxBase is still NULL when LoadMusicData calls SndInit (the display
         * opens it later): the original reads the word at $CE of the
         * exception vectors.  The host takes the PAL branch. */
        if (GfxBase == NULL || (GFX->display_flags & GFXF_PAL)) {
#else
        if (GFX->display_flags & GFXF_PAL) {
#endif
            SndTimerClock = PAL_CLOCK;
#ifdef POD_FIX_BUGS
            /* fixed: PAL_CLOCK stays (exec before V36 has no E clock) */
#else
            /* sic: the branch meant to skip the next line tests the
             * value just stored, never 0: on a PAL machine the clock is
             * taken from a field exec has only from V36 */
            SndTimerClock = EXEC->eclock_frequency * 5;
#endif
        }
    } else {
        SndTimerClock = EXEC->eclock_frequency * 5;
    }

    SndSfxChannel.number = 16;
    SndSfxChannel.flags = 0;
    SndSfxChannel.voices = 1;
    SndResetVoice(&SndSfxChannel);
    AddIntServer(INTB_VERTB, &SndVblankInterrupt);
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
        RemIntServer(INTB_VERTB, &SndVblankInterrupt);
        SndTickTime = 0;
    }
    if (SndMemBlock != NULL) {
        FreeMem(SndMemBlock, sizeof(struct SndMemory));
        SndMemBlock = NULL;
    }
}
