/* toggle_music.c - module m3fcf4 ($3FCF4-$40522) of the original program.
 *
 * Switching the music and the sound effects on and off, unloading the
 * music module.  (The rest of the module is a table of spell names.)
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"


/*
 * UnloadMusicModule   [$3fcf4]
 * Stops the song, shuts the module player down and gives the audio back
 * to the music task of the sound effects.
 */
void UnloadMusicModule(void)
{
    ResumeMusic();
    if (MusicModuleLoaded) {
        SndShutdown();
        StartMusicTask();
    }
    MusicModuleLoaded = 0;
    SoundStopAll();
}

/*
 * ToggleSound   [$3fd10]
 * Switches the sound effects on or off.
 */
void ToggleSound(void)
{
    SetSoundEnabled(!SoundEnabled());
}

/*
 * ToggleMusic   [$3fd28]
 * Flips MusicOnFlag.  With the music module loaded the volume fades to
 * full or to silence; otherwise SetMusicEnabled switches the music on
 * or off.
 */
void ToggleMusic(void)
{
    MusicOnFlag = !MusicOnFlag;
    if (MusicModuleLoaded) {
        MusicTargetVolume = MusicOnFlag ? MUSIC_FULL_VOLUME : 0;
        MusicVolumeChanged = 1;
    } else {
        SetMusicEnabled(MusicOnFlag);
    }
}
