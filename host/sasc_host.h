/* sasc_host.h - the SAS/C keywords of the sources for the host build
 * (docs/PORTING.md).  The Makefile includes it before every file of src/
 * and host/ (-include), as tools/gcc_lint.h does for the syntax check.
 *
 * The keywords themselves are in host/sasc_keywords.h.  The files of the
 * host layer (host/ files) are compiled with POD_HOST_LAYER: for them nothing
 * is defined here, before the system headers (which use `__asm' of gcc
 * and clang); host/host.h defines the keywords after them (phase 7). */
#ifndef POD_SASC_HOST_H
#define POD_SASC_HOST_H

#ifndef POD_HOST_LAYER
#include "sasc_keywords.h"
#endif

#endif
