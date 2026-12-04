/* glib_entry_addr.h - module m51b80 ($51B80-$51C3A): address of an entry
 * of a GLIB archive.  Hand-written interface of src/glib_entry_addr.c. */
#ifndef POD_GLIB_ENTRY_ADDR_H
#define POD_GLIB_ENTRY_ADDR_H

uint8_t *GlibEntryAddr(void *glib, int16_t entry);

#endif
