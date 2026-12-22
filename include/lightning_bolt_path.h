/* lightning_bolt_path.h - module m41bb0 ($41BB0-$41F36): lightning bolt, slow.
 * Hand-written interface of src/lightning_bolt_path.c. */
#ifndef POD_LIGHTNING_BOLT_PATH_H
#define POD_LIGHTNING_BOLT_PATH_H

#include "pod_shared.h"



/* bytes of the original frame (-3..-1), in the same order: the outputs of
 * CombatMapCell are written as in the original */
struct BoltCell {
    uint8_t pad;                      /* never used */
    uint8_t occupant;                 /* combatant on the cell reached (0: none) */
    uint8_t cell;                     /* terrain code of the cell reached (0: off the map) */
    uint8_t last_occupant;            /* combatant last hit (first: the one at the start) */
};


/* bytes of the original frame (-2..-1): the outputs of CombatMapCell */
struct HitCell {
    uint8_t cell;                     /* terrain code (never read) */
    uint8_t occupant;                 /* combatant on the cell (0: none) */
};


void LightningBoltPath(int16_t length, int16_t damage, int16_t can_rebound);
void BoltHitCell(int16_t x, int16_t y, int16_t damage);
void SpellLightningBolt(void);
void SpellSlow(void);

#endif
