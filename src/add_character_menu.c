/* add_character_menu.c - module m280e0 ($280E0-$283DE) of the original program.
 *
 * The add entry of the party menu: the saved characters (of Pools of
 * Darkness or imported from Secret of the Silver Blades) are listed, the
 * ones already in the party marked with "*", and the chosen one joins.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern char *AskSourceText;  /* $73366 question: where the character comes from */
extern char *AddTitleText;  /* $7336A title of the list of characters to add */
extern char *AddMenuText;  /* $73522 its entries */

extern __far char FmtInParty[];         /* $283BA "* %s" */
extern __far char FmtAdded[];           /* $283BF "* %s" */
extern __far char MsgTooManyRangers[];  /* $283C4 */

enum { SOURCE_POOLS, SOURCE_SECRET, SOURCE_EXIT };
enum { ADD_CHOSEN, ADD_EXIT };

#define MAX_RANGERS         3

/*
 * IsNameInParty   [$280e0]
 * A party member has this name (case not considered).
 */
int8_t IsNameInParty(char *name)
{
    struct Player *pl;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (StringsEqualNoCase(pl->name, name))
            return 1;
    }
    return 0;
}

/*
 * AddCharacterMenu   [$28112]
 * Characters are added until exit, six player characters or a full
 * party.  NPCs may join while the party has fewer than 8; no more than 3
 * rangers.
 * The count of player characters is set only when one is chosen: the
 * first test of the loop reads what the register D2 held before (sic,
 * read here with getreg).
 * The chosen line is marked "* " before the checks, and the mark stays
 * when the character is refused (a fourth ranger, an NPC with a full
 * party; sic): the list shows him as a member and he cannot be chosen
 * again.  Champions and Death Knights of Krynn take the mark away.  A
 * refused character frees only his record, not his items and effects
 * (as in the Krynn games).  The test that the loaded character is not
 * already in the party compares the new record with the members (never
 * equal; the Krynn games compare the names): the mark of the members
 * keeps them from being chosen instead.
 * The locals the original passes by address are kept in one record laid
 * out as its stack frame.
 */
void AddCharacterMenu(void)
{
    uint8_t players = (uint8_t)__builtin_getreg(REG_D2);    /* see above */
    uint8_t rangers;
    int8_t choice;
    char *file;
    struct Player *member;
    struct {
        uint8_t pad;              /* never used */
        uint8_t redraw;           /* ListMenu: draw the list again */
        int16_t selected;          /* ListMenu: line chosen */
        struct Player *pl;      /* the character being added */
        struct TextLine *line;  /* ListMenu: the line chosen */
        struct TextLine *files; /* file names, one per line */
        struct TextLine *names; /* the list shown */
    } f;

    ClearTextArea(1, 1, BOX_RIGHT, 0x16);
    MenuInitEntries(2);
    choice = ChooseMenu(AskSourceText, SourceMenuText, 0, 0);
    if (SpecialChoiceFlag && choice == KEY_ESC)
        choice = SOURCE_EXIT;
    switch ((uint8_t)choice) {
    case SOURCE_POOLS:
        CharacterSource = 1;
        break;
    case SOURCE_SECRET:
        CharacterSource = 2;
        break;
    case SOURCE_EXIT:
        return;
    default:
        CharacterSource = 1;
        break;
    }

    ListCharacterFiles(&f.names, &f.files, 0);
    if (f.names == NULL)
        return;
    f.line = f.names;
    f.selected = 0;
    do {
        for (f.line = f.names; f.line != NULL; f.line = f.line->next) {
            if (IsNameInParty(f.line->text))
                strcpy(f.line->text, FormatText(FmtInParty, f.line));
        }
        f.redraw = 1;
        MenuInitEntries(1);
        choice = ListMenu(AddTitleText, AddMenuText, 1, 2, BOX_RIGHT, 0x16,
                          f.names, 1, 0,
                          &f.redraw, &f.selected, &f.line);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = ADD_EXIT;
        if (choice != ADD_CHOSEN || f.line->text[0] == MARK_IN_PARTY)
            continue;

        PoolAlloc(&f.pl, PLAYER_SIZE, &PlayerPool);
        file = MenuEntryAt(f.selected, f.files)->text;
        /* (the original pushes two more words, 0 and 1, that LoadCharacter
         * ignores) */
        LoadCharacter(file, f.pl);
        strcpy(f.line->text, FormatText(FmtAdded, f.line));
        players = 0;
        if (PartyList == NULL) {
            GameVars->party_count = 0;
            AddToParty(f.pl);
            LoadCharacterIcon(1);
            continue;
        }
        rangers = 0;
        for (member = PartyList; member != NULL && member != f.pl; member = member->next) {
            if (member->control < CONTROL_NPC)
                players++;
            if (member->level[CL_RANGER] > 0)
                rangers++;
        }
        if (member == NULL &&
            ((!(f.pl->control & CONTROL_NPC) && players < MAX_PLAYER_CHARACTERS) ||
             ((f.pl->control & CONTROL_NPC) && GameVars->party_count < MAX_PARTY)) &&
            (f.pl->level[CL_RANGER] == 0 || rangers < MAX_RANGERS)) {
            AddToParty(f.pl);
            LoadCharacterIcon(1);
            if (!(f.pl->control & CONTROL_NPC))
                players++;
            continue;
        }
        if (f.pl->level[CL_RANGER] > 0 && rangers >= MAX_RANGERS)
            ShowStatus(MsgTooManyRangers);
#ifdef POD_FIX_BUGS
        /* fixed: the mark "* " goes away again, as in the Krynn games */
        {
            char *t = f.line->text;

            do
                t[0] = t[2];
            while (*t++ != '\0');
        }
#endif
        PoolFree(f.pl, PLAYER_SIZE, &PlayerPool);
    } while (choice != ADD_EXIT && players < MAX_PLAYER_CHARACTERS &&
             GameVars->party_count < MAX_PARTY);
    FreeMenuPair(f.names, f.files);
}
