/* sound_test.c - POD_TEST_SOUND=1: the sound of the game on the host
 * (docs/PORTING.md, phase 4).
 *
 *   SDL_VIDEODRIVER=dummy POD_TEST_SOUND=1 POD_WAV=sound.wav POD_DATA=<game> build/host/pod
 *
 * Runs in the context of the game (HostTestEntry, host/runtime.c) after the
 * set-up GameMain does (memory, POD.MX, display, sound, timer, SOUNDS.GLB)
 * and plays, with the functions of the game:
 * - the error buzz (SoundTone, straight on the audio registers);
 * - every sample of SOUNDS.GLB (PlaySound 3..13: PlaySample, a write of
 *   audio.device on channels 0 and 1), timing each one against its length
 *   and period;
 * - every song of POD.MX (PlaySound 14..21: the MaxTrax driver, through
 *   audio.device), POD_TEST_SOUND_SECONDS (default 6) seconds each.
 * Each step must make sound (the peak of the output); the exit code is the
 * number of failed steps.  With POD_WAV the whole test is recorded. */
#include <stdio.h>
#include <stdlib.h>
#include "host.h"
#include "pod_amiga.h"

#define PAULA_CLOCK  3546895.0
#define NTSC_CLOCK   3579545L           /* PlaySample: period = clock / rate */
#define MAX_SAMPLES  (SOUND_SONG_1 - SOUND_SAMPLE_1)
#define MAX_SONGS    (SOUND_SONG_LAST - SOUND_SONG_1 + 1)

extern uint16_t SndScoresLoaded;        /* sound_driver.c */

static int failures;

static void check(int ok, const char *what)
{
    printf("sound test: %-56s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok)
        failures++;
}

/* main context: time passes (the music task, the vertical blank, Paula) */
static void run_for(uint64_t micros)
{
    uint64_t end = HostMicros() + micros;

    while (HostMicros() < end) {
        HostSleep();
        HostPoll();
    }
}

static void test_samples(void)
{
    int16_t count = GlibCount(SoundsData);
    int16_t i;
    char what[80];

    printf("sound test: SOUNDS.GLB has %d samples\n", count);
    check(count > 0, "SOUNDS.GLB loaded");
    for (i = 0; i < count && i < MAX_SAMPLES; i++) {
        struct Sample *s = (struct Sample *)GlibEntryAddr(SoundsData, i);
        uint32_t rate = BE16U(s->rate), length = SAMPLE_LENGTH(s);
        int32_t period = ((int32_t)rate / 2 + NTSC_CLOCK) / (int32_t)rate;
        double expect = (double)(length & ~1u) * period / PAULA_CLOCK * 1000;
        uint64_t start;
        double took;
        int peak;

        HostAudioPeak();
        start = HostMicros();
        PlaySound((int16_t)(SOUND_SAMPLE_1 + i));
        WaitIO(AudioChannelRequests[0].request);
        WaitIO(AudioChannelRequests[1].request);
        took = (double)(HostMicros() - start) / 1000;
        HostAudioUpdate(HostMicros());
        peak = HostAudioPeak();
        printf("sound test: sample %2d: %5lu bytes at %5lu Hz (period %ld): %7.1f ms, "
               "expected %7.1f, peak %d\n", i, (unsigned long)length, (unsigned long)rate,
               (long)period, took, expect, peak);
        sprintf(what, "sample %d plays for its length", i);
        check(took > expect - 5 && took < expect + 40, what);
        sprintf(what, "sample %d is heard", i);
        check(peak > 1000, what);
        run_for(200000);
    }
}

static void test_songs(void)
{
    const char *v = getenv("POD_TEST_SOUND_SECONDS");
    int seconds = v != NULL && atoi(v) > 0 ? atoi(v) : 6;
    int16_t k;
    char what[80];
    int peak, playing;

    printf("sound test: POD.MX has %u songs\n", (unsigned)SndScoresLoaded);
    check(MusicModuleLoaded && SndScoresLoaded > 0, "POD.MX loaded");
    for (k = 0; k < (int16_t)SndScoresLoaded && k < MAX_SONGS; k++) {
        HostAudioPeak();
        PlaySound((int16_t)(SOUND_SONG_1 + k));
        run_for((uint64_t)seconds * 1000000);
        playing = MusicStatus & 1;
        peak = HostAudioPeak();
        printf("sound test: song %d: peak %d, %s after %d s\n", k, peak,
               playing ? "still playing" : "ended", seconds);
        sprintf(what, "song %d is heard", k);
        check(peak > 1000, what);
        ResumeMusic();                  /* the song stops, the sound effects come back */
        run_for(300000);
    }
}

int HostSoundTest(void)
{
    static char *args[] = { "pod", NULL };
    int peak;

    printf("sound test: POD_TEST_SOUND\n");
    AllocGameMemory();                  /* (LoadMusicData: POD.MX) */
    SetColourMode(1);
    InitSystem(1, args, 0x96, 400);     /* display, sound (InitSound), timer, music task */
    LoadSounds();

    HostAudioPeak();
    ErrorBuzz();
    HostAudioUpdate(HostMicros());
    peak = HostAudioPeak();
    printf("sound test: error buzz: peak %d\n", peak);
    check(peak > 1000, "error buzz (the audio registers)");
    run_for(50000);                     /* (the filters ring a little) */
    HostAudioUpdate(HostMicros());
    HostAudioPeak();
    run_for(250000);
    HostAudioUpdate(HostMicros());
    check(HostAudioPeak() == 0, "silence after the buzz (DMA off)");

    test_samples();
    test_songs();
    run_for(500000);
    printf("sound test: %d failed\n", failures);
    return failures;
}
