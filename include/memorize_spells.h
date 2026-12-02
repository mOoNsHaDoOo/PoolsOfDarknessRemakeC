/* memorize_spells.h - module m10000 ($10000-$104EE): start of the program,
 * party order flag, spells to memorize and scribe.
 * Hand-written interface of src/memorize_spells.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_MEMORIZE_SPELLS_H
#define POD_MEMORIZE_SPELLS_H

void StartupCode(void);                  /* $10000, assembler: jumps to the C start-up */
void UnusedReturn(void);
void SetPartyOrderMoving(int16_t moving);
int8_t IsPartyOrderMoving(void);
int16_t PlayerMemorizeMinutes(struct Player *pl);
void CancelPendingMemorize(struct Player *pl);
void CancelPendingScribe(struct Player *pl);
void CancelPartyPendingScribes(void);
int8_t SpellsLeftToMemorize(int16_t level, int16_t spell_class, uint8_t *selected);
int8_t CanUseMagicHere(int16_t action);

/* actions for CanUseMagicHere */
#define MAGIC_CAST      1
#define MAGIC_MEMORIZE  2
#define MAGIC_SCRIBE    3

#endif
