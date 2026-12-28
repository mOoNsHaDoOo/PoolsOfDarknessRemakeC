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
#include "pod_endian.h"

#ifndef EXEC_TYPES_H
#ifdef POD_HOST
/* 32 bits on every host (a long has 64 on Linux and macOS, 32 on Windows):
 * one layout of the structures, the arithmetic of the Amiga */
typedef int32_t         LONG;
typedef uint32_t        ULONG;
#else
typedef long            LONG;
typedef unsigned long   ULONG;
#endif
typedef short           WORD;
typedef unsigned short  UWORD;
typedef signed char     BYTE;
typedef unsigned char   UBYTE;
typedef void           *APTR;
#ifndef NULL
#define NULL ((void *)0)
#endif

#endif


/* An address used as a 32-bit number, or a number used as an address,
 * where the original does so (an address kept in a long, passed as two
 * words, aligned or compared as a number).  On the Amiga they are plain
 * casts.  The host build (docs/PORTING.md) keeps every address the game
 * sees in one window of 2 GB (the program, the AmigaOS allocations, the
 * stacks of the game: host/memory.c); the number of an address is its
 * offset in the window, and NULL is 0. */
#ifdef POD_HOST
int32_t HostAddrToLong(uintptr_t address);
uintptr_t HostLongToAddr(uint32_t n);
#define ADDR_TO_LONG(p)        HostAddrToLong((uintptr_t)(p))
#define ADDR_TO_ULONG(p)       ((uint32_t)HostAddrToLong((uintptr_t)(p)))
#define LONG_TO_ADDR(type, n)  ((type)HostLongToAddr((uint32_t)(n)))
#else
#define ADDR_TO_LONG(p)        ((int32_t)(intptr_t)(p))
#define ADDR_TO_ULONG(p)       ((uint32_t)(uintptr_t)(p))
#define LONG_TO_ADDR(type, n)  ((type)(intptr_t)(n))
#endif

/* va_arg of a word argument of a function with `...': SAS/C, whose int
 * has 16 bits, passes it as a word; with a 32-bit int it arrives as an int */
#ifdef POD_HOST
#define VA_ARG_WORD(ap)  ((int16_t)va_arg(ap, int))
#else
#define VA_ARG_WORD(ap)  va_arg(ap, int16_t)
#endif

/* an address passed among the `...' arguments of a function that reads it
 * with va_arg as a pointer (AddUiGadget): the original passes it as a
 * long, which on the host would not be a whole pointer */
#ifdef POD_HOST
#define VA_ADDR(p)  (p)
#else
#define VA_ADDR(p)  ((int32_t)(p))
#endif

/* the gadgets of the dialogs (struct Gadget in pod_structs.h, which uses
 * these types): the handler of a gadget receives the message and up to
 * two words, the callback of its owner the index of the gadget (or a
 * negative code) and up to two words; both are called with as many
 * arguments as each message needs */
struct Gadget;
#ifdef POD_HOST
/* On the host both always get the two words, 0 where the original passes
 * fewer: every handler and callback is defined with fixed parameters, and
 * on some ABIs (arm64 macOS) the arguments of a call through a type with
 * `...' are not where a function with fixed parameters looks for them.
 * GADGET_HANDLERn and GADGET_CALLBACKn are the calls with n arguments. */
typedef int32_t GadgetHandler(struct Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
typedef int32_t GadgetCallback(int16_t index, int16_t arg1, int16_t arg2);
#define GADGET_HANDLER2(g, m)           (g)->handler((g), (m), 0, 0)
#define GADGET_HANDLER3(g, m, a1)       (g)->handler((g), (m), (a1), 0)
#define GADGET_HANDLER4(g, m, a1, a2)   (g)->handler((g), (m), (a1), (a2))
#define GADGET_CALLBACK1(g, i)          (g)->callback((i), 0, 0)
#define GADGET_CALLBACK2(g, i, a1)      (g)->callback((i), (a1), 0)
#define GADGET_CALLBACK3(g, i, a1, a2)  (g)->callback((i), (a1), (a2))
#else
typedef int32_t GadgetHandler(struct Gadget *gadget, int16_t message, ...);
typedef int32_t GadgetCallback(int16_t index, ...);
#define GADGET_HANDLER2(g, m)           (g)->handler((g), (m))
#define GADGET_HANDLER3(g, m, a1)       (g)->handler((g), (m), (a1))
#define GADGET_HANDLER4(g, m, a1, a2)   (g)->handler((g), (m), (a1), (a2))
#define GADGET_CALLBACK1(g, i)          (g)->callback((i))
#define GADGET_CALLBACK2(g, i, a1)      (g)->callback((i), (a1))
#define GADGET_CALLBACK3(g, i, a1, a2)  (g)->callback((i), (a1), (a2))
#endif

/* A function used as one of another type, where the original really does
 * so: a FileCallback that returns a word or a long, an EffectHandler that
 * reads fewer arguments than it is passed, a call that pushes more
 * arguments than the callee reads or keeps the whole D0 of a function
 * returning a byte.  FUNCTION_AS(type, fn) is fn as a `type': the cast
 * goes through AnyFunction, from which C converts to any function type
 * (and GCC does not flag it).  tools/gcc_lint.h has its own definition. */
typedef void (*AnyFunction)(void);
#ifndef FUNCTION_AS
#ifdef POD_HOST
/* GCC flags a call through a cast function: the host build casts the
 * function that HostFunctionAs (host/runtime.c) returns unchanged */
AnyFunction HostFunctionAs(AnyFunction fn);
#define FUNCTION_AS(type, fn)  ((type)HostFunctionAs((AnyFunction)(fn)))
#else
#define FUNCTION_AS(type, fn)  ((type)(AnyFunction)(fn))
#endif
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
