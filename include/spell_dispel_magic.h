/* spell_dispel_magic.h - module m41552 ($41552-$41828): dispel magic.
 * Hand-written interface of src/spell_dispel_magic.c. */
#ifndef POD_SPELL_DISPEL_MAGIC_H
#define POD_SPELL_DISPEL_MAGIC_H

/* bytes of the original frame (-3..-1), in the same order: the outputs of
 * CombatMapCell are written as in the original */
struct DispelFrame {
    uint8_t pad;              /* never used */
    uint8_t parts;            /* parts of the cloud (first: occupant of the cell) */
    uint8_t cell;             /* terrain code of the cell */
    uint8_t caster_level;     /* level of the caster (DispelRoll reads it by address) */
};


int8_t DispelRoll(int16_t target_level, uint8_t *caster_level);
void SpellDispelMagic(void);

#endif
