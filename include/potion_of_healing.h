/* potion_of_healing.h - module m420f8 ($420F8-$42134): potion of healing.
 * The function stays in assembler: its real entry is $420F2 (LAB_420F2,
 * at the end of module m420AE, used by the spell handler table), six
 * bytes before the address the module starts at, which SAS/C cannot
 * reproduce.  Interface only. */
#ifndef POD_POTION_OF_HEALING_H
#define POD_POTION_OF_HEALING_H

void PotionOfHealing(void);              /* $420F8, assembler */

#endif
