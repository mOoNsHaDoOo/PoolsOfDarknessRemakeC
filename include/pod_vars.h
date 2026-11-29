/* pod_vars.h - readable declarations of global variables, for the
 * hand-written modules only.  (The generated modules declare the same
 * objects with the low-level types Ghidra inferred; the two views must not
 * meet in one translation unit.)  Objects are defined by asm/data*.asm. */
#ifndef POD_VARS_H
#define POD_VARS_H

extern struct Player   *PartyList;      /* $757A4 first party member */
extern struct Player   *CurrentPlayer;  /* $757A8 selected party member */
extern struct SpellInfo SpellTable[];   /* $72726 */

/* rest time shown in the camp menu ($757B2...) */
extern UBYTE RestTimeField;             /* $757B2 */
extern UWORD RestMinutes;               /* $757B4 units of minutes */
extern UWORD RestTensOfMinutes;         /* $757B6 */
extern UWORD RestHours;                 /* $757B8 */

#endif
