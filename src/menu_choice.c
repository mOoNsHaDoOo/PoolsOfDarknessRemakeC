/* menu_choice.c - module m38cec ($38CEC-$39E18) of the original program.
 *
 * Waiting for the answer to a menu: the menu bar of each situation (the
 * plain menus, the overland and combat maps with their direction areas,
 * aiming at a target, choosing a member, the modify character screen),
 * the wait itself (with the animation of the picture and the time-outs),
 * the translation of the gadget clicked or the key typed into the menu
 * entry, and the list menus.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * The gadget lists (AddUiGadget) are tags and values: 5 x y width height
 * is a clickable area, 0x29 n the key code it answers (n + MenuWordCount),
 * 0x14 a flag, 0x22 the click handler, 7 the key filter.
 */
#include "pod.h"
#include "pod_vars.h"

#include "pod_keys.h"

#define MAX_HOTKEYS      20        /* pairs in MenuEntries */

extern uint8_t MenuTimedOut;               /* $72360 */
extern uint8_t SpaceKeyPressed;            /* $72363 */
extern TextLine *ListMenuCurrentEntry;   /* $74E30 */
extern uint8_t PicAnimStopped;            /* $77ABA the picture is not animated */
extern uint8_t PicAnimEnabled;            /* $77435 */
extern uint8_t CombatMenuY;               /* $74E39 cell the combat direction areas were made for:
                                             row */
extern uint8_t CombatMenuX;               /* $74E38 and column (of the view) */
extern TextLine *ListMenuFirst;           /* $74E34 first line of the list shown */
extern int16_t ListMenuFirstShown;        /* $72366 */

extern __far char MsgEditName[];         /* $39DF4 */


/* overland map with the big picture of the overland ('y', not 'P') */
#define ON_OVERLAND_MAP() (GameMode == GM_OVERLAND && BigPicId == 'y' && LoadedPicId != 'P')

/* the menus that keep the clocks of the overland map going */
#define CLOCKED_MODE() (MenuMode == MENU_MODE_PLAIN || MenuMode == MENU_MODE_CHOOSE_CHAR || \
                        MenuMode == MENU_MODE_PARTY_ORDER || MenuMode == MENU_MODE_TREASURE)

/*
 * WaitMenuEvent   [$38cec]
 * Waits for a gadget event (>= 0), animating the picture (pic_id) in the
 * plain menus (CLOCKED_MODE).  In those menus only, MenuTimeout (when
 * set) ends the wait with MenuTimedOut once that many ticks have passed
 * since anim_start, which each animation step resets: with an animated
 * picture a timeout longer than 30 ticks never comes.  The two overland clocks are kept but never
 * used.  In the other menus the original leaves the clocks unset (whatever the caller had in
 * D2-D4); they are not used there either.  Returns the gadget (0 when the treasure menu picked a
 * member).
 */
int16_t WaitMenuEvent(int16_t pic_id)
{
    int16_t event;
    int16_t click_y, click_x;          /* outputs of GetMouseClick, not used */
    int32_t stamps[5];                 /* [1..4] set, never read */
    int32_t clock_a, clock_b, anim_start;
    int8_t pic = (int8_t)pic_id;
    int8_t input;

    clock_a = clock_b = anim_start = 0;   /* unset in the original (see above) */
    GetMouseClick(MOUSE_ANY, &click_y, &click_x);
    MenuTimedOut = 0;
    if (PicAnimStopped)
        pic = 0;
    else if (PicLastFrame < 1)
        pic = 0;
    if (CLOCKED_MODE()) {
        for (LoopCounter = 1; LoopCounter <= 4; LoopCounter++)
            stamps[LoopCounter] = GetTimeoutClock();
        (void)stamps;   /* (stored as the original does; never read) */
        anim_start = GetTimeoutClock();
        clock_a = GetTimeoutClock() + 30;
        clock_b = clock_a + 50;
    }
    do {
        input = InputPending();
        event = WaitGadgetEvent();
        if (input || !CLOCKED_MODE())
            continue;
        if (ON_OVERLAND_MAP() && GetTimeoutClock() >= clock_a)
            clock_a = clock_b + 30;
        if (pic && PicAnimEnabled) {
            DrawPicFrame(3, 3, pic, PicAnimFrame);
            if (GetTimeoutClock() - anim_start >= 30) {
                PicAnimFrame++;
                if (PicAnimFrame > PicLastFrame)
                    PicAnimFrame = AnimLoopStart;
                anim_start = GetTimeoutClock();
            }
        }
        if (MenuTimeout > 0 && GetTimeoutClock() - anim_start >= MenuTimeout) {
            MenuTimedOut = 1;
            break;
        }
        if (ON_OVERLAND_MAP() && GetTimeoutClock() >= clock_b)
            clock_b = clock_a + 50;
    } while (event < 0);
    if (TreasurePartyPicked())
        event = 0;
    return event;
}

/*
 * WaitMenuChoice   [$38e8e]
 * Waits for the answer to the menu bar prepared (words[] holds its
 * words) and translates it: a word clicked or typed gives the menu entry
 * of its hot key (NO_CHOICE when none), the direction areas of the maps
 * give keypad keys, a click on the map in the aim mode moves the cursor,
 * a member clicked again gives 'S', the other keys are returned with
 * SpecialChoiceFlag set.  The menu mode goes back to MENU_MODE_PLAIN.
 */
int8_t WaitMenuChoice(int16_t pic_id, char **words)
{
    int16_t event, count;
    uint8_t choice, hotkey, n;

    event = WaitMenuEvent((int8_t)pic_id);
    if (MenuTimedOut)
        return (int8_t)MenuTimeoutKey;

    count = MenuWordCount();
    if (MenuMode == MENU_MODE_EXPLORE)
        count++;                    /* the party list gadget */

    if ((MenuMode == MENU_MODE_MAP || MenuMode == MENU_MODE_EXPLORE)
        && event > count && event <= count + 8) {
        /* one of the direction areas around the party */
        SpecialChoiceFlag = 1;
        switch (event - count) {
        case 1: choice = KEYPAD(6); break;
        case 2: choice = KEYPAD(8); break;
        case 3: choice = KEYPAD(2); break;
        case 4: choice = KEYPAD(4); break;
        case 5: choice = KEYPAD(7); break;
        case 6: choice = KEYPAD(1); break;
        case 7: choice = KEYPAD(3); break;
        case 8: choice = KEYPAD(5); break;
        }
    } else if (MenuMode == MENU_MODE_MAP && event == count + 9) {
        SpecialChoiceFlag = 1;
        choice = ' ';
    } else if (MenuMode == MENU_MODE_AIM && event > count && event != 0xff) {
        MoveAimCursorTo(event - count, TargetMapClickY, TargetMapClickX);
        choice = KEY_ESC;
    } else if (MenuMode == MENU_MODE_MODIFY && event > count && event != 0xff) {
        SetMenuWordCount(MenuWordCount() + 1);
        event -= MenuWordCount();
        choice = (uint8_t)event;      /* the field clicked */
        SetModifyFieldClicked(1);
    } else if (MenuMode == MENU_MODE_CHOOSE_CHAR && PartyListReclick) {
        choice = 'S';
    } else if (MenuMode == MENU_MODE_PARTY_ORDER && PartyListReclick) {
        choice = 'S';
    } else if (MenuMode == MENU_MODE_TREASURE && TreasurePartyPicked()) {
        choice = 'S';
    } else {
        if (event == 0) {
            /* a key */
            if (MenuBarKey > 0xff) {
                choice = KEYPAD(MenuBarKey & 0x7f);
            } else {
                choice = (uint8_t)MenuBarKey;
                if (MenuBarKey < 0x20)
                    SpecialChoiceFlag = 1;
            }
        } else {
            /* a word: the entry of its hot key */
            hotkey = (uint8_t)words[event - 1][0];
            for (n = 0; n < MAX_HOTKEYS && MenuEntries[(uint32_t)n * 2 + 1] != hotkey; n++)
                ;
            if (n < MAX_HOTKEYS)
                choice = MenuEntries[(uint32_t)n * 2];
            else
                choice = NO_CHOICE;
        }
        if (choice == KEY_BACKQUOTE)
            choice = KEY_ESC;
        if (choice > 0x14)
            SpecialChoiceFlag = 1;
    }
    MenuMode = MENU_MODE_PLAIN;
    return (int8_t)choice;
}

/*
 * SetMenuMode   [$3909a]
 * Which menu is waiting (MENU_MODE_*): changes how the menu bar and the
 * clicks are handled.
 */
void SetMenuMode(int16_t mode)
{
    MenuMode = mode;
}

/*
 * ModifyMenuChoice   [$390a2]
 * The menu of the modify character screen: the fields of the sheet are
 * clickable areas (one more for a new character).
 */
int8_t ModifyMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id)
{
    char *words[20];

    SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn) {
        AddUiGadget(G_AREA, 0x1f64, 0x1f40, 4, 0x50, G_SET_FLAG(4),
                    G_AREA, 0x1f68, 0x1f40, 4, 0x50, G_SET_FLAG(4),
                    G_AREA, 0x1f6c, 0x1f40, 4, 0x50, G_SET_FLAG(4),
                    G_AREA, 0x1f70, 0x1f40, 4, 0x50, G_SET_FLAG(4),
                    G_AREA, 0x1f74, 0x1f40, 4, 0x50, G_SET_FLAG(4),
                    G_AREA, 0x1f78, 0x1f40, 4, 0x50, G_SET_FLAG(4),
                    G_AREA, 0x1f44, 0x1f40, 4, 0x50, G_SET_FLAG(4), G_END);
        if (IsModifyingNewCharacter())
            AddUiGadget(G_SET_FLAG(1), G_END);
        AddUiGadget(G_AREA, 0x1f4c, 0x1f90, 4, 0x50, G_SET_FLAG(4), G_END);
    }
    SetMenuMode(MENU_MODE_MODIFY);
    return WaitMenuChoice((int8_t)pic_id, words);
}

/*
 * CombatMenuSpaceKey   [$391e8]
 * Key filter of the combat menu: Space selects the gadget.
 */
int32_t CombatMenuSpaceKey(int16_t gadget, int16_t key)
{
    if ((int8_t)key != ' ')
        return 0;
    SpaceKeyPressed = 1;
    GadgetMessage(gadget, GMSG_SET_FLAG + 4);
    return 1;
}

/*
 * CombatMenuChoice   [$3920c]
 * The combat menu: the eight areas around the combatant's cell (y, x) of
 * the 7 x 7 view answer the directions, Space answers ' '.
 */
int8_t CombatMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id,
                        int16_t cell_y, int16_t cell_x)
{
    char *words[20];
    uint8_t y = (uint8_t)cell_y, x = (uint8_t)cell_x;
    uint8_t choice;

    if (CombatMenuY != y || CombatMenuX != x) {
        InvalidateMenuBar();
        CombatMenuY = y;
        CombatMenuX = x;
    }
    SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, y * CELL_SIZE + 0x1f44, 0x1f40, 0xc, x * CELL_SIZE + 4,
                        GMSG_POINTER, 9, G_SET_FLAG(4),
                    G_AREA, 0x1f40, x * CELL_SIZE + 0x1f44, y * CELL_SIZE + 2, 0xc,
                        GMSG_POINTER, 0xb, G_SET_FLAG(4),
                    G_AREA, y * CELL_SIZE + 0x1f44, x * CELL_SIZE + 0x1f4e, 0xc,
                        (6 - x) * CELL_SIZE + 6, GMSG_POINTER, 5, G_SET_FLAG(4),
                    G_AREA, y * CELL_SIZE + 0x1f52, x * CELL_SIZE + 0x1f42, (6 - y) * CELL_SIZE + 4,
                        0xc, GMSG_POINTER, 7, G_SET_FLAG(4), G_END);
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, 0x1f40, 0x1f40, y * CELL_SIZE + 4, x * CELL_SIZE + 4,
                        GMSG_POINTER, 0xa, G_SET_FLAG(4),
                    G_AREA, 0x1f40, x * CELL_SIZE + 0x1f50, y * CELL_SIZE + 4,
                        (6 - x) * CELL_SIZE + 4, GMSG_POINTER, 4, G_SET_FLAG(4),
                    G_AREA, y * CELL_SIZE + 0x1f50, x * CELL_SIZE + 0x1f50, (6 - y) * CELL_SIZE + 4,
                        (6 - x) * CELL_SIZE + 4, GMSG_POINTER, 6, G_SET_FLAG(4),
                    G_AREA, y * CELL_SIZE + 0x1f50, 0x1f40, (6 - y) * CELL_SIZE + 4,
                        x * CELL_SIZE + 4, GMSG_POINTER, 8, G_SET_FLAG(4), G_END);
    if (MenuBarDrawn)
        AddUiGadget(G_KEY_HANDLER, CombatMenuSpaceKey, G_END);
    SetMenuMode(MENU_MODE_MAP);
    choice = WaitMenuChoice((int8_t)pic_id, words);
    if (SpaceKeyPressed) {
        SpaceKeyPressed = 0;
        choice = ' ';
    }
    return (int8_t)choice;
}

/*
 * TargetMenuChoice   [$394a8]
 * The aim menu: the four edges of the combat map scroll it (direction
 * keys), a click inside goes to TargetMapClickHandler.
 */
int8_t TargetMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id)
{
    char *words[20];

    SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, 0x1f44, 0x1f40, 0x54, 4,
                        GMSG_POINTER, 9, G_SET_FLAG(4), G_CALLBACK, TargetMapClickHandler,
                    G_AREA, 0x1f40, 0x1f44, 4, 0x54,
                        GMSG_POINTER, 0xb, G_SET_FLAG(4), G_CALLBACK, TargetMapClickHandler,
                    G_AREA, 0x1f44, 0x1f98, 0x54, 8,
                        GMSG_POINTER, 5, G_SET_FLAG(4), G_CALLBACK, TargetMapClickHandler,
                    G_AREA, 0x1f98, 0x1f44, 0xc, 0x54,
                        GMSG_POINTER, 7, G_SET_FLAG(4), G_CALLBACK, TargetMapClickHandler,
                    G_END);
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, 0x1f44, 0x1f44, 0x54, 0x54,
                        GMSG_POINTER, 0x1c, G_SET_FLAG(4), G_CALLBACK,
                    TargetMapClickHandler, G_END);
    return WaitMenuChoice((int8_t)pic_id, words);
}

/*
 * ChooseCharMenuChoice   [$395e0]
 * Choosing a member: the party list (higher up in the party menu).
 */
int8_t ChooseCharMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id)
{
    char *words[20];

    SetMenuMode(MENU_MODE_CHOOSE_CHAR);
    SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (GameMode == GM_PARTY_MENU) {
        PartyListY = 0x1f50;
        PartyListX = 0x1f44;
    } else {
        PartyListY = 0x1f50;
        PartyListX = 0x1f84;
    }
    AddPartyListGadget(PartyListY, PartyListX);
    PartyListReclick = 0;
    return WaitMenuChoice((int8_t)pic_id, words);
}

/*
 * WaitContinue   [$39666]
 * A menu with the party list; the press-Return text gives the prompt
 * to go on instead (answer Return).
 */
int8_t WaitContinue(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id)
{
    char *words[20];
    uint8_t choice;

    PartyListY = 0x1f50;
    PartyListX = 0x1f84;
    if (StringsEqualNoCase(hotkeys, TextPressToContinue)) {
        SetMenuWordCount(1);
        SetMenuMode(MENU_MODE_PLAIN);
        ShowPressReturn();
        AddPartyListGadget(PartyListY, PartyListX);
        WaitMenuChoice((int8_t)pic_id, NULL);
        SpecialChoiceFlag = 0;
        choice = '\r';
    } else {
        if (MenuMode != MENU_MODE_TREASURE && MenuMode != MENU_MODE_PARTY_ORDER)
            SetMenuMode(MENU_MODE_PLAIN);
        SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                        &((struct WordBytes *)&all_keys)->low));
        AddPartyListGadget(PartyListY, PartyListX);
        choice = WaitMenuChoice((int8_t)pic_id, words);
    }
    return (int8_t)choice;
}

/*
 * ExploreMenuChoice   [$39734]
 * The menu of the 3D view: the party list and four areas of the view
 * (turn left, forward, turn right, turn around).
 */
int8_t ExploreMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id)
{
    char *words[20];

    PartyListY = 0x1f50;
    PartyListX = 0x1f84;
    SetMenuMode(MENU_MODE_EXPLORE);
    SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    AddPartyListGadget(PartyListY, PartyListX);
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, 0x1f40, 0x1f40, 0x32, 0x14, GMSG_POINTER, 0x1a, G_SET_FLAG(4),
                    G_AREA, 0x1f40, 0x1f54, 0x32, 0x1c, GMSG_POINTER, 0xb, G_SET_FLAG(4),
                    G_AREA, 0x1f40, 0x1f70, 0x32, 0x14, GMSG_POINTER, 0x19, G_SET_FLAG(4),
                    G_AREA, 0x1f72, 0x1f40, 0x1e, 0x44, GMSG_POINTER, 0x1b, G_SET_FLAG(4), G_END);
    return WaitMenuChoice((int8_t)pic_id, words);
}

/*
 * OverlandMenuChoice   [$39834]
 * The overland map: the eight areas around the party's square (y, x),
 * 4 units per square, and the square itself.
 */
int8_t OverlandMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id,
                          int16_t square_y, int16_t square_x)
{
    char *words[20];
    uint8_t y = (uint8_t)square_y, x = (uint8_t)square_x;

    InvalidateMenuBar();
    y <<= 2;
    x <<= 2;
    SetMenuMode(MENU_MODE_MAP);
    SetMenuWordCount(PrepareMenuBar(hotkeys, words, prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, y + 0x1f42, 0x1f3f, 6, x + 3,
                        GMSG_POINTER, 9, G_SET_FLAG(4),
                    G_AREA, 0x1f3f, x + 0x1f42, y + 3, 6,
                        GMSG_POINTER, 0xb, G_SET_FLAG(4),
                    G_AREA, y + 0x1f42, x + 0x1f48, 6, 0xff - x,
                        GMSG_POINTER, 5, G_SET_FLAG(4),
                    G_AREA, y + 0x1f48, x + 0x1f42, 0xff - y, 6,
                        GMSG_POINTER, 7, G_SET_FLAG(4), G_END);
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, 0x1f3f, 0x1f3f, y + 3, x + 3,
                        GMSG_POINTER, 0xa, G_SET_FLAG(4),
                    G_AREA, 0x1f3f, x + 0x1f48, y + 3, 0xff - x,
                        GMSG_POINTER, 4, G_SET_FLAG(4),
                    G_AREA, y + 0x1f48, x + 0x1f48, 0xff - y, 0xff - x,
                        GMSG_POINTER, 6, G_SET_FLAG(4),
                    G_AREA, y + 0x1f48, 0x1f3f, 0xff - y, x + 3,
                        GMSG_POINTER, 8, G_SET_FLAG(4), G_END);
    if (MenuBarDrawn)
        AddUiGadget(G_AREA, y + 0x1f42, x + 0x1f42, 6, 6,
                        GMSG_POINTER, 3, G_END);
    return WaitMenuChoice((int8_t)pic_id, words);
}

/*
 * ChooseMenu   [$39a7a]
 * The plain menu: prompt and words; the press-Return text gives the
 * prompt to go on instead (answer Return).
 */
int8_t ChooseMenu(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id)
{
    char *words[20];
    int8_t pic = (int8_t)pic_id;
    uint8_t choice;

    if (StringsEqualNoCase(hotkeys, TextPressToContinue)) {
        PressReturnMenu(pic);
        choice = '\r';
        SpecialChoiceFlag = 0;
    } else {
        PrepareMenuBar(hotkeys, words, prompt, &((struct WordBytes *)&all_keys)->low);
        choice = WaitMenuChoice(pic, words);
    }
    return (int8_t)choice;
}

/*
 * ListMenuGetEntry   [$39ae4]
 * The line `index` of the list shown (index < 0: the line after the
 * current one); *header gets its header flag.  NULL past the end.
 */
TextLine *ListMenuGetEntry(int16_t index, uint8_t *header)
{
    int16_t n;

    if (index < 0) {
        if (ListMenuCurrentEntry->next == NULL)
            return NULL;
        ListMenuCurrentEntry = ListMenuCurrentEntry->next;
    } else {
        ListMenuCurrentEntry = ListMenuFirst;
        for (n = 0; n < index; n++) {
            if (ListMenuCurrentEntry == NULL)
                return NULL;
            ListMenuCurrentEntry = ListMenuCurrentEntry->next;
        }
    }
    if (ListMenuCurrentEntry == NULL)
        return NULL;
    *header = ListMenuCurrentEntry->header;
    return ListMenuCurrentEntry;
}

/*
 * ListMenuRefresh   [$39b4e]
 * Callback of the list box.
 */
int32_t ListMenuRefresh(void)
{
    GadgetMessage(1, GMSG_ACTIVATE);
    return 1;
}

/*
 * ListMenu   [$39b60]
 * Shows the list of text lines `list` in the box (left, top) - (right,
 * bottom) (columns and rows) under the menu bar and waits: a line clicked
 * answers with the menu entry of the first word of the bar, a word with
 * its entry, Esc with KEY_ESC.  *position (a word) is the line
 * highlighted, moved past a header line; *chosen gets the line.  *redraw
 * is passed to the list box and cleared.  Without a list the answer is
 * KEY_ESC and only the copy of `chosen` on the stack is cleared (sic).
 */
int8_t ListMenu(char *prompt, char *hotkeys, int16_t left, int16_t top, int16_t right,
                int16_t bottom, TextLine *list, int16_t unused_8, int16_t unused_9, uint8_t *redraw,
                int16_t *position, TextLine **chosen)
{
    char *words[20];
    union WordOrBytes all_keys;       /* never set: PrepareMenuBar reads its low byte */
    struct ListBox box;
    union WordOrBytes header;         /* ListMenuGetEntry writes its low byte */
    int16_t *pos = position;
    int16_t count, event, lines;
    TextLine *line;
    uint8_t key, choice, n;

    if (list == NULL) {
        chosen = NULL;              /* sic: the argument, not *chosen */
        return KEY_ESC;
    }
    count = PrepareMenuBar(hotkeys, words, prompt, &all_keys.bytes.low);
    box.first = MaxWord(0, MinWord(*pos, ListMenuFirstShown));
    ListMenuFirst = list;
    lines = 0;
    for (line = list; line != NULL; line = line->next) {
        if (lines == *pos && line->header)
            (*pos)++;
        lines++;
    }
    box.top = (int8_t)top << 2;
    box.left = (int8_t)left << 2;
    box.lines = (int8_t)bottom - (int8_t)top;
    box.width = (int8_t)right - (int8_t)left;
    box.scroll_bar = ((int8_t)bottom - (int8_t)top < lines) ? 2 : 0;
    box.selected = *pos;
    box.gadget = count + 1;
    box.get_entry = ListMenuGetEntry;
    box.activate = ListMenuRefresh;
    box.on_change = 0;
    if (box.scroll_bar) {
        if ((int8_t)right == BOX_RIGHT)
            box.width--;
    } else if ((int8_t)right != BOX_RIGHT) {
        box.width++;
    }

    InvalidateMenuBar();
    BeginGadgets();
    DrawOnHiddenScreen(1);
    SetDrawMode(1);
    ClearStatusLine();
    AddMenuBarGadgets(count, words, prompt, 0, 1);
    DrawGadgets(1);
    SetDrawMode(0);
    UpdateScreen();
    ListBoxInit(&box, (int8_t)*redraw);
    *redraw = 0;
    GadgetMessage(1, GMSG_HOTKEY2, 0x40);
    event = WaitMenuEvent(0);
    if (MenuTimedOut)
        return (int8_t)MenuTimeoutKey;
    EndGadgets();

    if (event == 0) {
        key = KEY_ESC;
        SpecialChoiceFlag = 1;
    } else if (event > count) {
        key = words[0][0];          /* a line of the list */
    } else {
        key = words[event - 1][0];
    }
    for (n = 0; n < MAX_HOTKEYS && MenuEntries[(uint32_t)n * 2 + 1] != key; n++)
        ;
    if (n < MAX_HOTKEYS)
        choice = MenuEntries[(uint32_t)n * 2];
    else if (key == KEY_ESC)
        choice = KEY_ESC;
    else
        choice = NO_CHOICE;

    *pos = box.selected;
    ListMenuGetEntry(*pos, &header.bytes.low);
    *chosen = ListMenuCurrentEntry;
    ListMenuFirstShown = box.first;
    return (int8_t)choice;
}

/*
 * SelectModifyField   [$39d90]
 * Changes the field edited in the modify character screen; editing the
 * name hides the pointer and shows its prompt.
 */
void SelectModifyField(int16_t field)
{
    uint8_t new_field = (uint8_t)field;

    if (new_field == FIELD_NAME && ModifyField != FIELD_NAME) {
        HidePointer();
        ClearStatusLine();
        PrintAt(0, STATUS_ROW, COLOUR_NORMAL, BACKGROUND_LOW, MsgEditName);
        DrawModifyField(0, FIELD_NAME);
    } else if (ModifyField == FIELD_NAME && new_field != FIELD_NAME) {
        FlushKeys();
        ShowPointer();
    }
    ModifyField = new_field;
}
