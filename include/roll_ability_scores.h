/* roll_ability_scores.h - module m1e7ae ($1E7AE-$1F6A4): ability scores
 * and age of a new character, the gadgets of the creation screen.
 * Hand-written interface of src/roll_ability_scores.c. */
#ifndef POD_ROLL_ABILITY_SCORES_H
#define POD_ROLL_ABILITY_SCORES_H

#include "pod_shared.h"

/* StartingAgeBase (DATA $710F4): starting age by race and class,
 * base + dice */
struct StartingAge {
    uint16_t base;                      /* years added (a single class adds 10 more) */
    uint8_t dice;                       /* dice rolled; a multi-class takes the most */
    uint8_t sides;
};
struct RaceStartingAges {
    struct StartingAge cls[7];          /* single classes CL_* */
};




void RollAbilityScores(struct Player *pl);
int8_t RollStartingAge(struct Player *pl);
void InitNewCharacterClass(void);
void IconEditorCancel(void);
void SetAlignmentFromAxes(void);
void FixAlignmentForClass(void);
void UpdateAlignmentGadgets(void);
void DefaultAlignmentAxes(void);
void UpdateClassGadgets(void);
void LawChaosGadgetClick(void);
void GoodEvilGadgetClick(void);
void SexGadgetClick(void);
void ClassGadgetClick(void);
void DrawCreationLabels(void);

#endif
