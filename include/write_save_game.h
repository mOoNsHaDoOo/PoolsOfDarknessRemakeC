/* write_save_game.h - module m370b8 ($370B8-$3736C): saving the game.
 * Hand-written interface of src/write_save_game.c. */
#ifndef POD_WRITE_SAVE_GAME_H
#define POD_WRITE_SAVE_GAME_H

/* the slots of the saved games: 'A'..'J' */
#define FIRST_SLOT       'A'
#define SLOT_COUNT       10
#define GAMEVARS_SAVED   0x400  /* bytes of GameVars saved (from +1) */
#define POSITION_SIZE    6      /* PartyX and the bytes after it */

int32_t WriteSaveGame(int16_t file);
void ChooseSaveSlot(void);

#endif
