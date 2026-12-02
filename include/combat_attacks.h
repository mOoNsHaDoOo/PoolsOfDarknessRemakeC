/* combat_attacks.h - module m18334 ($18334-$18A0C): a step on the combat
 * map and the attacks it provokes (guards, enemies left behind), fleeing
 * the combat.
 * Hand-written interface of src/combat_attacks.c. */
#ifndef POD_COMBAT_ATTACKS_H
#define POD_COMBAT_ATTACKS_H

#include "pod_shared.h"

/* the combat map (record pointed to by Combatants.map) */
#define MAP_ROWS     25
#define MAP_COLUMNS  50

/* Combatants (DATA $75E2A): [0] the map, [1..60] the combatants by index */
union CombatantIndex {
    struct CombatMap *map;
    struct Player *by_index[61];
};


/* a kind of terrain (CombatTileInfo, DATA $71C3A) */
struct TerrainInfo {
    uint8_t move_cost;                /* +0 movement points per half step ($FF: wall) */
    uint8_t unk[3];
};

void GuardAttacks(struct Player *mover);
void CombatStep(struct Player *mover, int16_t dir);
void CombatAttacks(struct Player *mover, int16_t dir);
int8_t CombatFlee(struct Player *pl);

#endif
