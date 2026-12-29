/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_SETJMP_H
#define STANDIN_SETJMP_H
#include <sys/cdefs.h>
__BEGIN_DECLS
typedef int jmp_buf[48];
int setjmp(jmp_buf);
void longjmp(jmp_buf, int) __attribute__((noreturn));
__END_DECLS
#endif
