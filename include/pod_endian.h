/* pod_endian.h - the byte order of the game data (docs/PORTING.md, phase 3).
 *
 * The files of the game (archives, pictures, fonts, scripts, sounds, ...)
 * are big-endian, like the 68000.  The host build keeps them that way in
 * memory too, so that data written back is the same as the Amiga's, and
 * converts each word or long where the game reads or writes it.  On the
 * Amiga all of these are the plain expression (or nothing), so the code
 * of the Amiga build does not change.
 *
 * BE16(x), BE16U(x), BE32(x), BE32U(x): the value x, a word or a long
 *     read from game data as it is in memory, in the order of the CPU
 *     (int16_t, uint16_t, int32_t, uint32_t); the same macros turn a
 *     value of the CPU into the order of the data.
 * BE_SWAP16(v); BE_SWAP32(v);  the variable v (a word or a long copied
 *     from game data with MoveMem or FileRead, or about to be copied
 *     back) changes order in place; nothing on the Amiga.
 * BE_GET16(p), BE_GET16U(p), BE_GET32(p): the word or long at address p
 *     (any pointer, not necessarily aligned on the host).
 * BE_PUT16(p, v), BE_PUT32(p, v): store v there in the order of the data.
 */
#ifndef POD_ENDIAN_H
#define POD_ENDIAN_H

#define POD_SWAP16(x)  ((uint16_t)((((uint16_t)(x)) >> 8) | ((uint16_t)(x) << 8)))
#define POD_SWAP32(x)  ((uint32_t)(((uint32_t)(x) >> 24) \
                                   | (((uint32_t)(x) >> 8) & 0xff00UL) \
                                   | (((uint32_t)(x) << 8) & 0xff0000UL) \
                                   | ((uint32_t)(x) << 24)))

#ifdef POD_HOST
#define BE16(x)        ((int16_t)POD_SWAP16(x))
#define BE16U(x)       POD_SWAP16(x)
#define BE32(x)        ((int32_t)POD_SWAP32(x))
#define BE32U(x)       POD_SWAP32(x)
#define BE_SWAP16(v)   ((v) = BE16(v))
#define BE_SWAP32(v)   ((v) = BE32(v))
#define BE_GET16U(p)   ((uint16_t)((((const uint8_t *)(p))[0] << 8) \
                                   | ((const uint8_t *)(p))[1]))
#define BE_GET16(p)    ((int16_t)BE_GET16U(p))
#define BE_GET32(p)    ((int32_t)(((uint32_t)BE_GET16U(p) << 16) \
                                  | BE_GET16U((const uint8_t *)(p) + 2)))
#define BE_PUT16(p, v) (((uint8_t *)(p))[0] = (uint8_t)((uint16_t)(v) >> 8), \
                        ((uint8_t *)(p))[1] = (uint8_t)(v))
#define BE_PUT32(p, v) (BE_PUT16((p), (uint32_t)(v) >> 16), \
                        BE_PUT16((uint8_t *)(p) + 2, (v)))
#else
#define BE16(x)        (x)
#define BE16U(x)       (x)
#define BE32(x)        (x)
#define BE32U(x)       (x)
#define BE_SWAP16(v)
#define BE_SWAP32(v)
#define BE_GET16U(p)   (*(uint16_t *)(p))
#define BE_GET16(p)    (*(int16_t *)(p))
#define BE_GET32(p)    (*(int32_t *)(p))
#define BE_PUT16(p, v) (*(int16_t *)(p) = (v))
#define BE_PUT32(p, v) (*(int32_t *)(p) = (v))
#endif

#endif
