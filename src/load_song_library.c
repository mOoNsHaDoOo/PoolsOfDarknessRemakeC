/* load_song_library.c - module m4f1bc ($4F1BC-$4F248) of the original
 * program.
 *
 * Loading of the song library (a ".slb" file) and the music buffer.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

extern uint8_t *MusicBuffer;              /* $75092 */
extern void (*MusicTickHook)(int32_t now); /* $77DE4 */

extern __far char SongLibraryExt[];     /* $4F202 "slb" */
extern __far char MsgNoMemoryMLoadNl[]; /* $4F22A */

/*
 * LoadSongLibrary   [$4f1bc]
 * Loads the song library 'name' (extension .slb) from a disk of the game
 * and starts the music player on the timer.
 */
void LoadSongLibrary(int16_t disk, int32_t name)
{
    char path[79];

    strcpy(path, (char *)name);
    SetFileExtension((uint8_t *)path, (int32_t)SongLibraryExt, 1);
    LoadFromDisk((int8_t)disk, (uint8_t *)path, 0, (uint8_t *)ReadMusicFile);
    MusicTickHook = MusicTick;
}

/*
 * AllocMusicBuffer   [$4f206]
 * Allocates the music buffer; ends the program when there is no memory.
 */
void AllocMusicBuffer(int16_t size)
{
    MusicBuffer = (uint8_t *)AllocBlockShort(size);
    if (MusicBuffer == NULL) {
        ConsolePrintf((int32_t)MsgNoMemoryMLoadNl);
        RunExitHandlers(1);
    }
}
