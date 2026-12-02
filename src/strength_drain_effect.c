/* strength_drain_effect.c - module m24c8a ($24C8A-$24DA8) of the original program.
 *
 * The weapon a creature attacks with; effect handlers (see
 * snakes_effect.c) of protection from normal missiles, slow, strength
 * drain.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t MovementRate;      /* $7791C movement of the creature this round */
extern uint8_t  RoundAttacks;  /* $76ACD attacks of the creature this round */
extern __far char MsgIsWeakened[];      /* $24D9C */

#define EF_STRENGTH_DRAIN_TICK  0x2b    /* the drain comes back as this effect */
#define DRAIN_PERIOD            60      /* duration of each step */
#define DRAIN_MIN_STRENGTH      3

/*
 * CurrentWeaponItem   [$24c8a]
 * The item the creature attacks with: the ammunition of its readied
 * missile weapon, if it has some, else the readied weapon (NULL: none).
 */
struct Item *CurrentWeaponItem(struct Player *pl)
{
    struct Item *weapon = NULL;

    if (pl->readied[0] != NULL) {
        if (!GetAmmunition(pl, (uint8_t *)&weapon) || weapon == NULL)
            weapon = pl->readied[0];
    }
    return weapon;
}

/*
 * ProtNormalMissilesEffect   [$24ccc]
 * Missiles without a magic bonus are always avoided (at a distance).
 */
void ProtNormalMissilesEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (CurrentWeaponItem(CurrentPlayer) != NULL && CurrentWeaponItem(CurrentPlayer)->bonus == 0)
        AvoidMissile(pl, 100);
}

/*
 * SlowEffect   [$24d00]
 * Halves movement and attacks.
 */
void SlowEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    MovementRate = (int16_t)MovementRate / 2;
    RoundAttacks = (int16_t)RoundAttacks / 2;
}

/*
 * StrengthDrainEffect   [$24d2a]
 * Called when a step of the drain runs out: the drain goes on (unless
 * effects are being removed quietly) and takes a point of strength; with
 * strength 3 the creature becomes helpless instead.
 */
void StrengthDrainEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!AddEffectUnlessSuppressed(pl, EF_STRENGTH_DRAIN_TICK, ef->param, DRAIN_PERIOD))
        return;
    if (pl->ability[AB_STR].current > DRAIN_MIN_STRENGTH) {
        PlayerMessage(pl, (uint8_t *)MsgIsWeakened, 10, 1);
        pl->ability[AB_STR].current--;
    } else {
        /* helpless for good, not removed through the handler */
        AddEffect(pl, EF_HELPLESS, 0, 0xff, 0);
    }
}
