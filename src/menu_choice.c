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
#define KEY_BACKQUOTE    0x60
#define NO_ENTRY         0xff

/* MenuMode */
#define MODE_EXPLORE     1
#define MODE_PLAIN       2
#define MODE_MAP         4         /* overland or combat map: direction areas */
#define MODE_AIM         5         /* aiming on the combat map */
#define MODE_CHOOSE_CHAR 7
#define MODE_MODIFY      10
#define MODE_TREASURE    0x0c
#define MODE_PARTY_ORDER 0x0d

#define FIELD_NAME       6         /* ModifyField: the name is being edited */
#define LIST_RIGHT_EDGE  0x26      /* right column of a full-width list */
#define CELL             12        /* pixels of a combat map cell */

extern uint16_t MenuMode;                   /* $7235E */
extern uint8_t MenuTimedOut;               /* $72360 */
extern uint8_t MenuTimeoutKey;             /* $77922 answer of a timed-out menu */
extern int32_t  MenuTimeout;                /* $7791E ticks before a menu times out (0 never) */
extern uint8_t SpaceKeyPressed;            /* $72363 */
extern int16_t  MenuBarKey;                 /* $74F2E */
extern uint8_t PartyListReclick;           /* $72362 */
extern int16_t  PartyListX;                 /* $77930 */
extern int16_t  PartyListY;                 /* $77932 */
extern uint8_t GameMode;                   /* $75B12 */
extern uint8_t BigPicId;                   /* $76951 */
extern uint8_t LoadedPicId;                /* $75B40 */
extern uint8_t PicLastFrame;               /* $77AB8 */
extern uint8_t PicAnimFrame;               /* $77AB9 */
extern uint8_t AnimLoopStart;              /* $77AB7 */
extern int8_t  ModifyField;                /* $72368 */
extern TextLine *ListMenuCurrentEntry;   /* $74E30 */
extern uint8_t MenuBarDrawn;              /* $74F2C PrepareMenuBar drew the bar again */
extern int16_t TargetMapClickX;           /* $74F88 */
extern int16_t TargetMapClickY;           /* $74F86 */
extern uint8_t PicAnimStopped;            /* $77ABA the picture is not animated */
extern uint8_t PicAnimEnabled;            /* $77435 */
extern uint8_t CombatMenuX;               /* $74E39 cell the combat direction areas were made for */
extern uint8_t CombatMenuY;               /* $74E38 */
extern uint8_t *TextPressToContinue;          /* $731BA menu text meaning "Press Return" */
extern TextLine *ListMenuFirst;           /* $74E34 first line of the list shown */
extern int16_t ListMenuFirstShown;        /* $72366 */

extern __far char MsgEditName[];         /* $39DF4 */

/* AddUiGadget reads a list of tags and values, ended by 0 */
typedef void (*GadgetListFn)(int16_t tag, ...);
#define AddGadgetList ((GadgetListFn)AddUiGadget)

/* overland map with the big picture of the overland ('y', not 'P') */
#define ON_OVERLAND_MAP() (GameMode == GM_OVERLAND && BigPicId == 'y' && LoadedPicId != 'P')

/* the menus that keep the clocks of the overland map going */
#define CLOCKED_MODE() (MenuMode == MODE_PLAIN || MenuMode == MODE_CHOOSE_CHAR || \
                        MenuMode == MODE_PARTY_ORDER || MenuMode == MODE_TREASURE)

/*
 * WaitMenuEvent   [$38cec]
 * Waits for a gadget event (>= 0), animating the picture (pic_id) in the
 * plain menus; a menu with MenuTimeout set ends after that many ticks
 * with MenuTimedOut.  The two overland clocks are kept but never used.
 * In the other menus the original leaves the clocks unset (whatever the
 * caller had in D2-D4); they are not used there either.
 * Returns the gadget (0 when the treasure menu picked a member).
 */
int16_t WaitMenuEvent(int16_t pic_id)
{
    int16_t event;
    int16_t click_x, click_y;          /* outputs of GetMouseClick, not used */
    int32_t stamps[5];                 /* [1..4] set, never read */
    int32_t clock_a, clock_b, anim_start;
    int8_t pic = (int8_t)pic_id;
    int8_t input;

    clock_a = clock_b = anim_start = 0;   /* unset in the original (see above) */
    GetMouseClick(7, (uint8_t *)&click_x, (uint8_t *)&click_y);
    MenuTimedOut = 0;
    if (PicAnimStopped)
        pic = 0;
    else if (PicLastFrame < 1)
        pic = 0;
    if (CLOCKED_MODE()) {
        for (LoopCounter = 1; LoopCounter <= 4; LoopCounter++)
            stamps[LoopCounter] = GetTimeoutClock();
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
 * of its hot key (NO_ENTRY when none), the direction areas of the maps
 * give keypad keys, a click on the map in the aim mode moves the cursor,
 * a member clicked again gives 'S', the other keys are returned with
 * SpecialChoiceFlag set.  The menu mode goes back to MODE_PLAIN.
 */
int8_t WaitMenuChoice(int16_t pic_id, uint8_t *words)
{
    uint8_t **word = (uint8_t **)words;
    int16_t event, count;
    uint8_t choice, hotkey, n;

    event = WaitMenuEvent((int8_t)pic_id);
    if (MenuTimedOut)
        return (int8_t)MenuTimeoutKey;

    count = MenuWordCount();
    if (MenuMode == MODE_EXPLORE)
        count++;                    /* the party list gadget */

    if ((MenuMode == MODE_MAP || MenuMode == MODE_EXPLORE) && event > count && event <= count + 8) {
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
    } else if (MenuMode == MODE_MAP && event == count + 9) {
        SpecialChoiceFlag = 1;
        choice = ' ';
    } else if (MenuMode == MODE_AIM && event > count && event != 0xff) {
        MoveAimCursorTo(event - count, TargetMapClickX, TargetMapClickY);
        choice = KEY_ESC;
    } else if (MenuMode == MODE_MODIFY && event > count && event != 0xff) {
        SetMenuWordCount(MenuWordCount() + 1);
        event -= MenuWordCount();
        choice = (uint8_t)event;      /* the field clicked */
        SetModifyFieldClicked(1);
    } else if (MenuMode == MODE_CHOOSE_CHAR && PartyListReclick) {
        choice = 'S';
    } else if (MenuMode == MODE_PARTY_ORDER && PartyListReclick) {
        choice = 'S';
    } else if (MenuMode == MODE_TREASURE && TreasurePartyPicked()) {
        choice = 'S';
    } else {
        if (event == 0) {
            /* a key */
            if (MenuBarKey > 0xff) {
                choice = (MenuBarKey & 0x7f) + 0x80;
            } else {
                choice = (uint8_t)MenuBarKey;
                if (MenuBarKey < 0x20)
                    SpecialChoiceFlag = 1;
            }
        } else {
            /* a word: the entry of its hot key */
            hotkey = word[event - 1][0];
            for (n = 0; n < MAX_HOTKEYS && MenuEntries[(uint32_t)n * 2 + 1] != hotkey; n++)
                ;
            if (n < MAX_HOTKEYS)
                choice = MenuEntries[(uint32_t)n * 2];
            else
                choice = NO_ENTRY;
        }
        if (choice == KEY_BACKQUOTE)
            choice = KEY_ESC;
        if (choice > 0x14)
            SpecialChoiceFlag = 1;
    }
    MenuMode = MODE_PLAIN;
    return (int8_t)choice;
}

/*
 * SetMenuMode   [$3909a]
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
int8_t ModifyMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id)
{
    uint8_t *words[20];

    SetMenuWordCount(PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn) {
        AddGadgetList(5, 0x1f64, 0x1f40, 4, 0x50, 0x14,
                      5, 0x1f68, 0x1f40, 4, 0x50, 0x14,
                      5, 0x1f6c, 0x1f40, 4, 0x50, 0x14,
                      5, 0x1f70, 0x1f40, 4, 0x50, 0x14,
                      5, 0x1f74, 0x1f40, 4, 0x50, 0x14,
                      5, 0x1f78, 0x1f40, 4, 0x50, 0x14,
                      5, 0x1f44, 0x1f40, 4, 0x50, 0x14, 0);
        if (IsModifyingNewCharacter())
            AddGadgetList(0x11, 0);
        AddGadgetList(5, 0x1f4c, 0x1f90, 4, 0x50, 0x14, 0);
    }
    SetMenuMode(MODE_MODIFY);
    return WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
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
    GadgetMessage(gadget, 0x14);
    return 1;
}

/*
 * CombatMenuChoice   [$3920c]
 * The combat menu: the eight areas around the combatant's cell (x, y) of
 * the 7 x 7 view answer the directions, Space answers ' '.
 */
int8_t CombatMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id, int16_t cell_x, int16_t cell_y)
{
    uint8_t *words[20];
    uint8_t x = (uint8_t)cell_x, y = (uint8_t)cell_y;
    uint8_t choice;

    if (CombatMenuX != x || CombatMenuY != y) {
        InvalidateMenuBar();
        CombatMenuX = x;
        CombatMenuY = y;
    }
    SetMenuWordCount(PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn)
        AddGadgetList(5, x * CELL + 0x1f44, 0x1f40, 0xc, y * CELL + 4, 0x29, 9, 0x14,
                      5, 0x1f40, y * CELL + 0x1f44, x * CELL + 2, 0xc, 0x29, 0xb, 0x14,
                      5, x * CELL + 0x1f44, y * CELL + 0x1f4e, 0xc, (6 - y) * CELL + 6, 0x29, 5, 0x14,
                      5, x * CELL + 0x1f52, y * CELL + 0x1f42, (6 - x) * CELL + 4, 0xc, 0x29, 7, 0x14, 0);
    if (MenuBarDrawn)
        AddGadgetList(5, 0x1f40, 0x1f40, x * CELL + 4, y * CELL + 4, 0x29, 0xa, 0x14,
                      5, 0x1f40, y * CELL + 0x1f50, x * CELL + 4, (6 - y) * CELL + 4, 0x29, 4, 0x14,
                      5, x * CELL + 0x1f50, y * CELL + 0x1f50, (6 - x) * CELL + 4, (6 - y) * CELL + 4, 0x29, 6, 0x14,
                      5, x * CELL + 0x1f50, 0x1f40, (6 - x) * CELL + 4, y * CELL + 4, 0x29, 8, 0x14, 0);
    if (MenuBarDrawn)
        AddGadgetList(7, (int32_t)CombatMenuSpaceKey, 0);
    SetMenuMode(MODE_MAP);
    choice = WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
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
int8_t TargetMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id)
{
    uint8_t *words[20];

    SetMenuWordCount(PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn)
        AddGadgetList(5, 0x1f44, 0x1f40, 0x54, 4, 0x29, 9, 0x14, 0x22, (int32_t)TargetMapClickHandler,
                      5, 0x1f40, 0x1f44, 4, 0x54, 0x29, 0xb, 0x14, 0x22, (int32_t)TargetMapClickHandler,
                      5, 0x1f44, 0x1f98, 0x54, 8, 0x29, 5, 0x14, 0x22, (int32_t)TargetMapClickHandler,
                      5, 0x1f98, 0x1f44, 0xc, 0x54, 0x29, 7, 0x14, 0x22, (int32_t)TargetMapClickHandler,
                      0);
    if (MenuBarDrawn)
        AddGadgetList(5, 0x1f44, 0x1f44, 0x54, 0x54, 0x29, 0x1c, 0x14, 0x22,
                      (int32_t)TargetMapClickHandler, 0);
    return WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
}

/*
 * ChooseCharMenuChoice   [$395e0]
 * Choosing a member: the party list (higher up in the party menu).
 */
int8_t ChooseCharMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id)
{
    uint8_t *words[20];

    SetMenuMode(MODE_CHOOSE_CHAR);
    SetMenuWordCount(PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (GameMode == GM_PARTY_MENU) {
        PartyListX = 0x1f50;
        PartyListY = 0x1f44;
    } else {
        PartyListX = 0x1f50;
        PartyListY = 0x1f84;
    }
    AddPartyListGadget(PartyListX, PartyListY);
    PartyListReclick = 0;
    return WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
}

/*
 * WaitContinue   [$39666]
 * A menu with the party list; the "Press Return" text gives the prompt
 * to go on instead (answer Return).
 */
int8_t WaitContinue(int32_t prompt, uint8_t *hotkeys, int16_t all_keys, int16_t pic_id)
{
    uint8_t *words[20];
    uint8_t choice;

    PartyListX = 0x1f50;
    PartyListY = 0x1f84;
    if (StringsEqualNoCase(hotkeys, TextPressToContinue)) {
        SetMenuWordCount(1);
        SetMenuMode(MODE_PLAIN);
        ShowPressReturn();
        AddPartyListGadget(PartyListX, PartyListY);
        WaitMenuChoice((int8_t)pic_id, NULL);
        SpecialChoiceFlag = 0;
        choice = '\r';
    } else {
        if (MenuMode != MODE_TREASURE && MenuMode != MODE_PARTY_ORDER)
            SetMenuMode(MODE_PLAIN);
        SetMenuWordCount(PrepareMenuBar((int32_t)hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                        &((struct WordBytes *)&all_keys)->low));
        AddPartyListGadget(PartyListX, PartyListY);
        choice = WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
    }
    return (int8_t)choice;
}

/*
 * ExploreMenuChoice   [$39734]
 * The menu of the 3D view: the party list and four areas of the view
 * (turn left, forward, turn right, turn around).
 */
int8_t ExploreMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id)
{
    uint8_t *words[20];

    PartyListX = 0x1f50;
    PartyListY = 0x1f84;
    SetMenuMode(MODE_EXPLORE);
    SetMenuWordCount(PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    AddPartyListGadget(PartyListX, PartyListY);
    if (MenuBarDrawn)
        AddGadgetList(5, 0x1f40, 0x1f40, 0x32, 0x14, 0x29, 0x1a, 0x14,
                      5, 0x1f40, 0x1f54, 0x32, 0x1c, 0x29, 0xb, 0x14,
                      5, 0x1f40, 0x1f70, 0x32, 0x14, 0x29, 0x19, 0x14,
                      5, 0x1f72, 0x1f40, 0x1e, 0x44, 0x29, 0x1b, 0x14, 0);
    return WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
}

/*
 * OverlandMenuChoice   [$39834]
 * The overland map: the eight areas around the party's square (x, y),
 * 4 units per square, and the square itself.
 */
int8_t OverlandMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id, int16_t square_x, int16_t square_y)
{
    uint8_t *words[20];
    uint8_t x = (uint8_t)square_x, y = (uint8_t)square_y;

    InvalidateMenuBar();
    x <<= 2;
    y <<= 2;
    SetMenuMode(MODE_MAP);
    SetMenuWordCount(PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt,
                                    &((struct WordBytes *)&all_keys)->low));
    if (MenuBarDrawn)
        AddGadgetList(5, x + 0x1f42, 0x1f3f, 6, y + 3, 0x29, 9, 0x14,
                      5, 0x1f3f, y + 0x1f42, x + 3, 6, 0x29, 0xb, 0x14,
                      5, x + 0x1f42, y + 0x1f48, 6, 0xff - y, 0x29, 5, 0x14,
                      5, x + 0x1f48, y + 0x1f42, 0xff - x, 6, 0x29, 7, 0x14, 0);
    if (MenuBarDrawn)
        AddGadgetList(5, 0x1f3f, 0x1f3f, x + 3, y + 3, 0x29, 0xa, 0x14,
                      5, 0x1f3f, y + 0x1f48, x + 3, 0xff - y, 0x29, 4, 0x14,
                      5, x + 0x1f48, y + 0x1f48, 0xff - x, 0xff - y, 0x29, 6, 0x14,
                      5, x + 0x1f48, 0x1f3f, 0xff - x, y + 3, 0x29, 8, 0x14, 0);
    if (MenuBarDrawn)
        AddGadgetList(5, x + 0x1f42, y + 0x1f42, 6, 6, 0x29, 3, 0);
    return WaitMenuChoice((int8_t)pic_id, (uint8_t *)words);
}

/*
 * ChooseMenu   [$39a7a]
 * The plain menu: prompt and words; the "Press Return" text gives the
 * prompt to go on instead (answer Return).
 */
int8_t ChooseMenu(int32_t prompt, uint8_t *hotkeys, int16_t all_keys, int16_t pic_id)
{
    uint8_t *words[20];
    int8_t pic = (int8_t)pic_id;
    uint8_t choice;

    if (StringsEqualNoCase(hotkeys, TextPressToContinue)) {
        PressReturnMenu(pic);
        choice = '\r';
        SpecialChoiceFlag = 0;
    } else {
        PrepareMenuBar((int32_t)hotkeys, (uint8_t *)words, (uint8_t *)prompt, &((struct WordBytes *)&all_keys)->low);
        choice = WaitMenuChoice(pic, (uint8_t *)words);
    }
    return (int8_t)choice;
}

/*
 * ListMenuGetEntry   [$39ae4]
 * The line `index` of the list shown (index < 0: the line after the
 * current one); *header gets its header flag.  NULL past the end.
 */
int32_t ListMenuGetEntry(int16_t index, uint8_t *header)
{
    int16_t n;

    if (index < 0) {
        if (ListMenuCurrentEntry->next == NULL)
            return 0;
        ListMenuCurrentEntry = ListMenuCurrentEntry->next;
    } else {
        ListMenuCurrentEntry = ListMenuFirst;
        for (n = 0; n < index; n++) {
            if (ListMenuCurrentEntry == NULL)
                return 0;
            ListMenuCurrentEntry = ListMenuCurrentEntry->next;
        }
    }
    if (ListMenuCurrentEntry == NULL)
        return 0;
    *header = ListMenuCurrentEntry->header;
    return (int32_t)ListMenuCurrentEntry;
}

/*
 * ListMenuRefresh   [$39b4e]
 * Callback of the list box.
 */
int32_t ListMenuRefresh(void)
{
    GadgetMessage(1, 4);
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
int8_t ListMenu(int32_t prompt, int32_t hotkeys, int16_t left, int16_t top, int16_t right, int16_t bottom,
              Player *list, int16_t unused_8, int16_t unused_9, uint8_t *redraw, uint8_t *position,
              uint8_t *chosen)
{
    uint8_t *words[20];
    union WordOrBytes all_keys;       /* never set: PrepareMenuBar reads its low byte */
    struct ListBox box;
    union WordOrBytes header;         /* ListMenuGetEntry writes its low byte */
    int16_t *pos = (int16_t *)position;
    int16_t count, event, lines;
    TextLine *line;
    uint8_t key, choice, n;

    if (list == NULL) {
        chosen = NULL;              /* sic: the argument, not *chosen */
        return KEY_ESC;
    }
    count = PrepareMenuBar(hotkeys, (uint8_t *)words, (uint8_t *)prompt, &all_keys.bytes.low);
    box.first = MaxWord(0, MinWord(*pos, ListMenuFirstShown));
    ListMenuFirst = (TextLine *)list;
    lines = 0;
    for (line = (TextLine *)list; line != NULL; line = line->next) {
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
    box.get_entry = (int32_t (*)(int16_t, uint8_t *))ListMenuGetEntry;
    box.activate = (int8_t (*)(void))ListMenuRefresh;
    box.on_change = 0;
    if (box.scroll_bar) {
        if ((int8_t)right == LIST_RIGHT_EDGE)
            box.width--;
    } else if ((int8_t)right != LIST_RIGHT_EDGE) {
        box.width++;
    }

    InvalidateMenuBar();
    BeginGadgets();
    DrawOnFrontScreen(1);
    SetDrawMode(1);
    ClearStatusLine();
    AddMenuBarGadgets(count, (uint8_t *)words, (uint8_t *)prompt, 0, 1);
    DrawGadgets(1);
    SetDrawMode(0);
    UpdateScreen();
    ListBoxInit((uint8_t *)&box, (int8_t)*redraw);
    *redraw = 0;
    GadgetMessage(1, 0x21, 0x40);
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
        choice = NO_ENTRY;

    *pos = box.selected;
    ListMenuGetEntry(*pos, &header.bytes.low);
    *(TextLine **)chosen = ListMenuCurrentEntry;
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
    int8_t new_field = (int8_t)field;

    if (new_field == FIELD_NAME && ModifyField != FIELD_NAME) {
        HidePointer();
        ClearStatusLine();
        PrintAt(0, 0x18, 10, 6, (int32_t)MsgEditName);
        DrawModifyField(0, FIELD_NAME);
    } else if (ModifyField == FIELD_NAME && new_field != FIELD_NAME) {
        FlushKeys();
        ShowPointer();
    }
    ModifyField = new_field;
}
