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

/* FUNCTION_AS (pod_types.h): the original calls some functions through a
 * prototype that is not theirs.  GCC flags any call through a cast
 * function (it would compile it as a trap) and no option silences that,
 * so for the check the function goes through a function it cannot see
 * into; SAS/C compiles the plain cast. */
extern void (*gcc_lint_function(void (*fn)(void)))(void);
#define FUNCTION_AS(type, fn)  ((type)gcc_lint_function((void (*)(void))(fn)))
