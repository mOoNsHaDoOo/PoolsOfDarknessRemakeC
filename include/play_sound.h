/* play_sound.h - module m3faf0 ($3FAF0-$3FC9C): the sound commands of the
 * game, loading the music module.
 * Hand-written interface of src/play_sound.c. */
#ifndef POD_PLAY_SOUND_H
#define POD_PLAY_SOUND_H

/* PlaySound commands */
#define SOUND_OFF         0     /* sound effects off */
#define SOUND_ON          1     /* sound effects on */
#define SOUND_WAIT        2     /* wait for the music to end, then silence */
#define SOUND_SAMPLE_1    3     /* 3..13: sample n - 3 of SOUNDS.GLB */
#define SOUND_SAMPLE_LAST 13
#define SOUND_SONG_1     14     /* 14..21: song n - 14 of the music module */
#define SOUND_SONG_LAST  21
#define SOUND_STOP       0xff   /* stop the music */

/* the samples of SOUNDS.GLB */
#define SOUND_SPELL      3      /* the missile or ray of a spell */
#define SOUND_SPELL_HIT  4      /* a hit shown by ShowCombatHit */
#define SOUND_HEAL       5      /* ... a healing */
#define SOUND_FALL       6      /* a combatant falls */
#define SOUND_SWISH      7      /* darts */
#define SOUND_HIT        8
#define SOUND_LIGHTNING  9
#define SOUND_MISS       10     /* also a thrown missile */
#define SOUND_STEP       0x0b
#define SOUND_BURST      12     /* fireball and the other burst spells */
#define SOUND_BOLT       13     /* arrows, bolts */

#define SOUNDS_SIZE      0xec00 /* size of the block for SOUNDS.GLB */

void PlaySound(int16_t command);
int32_t LoadModuleFromFile(int16_t file);
void LoadMusicData(void);

#endif
