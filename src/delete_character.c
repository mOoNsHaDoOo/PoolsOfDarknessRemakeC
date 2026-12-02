/* delete_character.c - module m283de ($283DE-$28604) of the original program.
 *
 * "Delete Character" of the party menu: a saved character file is
 * deleted from the save disk after two confirmations.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern uint8_t CharacterSource;   /* $77934 where characters are listed from */
extern uint8_t *DeleteTitleText;  /* $7336E "delete a character:" */
extern uint8_t *DeleteMenuText;  /* $73526 its entries */
/* functions called with other arguments than their generated prototypes
 * show */
typedef int8_t (*AskYesNoFn)(uint8_t *question, int16_t flag);
#define ASK_YES_NO(q, flag)  (((AskYesNoFn)AskYesNo)((uint8_t *)(q), (flag)))
typedef void (*FreeMenuPairFn)(struct TextLine *names, struct TextLine *files);

extern __far char FmtInParty2[];        /* $285DC "* %s" */
extern __far char FmtDeleteForever[];   /* $285E1 */
extern __far char MsgDeleteSure[];      /* $285F5 */

enum { DELETE_CHOSEN, DELETE_EXIT };

#define GROUP_SAVE_DISK     0x53
#define FILE_DELETE         3           /* TryLoadFile: delete the file */
#define TEXT_LINE_SIZE      0x2e
#define MARK_IN_PARTY       '*'

/* takes a line out of a list and frees it */
static void remove_line(struct TextLine **list, struct TextLine *line)
{
    struct TextLine *prev;

    if (*list == line) {
        *list = (*list)->next;
    } else {
        for (prev = *list; prev->next != line; prev = prev->next)
            ;
        prev->next = prev->next->next;
    }
    PoolFree((int32_t)line, TEXT_LINE_SIZE, TextListPool);
}

/*
 * DeleteCharacterMenu   [$283de]
 * The characters in the party are marked with "*" (and may be deleted
 * too: the mark is skipped in the question).
 * The locals the original passes by address are kept in one record laid
 * out as its stack frame.
 */
void DeleteCharacterMenu(void)
{
    int8_t choice;
    struct TextLine *file;
    struct {
        uint8_t pad;
        uint8_t redraw;           /* ListMenu: draw the list again */
        int16_t selected;          /* ListMenu: line chosen */
        uint8_t pad2;
        char question[41];
        struct TextLine *line;  /* ListMenu: the line chosen */
        struct TextLine *files; /* file names, one per line */
        struct TextLine *names; /* the list shown */
    } v;

    ClearTextArea(1, 1, 0x26, 0x16);
    CharacterSource = 1;
    ListCharacterFiles((uint8_t *)&v.names, (uint8_t *)&v.files, 1);
    if (v.names == NULL)
        return;
    v.line = v.names;
    v.selected = 0;
    for (v.line = v.names; v.line != NULL; v.line = v.line->next) {
        if (IsNameInParty(v.line->text))
            strcpy(v.line->text, (char *)FormatText((int32_t)FmtInParty2, v.line));
    }

    do {
        v.redraw = 1;
        MenuInitEntries(1);
        choice = ListMenu((int32_t)DeleteTitleText, (int32_t)DeleteMenuText, 1, 2, 0x26, 0x16,
                          (struct Player *)v.names, 1, 0,
                          &v.redraw, (uint8_t *)&v.selected, (uint8_t *)&v.line);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = DELETE_EXIT;
        if (choice != DELETE_CHOSEN)
            continue;
        strcpy(v.question, (char *)FormatText((int32_t)FmtDeleteForever,
                   v.line->text + (v.line->text[0] == MARK_IN_PARTY ? 2 : 0)));
        if (!ASK_YES_NO(v.question, 0) || !ASK_YES_NO(MsgDeleteSure, 0))
            continue;
        file = (struct TextLine *)MenuEntryAt(v.selected, (uint8_t *)v.files);
        TryLoadFile(GROUP_SAVE_DISK, (int32_t)file, FILE_DELETE, NULL);
        remove_line(&v.names, v.line);
        remove_line(&v.files, file);
    } while (choice != DELETE_EXIT && v.names != NULL);
    ((FreeMenuPairFn)FreeMenuPair)(v.names, v.files);
}
