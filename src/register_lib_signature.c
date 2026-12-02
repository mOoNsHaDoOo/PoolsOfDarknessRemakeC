/* register_lib_signature.c - module m51952 ($51952-$519C2) of the original
 * program.
 *
 * Library signatures: a loaded archive whose first long is a registered
 * signature ('GLIB', 'TILE') is passed to the converter registered with
 * it (GlibConvert, InvertTileMaskCb), which prepares it after loading.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define MAX_LIB_SIGNATURES  3
#define SIG_GLIB            0x474c4942L     /* 'GLIB' */

extern int16_t LibSignatureCount;                      /* $77EE4 */
extern int32_t LibSignatures[MAX_LIB_SIGNATURES];      /* $77EE6 */
extern int32_t LibConverters[MAX_LIB_SIGNATURES];      /* $77EF6 converter functions */

extern __far char MsgTooManySignatures[];           /* $519A6 */

/*
 * InitLibrarySignatures   [$51952]
 * Empties the table and registers the GLIB archives.
 */
void InitLibrarySignatures(void)
{
    LibSignatureCount = 0;
    RegisterLibSignature(SIG_GLIB, (int32_t)GlibConvert);
}

/*
 * ShutdownHookNop3   [$51966]
 * Nothing to release at shutdown.
 */
void ShutdownHookNop3(void)
{
}

/*
 * RegisterLibSignature   [$51968]
 * Adds a signature and its converter (address of the function).
 */
void RegisterLibSignature(int32_t signature, int32_t converter)
{
    if (LibSignatureCount < MAX_LIB_SIGNATURES) {
        LibSignatures[LibSignatureCount] = signature;
        LibConverters[LibSignatureCount] = converter;
        LibSignatureCount++;
    } else {
        ShowError((int32_t)MsgTooManySignatures);
    }
}
