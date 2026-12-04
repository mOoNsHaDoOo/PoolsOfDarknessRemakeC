/* add_character_menu.c - module m280e0 ($280E0-$283DE) of the original program.
 *
 * "Add Character" of the party menu: the saved characters (of Pools of
 * Darkness or imported from Secret of the Silver Blades) are listed, the
 * ones already in the party marked with "*", and the chosen one joins.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern char *AskSourceText;  /* $73366 "add from where?" */
extern char *AddTitleText;  /* $7336A "add a character:" */
extern char *AddMenuText;  /* $73522 its entries */
/* the builtin of SAS/C that reads a register (dos.h: getreg) */
extern long __builtin_getreg(int);
#define REG_D2  2

/* functions called with more (or other) arguments than their generated
 * prototypes show */
typedef void (*LoadCharacterFn)(char *file, struct Player *pl, int16_t a, int16_t b);
typedef void (*FreeMenuPairFn)(struct TextLine *names, struct TextLine *files);

extern __far char FmtInParty[];         /* $283BA "* %s" */
extern __far char FmtAdded[];           /* $283BF "* %s" */
extern __far char MsgTooManyRangers[];  /* $283C4 */

enum { SOURCE_POOLS, SOURCE_SECRET, SOURCE_EXIT };
enum { ADD_CHOSEN, ADD_EXIT };

#define CONTROL_NPC         0x80
#define MAX_PLAYER_CHARACTERS 6
#define MAX_PARTY           8
#define MAX_RANGERS         3
#define PLAYER_RECORD_SIZE  0x194
#define MARK_IN_PARTY       '*'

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
 * Characters are added until "Exit", six player characters or a full
 * party.  NPCs may join while the party has fewer than 8; no more than 3
 * rangers.
 * The count of player characters is set only when one is chosen: the
 * first test of the loop reads what the register D2 held before (sic,
 * read here with getreg).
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
        uint8_t pad;
        uint8_t redraw;           /* ListMenu: draw the list again */
        int16_t selected;          /* ListMenu: line chosen */
        struct Player *pl;      /* the character being added */
        struct TextLine *line;  /* ListMenu: the line chosen */
        struct TextLine *files; /* file names, one per line */
        struct TextLine *names; /* the list shown */
    } v;

    ClearTextArea(1, 1, 0x26, 0x16);
    MenuInitEntries(2);
    choice = ChooseMenu(AskSourceText, (char *)SourceMenuText, 0, 0);  /* pod_vars.h: uint8_t * */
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

    ListCharacterFiles(&v.names, &v.files, 0);
    if (v.names == NULL)
        return;
    v.line = v.names;
    v.selected = 0;
    do {
        for (v.line = v.names; v.line != NULL; v.line = v.line->next) {
            if (IsNameInParty(v.line->text))
                strcpy(v.line->text, FormatText(FmtInParty, v.line));
        }
        v.redraw = 1;
        MenuInitEntries(1);
        choice = ListMenu(AddTitleText, AddMenuText, 1, 2, 0x26, 0x16,
                          v.names, 1, 0,
                          &v.redraw, &v.selected, &v.line);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = ADD_EXIT;
        if (choice != ADD_CHOSEN || v.line->text[0] == MARK_IN_PARTY)
            continue;

        PoolAlloc(&v.pl, PLAYER_RECORD_SIZE, &PlayerPool);
        file = MenuEntryAt(v.selected, v.files)->text;
        ((LoadCharacterFn)LoadCharacter)(file, v.pl, 0, 1);
        strcpy(v.line->text, FormatText(FmtAdded, v.line));
        players = 0;
        if (PartyList == NULL) {
            GameVars->party_count = 0;
            AddToParty(v.pl);
            LoadCharacterIcon(1);
            continue;
        }
        rangers = 0;
        for (member = PartyList; member != NULL && member != v.pl; member = member->next) {
            if (member->control < CONTROL_NPC)
                players++;
            if (member->level[CL_RANGER] > 0)
                rangers++;
        }
        if (member == NULL &&
            ((!(v.pl->control & CONTROL_NPC) && players < MAX_PLAYER_CHARACTERS) ||
             ((v.pl->control & CONTROL_NPC) && GameVars->party_count < MAX_PARTY)) &&
            (v.pl->level[CL_RANGER] == 0 || rangers < MAX_RANGERS)) {
            AddToParty(v.pl);
            LoadCharacterIcon(1);
            if (!(v.pl->control & CONTROL_NPC))
                players++;
            continue;
        }
        if (v.pl->level[CL_RANGER] > 0 && rangers >= MAX_RANGERS)
            ShowStatus(MsgTooManyRangers);
        PoolFree(v.pl, PLAYER_RECORD_SIZE, &PlayerPool);
    } while (choice != ADD_EXIT && players < MAX_PLAYER_CHARACTERS &&
             GameVars->party_count < MAX_PARTY);
    ((FreeMenuPairFn)FreeMenuPair)(v.names, v.files);
}
