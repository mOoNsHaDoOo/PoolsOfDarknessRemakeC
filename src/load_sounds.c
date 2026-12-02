/* load_sounds.c - module m3fc9c ($3FC9C-$3FCF4) of the original program.
 *
 * Loading the sound samples (SOUNDS.GLB) at the start of the game.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define SOUNDS_SIZE   0xec00    /* size of the block for SOUNDS.GLB */
#define DISK_POD        0x31    /* disk of the files ('1') */

extern uint8_t *SoundsData;             /* $74FF8 */
extern int8_t MusicModuleLoaded;        /* $74FF7 */
extern int8_t MusicOnFlag;              /* $74FF4 */

extern __far char SoundsFileName[];     /* $3FCE8 */

/*
 * ReadSoundsFile   [$3fc9c]
 * Reading function given to LoadFromDisk: true when something was read.
 */
int16_t ReadSoundsFile(int16_t file)
{
    return (int16_t)(FileReadLong(file, (int32_t)SoundsData, SOUNDS_SIZE) > 0);
}

/*
 * LoadSounds   [$3fcc0]
 */
void LoadSounds(void)
{
    if (MusicModuleLoaded)
        StopMusicTask();
    LoadFromDisk(DISK_POD, (uint8_t *)SoundsFileName, 0, (uint8_t *)ReadSoundsFile);
    MusicOnFlag = 1;
}
