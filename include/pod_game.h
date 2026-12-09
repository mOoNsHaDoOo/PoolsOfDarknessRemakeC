/* pod_game.h - constants of the game rules shared by the hand-written
 * modules (values found in the original code and its tables). */
#ifndef POD_GAME_H
#define POD_GAME_H

/* Player.status (names: DATA $7325E) */
#define STATUS_OKAY          0
#define STATUS_UNCONSCIOUS   4
#define STATUS_DYING         5
#define STATUS_DEAD          6
#define STATUS_PETRIFIED     7
#define STATUS_GONE          8    /* disintegrated, dispelled, drained away: no body */
#define STATUS_WAITING       9    /* added to the combat, not on the map yet */

/* spell ids used by name (SpellNames, DATA $7250A) */
#define SPELL_RESTORATION    0x66

/* spell classes (SpellInfo.spell_class, rows of Player.spells_per_level) */
#define SPELLS_CLERIC        0
#define SPELLS_DRUID         1
#define SPELLS_MAGE          2

/* index of Player.spells_per_level: class * 9 + level - 1 */
#define SLOTS(cls, lvl)      ((cls) * 9 + (lvl) - 1)

/* DamageType bits */
#define DMG_POISON           0x80

#endif
