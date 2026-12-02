/* play_sound.c - module m3faf0 ($3FAF0-$3FC9C) of the original program.
 *
 * The sound commands of the game (from the scripts and the engine): sound
 * effects on/off, waiting for the end of the music, sound samples of
 * SOUNDS.GLB, songs of the music module POD.MX; and loading the module.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

/* sound commands of PlaySound */
#define SOUND_OFF         0     /* sound effects off */
#define SOUND_ON          1     /* sound effects on */
#define SOUND_WAIT        2     /* wait for the music to end, then silence */
#define SOUND_SAMPLE_1    3     /* 3..13: sample n - 3 of SOUNDS.GLB */
#define SOUND_SAMPLE_LAST 13
#define SOUND_SONG_1     14     /* 14..21: song n - 14 of the music module */
#define SOUND_SONG_LAST  21
#define SOUND_STOP     0xff     /* stop the music */

#define SOUNDS_SIZE   0xec00    /* size of the block for SOUNDS.GLB */
#define DISK_POD        0x31    /* disk of the files ('1') */

extern uint8_t *SoundsData;             /* $74FF8 SOUNDS.GLB in memory */
extern int8_t ModuleSongPlaying;        /* $74FF6 */
extern int8_t MusicModuleLoaded;        /* $74FF7 */
extern volatile uint8_t MusicFading;    /* $747A0 bit 0: the music player is fading */
#define ModuleLoad   MusicLoadPerf          /* loads the music module from a file */

extern __far char DiskNamePod[];        /* $3FC90 */
extern __far char ModuleFileName[];     /* $3FC94 */

/*
 * PlaySound   [$3faf0]
 * Every command but SOUND_WAIT first stops a song of the module.
 */
void PlaySound(int16_t command)
{
    if (!((uint16_t)command < SOUND_SONG_LAST + 1 || command == SOUND_STOP))
        return;
    if (command != SOUND_WAIT)
        ResumeMusic();

    switch (command) {
    case SOUND_OFF:
        if (SoundEnabled())
            ToggleSound();
        break;
    case SOUND_ON:
        if (!SoundEnabled())
            ToggleSound();
        break;
    case SOUND_WAIT:
        if (MusicModuleLoaded && ModuleSongPlaying) {
            while (MusicFading & 1)
                ;
            ResumeMusic();
        } else {
            while (MusicVoicesActive())
                UpdateMusic();
        }
        SoundStopAll();
        break;
    case 3: case 4: case 5: case 6: case 7: case 8:
    case 9: case 10: case 11: case 12: case 13:
        PlaySampleTimes(1, (Player *)GlibEntryAddr(SoundsData, command - SOUND_SAMPLE_1));
        break;
    case 14: case 15: case 16: case 17: case 18: case 19: case 20: case 21:
        PlayModuleSong(command - SOUND_SONG_1);
        break;
    case SOUND_STOP:
        StopMusic();
        break;
    }
}

/*
 * LoadModuleFromFile   [$3fc0e]
 * Reading function given to TryLoadFile for POD.MX.
 */
int32_t LoadModuleFromFile(int16_t file)
{
    if (ModuleLoad(NULL, 0, GetFileHandle(file))) {
        MusicModuleLoaded = 1;
        ModuleSongPlaying = 0;
    } else {
        SndShutdown();
    }
    return 1;
}

/*
 * LoadMusicData   [$3fc3e]
 * Allocates the block of the sound samples and, if the sound system
 * starts, loads the music module (asking for the disk "Pod").
 */
void LoadMusicData(void)
{
    SoundsData = (uint8_t *)AllocBlock(SOUNDS_SIZE);
    MusicModuleLoaded = 0;
    if (SndInit() == 0) {
        SetDiskPromptHook(0, 1, (int32_t)DiskNamePod, 0x33);
        if (!TryLoadFile(DISK_POD, (int32_t)ModuleFileName, 0, (uint8_t *)LoadModuleFromFile))
            SndShutdown();
    }
}
