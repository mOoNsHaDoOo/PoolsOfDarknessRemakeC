/* combat_display.h - module m292ca ($292CA-$2A830): movement and armour
 * class from the items, dexterity and strength bonuses, numbers as text,
 * messages and names, missile and hit animations, effects, dying.
 * Hand-written interface of src/combat_display.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_COMBAT_DISPLAY_H
#define POD_COMBAT_DISPLAY_H

#include "pod_shared.h"



/* the local frame of RecalcStats ($29400, link a5,#-8): the parts of the
 * armour class (dexterity, shield, magic items, best ring, bracers,
 * armour) at -7(a5) and the flag "magic armour worn" at -1(a5), as in the
 * original (ApplyItemProtection gets pointers to both) */
struct ArmorClassParts {
    int8_t unused;
    int8_t part[6];
    int8_t magic_armor;
};

/* the state of LineInit / LineStep: a line walked cell by cell */
struct LineWalk {
    int16_t from_x, from_y, to_x, to_y;
    uint8_t work[15];
    uint8_t dir;                        /* direction (0..7) of the last step */
};

int8_t IsHelpless(struct Player *pl);
int8_t ComputeMovement(struct Player *pl);
void RecalcStats(struct Player *pl);
int32_t ByteToText(int16_t value);
int32_t WordToText(int16_t value);
int32_t LongToText(int32_t value);
int8_t DexterityAcBonus(struct Player *pl);
int8_t DexterityMissileBonus(struct Player *pl);
int8_t StrengthIndex(struct Player *pl);
int8_t StrengthHitBonus(struct Player *pl);
int8_t StrengthDamageBonus(struct Player *pl);
int16_t StrengthWeightAllowance(struct Player *pl);
void MarkSpellCast(struct Player *pl, int16_t spell);
void DestroyItem(struct Player *owner, struct Item *it);
void GiveItemCopy(struct Player *pl, struct Item *it);
void ShowStatus(int32_t text);
void PlayerMessage(struct Player *pl, uint8_t *text, int16_t row, int16_t wait);
void ClearMessageArea(void);
void PrintPlayerName(struct Player *pl, int16_t column, int16_t row, int16_t possessive);
void CopyMissileFrame(int16_t column, int16_t row, int16_t slot, int16_t mirror);
void LoadMissileFrames(int16_t column);
int16_t MissileCellToRow(int16_t third);
int16_t MissileCellToColumn(int16_t third);
void DrawMissileFrame(int16_t x, int16_t y, int16_t frame, int16_t mode, int32_t picture);
void AnimateMissile(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y, int16_t frames, int16_t delay);
void ShowCombatHit(struct Player *pl, int16_t healed, uint8_t *text);
int8_t FindEffect(struct Player *pl, int16_t type, void *found);   /* *found: struct Effect * */
void UpdateDyingStatus(struct Player *pl, int16_t damage);
void ReportHealing(struct Player *pl);

#endif
