/* glib_convert.h - module m5227a ($5227A-$525DA): unpacking and converting
 * a GLIB archive in place.  Hand-written interface of src/glib_convert.c. */
#ifndef POD_GLIB_CONVERT_H
#define POD_GLIB_CONVERT_H

uint8_t *UnpackLZBlock(uint8_t *src, uint8_t *dst, int16_t size);
void GlibUnpackEntry(int16_t group, int32_t offset, int32_t packed_size, int32_t unpacked_size,
                     int16_t method);
int32_t GlibConvert(int16_t group, int32_t offset, int32_t size);

#endif
