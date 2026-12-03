/* combat_outcome.h - module m3db3a ($3DB3A-$3E44C): big pictures, the end
 * of a combat (loot, experience, survivors).
 * Hand-written interface of src/combat_outcome.c. */
#ifndef POD_COMBAT_OUTCOME_H
#define POD_COMBAT_OUTCOME_H

void ShowBigPic(void);
void FreeBigPic(void);
void CombatOutcomeStub(void);
void StackTreasureItem(struct Item *item);
void CollectMonsterLoot(int32_t *experience);
void AwardExperience(int32_t experience);
void CheckCombatOutcome(void);
void ShowCombatResults(int32_t experience);

#endif
