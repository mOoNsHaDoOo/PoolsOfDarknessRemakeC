/* sasc_keywords.h - the SAS/C keywords of the game sources, empty on the
 * host (docs/PORTING.md).
 *
 * __far, __chip, __saveds: the data model and the A4 base of the Amiga
 * build, nothing to do on the host.  __asm and register __d0 ... __a6: the
 * arguments in registers; on the host every function takes its arguments
 * in the usual way (`register' stays, without effect).
 *
 * Phase 7: `__asm' is also a keyword of gcc and clang, used by the system
 * headers for symbol renaming (glibc <wchar.h> at -O2, __DARWIN_ALIAS in
 * the macOS SDK).  The files of src/ get these macros before anything else
 * (host/sasc_host.h, -include); the files of the host layer (host/ files,
 * compiled with -DPOD_HOST_LAYER) get them from host/host.h, after their
 * system headers: there a system header must be included before host.h. */
#ifndef POD_SASC_KEYWORDS_H
#define POD_SASC_KEYWORDS_H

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
