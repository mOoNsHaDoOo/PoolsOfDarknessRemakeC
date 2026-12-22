/* delete_character.c - module m283de ($283DE-$28604) of the original program.
 *
 * The delete command of the party menu: a saved character file is
 * deleted from the save disk after two confirmations.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern char *DeleteTitleText;     /* $7336E title of the delete menu */
extern char *DeleteMenuText;     /* $73526 its entries */

extern __far char FmtInParty2[];        /* $285DC "* %s" */
extern __far char FmtDeleteForever[];   /* $285E1 */
extern __far char MsgDeleteSure[];      /* $285F5 */

enum { DELETE_CHOSEN, DELETE_EXIT };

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
    PoolFree(line, TEXT_LINE_SIZE, TextListPool);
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
        uint8_t pad;              /* never used */
        uint8_t redraw;           /* ListMenu: draw the list again */
        int16_t selected;          /* ListMenu: line chosen */
        uint8_t pad2;             /* never used */
        char question[41];        /* the first question (FmtDeleteForever) */
        struct TextLine *line;  /* ListMenu: the line chosen */
        struct TextLine *files; /* file names, one per line */
        struct TextLine *names; /* the list shown */
    } f;

    ClearTextArea(1, 1, BOX_RIGHT, 0x16);
    CharacterSource = 1;
    ListCharacterFiles(&f.names, &f.files, 1);
    if (f.names == NULL)
        return;
    f.line = f.names;
    f.selected = 0;
    for (f.line = f.names; f.line != NULL; f.line = f.line->next) {
        if (IsNameInParty(f.line->text))
            strcpy(f.line->text, FormatText(FmtInParty2, f.line->text));
    }

    do {
        f.redraw = 1;
        MenuInitEntries(1);
        choice = ListMenu(DeleteTitleText, DeleteMenuText, 1, 2, BOX_RIGHT, 0x16,
                          f.names, 1, 0,
                          &f.redraw, &f.selected, &f.line);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = DELETE_EXIT;
        if (choice != DELETE_CHOSEN)
            continue;
        strcpy(f.question, FormatText(FmtDeleteForever,
                   f.line->text + (f.line->text[0] == MARK_IN_PARTY ? 2 : 0)));
        /* (the original pushes one more word, 0, that AskYesNo ignores) */
        if (!AskYesNo(f.question) || !AskYesNo(MsgDeleteSure))
            continue;
        file = MenuEntryAt(f.selected, f.files);
        TryLoadFile(DISK_SAVE, file->text, FILE_DELETE, NULL);
        remove_line(&f.names, f.line);
        remove_line(&f.files, file);
    } while (choice != DELETE_EXIT && f.names != NULL);
    FreeMenuPair(f.names, f.files);
}
