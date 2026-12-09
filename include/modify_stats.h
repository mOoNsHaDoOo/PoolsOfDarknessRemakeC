/* modify_stats.h - module m39e18 ($39E18-$3B020): the "Modify" screen of
 * a character (abilities, hit points, name).
 * Hand-written interface of src/modify_stats.c.  The Modify functions take
 * the answer of the modify menu. */
#ifndef POD_MODIFY_STATS_H
#define POD_MODIFY_STATS_H

#include "pod_shared.h"

/* ModifyField: the field being edited */
#define FIELD_NAME       6
#define FIELD_HP         7

void SetModifyFieldClicked(int16_t clicked);
int8_t ModifyFieldClicked(void);
int8_t MinimumMaxHp(Player *pl);
void UndoModifyCharacter(void);
void CommitModifyCharacter(void);
void ModifyStrength(int16_t key);
void ModifyIntelligence(int16_t key);
void ModifyWisdom(int16_t key);
void ModifyDexterity(int16_t key);
void ModifyConstitution(int16_t key);
void ModifyCharisma(int16_t key);
void EditCharacterName(void);

#endif
