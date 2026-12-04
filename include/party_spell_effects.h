/* party_spell_effects.h - module m10eb0 ($10EB0-$1120A): list of the spell
 * effects on the party.  Hand-written interface of src/party_spell_effects.c. */
#ifndef POD_PARTY_SPELL_EFFECTS_H
#define POD_PARTY_SPELL_EFFECTS_H

void AddTextListLine(int16_t header, char *text, TextLine **last);
void ShowPartySpellEffects(void);

#endif
