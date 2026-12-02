/* load_song_library.h - module m4f1bc ($4F1BC-$4F248): song library.
 * Hand-written interface of src/load_song_library.c. */
#ifndef POD_LOAD_SONG_LIBRARY_H
#define POD_LOAD_SONG_LIBRARY_H

void LoadSongLibrary(int16_t disk, int32_t name);     /* name: char * */
void AllocMusicBuffer(int16_t size);

#endif
