/* camp_fix.h - module m11722 ($11722-$12372): the alternative camp menu and
 * the fix command (heal the party with the healing spells it knows).
 * Hand-written interface of src/camp_fix.c. */
#ifndef POD_CAMP_FIX_H
#define POD_CAMP_FIX_H

void AltMenu(void);
int8_t CountDrainedLevels(struct Player *pl);
void CountPartyAilments(uint16_t *dead, uint16_t *cursed, uint16_t *blind, uint16_t *enfeebled,
                        uint16_t *poisoned, uint16_t *petrified, uint16_t *drained);
int8_t IsPlayerOkay(struct Player *pl);
void CountHealingSpells(uint16_t *hit_points, uint16_t *resurrection, uint16_t *cure_blindness,
                        uint16_t *stone_to_flesh, uint16_t *remove_curse, uint16_t *raise_dead,
                        uint16_t *neutralize_poison, uint16_t *heal);
void RollCampHealing(uint16_t *hit_points, uint16_t *cure4, uint16_t *cure3, uint16_t *cure2,
                     uint16_t *cure1);
int16_t PartyHitPointsLost(void);
void ComputeHealTime(uint16_t *cure4, uint16_t *cure3, uint16_t *cure2, uint16_t *cure1,
                     uint16_t *hit_points);
void ComputeCureTime(uint16_t *cursed, uint16_t *blind, uint16_t *poisoned, uint16_t *petrified,
                     uint16_t *enfeebled, uint16_t *dead, uint16_t *drained,
                     uint16_t *cure_blindness, uint16_t *remove_curse, uint16_t *neutralize_poison,
                     uint16_t *raise_dead, uint16_t *stone_to_flesh, uint16_t *heal,
                     uint16_t *resurrection, uint16_t *restoration);
void DistributeHealing(uint16_t *hit_points);
void CampFix(uint16_t *cure_blindness, uint16_t *remove_curse, uint16_t *raise_dead,
             uint16_t *neutralize_poison, uint16_t *stone_to_flesh, uint16_t *heal,
             uint16_t *restoration, uint16_t *resurrection);

#endif
