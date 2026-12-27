/* pod_regs.h - the SAS/C builtin that reads a register, as <dos.h>
 * declares it (that header also brings in the AmigaOS includes, which the
 * hand-written code does without).  Some functions of the original read a
 * value that their caller left in a register: getreg(REG_Dn) gives it. */
#ifndef POD_REGS_H
#define POD_REGS_H

#ifdef POD_HOST
/* host build: there are no registers left by the caller; HostGetReg
 * (host/runtime.c) gives a defined value, 0 for every register.  Where
 * the original really reads a value the caller left there (and not an
 * undefined one) the host build needs its own code: docs/PORTING.md. */
long HostGetReg(int reg);
/* (as an intptr_t: a long has only 32 bits on 64-bit Windows, and the
 * value is sometimes taken as a pointer) */
#define __builtin_getreg(reg)  ((intptr_t)HostGetReg(reg))
#else
extern long __builtin_getreg(int);
#endif
#define getreg  __builtin_getreg

/* GETREG_OR(reg, value): getreg(reg) where 0 would not do on the host
 * (a pointer, a length that 0 turns into another answer): the host
 * build takes value, chosen at each use, instead */
#ifdef POD_HOST
#define GETREG_OR(reg, value)  (value)
#else
#define GETREG_OR(reg, value)  __builtin_getreg(reg)
#endif

/* register numbers of getreg */
#define REG_D0  0
#define REG_D1  1
#define REG_D2  2
#define REG_D3  3
#define REG_D4  4
#define REG_D5  5
#define REG_D6  6
#define REG_D7  7
#define REG_A0  8
#define REG_A1  9
#define REG_A2  10
#define REG_A3  11
#define REG_A4  12
#define REG_A5  13
#define REG_A6  14
#define REG_A7  15

#endif
