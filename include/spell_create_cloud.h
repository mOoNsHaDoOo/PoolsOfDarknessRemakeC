/* spell_create_cloud.h - module m40f32 ($40F32-$4146E): stinking cloud, strength, cure disease effects, heal.
 * Hand-written interface of src/spell_create_cloud.c. */
#ifndef POD_SPELL_CREATE_CLOUD_H
#define POD_SPELL_CREATE_CLOUD_H

#include "pod_shared.h"

/* the combat map (DATA, pointed to by the first slot of Combatants) */
#define MAP_WIDTH    50             /* combat map: 50 x 25 cells */
#define MAP_HEIGHT   25

/* Combatants (DATA $75E2A, $F4 bytes): the map, then the combatants by
 * number (the number kept on the map cells, from 1) */
struct CombatantSlots {
    struct CombatMap *map;          /* +$00 */
    Player *number[60];             /* +$04: [n - 1]: combatant n */
};


/* kinds of the map cells: 4 bytes each, the first one tested here */
struct CellType {
    uint8_t kind;
    uint8_t data[3];
};


/* the frame of SpellCreateCloud as in the original (-$18..+3 from its
 * frame pointer): the outputs of CombatMapCell and the cloud pointer lie
 * just after the list of combatants found, then the caller's frame
 * pointer saved by LINK, then the return address */
struct CloudFrame {
    int16_t occupant[9];            /* -$18 combatant under each part (0 none) */
    uint8_t who;                    /* -$06 combatant on the cell */
    uint8_t cell;                   /* -$05 cell code */
    struct Cloud *cloud;            /* -$04 the new cloud */
    int32_t caller_frame;           /* +$00 the caller's A5 */
};


void SpellCreateCloud(void);
void SpellStrength(void);
int8_t CureDiseaseEffects(void);
void SpellHeal(void);

#endif
