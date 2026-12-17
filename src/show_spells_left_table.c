/* show_spells_left_table.c - module m105ac ($105AC-$107A4) of the original
 * program.
 *
 * The table shown by the memorize menu: for each spell class the character
 * can use, how many spells of each level (1..9) can still be selected.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define SPELL_CLASSES 3         /* cleric, druid, magic-user */
#define LEVELS   9

extern __far char LabelClericSpells[];   /* $1077A */
extern __far char LabelDruidSpells[];    /* $10787 */
extern __far char LabelMageSpells[];     /* $10794 */
extern __far char FmtNumber[];           /* $107A1 "%d" */

/*
 * ShowSpellsLeftTable   [$105ac]
 * Prints one row per spell class the current character has spells in,
 * with the free slots of every level (levels without slots stay empty).
 * Returns non zero when the character has spell slots at all (then the
 * table is drawn).  ExtraMageSpells is reset first.
 */
int8_t ShowSpellsLeftTable(void)
{
    int8_t uses_class[SPELL_CLASSES];
    int8_t slots_left[LEVELS][SPELL_CLASSES]; /* -1: no slots at that level */
    uint16_t selected;             /* a byte output (not used), given a word so that
                                    * nothing shares it: the differential test
                                    * writes a word at &selected, hence the cast */
    char label[41];
    int8_t any = 0;
    int8_t cls;
    uint8_t lvl, row, column;
    int8_t slots;

    ExtraMageSpells = 0;
    for (cls = 0; cls < SPELL_CLASSES; cls++) {
        uses_class[cls] = 0;
        for (lvl = 1; lvl <= LEVELS; lvl++) {
            slots_left[lvl - 1][cls] = SpellsLeftToMemorize(lvl, cls, (uint8_t *)&selected);
            if (CurrentPlayer->spells_per_level[SLOTS(cls, lvl)] == 0) {
                slots_left[lvl - 1][cls] = -1;
            } else {
                uses_class[cls] = 1;
                any = 1;
            }
        }
    }
    if (!any)
        return 0;

    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
    row = 1;
    for (cls = 0; cls < SPELL_CLASSES; cls++) {
        if (!uses_class[cls])
            continue;
        switch (cls) {
        case SPELLS_CLERIC: strcpy(label, LabelClericSpells); break;
        case SPELLS_DRUID:  strcpy(label, LabelDruidSpells);  break;
        case SPELLS_MAGE:   strcpy(label, LabelMageSpells);   break;
        }
        PrintAt(1, row + 0x11, COLOUR_NORMAL, 0, label);
        column = 13;
        for (lvl = 1; lvl <= LEVELS; lvl++) {
            slots = slots_left[lvl - 1][cls];
            if (slots >= 0)
                PrintAt(column + 1, row + 0x11, COLOUR_NORMAL, 0, FmtNumber, (int16_t)slots);
            column += 3;
        }
        row++;
    }
    return any;
}
