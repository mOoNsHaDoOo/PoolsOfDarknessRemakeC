/* combat_display.h - module m292ca ($292CA-$2A830): movement and armour
 * class from the items, dexterity and strength bonuses, numbers as text,
 * messages and names, missile and hit animations, effects, dying.
 * Hand-written interface of src/combat_display.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_COMBAT_DISPLAY_H
#define POD_COMBAT_DISPLAY_H

#include "pod_shared.h"

/* first row of the messages in the combat panel (PlayerMessage row, up
 * to row $15) */
#define PANEL_MESSAGE_ROW 10

#define MISSILE_FRAME    0x95   /* first frame of CombatIconPic for missiles */

/* columns of missile frames (LoadMissileFrames) */
#define MISSILE_RAY          0x13   /* rays, small spell missiles, breath, gazes */
#define MISSILE_LIGHTNING    0x14   /* lightning; also some gazes */
#define MISSILE_BALL         0x20   /* the big ball spells, the meteors */

/* the local frame of RecalcStats ($29400, link a5,#-8): the parts of the
 * armour class at -7(a5) and the flag "magic armour worn" at -1(a5), as
 * in the original (ApplyItemProtection gets pointers to both) */
struct ArmorClassParts {
    int8_t unused;              /* -8 never used */
    int8_t part[6];             /* -7 by ACP_*: dexterity, shield, other magic items,
                                 *    best ring, cloak, best armour value worn */
    int8_t magic_armor;         /* -1 a magic body armour is worn: rings and cloaks
                                 *    (except displacement) do not count */
};

int8_t IsHelpless(struct Player *pl);
int8_t ComputeMovement(struct Player *pl);
void RecalcStats(struct Player *pl);
char *ByteToText(int16_t value);
char *WordToText(int16_t value);
char *LongToText(int32_t value);
int8_t DexterityAcBonus(struct Player *pl);
int8_t DexterityMissileBonus(struct Player *pl);
int8_t StrengthIndex(struct Player *pl);
int8_t StrengthHitBonus(struct Player *pl);
int8_t StrengthDamageBonus(struct Player *pl);
int16_t StrengthWeightAllowance(struct Player *pl);
void MarkSpellCast(struct Player *pl, int16_t spell);
void DestroyItem(struct Player *owner, struct Item *it);
void GiveItemCopy(struct Player *pl, struct Item *it);
void ShowStatus(char *text);
void PlayerMessage(struct Player *pl, char *text, int16_t row, int16_t wait);
void ClearMessageArea(void);
void PrintPlayerName(struct Player *pl, int16_t column, int16_t row, int16_t possessive);
void CopyMissileFrame(int16_t column, int16_t row, int16_t slot, int16_t mirror);
void LoadMissileFrames(int16_t column);
int16_t MissileCellToRow(int16_t third);
int16_t MissileCellToColumn(int16_t third);
void DrawMissileFrame(int16_t x, int16_t y, int16_t frame, int16_t mode,
                      struct PictureSlot *picture);
void AnimateMissile(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y, int16_t frames,
                    int16_t delay);
void ShowCombatHit(struct Player *pl, int16_t healed, char *text);
int8_t FindEffect(struct Player *pl, int16_t type, struct Effect **found);
void UpdateDyingStatus(struct Player *pl, int16_t damage);
void ReportHealing(struct Player *pl);

#endif
