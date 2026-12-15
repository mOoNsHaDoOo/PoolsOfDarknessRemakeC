/* party_spell_effects.c - module m10eb0 ($10EB0-$1120A) of the original
 * program.
 *
 * The "Spells" entry of the camp: a scrollable list with every party member
 * and the spell effects on him (blessed, hasted, invisible, ...).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char FmtIndentedString[];   /* $111F2 " %s" */
extern __far char MsgNoSpellEffects[];   /* $111F6 */
extern __far char TextBlankLine[];       /* $1120A " " */

/*
 * AddTextListLine   [$10eb0]
 * Appends a line to a text list: *last points to the last line, a new one
 * is taken from TextListPool, linked after it and becomes the last.
 * 'header' marks a heading line.
 */
void AddTextListLine(int16_t header, char *text, TextLine **last)
{
    TextLine **tail = last;

    PoolAlloc(&(*tail)->next, sizeof(TextLine), TextListPool);
    *tail = (*tail)->next;
    (*tail)->next = NULL;
    strcpy((*tail)->text, text);
    (*tail)->header = (uint8_t)header;
}

/* the effects that are shown in the list (the others are internal) */
static int8_t is_listed_effect(uint8_t type)
{
    switch (type) {
    case EF_BLESSED: case EF_CURSED: case EF_DISPELLING_EVIL: case EF_DETECTING_MAGIC:
    case EF_IMMUNE_TO_ELECTRICITY: case EF_PROTECTED_FROM_EVIL: case EF_PROTECTED_FROM_GOOD:
    case EF_RESISTANT_TO_COLD: case EF_ENLARGED: case EF_BARKSKIN: case EF_FRIENDLY:
    case EF_SLOW_POISON: case EF_READING_MAGIC: case EF_SHIELDED: case EF_ABLE_TO_FIND_TRAPS:
    case EF_FIRE_RESISTANT_SPELL: case EF_SILENCED: case EF_CARRIES_SPIRITUAL_HAMMER:
    case EF_SEES_INVISIBLE: case EF_INVISIBLE_SPELL: case EF_DUPLICATED: case EF_WEAKENED:
    case EF_DISPEL_EVIL_HIT: case EF_BLIND: case EF_DISEASED: case EF_CONFUSED: case EF_ACCURSED:
    case EF_BLINKING: case EF_STRENGTHENED: case EF_HASTENED:
    case EF_PROTECTED_FROM_NORMAL_MISSILES: case EF_SLOWED: case EF_PROTECTED_FROM_EVIL_10FT:
    case EF_PROTECTED_FROM_GOOD_10FT: case EF_AFFECTED_BY_PRAYER: case EF_FIRE_SHIELD_HOT_FLAMES:
    case EF_FIRE_SHIELD_COLD_FLAMES: case EF_POISONED: case EF_INVISIBLE_RING:
    case EF_WITHIN_GLOBE_OF_INVULNERABILITY: case EF_FIRE_RESISTANT_RING: case EF_REGENERATION:
    case EF_IN_MINOR_GLOBE_OF_INVULNERABILITY: case EF_MENTALLY_ENFEEBLED:
    case EF_INVISIBLE_TO_ANIMALS: case EF_MAGICALLY_HIGHLIGHTED: case EF_WEARING_MAGICAL_BOOTS:
    case EF_SLAYER_WEAPON: case EF_CARRYING_MAGICAL_STONE: case EF_WEARING_MAGICAL_CLOAK: case EF_IMMUNE_TO_FEAR:
    case EF_IMMUNE_TO_FIRE: case EF_IMMUNE_TO_COLD: case EF_VORPAL_WEAPON: case EF_RESIST_FIRE_DRUID:
    case EF_FIRE_TOUCH: case EF_IRON_SKIN: case EF_SHIELDED_BY_MIND_BLANK: case EF_GAZE_IMMUNE:
        return 1;
    }
    return 0;
}

/*
 * ShowPartySpellEffects   [$10ef6]
 * Builds the list (name of each member, then one line per listed effect,
 * or a line saying there are none, then a blank line) and shows it in a
 * list menu until the player leaves it.
 */
void ShowPartySpellEffects(void)
{
    TextLine *first, *last;
    struct Player *pl;
    struct Effect *ef;
    char name[41];
    uint8_t count;
    int8_t redraw_flag;
    int16_t cursor;

    PoolAlloc(&first, sizeof(TextLine), TextListPool);
    last = first;
    last->header = 1;
    last->next = NULL;
    strcpy(last->text, PartyList->name);

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        count = 0;
        if (pl != PartyList)
            AddTextListLine(1, pl->name, &last);
        for (ef = pl->effects; ef != NULL; ef = ef->next) {
            if (!is_listed_effect(ef->type))
                continue;
            strcpy(name, EffectNames[ef->type]);
            count++;
            AddTextListLine(0, FormatText(FmtIndentedString, name), &last);
        }
        if (count == 0)
            AddTextListLine(0, MsgNoSpellEffects, &last);
        AddTextListLine(0, TextBlankLine, &last);
    }

    redraw_flag = 1;
    cursor = 0;
    DrawPlainFrame();
    MenuInitEntries(1);
    ListMenu(EmptyTextPtr, ExitTextPtr, 1, 4, 0x26, 0x16, first, 1, -1,
             &redraw_flag, &cursor, &last);
    MenuFree(&first);
    RedrawScreen();
}
