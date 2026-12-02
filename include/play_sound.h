/* play_sound.h - module m3faf0 ($3FAF0-$3FC9C): the sound commands of the
 * game, loading the music module.
 * Hand-written interface of src/play_sound.c. */
#ifndef POD_PLAY_SOUND_H
#define POD_PLAY_SOUND_H

void PlaySound(int16_t command);
int32_t LoadModuleFromFile(int16_t file);
void LoadMusicData(void);

#endif
