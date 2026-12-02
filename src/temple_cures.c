/* temple_cures.c - module m4a374 ($4A374-$4A61C) of the original program.
 *
 * Cures bought in a temple for the selected character: cure wounds (four
 * strengths), raise dead and neutralize poison.  When the cure is not
 * needed the temple says so and asks whether to go on (TempleRefuse).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define STATUS_ANIMATED     1
#define STATUS_GONE         8
#define SPELL_RAISE_DEAD    0x4b
#define EF_POISON_DAMAGE    0x16    /* the effect removed with the poison */

extern uint8_t *TempleCannotRaiseText;  /* $7345A not a race that can be raised */
extern uint8_t *TempleGoneText;         /* $7345E the character is gone for good */
extern uint8_t *TempleNotDeadText;      /* $73462 the character is not dead */

extern __far char MsgNotPoisoned[];     /* $4A60A */

/*
 * TempleCureWounds   [$4a374]
 * Cure light (1d8), serious (2d8+1) and critical (3d8+3) wounds; strength
 * 4 (heal) also cures blindness and mental enfeeblement, but heals the
 * wounds less 1d4 points (nothing when the 1d4 would overflow; sic).
 */
void TempleCureWounds(int16_t strength)
{
    uint8_t hp;
    Player *pl;

    switch ((uint8_t)strength) {
    case 1:
        hp = (uint8_t)RollDice(1, 8);
        HealPlayer(CurrentPlayer, hp, 0);
        break;
    case 2:
        hp = (uint8_t)(RollDice(2, 8) + 1);
        HealPlayer(CurrentPlayer, hp, 0);
        break;
    case 3:
        hp = (uint8_t)(RollDice(3, 8) + 3);
        HealPlayer(CurrentPlayer, hp, 0);
        break;
    case 4:
        hp = (uint8_t)RollDice(1, 4);
        pl = CurrentPlayer;
        if ((uint16_t)pl->hp + hp > pl->hp_max)
            hp = 0;
        else
            hp = (uint8_t)(pl->hp_max - pl->hp - hp);
        HealPlayer(CurrentPlayer, hp, 0);
        RemoveEffect(CurrentPlayer, EF_BLIND, NULL);
        RemoveEffect(CurrentPlayer, EF_MENTALLY_ENFEEBLED, NULL);
        RecomputeStat(CurrentPlayer, AB_INT);
        RecomputeStat(CurrentPlayer, AB_WIS);
        break;
    }
}

/*
 * TempleRaiseDead   [$4a4b2]
 * Casts raise dead on a dead (or animated) character of a playable race
 * that is not gone; otherwise the temple explains and the money may be
 * spent for nothing.
 */
void TempleRaiseDead(void)
{
    Player *pl = CurrentPlayer;
    int8_t dead = 0, bad_race = 0, gone;
    int8_t go_on = 1;

    if (pl->status == STATUS_DEAD || pl->status == STATUS_ANIMATED)
        dead = 1;
    gone = pl->status == STATUS_GONE;
    if ((int8_t)pl->race < 1)
        bad_race = 1;
    if (!dead || bad_race) {
        if (bad_race)
            go_on = TempleRefuse((int32_t)TempleCannotRaiseText);
        else if (gone)
            go_on = TempleRefuse((int32_t)TempleGoneText);
        else
            go_on = TempleRefuse((int32_t)TempleNotDeadText);
    }
    if (go_on == 1 && dead && !bad_race && !gone) {
        FirstSpellTarget = pl;
        CastingSpell = SPELL_RAISE_DEAD;
        SpellHandlers[SPELL_RAISE_DEAD]();
    }
}

/*
 * TempleNeutralizePoison   [$4a54c]
 */
void TempleNeutralizePoison(void)
{
    uint8_t found[4];
    int8_t poisoned = 0;
    int8_t go_on = 1;

    if (FindEffect(CurrentPlayer, EF_POISONED, found))
        poisoned = 1;
    if (!poisoned)
        go_on = TempleRefuse((int32_t)MsgNotPoisoned);
    if (go_on == 1 && poisoned && FindEffect(CurrentPlayer, EF_POISONED, found)) {
        if (CurrentPlayer->hp == 0)
            CurrentPlayer->hp = 1;
        EffectAddSuppressed = 1;
        RemoveEffect(CurrentPlayer, EF_POISONED, NULL);
        RemoveEffect(CurrentPlayer, EF_POISON_DAMAGE, NULL);
        RemoveEffect(CurrentPlayer, EF_SLOW_POISON, NULL);
        EffectAddSuppressed = 0;
        CurrentPlayer->active = 1;
        CurrentPlayer->status = STATUS_OKAY;
    }
}
