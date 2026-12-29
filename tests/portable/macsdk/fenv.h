/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_FENV_H
#define STANDIN_FENV_H
#include <sys/cdefs.h>
__BEGIN_DECLS
#if defined(__aarch64__) || defined(__arm64__)
#define FE_TONEAREST  0x00000000
#define FE_UPWARD     0x00400000
#define FE_DOWNWARD   0x00800000
#define FE_TOWARDZERO 0x00C00000
#else
#define FE_TONEAREST  0x0000
#define FE_DOWNWARD   0x0400
#define FE_UPWARD     0x0800
#define FE_TOWARDZERO 0x0C00
#endif
int fegetround(void);
int fesetround(int);
__END_DECLS
#endif
