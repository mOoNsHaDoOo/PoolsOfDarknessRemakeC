/* menu_bar.c - module m38396 ($38396-$38CEC) of the original program.
 *
 * The menu bar at the bottom of the screen: a prompt and a row of words,
 * one gadget per word (the capital letter of a word is its hot key), the
 * key filters of the bar, the party list gadget (clicking a member makes
 * him the current one), the waits for Return and the lists of text
 * lines used by the list menus.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

#define MAX_LIST_ROWS    9         /* rows of the party list */
#define BAR_LEFT         0x1f44    /* virtual x (column) of the menu bar */
#define BAR_ROW          0x1f9e    /* virtual y (row) of the menu words */
#define BAR_ROW_HIGH     0x1f99    /* the words up to the one marked '@' */
#define BAR_ROW_LOW      0x1f9f    /* the words after it */

/* gadget messages */
#define GM_SELECT        0x14

extern uint8_t MenuBarDirty;               /* $72365 the bar must be drawn again */
extern char  MenuBarText[];              /* $74F34 the words of the bar */
extern int16_t  MenuWordCountVar;           /* $74F8E */
extern int16_t  PartyListCount;             /* $779DE members shown in the party list */
extern char PrevMenuBarText[];            /* $74E8A the words of the bar drawn last */
extern char PrevMenuPrompt[];             /* $74E3A the prompt drawn last */
extern char MenuWordBuffer[];             /* $74EDA copy of the words, cut by SplitMenuWords */
extern int16_t PrevPartyListCount;        /* $74F2A */
extern uint8_t MenuWordMarked;            /* $72364 a word of the bar is marked with '@' */
extern uint8_t MarkedMenuWord;            /* $74F85 index of that word */

extern __far char StrSpace[];            /* $38790 " " */
extern __far char FmtString[];           /* $38792 "%s" */
extern __far char EmptyString3[];        /* $38CE6 "" */
extern __far char FmtConcat[];           /* $38CE7 "%s%s" */


#define IS_CAPITAL(c)  ((int8_t)(c) >= 'A' && (int8_t)(c) <= 'Z')
#define IS_DIGIT(c)    ((int8_t)(c) >= '0' && (int8_t)(c) <= '9')

/*
 * WaitPressReturn   [$38396]
 * Shows the prompt with its Return button and runs the gadgets until it
 * is chosen.
 */
void WaitPressReturn(void)
{
    ShowPressReturn();
    RunGadgets(NULL);
}

/*
 * PressReturnMenu   [$383a4]
 * The prompt to press Return, as a menu.  The original also pushes
 * &SpecialChoiceFlag as a third argument, which WaitMenuChoice ignores.
 */
void PressReturnMenu(int16_t key)
{
    ShowPressReturn();
    SetMenuMode(MENU_MODE_PLAIN);
    WaitMenuChoice((int8_t)key, NULL);
}

/*
 * MenuAlloc   [$383c8]
 * Allocates a list of `count` empty text lines into *list (fewer when the
 * pool runs out).
 */
void MenuAlloc(int16_t count, TextLine **list)
{
    TextLine **first = list;
    TextLine *line;
    int16_t n;

    PoolAlloc(list, TEXT_LINE_SIZE, TextListPool);
    if (*first == NULL)
        return;
    (*first)->next = NULL;
    (*first)->header = 0;
    (*first)->text[0] = '\0';
    line = *first;
    for (n = 1; n < count; n++) {
        PoolAlloc(&line->next, TEXT_LINE_SIZE, TextListPool);
        if (line->next == NULL)
            return;
        line = line->next;
        line->next = NULL;
        line->header = 0;
        line->text[0] = '\0';
    }
}

/*
 * MenuFree   [$38438]
 * Gives the lines of the list *list back to the pool (*list is left as
 * it is).
 */
void MenuFree(TextLine **list)
{
    TextLine *line, *next;

    next = *list;
    while (next != NULL) {
        line = next;
        next = line->next;
        if (line != NULL)
            PoolFree(line, TEXT_LINE_SIZE, TextListPool);
    }
}

/*
 * MenuBarKeyFilter   [$3846a]
 * Key filter of the menu bar: takes the last key typed (the sound and
 * music keys act at once), then accepts the cursor keys, Esc, ` and the
 * control keys 1..26 into MenuBarKey.
 */
int32_t MenuBarKeyFilter(int16_t gadget, int16_t key)
{
    while (KeyPressed()) {
        if (key == KEY_SOUND)
            ToggleSound();
        else if (key == KEY_MUSIC)
            ToggleMusic();
        else
            key = GetKey();
    }
    /* the cursor / keypad keys, Esc, Ctrl + letter */
    if ((key >= KEY_UP_RIGHT && key <= KEY_UP) || key == KEY_ESC ||
        key == KEY_BACKQUOTE || (key >= 1 && key <= 26)) {
        if (key == KEY_SOUND)
            ToggleSound();
        if (key == KEY_MUSIC)
            ToggleMusic();
        MenuBarKey = key;
        return 1;
    }
    return 0;
}

/*
 * MenuBarEscKeyFilter   [$384e2]
 * The same for the bars that only accept Esc (or `).
 */
int32_t MenuBarEscKeyFilter(int16_t gadget, int16_t key)
{
    while (KeyPressed()) {
        if (key == KEY_SOUND)
            ToggleSound();
        else if (key == KEY_MUSIC)
            ToggleMusic();
        else
            key = GetKey();
    }
    if (key == KEY_ESC || key == KEY_BACKQUOTE) {
        MenuBarKey = key;
        return 1;
    }
    if (key == KEY_SOUND) {
        ToggleSound();
        return 0;
    }
    if (key == KEY_MUSIC) {
        ToggleMusic();
        return 0;
    }
    return 0;
}

/*
 * SplitMenuWords   [$3854a]
 * Cuts text into words, each starting at a capital letter or a digit
 * (the character before it, normally a space, becomes the end of the
 * word before); words[] gets a pointer to each.  A word holding '@' is
 * the marked one (MarkedMenuWord).  Returns the number of words.
 */
int16_t SplitMenuWords(char *text, char **words)
{
    int16_t count = 0;
    char *before;
    int8_t last, marked;

    MenuWordMarked = 0;
    while (*text == ' ')
        text++;
    if (*text == '\0') {
        words[0] = NULL;
        return 0;
    }
    last = 0;
    do {
        words[count] = text;
        marked = 0;
        do {
            before = text;          /* the character before the next word */
            text++;
            if (*text == '@')
                marked = 1;
        } while (*text != '\0' && !IsUpperCase((int8_t)*text) && !IS_DIGIT(*text));
        if (marked) {
            marked = 0;
            MarkedMenuWord = (uint8_t)count;
            MenuWordMarked = 1;
        }
        if (*text == '\0')
            last = 1;
        else
            *before = '\0';
        count++;
    } while (!last);
    return count;
}

/*
 * AddMenuWordGadgets   [$385d0]
 * One button per word, from x on (4 units per character plus one
 * space); the hot keys are the first letter in both cases.  With a
 * marked word the words up to it go on the upper row and the next ones
 * on the lower row starting again from x.
 */
void AddMenuWordGadgets(int16_t x, int16_t count, char **words)
{
    int16_t start_x = x;
    int16_t n, length, row, lower, upper;

    for (n = 0; n < count; n++) {
        length = strlen(words[n]);
        if (MenuWordMarked)
            row = (MarkedMenuWord >= n) ? BAR_ROW_HIGH : BAR_ROW_LOW;
        else
            row = BAR_ROW;
        lower = ToLowerCase((int8_t)words[n][0]);
        upper = ToUpperCase((int8_t)words[n][0]);
        AddUiGadget(G_BUTTON, row, x, words[n], G_WIDTH, length, G_HOTKEY, upper, G_HOTKEY2, lower,
                    G_SET_FLAG(4), G_SET_FLAG(5), 0);
        if (MenuWordMarked && MarkedMenuWord == n)
            x = start_x;
        else
            x += (length + 1) * 4;
    }
}

/*
 * AddMenuBarGadgets   [$386a4]
 * Prints the prompt (a space added unless it ends with ':', a trailing
 * space or '@' after ':' removed) when show is set, then adds the key
 * filter of the bar (all keys or Esc only) and the word buttons after
 * the prompt.
 */
void AddMenuBarGadgets(int16_t count, char **words, char *prompt, int16_t all_keys, int16_t show)
{
    char text[41];
    int16_t length, x;

    SpecialChoiceFlag = 0;
    if (*prompt == '\0') {
        x = BAR_LEFT;
    } else {
        strcpy(text, prompt);
        length = strlen(text);
        if (prompt[length - 1] == ' ' || prompt[length - 1] == '@') {
            if (prompt[length - 2] == ':') {
                length--;
                text[length] = '\0';
            }
        } else if (prompt[length - 1] != ':') {
            StrCat(text, StrSpace);
            length++;
        }
        if ((int8_t)show)
            PrintAt(0, STATUS_ROW, COLOUR_NORMAL, BACKGROUND_LOW, FmtString, text);
        x = length * 4 + BAR_LEFT;
    }
    if (!(int8_t)show)
        return;
    AddUiGadget(G_KEY_HANDLER, (int8_t)all_keys ? MenuBarKeyFilter : MenuBarEscKeyFilter,
                G_SET_FLAG(4), 0);
    /* sic: a bar without words has words[0] = NULL, and the byte at
     * address 0 is read */
#ifdef POD_FIX_BUGS
    /* fixed: a bar without words is not read through NULL */
    if (words[0] != NULL && *words[0] != '\0')
        AddMenuWordGadgets(x, count, words);
#else
    if (*words[0] != '\0')
        AddMenuWordGadgets(x, count, words);
#endif
}

/*
 * TargetMapClickHandler   [$38796]
 * A click on the combat map: the cell (12 virtual units, 24 pixels
 * each) into TargetMapClickY (row) and TargetMapClickX (column), counted
 * from the corner of the map, 8 pixels in (G_INSET).
 */
void TargetMapClickHandler(int16_t gadget, int16_t mouse_y, int16_t mouse_x)
{
    int16_t x, y;

    VirtualDistance(G_INSET, G_INSET, mouse_y, mouse_x, &y, &x);
    TargetMapClickY = y / 12;
    TargetMapClickX = x / 12;
}

/*
 * PartyListClickCurrent   [$387da]
 * A click on the party list: the member on that row becomes the current
 * one (moving him when the party order menu moves a member).  Clicking
 * the current member again selects the gadget in the party and party
 * order menus.
 */
void PartyListClickCurrent(int16_t gadget, int16_t mouse_y, int16_t mouse_x)
{
    int16_t x, y;                      /* outputs of VirtualDistance */
    int16_t row, index;
    int8_t found;
    Player *pl;

    PartyListReclick = 0;
    VirtualDistance(PartyListY, PartyListX, mouse_y, mouse_x, &y, &x);
    row = y / 4;
    index = 0;
    pl = PartyList;
    found = 0;
    while (found != 1) {
        if (pl == CurrentPlayer) {
            found = 1;
        } else {
            pl = pl->next;
            index++;
        }
    }
    if (index == row && (MenuMode == MENU_MODE_PARTY_ORDER || MenuMode == MENU_MODE_PARTY)) {
        GadgetMessage(gadget, GM_SELECT);
        PartyListReclick = 1;
    }
    while (index != row) {
        if (!IsPartyOrderMoving())
            CyclePartyMember(KEY_NEXT2);
        else
            MoveMemberDown();
        index = (index + 1) % PartyListCount;
    }
    if (!PartyListReclick) {
        if (MenuMode == MENU_MODE_TREASURE)
            SetTreasurePartyPick(1);
        ShowPartyList(CurrentPlayer);
    }
}

/*
 * PartyListClickChosen   [$388ac]
 * The same while choosing a member: moves ChosenPlayer instead.
 */
void PartyListClickChosen(int16_t gadget, int16_t mouse_y, int16_t mouse_x)
{
    int16_t x, y;
    int16_t row, index;
    int8_t found;
    Player *pl;

    VirtualDistance(PartyListY, PartyListX, mouse_y, mouse_x, &y, &x);
    row = y / 4;
    index = 0;
    pl = PartyList;
    found = 0;
    while (found != 1) {
        if (GetChosenPlayer() == pl) {
            found = 1;
        } else {
            pl = pl->next;
            index++;
        }
    }
    if (index == row && (MenuMode == MENU_MODE_PARTY_ORDER || MenuMode == MENU_MODE_CHOOSE_CHAR)) {
        GadgetMessage(gadget, GM_SELECT);
        PartyListReclick = 1;
    }
    while (index != row) {
        SetChosenPlayer(GetChosenPlayer()->next);
        if (GetChosenPlayer() == 0)
            SetChosenPlayer(PartyList);
        index = (index + 1) % PartyListCount;
    }
    ShowPartyList(GetChosenPlayer());
}

/*
 * AddPartyListGadget   [$3896e]
 * The party list gadget (4 units per member, at most 9).  When the bar
 * was not drawn again only its height is updated, if the party changed.
 */
void AddPartyListGadget(int16_t y, int16_t x)
{
    Player *pl = PartyList;

    for (PartyListCount = 0; pl != NULL && PartyListCount < MAX_LIST_ROWS; PartyListCount++)
        pl = pl->next;

    if (!MenuBarDrawn) {
        if (PrevPartyListCount != PartyListCount)
            GadgetMessage(MenuWordCountVar, GMSG_HEIGHT, PartyListCount * 4);
    } else if (MenuMode == MENU_MODE_CHOOSE_CHAR) {
        AddUiGadget(5, y, x, PartyListCount * 4, 0x1fe0 - (0xa0 - x), 0x22,
                    PartyListClickChosen, 0);
    } else if (MenuMode == MENU_MODE_PARTY || MenuMode == MENU_MODE_TREASURE) {
        AddUiGadget(5, y, x, PartyListCount * 4, 0x1fe0 - (0xa0 - x), 0x22,
                    PartyListClickCurrent, 0x14, 0);
    } else {
        AddUiGadget(5, y, x, PartyListCount * 4, 0x1fe0 - (0xa0 - x), 0x22,
                    PartyListClickCurrent, 0);
    }
    PrevPartyListCount = PartyListCount;
}

/*
 * InvalidateMenuBar   [$38a7c]
 * Makes PrepareMenuBar draw the menu bar again next time.
 */
void InvalidateMenuBar(void)
{
    MenuBarDirty = 1;
}

/*
 * PrepareMenuBar   [$38a84]
 * Builds the bar from hotkey_text (the words with their hot keys) and the
 * prompt: draws it again only when the words or the prompt changed (or
 * someone invalidated it); in menu mode 8 an unchanged bar is not drawn
 * again even when invalidated (no menu sets that mode: the modify menu,
 * meant here, sets 10, sic).  words[] receives the words; the
 * byte *all_keys picks the key filter.  Returns the number of words.
 */
int16_t PrepareMenuBar(char *hotkey_text, char **words, char *prompt, uint8_t *all_keys)
{
    int16_t count;

    BuildMenuHotkeys(hotkey_text);
    if (CompareStrings(PrevMenuBarText, MenuBarText) != 0 ||
        CompareStrings(PrevMenuPrompt, prompt) != 0)
        MenuBarDirty = 1;
    else if (MenuMode == MENU_MODE_UNUSED_8)
        MenuBarDirty = 0;
    strcpy(MenuWordBuffer, MenuBarText);
    strcpy(PrevMenuBarText, MenuBarText);
    strcpy(PrevMenuPrompt, prompt);
    count = SplitMenuWords(MenuWordBuffer, words);
    SetMenuWordCount(count);

    if (MenuBarDirty) {
        BeginGadgets();
        DrawOnHiddenScreen(1);
        SetDrawMode(1);
        ClearStatusLine();
    }
    AddMenuBarGadgets(count, words, prompt, (int8_t)*all_keys, (int8_t)MenuBarDirty);
    if (MenuBarDirty) {
        DrawGadgets(1);
        SetDrawMode(0);
        UpdateScreen();
    }
    MenuBarDrawn = MenuBarDirty;
    MenuBarDirty = 0;
    return count;
}

/*
 * SetMenuWordCount   [$38b72]
 * Number of words of the current menu bar (AddPartyListGadget also uses
 * it as the index of the party list gadget).
 */
void SetMenuWordCount(int16_t count)
{
    MenuWordCountVar = count;
}

/*
 * MenuWordCount   [$38b7a]
 * Number of words of the current menu bar (SetMenuWordCount).
 */
int16_t MenuWordCount(void)
{
    return MenuWordCountVar;
}

/*
 * BuildMenuHotkeys   [$38b80]
 * Builds MenuBarText from text: a word starts at each capital letter or
 * digit; the words of the enabled entries (MenuEntries) are kept and
 * their first letter becomes the hot key of the entry.  A trailing space
 * or '@' is removed.
 */
void BuildMenuHotkeys(char *text)
{
    char word[81];
    uint8_t length, i, start;
    uint8_t entry = 0;                /* entries kept so far */
    int8_t word_number = 0;

    length = (uint8_t)StrLength(text);
    strcpy(MenuBarText, EmptyString3);
    i = 0;
    while (i < length) {
        if (!IS_CAPITAL(text[i]) && !IS_DIGIT(text[i])) {
            i++;
            continue;
        }
        if (word_number == (int8_t)MenuEntries[(uint32_t)entry * 2]) {
            MenuEntries[(uint32_t)entry * 2 + 1] = text[i];        /* hot key */
            start = i;
            i++;
            while (!IS_CAPITAL(text[i]) && i < length)
                i++;
            strcpy(word, SubString(text, start + 1, i - start));
            strcpy(MenuBarText, FormatText(FmtConcat, MenuBarText, word));
            entry++;
        } else {
            i++;
        }
        word_number++;
    }
    length = (uint8_t)StrLength(MenuBarText);
    if (MenuBarText[length - 1] == ' ' || MenuBarText[length - 1] == '@')
        DeleteChars(MenuBarText, length, 1);
}
