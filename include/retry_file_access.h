/* retry_file_access.h - module m351ea ($351EA-$35270): writing a file with
 * a menu that offers to retry.
 * Hand-written interface of src/retry_file_access.c. */
#ifndef POD_RETRY_FILE_ACCESS_H
#define POD_RETRY_FILE_ACCESS_H

/* handler: the function that writes the open file (as for TryLoadFile) */
int8_t RetryFileAccess(char *file_name, FileCallback handler);

#endif
