/* camp_fix.h - module m11722 ($11722-$12372): the alternative camp menu and
 * the "Fix" command (heal the party with the healing spells it knows).
 * Hand-written interface of src/camp_fix.c. */
#ifndef POD_CAMP_FIX_H
#define POD_CAMP_FIX_H

void AltMenu(void);
BYTE CountDrainedLevels(struct Player *pl);
void CountPartyAilments(UWORD *dead, UWORD *cursed, UWORD *blind, UWORD *enfeebled,
                        UWORD *poisoned, UWORD *petrified, UWORD *drained);
BYTE IsPlayerOkay(struct Player *pl);
void CountHealingSpells(UWORD *hit_points, UWORD *resurrection, UWORD *cure_blindness,
                        UWORD *stone_to_flesh, UWORD *remove_curse, UWORD *raise_dead,
                        UWORD *neutralize_poison, UWORD *heal);
void RollCampHealing(UWORD *hit_points, UWORD *cure4, UWORD *cure3, UWORD *cure2, UWORD *cure1);
WORD PartyHitPointsLost(void);
void ComputeHealTime(UWORD *cure4, UWORD *cure3, UWORD *cure2, UWORD *cure1, UWORD *hit_points);
void ComputeCureTime(UWORD *cursed, UWORD *blind, UWORD *poisoned, UWORD *petrified,
                     UWORD *enfeebled, UWORD *dead, UWORD *drained,
                     UWORD *cure_blindness, UWORD *remove_curse, UWORD *neutralize_poison,
                     UWORD *raise_dead, UWORD *stone_to_flesh, UWORD *heal,
                     UWORD *resurrection, UWORD *restoration);
void DistributeHealing(UWORD *hit_points);
void CampFix(UWORD *cure_blindness, UWORD *remove_curse, UWORD *raise_dead,
             UWORD *neutralize_poison, UWORD *stone_to_flesh, UWORD *heal,
             UWORD *restoration, UWORD *resurrection);

#endif
