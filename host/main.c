/* main.c - the program of the host build (docs/PORTING.md).
 *
 *   POD_DATA=<folder of the game> build/host/pod [arguments of the game]
 *
 * POD_DATA: the installation of the game (DISK1, DISK2, DISK3, SAVE as on
 * the hard disk of the Amiga); default the current folder.
 * POD_TRACE=1: every call of AmigaOS is logged on stderr.
 * POD_STOP_AT_SCREEN=1: the program ends when the game opens its first
 * screen (the goal of phase 1).
 * POD_SCREENSHOT=file.bmp, POD_TEST_DISPLAY=1: see host/display.c.
 * POD_TEST_RECORDS=1: see host/records_test.c.
 * POD_WAV=file.wav, POD_MUTE=1, POD_STEREO, POD_FILTER, POD_AUDIO_MS: the
 * sound, see host/audio.c; POD_TEST_SOUND=1: see host/sound_test.c.
 * POD_SEED=n: the seed of the random numbers (TimerSeed) is n instead of
 * the time of the start, for comparisons with an Amiga build that does the
 * same (phase 5).
 *
 * main() does the work of CStartup (asm/m5a2da.asm): the BSS is cleared
 * by the C loader, the library bases are made (host/exec.c), dos.library
 * opened; then the game runs on its own stack (HostRunGame,
 * host/runtime.c) from RuntimeMain.
 */
#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "host.h"

int HostTraceOn;
const char *HostDataDir = ".";

void HostTrace(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fputs("pod: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

void HostFatal(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fputs("pod: fatal: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(70);
}

int32_t HostSeed(int32_t seed)
{
    const char *env = getenv("POD_SEED");

    if (env != NULL && *env != '\0')
        seed = (int32_t)strtoll(env, NULL, 0);  /* (a long may have 32 bits) */
    HOST_TRACE("TimerSeed: %ld", (long)seed);
    return seed;
}

int main(int argc, char **argv)
{
    const char *env;
    int code;

    env = getenv("POD_TRACE");
    HostTraceOn = env != NULL && *env != '\0' && *env != '0';
    env = getenv("POD_DATA");
    if (env != NULL && *env != '\0')
        HostDataDir = env;

    HostMemoryInit();
    HostDataCheck();
    if (HostDataBad)
        HostFatal("%d objects of the DATA hunk are not in place", HostDataBad);
    if (SDL_Init(0) != 0)
        HostFatal("SDL: %s", SDL_GetError());
    HostDisplayInit();
    HostExecInit();
    HostAudioInit();
    DOSBase = OpenLibrary("dos.library", 0);
    HOST_TRACE("start: data in %s", HostDataDir);

    if (getenv("POD_TEST_RECORDS") != NULL)   /* host/records_test.c */
        HostTestEntry = HostRecordsTest;
    if (getenv("POD_TEST_SOUND") != NULL)     /* host/sound_test.c */
        HostTestEntry = HostSoundTest;
    if (getenv("POD_TEST_DISPLAY") != NULL)   /* host/display_test.c */
        code = HostDisplayTest();
    else if (getenv("POD_TEST_OBJECTS") != NULL)  /* host/objects_test.c */
        code = HostObjectsTest();
    else
        code = HostRunGame(argc, argv);

    HostAudioQuit();
    HostDisplayQuit();
    SDL_Quit();
    HOST_TRACE("end: exit code %d", code);
    return code;
}
