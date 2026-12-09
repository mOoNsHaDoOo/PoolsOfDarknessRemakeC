/* load_glib_file.h - module m519c2 ($519C2-$51AD4): loading a GLIB archive
 * into a resource group.  Hand-written interface of src/load_glib_file.c. */
#ifndef POD_LOAD_GLIB_FILE_H
#define POD_LOAD_GLIB_FILE_H

#define FILE_NAME_SIZE   79     /* buffer of a file name with its path */

int8_t ReadGlibIntoGroup(int16_t file, int32_t size, int16_t group);
int16_t ReadGlibCallback(int16_t file);
void LoadGlibFile(int16_t disk, char *name, int16_t group);

#endif
