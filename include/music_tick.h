/* music_tick.h - module m4f3b6 ($4F3B6-$4F784): music player tick, disk
 * messages.
 * Hand-written interface of src/music_tick.c. */
#ifndef POD_MUSIC_TICK_H
#define POD_MUSIC_TICK_H

/* AskForDisk kinds (also the first argument of DiskPromptHook) */
#define DISK_PROMPT_RESTORE  0  /* clear the message */
#define DISK_PROMPT_INSERT   1  /* insert a disk, or file not found */
#define DISK_PROMPT_ERROR    2  /* read or write error */

void MusicTick(int32_t now);
void AskForDisk(int16_t kind, int16_t disk, char *file);

#endif
