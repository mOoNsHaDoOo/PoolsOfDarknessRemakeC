/* add_spell_menu_entry.c - module m452EE ($452EE-$45490) of the original program.
 *
 * Builds the spell menu (SpellMenuList) one spell at a time: a header
 * line with the spell level each time the level changes, then the spell's
 * name, marked with an asterisk when it is only selected.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_SELECTED   0x80
#define SPELL_ID_MASK    0x7f

extern struct TextLine *SpellMenuList;   /* $77B7C lines of the spell menu */
extern uint8_t SpellMenuIds[];             /* $77B80 spell of each spell line */
extern char *SpellNames[];               /* $7250A */
/* $72FE6 header line of each spell level, 41 characters each (a table of
 * strings: a struct of 41 bytes would be padded to 42 by SAS/C) */
extern char SpellLevelHeaders[][41];

extern __far char MsgSelectedMark[];     /* $45486 mark of a selected spell */
extern __far char MsgSpellIndent[];      /* $45489 a tab */
extern __far char FmtSpellLine[];        /* $4548B two strings */

/* a new line at the end of the list (after last) */
static struct TextLine *append_line(struct TextLine *last)
{
    PoolAlloc((uint8_t *)&last->next, sizeof(struct TextLine), TextListPool);
    return last->next;
}

/*
 * AddSpellMenuEntry   [$452ee]
 * entry: spell id, | $80 when only selected.
 */
void AddSpellMenuEntry(int16_t entry)
{
    struct TextLine *line = SpellMenuList;
    uint16_t index;                    /* number of the spell among the spell lines */
    uint8_t last_level;               /* level of the last spell in the list */
    uint8_t spell = (uint8_t)entry & SPELL_ID_MASK;

    if (SpellMenuList == NULL) {
        PoolAlloc((uint8_t *)&line, sizeof(struct TextLine), TextListPool);
        SpellMenuList = line;
        last_level = 0;
        index = 0;
    } else {
        index = 1;
        for (; line->next != NULL; line = line->next) {
            if (!line->header)
                index++;
        }
        last_level = SpellTable[SpellMenuIds[index - 1]].spell_level;
        line = append_line(line);
    }
    line->next = NULL;

    if (last_level != SpellTable[spell].spell_level) {
        strcpy(line->text, SpellLevelHeaders[SpellTable[spell].spell_level]);
        line->header = 1;
        line = append_line(line);
        line->next = NULL;
    }
    if ((uint8_t)entry & SPELL_SELECTED)
        strcpy(line->text, MsgSelectedMark);
    else
        strcpy(line->text, MsgSpellIndent);
    strcpy(line->text, (char *)FormatText((int32_t)FmtSpellLine, line->text, SpellNames[spell]));
    line->header = 0;
    SpellMenuIds[index] = spell;
}
