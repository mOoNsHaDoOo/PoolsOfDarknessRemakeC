/* dispel_evil_effect.c - module m247b8 ($247B8-$24876) of the original program.
 *
 * Effect handler of dispel evil (see snakes_effect.c).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct Player *ActionTarget;     /* $77918 target of the current action */

extern __far char MsgIsDispelled[];        /* $24854 */
extern __far char MsgResistsDispelEvil[];  /* $24861 */

#define STATUS_GONE         8       /* Player.status: sent away */
#define CREATURE_EVIL       0x01    /* creature_flags */
#define SAVE_VS_SPELL       4       /* kind of saving throw */
#define EF_DISPEL_EVIL_HIT  0x20

/*
 * DispelEvilEffect   [$247b8]
 * When the cleric hits his target: an evil creature that fails its
 * saving throw against spells is sent away, and the spell ends.
 */
void DispelEvilEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    int8_t failed;

    if (pl->turn == NULL)
        return;
    if ((uint8_t)removing)
        return;
    ActionTarget = pl->turn->target;
    failed = !SavingThrow(ActionTarget, SAVE_VS_SPELL, 0);
    if (failed & (ActionTarget->creature_flags & CREATURE_EVIL)) {
        KnockOut(ActionTarget, STATUS_GONE, (int32_t)MsgIsDispelled);
        RemoveEffect(pl, EF_DISPELLING_EVIL, NULL);
        RemoveEffect(pl, EF_DISPEL_EVIL_HIT, NULL);
    } else {
        PlayerMessage(ActionTarget, (uint8_t *)MsgResistsDispelEvil, 10, 1);
    }
}
