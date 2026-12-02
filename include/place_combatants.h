/* place_combatants.h - module m1586c ($1586C-$1662C): start of a combat
 * and placement of the combatants.
 * Hand-written interface of src/place_combatants.c. */
#ifndef POD_PLACE_COMBATANTS_H
#define POD_PLACE_COMBATANTS_H

#include "pod_shared.h"

/* where a combatant stands (CombatantPos, $7629C, one entry per combatant) */
struct CombatantPos {
    int16_t x;                     /* +0: square on the combat map */
    int16_t y;                     /* +2 */
    uint8_t index;                /* +4: its index in Combatants */
    uint8_t size;                 /* +5: size (0 = not on the map) */
};


#define DEPLOY_W        11      /* a deployment group: 11 x 6 squares */
#define DEPLOY_H        6
#define DEPLOY_MASKS    4       /* the masks of a side: [0] [2] [3] by direction, [1] square */

/* a row of a deployment shape (DeployShapes, $70CE5): the columns used */
struct DeployRowSpan {
    int8_t first;               /* +0 */
    int8_t last;                /* +1 */
};

void InitCombatants(void);
int8_t OutsideDeployGrid(int16_t x, int16_t y);
int8_t TryPlaceCombatant(int16_t index, int16_t x, int16_t y, int16_t group_x, int16_t group_y, int16_t mask);
int8_t PlaceCombatantInSpiral(int16_t index);
void SetupDeployGroups(void);
void PlaceCombatants(void);
void StartCombat(void);

#endif
