/* insert_spell_entry.c - module m45490 ($45490-$45728) of the original program.
 *
 * Builds a sorted spell menu (SpellMenuList): spells by level, the same
 * spell only once with the number of copies after its name.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_SELECTED   0x80
#define SPELL_ID_MASK    0x7f
#define MAX_LINES        0x8d   /* SpellListCounts entries shifted */
#define MAX_IDS          0x87   /* SpellMenuIds entries shifted */

extern struct TextLine *SpellMenuList;   /* $77B7C lines of the spell menu */
extern uint8_t SpellMenuIds[];             /* $77B80 spell of each line */
extern uint8_t SpellListCounts[];          /* $77CE0 copies of the spell of each line */
extern char *SpellNames[];               /* $7250A */

extern __far char MsgSelectedMark2[];    /* $45716 mark of a selected spell */
extern __far char MsgSpellIndent2[];     /* $45719 a tab */
extern __far char FmtSpellLine2[];       /* $4571B two strings */
extern __far char FmtSpellCount[];       /* $45720 name and (count) */

/* a new line, linked into the list just before line */
static struct TextLine *insert_line_before(struct TextLine *line)
{
    struct TextLine *prev, *added;

    prev = SpellMenuList;
    if (prev == line) {
        PoolAlloc((uint8_t *)&added, sizeof(struct TextLine), TextListPool);
        added->next = line;
        SpellMenuList = added;
    } else {
        while (prev->next != line)
            prev = prev->next;
        PoolAlloc((uint8_t *)&added, sizeof(struct TextLine), TextListPool);
        added->next = prev->next;
        prev->next = added;
    }
    return added;
}

/*
 * InsertSpellEntry   [$45490]
 * entry: spell id, | $80 when only selected.  The spell goes before the
 * first one of a higher level; a spell already listed gets its count
 * raised.
 */
void InsertSpellEntry(int16_t entry)
{
    struct TextLine *line = SpellMenuList;
    uint8_t spell = (uint8_t)entry & SPELL_ID_MASK;
    uint8_t level = SpellTable[spell].spell_level;
    uint16_t index, i;
    uint8_t carry, next;
    int8_t found = 0;

    if (SpellMenuList == NULL) {
        ClearMem((int32_t)SpellListCounts, 0x97);
        PoolAlloc((uint8_t *)&line, sizeof(struct TextLine), TextListPool);
        line->next = NULL;
        SpellMenuList = line;
        index = 0;
        SpellListCounts[index] = 1;
    } else {
        /* the place of the spell: index counts every line passed */
        index = 0;
        while (line != NULL && !found) {
            if (!line->header &&
                (level < SpellTable[SpellMenuIds[index]].spell_level ||
                 SpellMenuIds[index] == spell)) {
                found = 1;
            } else {
                index++;
                line = line->next;
            }
        }
        if (SpellMenuIds[index] == spell) {
            SpellListCounts[index]++;
        } else {
            line = insert_line_before(line);
            carry = 1;
            for (i = index; i < MAX_LINES; i++) {
                next = SpellListCounts[i];
                SpellListCounts[i] = carry;
                carry = next;
            }
        }
    }

    if ((uint8_t)entry & SPELL_SELECTED)
        strcpy(line->text, MsgSelectedMark2);
    else
        strcpy(line->text, MsgSpellIndent2);
    strcpy(line->text, (char *)FormatText((int32_t)FmtSpellLine2, line->text, SpellNames[spell]));
    line->header = 0;
    if (SpellListCounts[index] > 1)
        strcpy(line->text, (char *)FormatText((int32_t)FmtSpellCount, line->text,
                                              ByteToText(SpellListCounts[index])));

    if (SpellMenuIds[index] != spell) {
        carry = SpellMenuIds[index];
        SpellMenuIds[index] = spell;
        for (i = index + 1; i < MAX_IDS; i++) {
            next = SpellMenuIds[i];
            SpellMenuIds[i] = carry;
            carry = next;
        }
    }
}
