/* read_save_game.h - module m368dc ($368DC-$36B78): loading a saved game.
 * Hand-written interface of src/read_save_game.c. */
#ifndef POD_READ_SAVE_GAME_H
#define POD_READ_SAVE_GAME_H

int16_t ReadSaveGame(int16_t file);
void LoadSavedGame(int32_t file_name);

#endif
