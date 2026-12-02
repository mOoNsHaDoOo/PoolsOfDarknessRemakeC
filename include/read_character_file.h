/* read_character_file.h - module m35790 ($35790-$35B86): deleting and
 * reading a saved character.  Hand-written interface of
 * src/read_character_file.c. */
#ifndef POD_READ_CHARACTER_FILE_H
#define POD_READ_CHARACTER_FILE_H

void DeleteCharacterFile(struct Player *pl);
int8_t ReadCharacterFile(int16_t file);

#endif
