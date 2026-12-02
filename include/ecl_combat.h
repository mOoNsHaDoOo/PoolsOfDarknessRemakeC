/* ecl_combat.h - module m2ed08 ($2ED08-$2F498): ECL commands CLEAR
 * MONSTERS, PARTY CHECK, COMBAT, ON GOTO/GOSUB, TREASURE, ROB, FIND ITEM,
 * DELAY, DAMAGE.
 * Hand-written interface of src/ecl_combat.c. */
#ifndef POD_ECL_COMBAT_H
#define POD_ECL_COMBAT_H

void EclClearMonsters(void);
void EclCheckParty(void);
void EclCombat(void);
void EclOnGoto(void);
void EclTreasure(void);
void EclRob(void);
void EclFindItem(void);
void EclDelay(void);
void EclDamage(void);

#endif
