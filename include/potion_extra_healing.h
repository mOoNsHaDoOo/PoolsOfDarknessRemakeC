/* potion_extra_healing.h - module m42f42 ($42F42-$42F7E): potion of extra
 * healing.  The function stays in assembler: its real entry is $42F3C
 * (LAB_42F3C, at the end of module m42EE8, used by the spell handler
 * table), six bytes before the address the module starts at, which SAS/C
 * cannot reproduce.  Interface only. */
#ifndef POD_POTION_EXTRA_HEALING_H
#define POD_POTION_EXTRA_HEALING_H

void PotionOfExtraHealing(void);         /* $42F42, assembler */

#endif
