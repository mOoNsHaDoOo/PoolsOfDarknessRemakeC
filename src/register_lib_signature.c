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


extern __far char MsgTooManySignatures[];           /* $519A6 */

/*
 * InitLibrarySignatures   [$51952]
 * Empties the table and registers the GLIB archives.
 */
void InitLibrarySignatures(void)
{
    LibSignatureCount = 0;
    RegisterLibSignature(GLIB_MAGIC, GlibConvert);
}

/*
 * CloseLibrarySignatures   [$51966]
 * Counterpart of InitLibrarySignatures (just before it) in
 * ShutdownSystem: nothing to release at shutdown.
 */
void CloseLibrarySignatures(void)
{
}

/*
 * RegisterLibSignature   [$51968]
 * Adds a signature and its converter (address of the function).
 */
void RegisterLibSignature(int32_t signature, GlibConverter converter)
{
    if (LibSignatureCount < MAX_LIB_SIGNATURES) {
        LibSignatures[LibSignatureCount] = signature;
        LibConverters[LibSignatureCount] = converter;
        LibSignatureCount++;
    } else {
        ShowError(MsgTooManySignatures);
    }
}
