/* scan_character_files.h - module m35270 ($35270-$35516): the lists of the
 * saved characters (or of the characters to import) on a disk.
 * Hand-written interface of src/scan_character_files.c. */
#ifndef POD_SCAN_CHARACTER_FILES_H
#define POD_SCAN_CHARACTER_FILES_H

int32_t ReadCharFileName(int16_t file);
int16_t ReadImportCharFileName(int16_t file);
void ScanCharacterFiles(char *pattern, struct TextLine **names, struct TextLine **files);

#endif
