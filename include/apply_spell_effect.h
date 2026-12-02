/* apply_spell_effect.h - module m23ab6 ($23AB6-$23B9E): an effect given
 * by a spell.
 * Hand-written interface of src/apply_spell_effect.c. */
#ifndef POD_APPLY_SPELL_EFFECT_H
#define POD_APPLY_SPELL_EFFECT_H

void ApplySpellEffect(Player *pl, int16_t type, int16_t duration, int16_t param, int16_t call_on_remove,
                      int16_t save_kind, int16_t saved, uint8_t *message);

#endif
