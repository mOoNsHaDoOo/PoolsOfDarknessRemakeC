/* effect_events.h - module m21c48 ($21C48-$22CEE): random scroll, character
 * variables written by the scripts, knock-out, removing effects, magic
 * resistance, events that call the effect handlers.
 * Hand-written interface of src/effect_events.c.
 * Effects are passed as Player* (as by the generated callers): they are
 * Effect*.  target of the events is the address of a Player*. */
#ifndef POD_EFFECT_EVENTS_H
#define POD_EFFECT_EVENTS_H

#include "pod_shared.h"

/* TriggerEvent */
#define EVENT_ATTACKED       9      /* the target is attacked */
#define EVENT_ROUND_ATTACKS  0x12   /* attacks of the round computed */

/* locals of CheckCombatantInCloud, laid out as in the original frame */
struct CloudCheckFrame {
    uint8_t pad;
    uint8_t cloud;                  /* -$0B */
    Effect *nausea;                 /* -$0A */
    Effect *helpless;               /* -$06 */
    uint8_t x, y;                   /* -$02, -$01 */
};

void MakeRandomScroll(struct ItemRecord *item);
void EclWriteCharVar(int16_t var, int16_t value);
void KnockOut(Player *pl, int16_t status, char *message);
void RemoveEffect(Player *pl, int16_t type, struct Effect *effect);
void CheckMagicResistance(Player *pl);
void EffectEventCheck(Player **target, int16_t type);
void CallEffectHandler(int16_t type, Player *pl, struct Effect *effect, int16_t removing);
void TriggerEvent(int16_t event, Player **target);
void CheckCombatantInCloud(Player *pl, int16_t save_allowed, int16_t no_stinking);

#endif
