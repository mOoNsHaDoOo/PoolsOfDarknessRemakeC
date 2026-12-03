/* cast_spell.h - module m46142 ($46142-$46F32): casting a spell, the targets
 * of cone spells, spells with a saving throw per target, loading the
 * combat tileset and icons.
 * Hand-written interface of src/cast_spell.c. */
#ifndef POD_CAST_SPELL_H
#define POD_CAST_SPELL_H

#include "pod_shared.h"



void CastSpell(int16_t spell, int16_t no_confirm, int16_t show_message, uint8_t *ok);
void LineInitPoints(int16_t x0, int16_t y0, int16_t x1, int16_t y1, struct MapLine *line);
void ClampToCombatMap(int8_t *x, int8_t *y);
void TraceLineCells(uint8_t *found, uint8_t *floor, uint8_t *occupant, struct MapLine *line,
                    uint8_t *done);
void FindConeTargets(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t spread, int16_t length);
void AffectSpellTargets(int16_t save_modifier, int32_t text);
void CastSpellStub(void);
void LoadCombatTileset(uint8_t *file, int16_t block, int16_t tileset);
void FreeCombatIcon(int16_t slot);
void LoadCombatSprites(uint8_t *name, int16_t block, int16_t slot);

#endif
