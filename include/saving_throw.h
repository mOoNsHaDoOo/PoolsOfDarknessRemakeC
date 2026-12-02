/* saving_throw.h - module m22cee ($22CEE-$231C2): to-hit rolls, saving
 * throws, dice, adding effects, leaving the combat, effects that end.
 * Hand-written interface of src/saving_throw.c. */
#ifndef POD_SAVING_THROW_H
#define POD_SAVING_THROW_H

/* place of a combatant on the combat map (CombatantPos, 6 bytes) */
struct CombatantPosition {
    uint8_t unknown[5];
    uint8_t on_map;                 /* cleared when he leaves the combat */
};

int8_t EclAttackHits(Player *target, int16_t bonus);
/* the target (a Player*) is passed as two words, high word first */
int8_t AttackRoll(Player *attacker, int16_t target_hi, int16_t target_lo, int16_t needed);
int8_t SavingThrow(Player *pl, int16_t type, int16_t bonus);
int16_t RollDice(int16_t count, int16_t sides);
int16_t RollDamageDice(int16_t count, int16_t sides);
void AddEffect(Player *pl, int16_t type, int16_t duration, int16_t param, int16_t call_on_remove);
void LeaveCombat(Player *pl, int16_t status, int32_t message);
void RemoveInvisibility(Player *pl);
void DropEffects(Player *pl);
int8_t CureEffect(Player *pl, int16_t type);

#endif
