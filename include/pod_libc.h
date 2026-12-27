/* pod_libc.h - functions of the original Lattice runtime that the rebuild
 * takes from the SAS/C 6.58 libraries instead:
 *   scs.lib   (C library compiled with 16-bit int, like the game)
 *   amiga.lib (exec support functions: ports and IO requests)
 * Arguments are declared with the generic types used by the generated
 * code; the stack layout is the same as in the original calls. */
#ifndef POD_LIBC_H
#define POD_LIBC_H

char *strcpy(char *dst, const char *src);   /* was $5AB68 */
#ifdef POD_HOST
/* the host's own strlen: its size_t is not an unsigned long everywhere
 * (64-bit Windows) */
#include <stddef.h>
size_t strlen(const char *s);
#else
unsigned long strlen(const char *s);         /* was $5AB76 */
#endif

void *CreatePort(char *name, int32_t pri);      /* was $5A950 */
void  DeletePort(void *port);                /* was $5A9E2 */
void *CreateExtIO(void *port, int32_t size);    /* was $5AA44 */
void  DeleteExtIO(void *io);                 /* was $5AA88 */
void *CreateStdIO(void *port);               /* was $5AA28 */
void  DeleteStdIO(void *io);                 /* was $5AA38 */
void  NewList(void *list);                   /* was $5AD44 */

#endif
