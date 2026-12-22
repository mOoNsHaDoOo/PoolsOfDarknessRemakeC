/* effect_events.h - module m21c48 ($21C48-$22CEE): random scroll, character
 * variables written by the scripts, knock-out, removing effects, magic
 * resistance, events that call the effect handlers.
 * Hand-written interface of src/effect_events.c.
 * The target of the events is the address of a Player* (Player **). */
#ifndef POD_EFFECT_EVENTS_H
#define POD_EFFECT_EVENTS_H

#include "pod_shared.h"

/* events of TriggerEvent: what happens to the character *target; the
 * effects that react to it may change the globals named */
#define EVENT_ATTACK_DECLARED   0   /* he attacks turn->target (no effect reacts) */
#define EVENT_TARGET_CHOSEN     1   /* CurrentPlayer chooses him as target (AttackForbidden) */
#define EVENT_HIT_1             2   /* his first attack hit and did damage */
#define EVENT_HIT_2             3   /* ... his second attack */
#define EVENT_DAMAGE_ROLLED     4   /* he rolled the damage of an attack (DamageAmount) */
#define EVENT_DAMAGE_RECEIVED   5   /* an attack's damage reaches him: mirror images, ... */
#define EVENT_DAMAGE            6   /* he takes damage (DamageAmount): resistances, immunities */
#define EVENT_CAN_ACT           7   /* his combat turn comes: held, asleep, stunned (initiative) */
#define EVENT_PLACED            8   /* placed on the combat map */
#define EVENT_SPELL_REACHES     9   /* a spell reaches him: magic resistance, globes, immunities
                                     * (IncomingEffect, DamageAmount) */
#define EVENT_TO_HIT           10   /* he makes a to-hit roll (HitRollValue) */
#define EVENT_ARMOR_CLASS      11   /* he is about to be attacked: his armour class */
#define EVENT_SAVING_THROW     12   /* he makes a saving throw (SaveRollValue) */
#define EVENT_KNOCKED_OUT      13   /* he went down (no effect reacts) */
#define EVENT_AI_TURN          14   /* an automatic turn starts: breath weapons, ... */
#define EVENT_TURN_BEGUN       15   /* his turn begins: charm, silence, nausea */
#define EVENT_TO_HIT_AGAINST   16   /* a to-hit roll is made against him (HitRollValue) */
#define EVENT_MORALE           17   /* a morale check is made (MoraleValue) */
#define EVENT_ROUND_ATTACKS    18   /* his attacks of the round are counted (RoundAttacks) */
#define EVENT_ROUND_END        19   /* the combat round ends */
#define EVENT_DAMAGE_NOT_SAVED 20   /* he takes damage he did not save against: fire shields */
#define EVENT_NO_SPELL         21   /* his turn begins with no spell prepared: confusion */
#define EVENT_COMBAT_START     24   /* the combat starts */

/* locals of CheckCombatantInCloud, laid out as in the original frame */
struct CloudCheckFrame {
    uint8_t pad;                    /* -$0C never used */
    uint8_t cloud;                  /* -$0B cloud code under the combatant (ProbeCombatStep's
                                     *       special cell; 0: none) */
    Effect *nausea;                 /* -$0A nausea effect found by FindEffect (only tested) */
    Effect *helpless;               /* -$06 helplessness effect found by FindEffect; also
                                     *       given to the nausea handler (sic), maybe unset */
    uint8_t occupant;               /* -$02 ProbeCombatStep: combatant in the cell (never read) */
    uint8_t terrain;                /* -$01 ProbeCombatStep: terrain code (never read) */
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
