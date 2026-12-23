/* sasc_host.h - the SAS/C keywords of the sources for the host build
 * (docs/PORTING.md).  The Makefile includes it before every file of src/
 * and host/ (-include), as tools/gcc_lint.h does for the syntax check.
 *
 * __far, __chip, __saveds: the data model and the A4 base of the Amiga
 * build, nothing to do on the host.  __asm and register __d0 ... __a6: the
 * arguments in registers; on the host every function takes its arguments
 * in the usual way (`register' stays, without effect). */
#ifndef POD_SASC_HOST_H
#define POD_SASC_HOST_H

#define __far
#define __chip
#define __saveds
#define __asm
#define __a0
#define __a1
#define __a2
#define __a3
#define __a4
#define __a5
#define __a6
#define __d0
#define __d1
#define __d2
#define __d3
#define __d4
#define __d5
#define __d6
#define __d7

#endif
