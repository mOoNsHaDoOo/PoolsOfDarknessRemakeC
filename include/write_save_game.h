/* write_save_game.h - module m370b8 ($370B8-$3736C): saving the game.
 * Hand-written interface of src/write_save_game.c. */
#ifndef POD_WRITE_SAVE_GAME_H
#define POD_WRITE_SAVE_GAME_H

int32_t WriteSaveGame(int16_t file);
void ChooseSaveSlot(void);

#endif
