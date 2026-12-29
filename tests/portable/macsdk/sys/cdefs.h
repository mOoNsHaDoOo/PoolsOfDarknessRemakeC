/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_SYS_CDEFS_H
#define STANDIN_SYS_CDEFS_H
#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif
#define __restrict restrict
#if defined(__APPLE__)
/* the renaming of the SDK: a macro called __asm breaks these */
#define __DARWIN_EXTSN(sym) __asm("_" #sym "$DARWIN_EXTSN")
#if defined(__x86_64__)
#define __DARWIN_INODE64(sym) __asm("_" #sym "$INODE64")
#else
#define __DARWIN_INODE64(sym)
#endif
#else
#define __DARWIN_EXTSN(sym)
#define __DARWIN_INODE64(sym)
#endif
#endif
