/* load_song_library.c - module m4f1bc ($4F1BC-$4F248) of the original
 * program.
 *
 * Loading of the song library (a ".slb" file) and the music buffer.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"


extern __far char SongLibraryExt[];     /* $4F202 "slb" */
extern __far char MsgNoMemoryMLoadNl[]; /* $4F22A */

/*
 * LoadSongLibrary   [$4f1bc]
 * Loads the song library 'name' (extension .slb) from a disk of the game
 * and starts the music player on the timer.
 * Never called by the game (docs/UNUSED.md).
 */
void LoadSongLibrary(int16_t disk, char *name)
{
    char path[FILE_NAME_SIZE];

    strcpy(path, name);
    SetFileExtension(path, SongLibraryExt, 1);
    LoadFromDisk((int8_t)disk, path, FILE_READ, FUNCTION_AS(FileCallback, ReadMusicFile));
    MusicTickHook = MusicTick;
}

/*
 * AllocMusicBuffer   [$4f206]
 * Allocates the music buffer; ends the program when there is no memory.
 * Never called by the game (docs/UNUSED.md).
 */
void AllocMusicBuffer(int16_t size)
{
    MusicBuffer = AllocBlockShort(size);
    if (MusicBuffer == NULL) {
        ConsolePrintf(MsgNoMemoryMLoadNl);
        RunExitHandlers(1);
    }
}
