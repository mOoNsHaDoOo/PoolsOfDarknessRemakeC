/* toggle_music.h - module m3fcf4 ($3FCF4-$40522): music and sound effects
 * on and off, unloading the music module.
 * Hand-written interface of src/toggle_music.c. */
#ifndef POD_TOGGLE_MUSIC_H
#define POD_TOGGLE_MUSIC_H

/* MusicMasterVolume, MusicTargetVolume: full volume */
#define MUSIC_FULL_VOLUME  0x40

void UnloadMusicModule(void);
void ToggleSound(void);
void ToggleMusic(void);

#endif
