/* pod_types.h - basic types for the Pools of Darkness reconstruction.
 *
 * The original was built with Lattice C 5 using 16-bit ints (-w); we build
 * with SAS/C 6.58 and SHORTINTEGERS, so `int' is 16 bits again.  To keep
 * the source unambiguous every object uses an explicit-size type: the
 * generated headers (pod_structs.h, pod_protos.h) use
 *   BYTE/UBYTE 8 bit, WORD/UWORD 16 bit, LONG/ULONG 32 bit,
 * the hand-written code the int8_t ... uint32_t of pod_stdint.h.
 */
#ifndef POD_TYPES_H
#define POD_TYPES_H

#include "pod_stdint.h"

#ifndef EXEC_TYPES_H
typedef long            LONG;
typedef unsigned long   ULONG;
typedef short           WORD;
typedef unsigned short  UWORD;
typedef signed char     BYTE;
typedef unsigned char   UBYTE;
typedef void           *APTR;
#ifndef NULL
#define NULL ((void *)0)
#endif

#endif


/* the gadgets of the dialogs (struct Gadget in pod_structs.h, which uses
 * these types): the handler of a gadget receives the message and up to
 * two words, the callback of its owner the index of the gadget (or a
 * negative code) and up to two words; both are called with as many
 * arguments as each message needs */
struct Gadget;
typedef int32_t GadgetHandler(struct Gadget *gadget, int16_t message, ...);
typedef int32_t GadgetCallback(int16_t index, ...);

/* A function used as one of another type, where the original really does
 * so: a FileCallback that returns a word or a long, an EffectHandler that
 * reads fewer arguments than it is passed, a call that pushes more
 * arguments than the callee reads or keeps the whole D0 of a function
 * returning a byte.  FUNCTION_AS(type, fn) is fn as a `type': the cast
 * goes through AnyFunction, from which C converts to any function type
 * (and GCC does not flag it).  tools/gcc_lint.h has its own definition. */
typedef void (*AnyFunction)(void);
#ifndef FUNCTION_AS
#define FUNCTION_AS(type, fn)  ((type)(AnyFunction)(fn))
#endif

/* Helpers of the code Ghidra's decompiler generated, for partial-register
 * operations (tools/ghidra2c.py emits them; no source file uses them now) */
#define CONCAT11(h,l)  ((UWORD)(((UWORD)(UBYTE)(h) << 8) | (UBYTE)(l)))
#define CONCAT22(h,l)  ((ULONG)(((ULONG)(UWORD)(h) << 16) | (UWORD)(l)))
#define CONCAT31(h,l)  ((ULONG)(((ULONG)(h) << 8) | (UBYTE)(l)))
#define CONCAT13(h,l)  ((ULONG)(((ULONG)(UBYTE)(h) << 24) | ((ULONG)(l) & 0xffffffL)))
#define CONCAT21(h,l)  ((ULONG)(((ULONG)(UWORD)(h) << 8) | (UBYTE)(l)))
#define CONCAT12(h,l)  ((ULONG)(((ULONG)(UBYTE)(h) << 16) | (UWORD)(l)))

#ifndef true
#define true  1
#define false 0
#endif

#endif
