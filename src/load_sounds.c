/* load_sounds.c - module m3fc9c ($3FC9C-$3FCF4) of the original program.
 *
 * Loading the sound samples (SOUNDS.GLB) at the start of the game.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"


extern __far char SoundsFileName[];     /* $3FCE8 */

/*
 * ReadSoundsFile   [$3fc9c]
 * Reading function given to LoadFromDisk: true when something was read.
 */
int16_t ReadSoundsFile(int16_t file)
{
    return (int16_t)(FileReadLong(file, SoundsData, SOUNDS_SIZE) > 0);
}

/*
 * LoadSounds   [$3fcc0]
 * Loads the sound effects file from the game disk into SoundsData (the
 * music task is stopped first if a module is loaded) and turns music on.
 */
void LoadSounds(void)
{
    if (MusicModuleLoaded)
        StopMusicTask();
    LoadFromDisk(DISK_1, SoundsFileName, FILE_READ, FUNCTION_AS(FileCallback, ReadSoundsFile));
    MusicOnFlag = 1;
}
