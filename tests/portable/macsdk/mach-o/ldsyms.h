/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_MACHO_LDSYMS_H
#define STANDIN_MACHO_LDSYMS_H
#include <mach-o/loader.h>
#define _MH_EXECUTE_SYM "__mh_execute_header"
extern const struct mach_header_64 _mh_execute_header;
#endif
