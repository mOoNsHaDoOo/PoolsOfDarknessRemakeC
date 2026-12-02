/* pod_stdint.h - exact-width integer types.
 *
 * SAS/C 6.58 (Amiga) has no <stdint.h>: the types are defined here on the
 * same base types as BYTE ... ULONG of pod_types.h (int8_t is the same type
 * as BYTE, uint16_t as UWORD, ...), so old and new declarations stay
 * compatible.  Every other compiler gets the standard header.
 * The hand-written modules use these types.
 */
#ifndef POD_STDINT_H
#define POD_STDINT_H

#if defined(__SASC) || defined(__SASC_60) || defined(LATTICE)
typedef signed char     int8_t;
typedef unsigned char   uint8_t;
typedef short           int16_t;
typedef unsigned short  uint16_t;
typedef long            int32_t;
typedef unsigned long   uint32_t;
typedef long            intptr_t;
typedef unsigned long   uintptr_t;
#define INT8_MIN   (-128)
#define INT8_MAX   127
#define UINT8_MAX  255
#define INT16_MIN  (-32767 - 1)
#define INT16_MAX  32767
#define UINT16_MAX 65535U
#define INT32_MIN  (-2147483647L - 1)
#define INT32_MAX  2147483647L
#define UINT32_MAX 4294967295UL
#else
#include <stdint.h>
#endif

#endif
