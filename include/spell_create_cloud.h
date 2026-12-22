/* spell_create_cloud.h - module m40f32 ($40F32-$4146E): stinking cloud, strength, cure disease
 * effects, heal.  Hand-written interface of src/spell_create_cloud.c. */
#ifndef POD_SPELL_CREATE_CLOUD_H
#define POD_SPELL_CREATE_CLOUD_H

#include "pod_shared.h"

/* the frame of SpellCreateCloud as in the original (-$18..+3 from its
 * frame pointer): the outputs of CombatMapCell and the cloud pointer lie
 * just after the list of combatants found, then the caller's frame
 * pointer saved by LINK, then the return address */
struct CloudFrame {
    int16_t occupant[9];            /* -$18 combatant under each part (0 none) */
    uint8_t who;                    /* -$06 combatant on the cell (0: none or already
                                     *      counted) */
    uint8_t cell;                   /* -$05 code of the cell under the part (clouds and
                                     *      bodies included) */
    struct Cloud *cloud;            /* -$04 the new cloud */
    int32_t caller_frame;           /* +$00 the caller's A5 (stored, never read) */
};

void SpellCreateCloud(void);
void SpellStrength(void);
int8_t CureDiseaseEffects(void);
void SpellHeal(void);

#endif
