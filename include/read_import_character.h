/* read_import_character.h - module m35b86 ($35B86-$35FD8): loading a saved
 * character or importing one from an earlier game.  Hand-written interface
 * of src/read_import_character.c. */
#ifndef POD_READ_IMPORT_CHARACTER_H
#define POD_READ_IMPORT_CHARACTER_H

void LoadPcCharacter(int32_t file_name, struct Player *pl);
void LoadImportCharacter(int32_t file_name, struct Player *pl);
int8_t ReadImportCharacter(int16_t file);

#endif
