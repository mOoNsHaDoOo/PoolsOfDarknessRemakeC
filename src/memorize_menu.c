/* memorize_menu.c - module m107a4 ($107A4-$10B10) of the original program.
 *
 * The "Memorize" entry of the camp magic menu: the player picks spells from
 * the spell book of the current character; the selected spells are learned
 * while resting (see memorize_spells.c for the time it takes).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80
#define SPELL_ID_MASK    0x7f
#define CLASS_MAGIC_USER 2

extern __far char MsgCannotMemorize[];    /* $10ADA */
extern __far char MsgCannotMemorize2[];   /* $10AF5, same text */

/*
 * ComputeRestTime   [$107a4]
 * Fills the rest time of the camp menu with the time needed by the slowest
 * party member, then lets the player edit it.  *result receives the answer
 * of the menu prompt.
 */
void ComputeRestTime(uint8_t *result)
{
    struct Player *pl;
    uint16_t minutes = 0, m;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        m = PlayerMemorizeMinutes(pl);
        if (minutes < m)
            minutes = m;
    }
    RestHours         = minutes / 60;
    RestTensOfMinutes = (minutes % 60) / 10;
    RestMinutes       = minutes % 10;

    *result = (uint8_t)AskStopResting(1);
    SetMem((uint8_t *)&RestTimeField, sizeof(RestTimeField), 0);
    ShowPositionLine();
}

/*
 * SortMemorizedSpells   [$10832]
 * Sorts the spell list of the current character by spell id, empty entries
 * last (a simple exchange sort over the 141 entries; the selected bit is
 * not part of the key).
 */
void SortMemorizedSpells(void)
{
    uint8_t *spells = CurrentPlayer->memorized;
    uint8_t i, j, t;

    for (i = 0; i < MEMORIZED_SIZE - 1; i++) {
        for (j = i + 1; j < MEMORIZED_SIZE; j++) {
            if (spells[i] == 0 ||
                ((spells[j] & SPELL_ID_MASK) < (spells[i] & SPELL_ID_MASK) && spells[j] != 0)) {
                t = spells[i];
                spells[i] = spells[j];
                spells[j] = t;
            }
        }
    }
}

/*
 * MemorizeMenu   [$108f4]
 * First shows the spells already selected (the player can keep or clear
 * them), then lets the player add spells from the spell book while there
 * are free slots: a new spell is stored with the "selected" bit, to be
 * learned while resting.  Leaving the book with spells selected offers the
 * selection again.
 */
void MemorizeMenu(void)
{
    int8_t done;
    uint8_t spell;
    int8_t listed;            /* output of BuildSpellList/ChooseSpell: list not empty */
    uint8_t selected;         /* output of SpellsLeftToMemorize, not used */
    int16_t cursor;            /* position in the spell list, kept by ChooseSpell */
    uint8_t i;
    struct SpellInfo *info;

    if (!CanUseMagicHere(MAGIC_MEMORIZE)) {
        if (CurrentPlayer->active)
            PlayerMessage(CurrentPlayer, (uint8_t *)MsgCannotMemorize2, 10, 1);
        return;
    }

    done = 0;
    cursor = -1;
    MenuSelection = 1;
    listed = BuildSpellList(5);
    if (listed) {
        /* spells selected before: keep them or start again */
        spell = ChooseSpell(5, 8, (uint8_t *)&cursor, (int32_t)&listed);
        if (spell == 0)
            CancelPendingMemorize(CurrentPlayer);
        else
            done = 1;
    } else {
        ChooseSpell(5, 5, (uint8_t *)&cursor, (int32_t)&listed);
        selected = 1;
    }
    cursor = -1;
    DrawMemorizeFrame();

    while (!done) {
        done = !ShowSpellsLeftTable();
        if (done) {
            PlayerMessage(CurrentPlayer, (uint8_t *)MsgCannotMemorize, 10, 1);
            continue;
        }
        spell = ChooseSpell(1, 2, (uint8_t *)&cursor, (int32_t)&listed);
        if (spell == 0) {
            done = 1;
            continue;
        }
        info = &SpellTable[spell];
        if ((uint8_t)SpellsLeftToMemorize(info->spell_level, (int8_t)info->spell_class, &selected) > 0 ||
            (info->spell_class == CLASS_MAGIC_USER && (uint8_t)ExtraMageSpells > 0)) {
            SpellListFlag = 0;
            for (i = 0; CurrentPlayer->memorized[i] != 0; i++)
                ;
            CurrentPlayer->memorized[i] = spell + SPELL_SELECTED;
            SortMemorizedSpells();
        }
    }

    if (cursor != -1) {
        /* the spells just selected: confirm them or clear them */
        cursor = -1;
        spell = ChooseSpell(5, 8, (uint8_t *)&cursor, (int32_t)&listed);
        if (listed && spell == 0)
            CancelPendingMemorize(CurrentPlayer);
    }
    RedrawScreen();
}
