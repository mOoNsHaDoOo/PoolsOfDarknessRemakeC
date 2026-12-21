/* modify_stats.h - module m39e18 ($39E18-$3B020): the modify screen of
 * a character (abilities, hit points, name).
 * Hand-written interface of src/modify_stats.c.  The Modify functions take
 * the answer of the modify menu. */
#ifndef POD_MODIFY_STATS_H
#define POD_MODIFY_STATS_H

#include "pod_shared.h"

/* the fields of the modify screen (ModifyField, SelectModifyField,
 * DrawModifyField) */
#define FIELD_STR        0
#define FIELD_INT        1
#define FIELD_WIS        2
#define FIELD_DEX        3
#define FIELD_CON        4
#define FIELD_CHA        5
#define FIELD_NAME       6
#define FIELD_HP         7

/* the answers of the modify menu ("Next Previous Add Sub Keep Exit"); the
 * editors also take the keypad keys KEY_NEXT1/KEY_NEXT2, KEY_PREV1/KEY_PREV2,
 * KEYPAD_RIGHT and KEYPAD_LEFT */
#define MODIFY_NEXT      0      /* next field */
#define MODIFY_PREVIOUS  1      /* previous field */
#define MODIFY_ADD       2      /* raise the value */
#define MODIFY_SUB       3      /* lower the value */
#define MODIFY_KEEP      4      /* keep the changes */
#define MODIFY_EXIT      5      /* leave restoring the saved values */
#define KEYPAD_RIGHT     KEYPAD(2)  /* KEY_RIGHT: raise the value; in the name, cursor
                                     * right */
#define KEYPAD_LEFT      KEYPAD(6)  /* KEY_LEFT: lower the value; in the name, cursor
                                     * left */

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
