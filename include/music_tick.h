/* music_tick.h - module m4f3b6 ($4F3B6-$4F784): music player tick, disk
 * messages.
 * Hand-written interface of src/music_tick.c. */
#ifndef POD_MUSIC_TICK_H
#define POD_MUSIC_TICK_H

void MusicTick(int32_t now);
void AskForDisk(int16_t kind, int16_t disk, int32_t file);  /* file: char * */

#endif
