/* pod_regs.h - the SAS/C builtin that reads a register, as <dos.h>
 * declares it (that header also brings in the AmigaOS includes, which the
 * hand-written code does without).  Some functions of the original read a
 * value that their caller left in a register: getreg(REG_Dn) gives it. */
#ifndef POD_REGS_H
#define POD_REGS_H

extern long __builtin_getreg(int);
#define getreg  __builtin_getreg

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
