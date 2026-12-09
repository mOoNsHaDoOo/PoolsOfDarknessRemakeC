/* register_lib_signature.h - module m51952 ($51952-$519C2): signatures of
 * the loadable archives and their converters.  Hand-written interface of
 * src/register_lib_signature.c. */
#ifndef POD_REGISTER_LIB_SIGNATURE_H
#define POD_REGISTER_LIB_SIGNATURE_H
#include "pod_shared.h"

#define SIG_GLIB         0x474c4942L    /* 'GLIB' */

void InitLibrarySignatures(void);
void ShutdownHookNop3(void);
void RegisterLibSignature(int32_t signature, GlibConverter converter);

#endif
