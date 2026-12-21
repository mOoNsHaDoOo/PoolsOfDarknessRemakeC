/* encumbrance.c - module m3b3b8 ($3B3B8-$3B63E) of the original program.
 *
 * The end of the character modify screen (drawing a field, forgetting the
 * magic-user spells) and the weight of the coins a character carries:
 * every coin counts one unit of encumbrance, and a character can carry
 * 1500 units plus what his strength allows.  Money that does not fit goes
 * to the party's pool.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgOverloadedToPool[]; /* $3B616 */

#define BASE_CARRY   1500               /* encumbrance anyone can carry */

/*
 * DrawModifyField   [$3b3b8]
 * Draws a field of the modify screen, highlighted or not: an ability
 * score, the name (on a blanked line when highlighted) or the hit points.
 */
void DrawModifyField(int16_t highlight, int16_t field)
{
    int8_t hl = (int8_t)highlight;
    int8_t fld = (int8_t)field;

    switch ((uint8_t)field) {
    case FIELD_STR: case FIELD_INT: case FIELD_WIS: case FIELD_DEX: case FIELD_CON: case FIELD_CHA:
        PrintAbilityScore(fld, hl);
        break;
    case FIELD_NAME:
        if (hl) {
            PrintSpacesAt(1, 1, 0, 16);
            PrintAt(1, 1, COLOUR_WHITE, 0, CurrentPlayer->name);
        } else {
            PrintAt(1, 1, COLOUR_NORMAL, 0, CurrentPlayer->name);
        }
        break;
    case FIELD_HP:
        PrintHitPoints(CurrentPlayer, 0x1f, 3, hl, 0);
        break;
    }
}

/*
 * ForgetMageSpells   [$3b484]
 * Meant to clear the magic-user spells from the list of known spells (a
 * character who is no longer a magic-user after the changes).  Spell n is
 * bit (n-1) % 8 of known_spells[(n-1) / 8], but the original clears bit
 * n % 8 of byte n / 8, i.e. spell n + 1 (sic).
 */
void ForgetMageSpells(void)
{
    uint8_t spell;

    for (spell = 1; spell <= LAST_SPELL_ID; spell++) {
        if (SpellTable[spell].spell_class == SPELLS_MAGE)
#ifdef POD_FIX_BUGS
            /* fixed: spell n is bit (n-1), as where it is learned */
            CurrentPlayer->known_spells[(spell - 1) / 8] &= ~BitMasks[(spell - 1) % 8];
#else
            CurrentPlayer->known_spells[spell / 8] &= ~BitMasks[spell % 8];   /* sic */
#endif
    }
}

/*
 * WouldBeOverloaded   [$3b4f8]
 * True when amount more coins would exceed what the character can carry;
 * *room receives how many still fit (0 when they all fit, sic: the caller
 * uses it only when the answer is true).
 */
int8_t WouldBeOverloaded(struct Player *pl, int32_t amount, uint32_t *room)
{
    uint16_t limit = MaxEncumbrance(pl);
    int8_t overloaded;

    if ((int32_t)pl->encumbrance + amount > (int32_t)limit) {
        overloaded = 1;
        if (pl->encumbrance > limit)
            *room = 0;
        else
            *room = (uint16_t)(limit - pl->encumbrance);
    } else {
        overloaded = 0;
        *room = 0;
    }
    return overloaded;
}

/*
 * MaxEncumbrance   [$3b548]
 * The weight the character can carry: the base load plus the allowance
 * for his strength.
 */
int16_t MaxEncumbrance(struct Player *pl)
{
    return StrengthWeightAllowance(pl) + BASE_CARRY;
}

/*
 * SubtractEncumbrance   [$3b564]
 * Takes amount from the character's carried weight.
 */
void SubtractEncumbrance(struct Player *pl, int16_t amount)
{
    pl->encumbrance -= amount;
}

/*
 * AddEncumbrance   [$3b57e]
 * Adds amount to the character's carried weight.
 */
void AddEncumbrance(struct Player *pl, int16_t amount)
{
    pl->encumbrance += amount;
}

/*
 * AddPlatinum   [$3b598]
 * Gives platinum coins to the current character; what he cannot carry
 * goes to the pool.
 */
void AddPlatinum(int16_t amount)
{
    uint32_t room;

    if (!WouldBeOverloaded(CurrentPlayer, (uint16_t)amount, &room)) {
        CurrentPlayer->platinum += amount;
        AddEncumbrance(CurrentPlayer, amount);
    } else {
        ShowStatus(MsgOverloadedToPool);
        CurrentPlayer->platinum += (uint16_t)room;
        AddEncumbrance(CurrentPlayer, (int16_t)room);
        PooledMoney[COIN_PLATINUM] += (uint16_t)amount - room;
    }
}
