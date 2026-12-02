/* spell_burst.h - module m2b408 ($2B408-$2BDD6): removing a member,
 * training limits, spell burst animation, constitution bonus, missile
 * frames, record pools, cheat code.
 * Hand-written interface of src/spell_burst.c. */
#ifndef POD_SPELL_BURST_H
#define POD_SPELL_BURST_H

#include "pod_shared.h"



void RemoveCurrentMember(int16_t keep_count, int16_t free_icon);
int8_t CanAdvanceLevel(struct Player *pl);
void AnimateSpellBurst(int16_t radius, int16_t missile, int16_t sound);
int8_t ConHitPointBonus(struct Player *pl, int16_t cls);
void ClearLoadedMonsters(void);
void LoadMissileFrameForDir(int16_t dir, int16_t column);
int8_t PercentChance(int16_t percent);
void InitPlayerPool(int16_t count);
void InitItemPool(int16_t count);
void InitTextListPool(void);
void InitEffectPool(int16_t count);
void InitCloudPool(int16_t count);
void InitCombatTurnPool(int16_t count);
void InitEclStackPool(int16_t count);
void InitCheatCode(void);

#endif
