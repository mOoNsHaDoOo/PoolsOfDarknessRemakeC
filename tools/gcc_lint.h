/* gcc_lint.h - lets GCC read the SAS/C sources for tools/gcc_lint.sh: the
 * SAS/C keywords (__far, __chip, __saveds, __asm and the register names of
 * register __a0 ...) expand to nothing.  Only for the syntax check: the
 * real build is SAS/C (Makefile, smakefile). */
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
