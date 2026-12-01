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
void ComputeRestTime(UBYTE *result)
{
    struct Player *pl;
    UWORD minutes = 0, m;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        m = PlayerMemorizeMinutes(pl);
        if (minutes < m)
            minutes = m;
    }
    RestHours         = minutes / 60;
    RestTensOfMinutes = (minutes % 60) / 10;
    RestMinutes       = minutes % 10;

    *result = (UBYTE)AskStopResting(1);
    SetMem(&RestTimeField, 0xe, 0);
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
    UBYTE *spells = CurrentPlayer->memorized;
    UBYTE i, j, t;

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
    BYTE done;
    UBYTE spell;
    BYTE listed;            /* output of BuildSpellList/ChooseSpell: list not empty */
    UBYTE selected;         /* output of SpellsLeftToMemorize, not used */
    WORD cursor;            /* position in the spell list, kept by ChooseSpell */
    UBYTE i;
    struct SpellInfo *info;

    if (!CanUseMagicHere(MAGIC_MEMORIZE)) {
        if (CurrentPlayer->active)
            PlayerMessage(CurrentPlayer, (UBYTE *)MsgCannotMemorize2, 10, 1);
        return;
    }

    done = 0;
    cursor = -1;
    MenuSelection = 1;
    listed = BuildSpellList(5);
    if (listed) {
        /* spells selected before: keep them or start again */
        spell = ChooseSpell(5, 8, (UBYTE *)&cursor, (LONG)&listed);
        if (spell == 0)
            CancelPendingMemorize(CurrentPlayer);
        else
            done = 1;
    } else {
        ChooseSpell(5, 5, (UBYTE *)&cursor, (LONG)&listed);
        selected = 1;
    }
    cursor = -1;
    DrawMemorizeFrame();

    while (!done) {
        done = !ShowSpellsLeftTable();
        if (done) {
            PlayerMessage(CurrentPlayer, (UBYTE *)MsgCannotMemorize, 10, 1);
            continue;
        }
        spell = ChooseSpell(1, 2, (UBYTE *)&cursor, (LONG)&listed);
        if (spell == 0) {
            done = 1;
            continue;
        }
        info = &SpellTable[spell];
        if ((UBYTE)SpellsLeftToMemorize(info->spell_level, (BYTE)info->spell_class, &selected) > 0 ||
            (info->spell_class == CLASS_MAGIC_USER && (UBYTE)ExtraMageSpells > 0)) {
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
        spell = ChooseSpell(5, 8, (UBYTE *)&cursor, (LONG)&listed);
        if (listed && spell == 0)
            CancelPendingMemorize(CurrentPlayer);
    }
    RedrawScreen();
}
