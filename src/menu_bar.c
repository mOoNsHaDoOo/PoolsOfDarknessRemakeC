/* menu_bar.c - module m38396 ($38396-$38CEC) of the original program.
 *
 * The menu bar at the bottom of the screen: a prompt and a row of words,
 * one gadget per word (the capital letter of a word is its hot key), the
 * key filters of the bar, the party list gadget (clicking a member makes
 * him the current one), the "Press Return" waits and the lists of text
 * lines used by the list menus.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

#define TEXT_LINE_SIZE   0x2e
#define MAX_LIST_ROWS    9         /* rows of the party list */
#define BAR_LEFT         0x1f44    /* virtual x of the menu bar */
#define BAR_ROW          0x1f9e    /* virtual y of the menu words */
#define BAR_ROW_HIGH     0x1f99    /* the words up to the one marked '@' */
#define BAR_ROW_LOW      0x1f9f    /* the words after it */

/* keys the menu bar accepts besides the hot keys */
#define KEY_SOUND        0x13      /* toggles the sound effects */
#define KEY_MUSIC        0x14      /* toggles the music */
#define KEY_BACKQUOTE    0x60      /* same as Esc */
#define KEY_FIRST_CURSOR 0x101     /* cursor / keypad keys $101..$108 */
#define KEY_LAST_CURSOR  0x108
#define KEY_NEXT_MEMBER  0x85      /* CyclePartyMember: the next member */

/* MenuMode: which menu is waiting (set by the menu functions) */
#define MODE_CHOOSE_CHAR 7         /* choosing a member (ChosenPlayer) */
#define MODE_MODIFY      8
#define MODE_PARTY       9
#define MODE_TREASURE    0x0c
#define MODE_PARTY_ORDER 0x0d

/* gadget messages */
#define GM_SELECT        0x14
#define GM_SET_HEIGHT    0x2a

extern uint16_t MenuMode;                   /* $7235E */
extern uint8_t MenuBarDirty;               /* $72365 the bar must be drawn again */
extern int16_t  MenuBarKey;                 /* $74F2E key accepted by the filters */
extern char  MenuBarText[];              /* $74F34 the words of the bar */
extern int16_t  MenuWordCountVar;           /* $74F8E */
extern int16_t  PartyListCount;             /* $779DE members shown in the party list */
extern int16_t  PartyListX;                 /* $77930 */
extern int16_t  PartyListY;                 /* $77932 */
extern uint8_t PartyListReclick;           /* $72362 */
extern char PrevMenuBarText[];            /* $74E8A the words of the bar drawn last */
extern char PrevMenuPrompt[];             /* $74E3A the prompt drawn last */
extern char MenuWordBuffer[];             /* $74EDA copy of the words, cut by SplitMenuWords */
extern uint8_t MenuBarDrawn;              /* $74F2C the last PrepareMenuBar drew the bar */
extern int16_t PrevPartyListCount;        /* $74F2A */
extern int16_t TargetMapClickX;           /* $74F88 cell clicked on the combat map */
extern int16_t TargetMapClickY;           /* $74F86 */
extern uint8_t MenuWordMarked;            /* $72364 a word of the bar is marked with '@' */
extern uint8_t MarkedMenuWord;            /* $74F85 index of that word */

extern __far char StrSpace[];            /* $38790 " " */
extern __far char FmtString[];           /* $38792 "%s" */
extern __far char EmptyString3[];        /* $38CE6 "" */
extern __far char FmtConcat[];           /* $38CE7 "%s%s" */

/* AddUiGadget reads a list of tags and values, ended by 0 */
typedef void (*GadgetListFn)(int16_t tag, ...);
#define AddGadgetList ((GadgetListFn)AddUiGadget)

#define IS_CAPITAL(c)  ((int8_t)(c) >= 'A' && (int8_t)(c) <= 'Z')
#define IS_DIGIT(c)    ((int8_t)(c) >= '0' && (int8_t)(c) <= '9')

/*
 * WaitPressReturn   [$38396]
 */
void WaitPressReturn(void)
{
    ShowPressReturn();
    RunGadgets(NULL);
}

/*
 * PressReturnMenu   [$383a4]
 * The "Press Return" prompt as a menu.  The original also pushes
 * &SpecialChoiceFlag as a third argument, which WaitMenuChoice ignores.
 */
void PressReturnMenu(int16_t key)
{
    ShowPressReturn();
    SetMenuMode(2);
    WaitMenuChoice((int8_t)key, NULL);
}

/*
 * MenuAlloc   [$383c8]
 * Allocates a list of `count` empty text lines into *list (fewer when the
 * pool runs out).
 */
void MenuAlloc(int16_t count, uint8_t *list)
{
    TextLine **first = (TextLine **)list;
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
        PoolAlloc((uint8_t *)&line->next, TEXT_LINE_SIZE, TextListPool);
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
void MenuFree(uint8_t *list)
{
    TextLine *line, *next;

    next = *(TextLine **)list;
    while (next != NULL) {
        line = next;
        next = line->next;
        if (line != NULL)
            PoolFree((int32_t)line, TEXT_LINE_SIZE, TextListPool);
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
    if ((key >= KEY_FIRST_CURSOR && key <= KEY_LAST_CURSOR) || key == KEY_ESC ||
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
int16_t SplitMenuWords(uint8_t *text, uint8_t *words)
{
    uint8_t **word = (uint8_t **)words;
    int16_t count = 0;
    uint8_t *before;
    int8_t last, marked;

    MenuWordMarked = 0;
    while (*text == ' ')
        text++;
    if (*text == '\0') {
        word[0] = NULL;
        return 0;
    }
    last = 0;
    do {
        word[count] = text;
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
void AddMenuWordGadgets(int16_t x, int16_t count, uint8_t *words)
{
    uint8_t **word = (uint8_t **)words;
    int16_t start_x = x;
    int16_t n, length, row, lower, upper;

    for (n = 0; n < count; n++) {
        length = strlen((char *)word[n]);
        if (MenuWordMarked)
            row = (MarkedMenuWord >= n) ? BAR_ROW_HIGH : BAR_ROW_LOW;
        else
            row = BAR_ROW;
        lower = ToLowerCase((int8_t)word[n][0]);
        upper = ToUpperCase((int8_t)word[n][0]);
        AddGadgetList(1, row, x, (int32_t)word[n], 0x24, length, 0x20, upper, 0x21, lower,
                      0x14, 0x15, 0);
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
void AddMenuBarGadgets(int16_t count, uint8_t *words, uint8_t *prompt, int16_t all_keys, int16_t show)
{
    char text[41];
    int16_t length, x;

    SpecialChoiceFlag = 0;
    if (*prompt == '\0') {
        x = BAR_LEFT;
    } else {
        strcpy(text, (char *)prompt);
        length = strlen(text);
        if (prompt[length - 1] == ' ' || prompt[length - 1] == '@') {
            if (prompt[length - 2] == ':') {
                length--;
                text[length] = '\0';
            }
        } else if (prompt[length - 1] != ':') {
            StrCat((int32_t)text, (int32_t)StrSpace);
            length++;
        }
        if ((int8_t)show)
            PrintAt(0, 0x18, 10, 6, (int32_t)FmtString, (int32_t)text);
        x = length * 4 + BAR_LEFT;
    }
    if (!(int8_t)show)
        return;
    AddGadgetList(7, (int8_t)all_keys ? (int32_t)MenuBarKeyFilter : (int32_t)MenuBarEscKeyFilter, 0x14, 0);
    if (**(uint8_t **)words != '\0')
        AddMenuWordGadgets(x, count, words);
}

/*
 * TargetMapClickHandler   [$38796]
 * A click on the combat map: the cell (12 pixels each) into
 * TargetMapClickX/Y.
 */
void TargetMapClickHandler(int16_t gadget, int16_t mouse_x, int16_t mouse_y)
{
    int16_t y, x;

    VirtualDistance(BAR_LEFT, BAR_LEFT, mouse_x, mouse_y, (uint8_t *)&x, (uint8_t *)&y);
    TargetMapClickX = x / 12;
    TargetMapClickY = y / 12;
}

/*
 * PartyListClickCurrent   [$387da]
 * A click on the party list: the member on that row becomes the current
 * one (moving him when the party order menu moves a member).  Clicking
 * the current member again selects the gadget in the party and party
 * order menus.
 */
void PartyListClickCurrent(int16_t gadget, int16_t mouse_x, int16_t mouse_y)
{
    int16_t y, x;                      /* outputs of VirtualDistance */
    int16_t row, index;
    int8_t found;
    Player *pl;

    PartyListReclick = 0;
    VirtualDistance(PartyListX, PartyListY, mouse_x, mouse_y, (uint8_t *)&x, (uint8_t *)&y);
    row = x / 4;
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
    if (index == row && (MenuMode == MODE_PARTY_ORDER || MenuMode == MODE_PARTY)) {
        GadgetMessage(gadget, GM_SELECT);
        PartyListReclick = 1;
    }
    while (index != row) {
        if (!IsPartyOrderMoving())
            CyclePartyMember(KEY_NEXT_MEMBER);
        else
            MoveMemberDown();
        index = (index + 1) % PartyListCount;
    }
    if (!PartyListReclick) {
        if (MenuMode == MODE_TREASURE)
            SetTreasurePartyPick(1);
        ShowPartyList(CurrentPlayer);
    }
}

/*
 * PartyListClickChosen   [$388ac]
 * The same while choosing a member: moves ChosenPlayer instead.
 */
void PartyListClickChosen(int16_t gadget, int16_t mouse_x, int16_t mouse_y)
{
    int16_t y, x;
    int16_t row, index;
    int8_t found;
    Player *pl;

    VirtualDistance(PartyListX, PartyListY, mouse_x, mouse_y, (uint8_t *)&x, (uint8_t *)&y);
    row = x / 4;
    index = 0;
    pl = PartyList;
    found = 0;
    while (found != 1) {
        if ((Player *)GetChosenPlayer() == pl) {
            found = 1;
        } else {
            pl = pl->next;
            index++;
        }
    }
    if (index == row && (MenuMode == MODE_PARTY_ORDER || MenuMode == MODE_CHOOSE_CHAR)) {
        GadgetMessage(gadget, GM_SELECT);
        PartyListReclick = 1;
    }
    while (index != row) {
        SetChosenPlayer(((Player *)GetChosenPlayer())->next);
        if (GetChosenPlayer() == 0)
            SetChosenPlayer(PartyList);
        index = (index + 1) % PartyListCount;
    }
    ShowPartyList((Player *)GetChosenPlayer());
}

/*
 * AddPartyListGadget   [$3896e]
 * The party list gadget (4 units per member, at most 9).  When the bar
 * was not drawn again only its height is updated, if the party changed.
 */
void AddPartyListGadget(int16_t x, int16_t y)
{
    Player *pl = PartyList;

    for (PartyListCount = 0; pl != NULL && PartyListCount < MAX_LIST_ROWS; PartyListCount++)
        pl = pl->next;

    if (!MenuBarDrawn) {
        if (PrevPartyListCount != PartyListCount)
            GadgetMessage(MenuWordCountVar, GM_SET_HEIGHT, PartyListCount * 4);
    } else if (MenuMode == MODE_CHOOSE_CHAR) {
        AddGadgetList(5, x, y, PartyListCount * 4, 0x1fe0 - (0xa0 - y), 0x22,
                      (int32_t)PartyListClickChosen, 0);
    } else if (MenuMode == MODE_PARTY || MenuMode == MODE_TREASURE) {
        AddGadgetList(5, x, y, PartyListCount * 4, 0x1fe0 - (0xa0 - y), 0x22,
                      (int32_t)PartyListClickCurrent, 0x14, 0);
    } else {
        AddGadgetList(5, x, y, PartyListCount * 4, 0x1fe0 - (0xa0 - y), 0x22,
                      (int32_t)PartyListClickCurrent, 0);
    }
    PrevPartyListCount = PartyListCount;
}

/*
 * InvalidateMenuBar   [$38a7c]
 */
void InvalidateMenuBar(void)
{
    MenuBarDirty = 1;
}

/*
 * PrepareMenuBar   [$38a84]
 * Builds the bar from hotkey_text (the words with their hot keys) and the
 * prompt: draws it again only when the words or the prompt changed (or
 * someone invalidated it); in the modify menu an unchanged bar is not
 * drawn again even when invalidated.  words[] receives the words; the
 * byte *all_keys picks the key filter.  Returns the number of words.
 */
int16_t PrepareMenuBar(int32_t hotkey_text, uint8_t *words, uint8_t *prompt, uint8_t *all_keys)
{
    int16_t count;

    BuildMenuHotkeys((uint8_t *)hotkey_text);
    if (CompareStrings((uint8_t *)PrevMenuBarText, (uint8_t *)MenuBarText) != 0 ||
        CompareStrings((uint8_t *)PrevMenuPrompt, prompt) != 0)
        MenuBarDirty = 1;
    else if (MenuMode == MODE_MODIFY)
        MenuBarDirty = 0;
    strcpy(MenuWordBuffer, MenuBarText);
    strcpy(PrevMenuBarText, MenuBarText);
    strcpy(PrevMenuPrompt, (char *)prompt);
    count = SplitMenuWords((uint8_t *)MenuWordBuffer, words);
    SetMenuWordCount(count);

    if (MenuBarDirty) {
        BeginGadgets();
        DrawOnFrontScreen(1);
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
 */
void SetMenuWordCount(int16_t count)
{
    MenuWordCountVar = count;
}

/*
 * MenuWordCount   [$38b7a]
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
void BuildMenuHotkeys(uint8_t *text)
{
    char word[81];
    uint8_t length, i, start;
    uint8_t entry = 0;                /* entries kept so far */
    int8_t word_number = 0;

    length = (uint8_t)StrLength((int32_t)text);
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
            strcpy(word, (char *)SubString((int32_t)text, start + 1, i - start));
            strcpy(MenuBarText, (char *)FormatText((int32_t)FmtConcat, (int32_t)MenuBarText, (int32_t)word));
            entry++;
        } else {
            i++;
        }
        word_number++;
    }
    length = (uint8_t)StrLength((int32_t)MenuBarText);
    if (MenuBarText[length - 1] == ' ' || MenuBarText[length - 1] == '@')
        DeleteChars((uint8_t *)MenuBarText, length, 1);
}
