/* list_box.c - module m33fc6 ($33FC6-$351EA) of the original program.
 *
 * A small menu that picks the party member for a command of the sheet;
 * the double click timer; the hit points of the levels of a character
 * (largest possible, rolled for a new level or taken back for a lost
 * one); the scrolling list box used by ListMenu (drawing, selection,
 * keys, mouse, scroll bar); the request for the save disk.
 *
 * Positions in a list box are kept in quarters of a character cell; the
 * original adds 8000 before dividing by 4 and takes it off again (to
 * round negative values down): kept as it is.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

/* the program's table of text pointers (DATA $73252-$735AA): the entries
 * without a name of their own are reached from EmptyTextPtr ($7347A) */

/* messages of this module (code hunk) */
extern __far char FmtListText1[];        /* $34A16 "%s" */
extern __far char FmtListText2[];        /* $34A19 "%s" */
extern __far char FmtListText3[];        /* $34A1C "%s" */
extern __far char FmtListText4[];        /* $34A1F "%s" */
extern __far char FmtListText5[];        /* $34A22 "%s" */
extern __far char FmtListText6[];        /* $34A25 "%s" */
extern __far char FmtListText7[];        /* $350C4 "%s" */
extern __far char FmtListText8[];        /* $350C7 "%s" */
extern __far char MsgInsertSaveDisk[];   /* $351CC */
extern __far char SaveDiskMenuText[];    /* $351E2 */

#define DOUBLE_CLICK_TICKS 0x30

/* the next entry of a list (after the one asked last) */
#define NEXT_ENTRY       (-1)

/* scroll bars of a list box (ListBox.scroll_bar) */
#define BAR_BUTTONS      1
#define BAR_SLIDER       2

/* screen column/row of a position in quarters (with VIRTUAL_ORIGIN added) */
#define TEXT_POS(q)      ((int16_t)((q) - VIRTUAL_ORIGIN) >> 2)

/*
 * PickCharacterMenu   [$33fc6]
 * The menu keys move the highlight in the party list; Esc gives 1.  Only
 * answers above 1 end the menu, so the result is always 0.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t PickCharacterMenu(void)
{
    uint8_t keys_before = PartyListKeys;
    uint8_t choice;

    PartyListKeys = 1;
    do {
        MenuInitEntries(1);
        choice = ChooseMenu(PickMenuTitle, ChoiceMenuText, 1, 0);
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC) {
                choice = 1;
                SpecialChoiceFlag = 0;
            } else {
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
            }
        }
    } while (SpecialChoiceFlag || choice <= 1);
    PrintPartyRow(CurrentPlayer, 1);
    PartyListKeys = keys_before;
    return choice == 0;
}

/*
 * ResetDoubleClickTimer   [$34060]
 * Starts the double-click interval from now (LastClickTicks).
 */
void ResetDoubleClickTimer(void)
{
    LastClickTicks = GetTicks();
}

/*
 * IsDoubleClick   [$3406a]
 * A click less than $30 ticks after the one before.
 */
int8_t IsDoubleClick(void)
{
    int32_t now = GetTicks();
    int8_t quick = now - LastClickTicks < DOUBLE_CLICK_TICKS;

    LastClickTicks = now;
    return quick;
}

/*
 * MaxPossibleHitPoints   [$34096]
 * The largest number of hit points the character can have with his levels:
 * every hit die at its maximum (plus the constitution bonus), then the
 * fixed points of the levels beyond the hit dice; for a multi-class
 * character the average of his classes.  A human who changed class counts
 * the levels of his former class and those of the new class above them.
 * (Death Knights of Krynn sets the total instead of adding to it for a
 * class beyond its hit dice; here the classes are added up.)
 */
int8_t MaxPossibleHitPoints(struct Player *pl)
{
    uint8_t classes = 0;          /* classes of a multi-class character */
    int16_t total = 0;
    int8_t cls;
    int8_t con;
    uint8_t level;
    int8_t gives_hp;                /* these levels give hit points */
    uint8_t extra = 0;            /* levels beyond the hit dice */
    int16_t dice_hp = 0;           /* hit points of the hit dice */
    uint8_t result;

    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (!((pl->level[cls] != 0 && pl->level[cls] > pl->dual_class_level) ||
              pl->level_former[cls] != 0))
            continue;
        con = ConHitPointBonus(pl, cls);
        if (pl->level_former[cls] != 0) {
            level = pl->level_former[cls];
            gives_hp = 1;
        } else {
            classes++;
            level = pl->level[cls];
            gives_hp = pl->dual_class_level == 0;
        }
        if (level < MaxHitDiceLevels[cls]) {
            if (!gives_hp && level > pl->dual_class_level) {
                level -= pl->dual_class_level;
                gives_hp = 1;
            } else if (cls == CL_RANGER) {
                level++;                    /* rangers start with two dice */
            }
            if (gives_hp)
                total += (ClassHitDice[cls] + con) * level;
            continue;
        }
        if (!gives_hp && level > pl->dual_class_level) {
            gives_hp = 1;
            if ((int16_t)pl->dual_class_level >= (int16_t)(MaxHitDiceLevels[cls] - 1)) {
                extra = level - pl->dual_class_level;
                dice_hp = 0;
            } else {
                dice_hp = (MaxHitDiceLevels[cls] - pl->dual_class_level - 1) *
                          (ClassHitDice[cls] + con);
                extra = level - MaxHitDiceLevels[cls] + 1;
            }
        } else {
            extra = level - MaxHitDiceLevels[cls] + 1;
            dice_hp = (ClassHitDice[cls] + con) * (MaxHitDiceLevels[cls] - 1);
        }
        if (cls == CL_RANGER)
            dice_hp += con + ClassHitDice[cls];
        if (!gives_hp)
            continue;
        switch (cls) {
        case CL_CLERIC:
        case CL_RANGER:
        case CL_THIEF:
            total = extra * 2 + total + dice_hp;
            break;
        case CL_FIGHTER:
        case CL_PALADIN:
            total = extra * 3 + total + dice_hp;
            break;
        case CL_MAGE:
            total = extra + total + dice_hp;
            break;
        }
    }
    if (classes != 0)
        total = (uint16_t)total / classes;
    else if (pl->dual_class_level == 0)
        total = 0;
    result = (uint8_t)total;
    return (int8_t)result;
}

/*
 * AdjustLevelHitPoints   [$3430c]
 * Hit points of a new level (adding) or of a level lost (otherwise) in the
 * classes of class_mask: the best of two rolls of the hit dice, or the
 * fixed points beyond the hit dice; divided among the classes (classes =
 * 0: the character has no hit points at all).
 */
void AdjustLevelHitPoints(struct Player *pl, int16_t class_mask, int16_t classes, int16_t adding)
{
    uint8_t hp = 0, con_hp = 0;
    int8_t cls;
    uint8_t dice, roll, roll2;
    uint8_t wounds, total, most;

    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (pl->level[cls] == 0 || (ClassMasks[cls] & (uint8_t)class_mask) <= 0)
            continue;
        if (pl->level[cls] < MaxHitDiceLevels[cls]) {
            dice = pl->level[cls] > 1 ? 1 : FirstLevelHitDice[cls];
            roll = (uint8_t)RollDice(dice, ClassHitDice[cls]);
            roll2 = (uint8_t)RollDice(dice, ClassHitDice[cls]);
            if (roll2 > roll)
                roll = roll2;
            hp += roll;
            con_hp = (int16_t)ConHpAdjustment(pl, cls) * dice + con_hp;
        } else {
#ifdef POD_FIX_BUGS
            /* beyond the hit dice: the fixed points are added to those of
             * the other classes */
            switch (cls) {
            case CL_CLERIC:
            case CL_RANGER:
            case CL_THIEF:
                hp += 2;
                break;
            case CL_FIGHTER:
            case CL_PALADIN:
                hp += 3;
                break;
            case CL_MAGE:
                hp += 1;
                break;
            }
#else
            /* beyond the hit dice: the original sets, does not add (sic: the
             * points rolled for the classes before this one are lost; the
             * same in Champions and Death Knights of Krynn) */
            switch (cls) {
            case CL_CLERIC:
            case CL_RANGER:
            case CL_THIEF:
                hp = 2;
                break;
            case CL_FIGHTER:
            case CL_PALADIN:
                hp = 3;
                break;
            case CL_MAGE:
                hp = 1;
                break;
            }
#endif
        }
    }

    if ((uint8_t)classes == 0) {
        pl->hp = 0;
        pl->hp_base = 0;
        pl->hp_max = 0;
        return;
    }
    hp = (int16_t)hp / (uint8_t)classes;
    if (hp < 1)
        hp = 1;
    con_hp = (int16_t)con_hp / (uint8_t)classes;
    wounds = pl->hp_max - pl->hp;
    if ((uint8_t)adding) {
        pl->hp_base += hp;
        pl->hp_max = pl->hp_max + con_hp + hp;
    } else {
        if (pl->hp_base > hp)
            pl->hp_base -= hp;
        else
            pl->hp_base = 0;
        total = hp + con_hp;
        most = MaxPossibleHitPoints(pl);
        if ((int16_t)(pl->hp_max - total) > (int16_t)most)
            total = pl->hp_max - most;
        if (total > pl->hp_max)
            pl->hp_max = 0;
        else
            pl->hp_max -= total;
    }
    if (wounds > pl->hp_max)
        pl->hp = 0;
    else
        pl->hp = pl->hp_max - wounds;
}

/*
 * ConHpAdjustment   [$34528]
 * Hit points per level by constitution; fighters, paladins, rangers (and
 * knights) get more with 17 and above.
 */
int8_t ConHpAdjustment(struct Player *pl, int16_t cls)
{
    uint8_t c = (uint8_t)cls;
    int8_t bonus = 0;

    bonus += ConHitPointsTable[pl->ability[AB_CON].current];
    if (c == CL_FIGHTER || c == CL_RANGER || c == CL_PALADIN || c == CL_KNIGHT) {
        switch (pl->ability[AB_CON].current) {
        case 17: bonus += 1; break;
        case 18: bonus += 2; break;
        case 19:
        case 20: bonus += 3; break;
        case 21:
        case 22:
        case 23: bonus += 4; break;
        case 24:
        case 25: bonus += 5; break;
        }
    }
    return bonus;
}

/*
 * ListBoxCount   [$345aa]
 * Number of entries of the list box, counted through its get_entry
 * function (first entry, then NEXT_ENTRY until NULL).
 */
int16_t ListBoxCount(struct ListBox *box)
{
    int16_t count = 0;
    uint8_t disabled;
    TextLine *line;

    for (line = box->get_entry(0, &disabled); line != NULL;
         line = box->get_entry(NEXT_ENTRY, &disabled))
        count++;
    return count;
}

/*
 * ListBoxScrollTo   [$345ec]
 * Shows the list from entry first with entry selected highlighted (a
 * disabled entry is not selected).  When the list moves by less than a
 * page the lines already shown are scrolled.  Returns 0 when nothing had
 * to change (even if the entry asked for was disabled), else -1 when the
 * entry was disabled (the old selection stays), otherwise 1.
 */
int16_t ListBoxScrollTo(int16_t first, int16_t selected, int16_t redraw, struct ListBox *box)
{
    int16_t count, lines, old_first, old_selected, width, shift, result;
    int16_t top, left, offset, entry;
    TextLine *old_line, *new_line, *line;
    uint8_t disabled;

    count = ListBoxCount(box);
    lines = box->lines;
    first = MaxWord(0, MinWord(MaxWord(count, lines) - lines, first));
    selected = MaxWord(0, MinWord(count - 1, selected));
    old_first = box->first;
    old_selected = box->selected;
    old_line = box->get_entry(old_selected, &disabled);
    new_line = box->get_entry(selected, &disabled);
    if (disabled) {
        selected = old_selected;
        new_line = old_line;
        result = -1;
    } else {
        result = 1;
    }
    if (!(int8_t)redraw && old_first == first && old_selected == selected)
        return 0;

    top = box->top + VIRTUAL_ORIGIN;
    left = box->left + VIRTUAL_ORIGIN;
    width = box->width;
    if (first != old_first && Abs(first - old_first) < lines && !(int8_t)redraw) {
        if (first > old_first) {
            /* down: the lines move up */
            shift = first - old_first;
            if (old_selected != selected && old_first + shift <= old_selected &&
                old_first + lines > old_selected)
                PrintAt(TEXT_POS(left), TEXT_POS(top) + (old_selected - old_first),
                        COLOUR_NORMAL, 0, FmtListText1, old_line->text);
            ScrollArea(top, left, top + lines * 4, left + width * 4,
                       shift * 4 + VIRTUAL_ORIGIN, VIRTUAL_ORIGIN, 0);
            if (old_selected != selected && selected >= first &&
                first + lines - shift > selected)
                PrintAt(TEXT_POS(left), TEXT_POS(top) + (selected - first), COLOUR_WHITE, 0,
                        FmtListText2, new_line->text);
            offset = (lines - shift) * 4;
            entry = old_first + lines;
        } else {
            /* up: the lines move down */
            shift = old_first - first;
            if (old_selected != selected && old_selected >= old_first &&
                old_first + lines - shift > old_selected)
                PrintAt(TEXT_POS(left), TEXT_POS(top) + (old_selected - old_first),
                        COLOUR_NORMAL, 0, FmtListText3, old_line->text);
            ScrollArea(top, left, top + lines * 4, left + width * 4,
                       VIRTUAL_ORIGIN - shift * 4, VIRTUAL_ORIGIN, 0);
            if (old_selected != selected && first + shift <= selected &&
                first + lines > selected)
                PrintAt(TEXT_POS(left), TEXT_POS(top) + (selected - first), COLOUR_WHITE, 0,
                        FmtListText4, new_line->text);
            offset = 0;
            entry = first;
            lines = shift;          /* only the new lines are drawn */
        }
    } else {
        offset = 0;
        entry = first;
    }

    /* the lines to draw, then the rest of the box is cleared */
    line = box->get_entry(entry, &disabled);
    do {
        ClearTextArea(TEXT_POS(left), TEXT_POS(top + offset), TEXT_POS(left) + width - 1,
                      TEXT_POS(top + offset));
        if (selected != entry)
            PrintAt(TEXT_POS(left), TEXT_POS(top + offset),
                    disabled ? COLOUR_WHITE : COLOUR_NORMAL, 0, FmtListText5, line->text);
        else
            PrintAt(TEXT_POS(left), TEXT_POS(top + offset), COLOUR_WHITE, 0, FmtListText6,
                    line->text);
        offset += 4;
        entry++;
        if (first + lines <= entry)
            break;
        line = box->get_entry(NEXT_ENTRY, &disabled);
    } while (line != NULL);
    ClearTextArea(TEXT_POS(left), TEXT_POS(top + offset), TEXT_POS(left) + width - 1,
                  TEXT_POS(top) + lines - 1);

    box->selected = selected;
    if (box->scroll_bar == BAR_SLIDER)
        GadgetMessage(box->gadget + 2, 0x20, first);    /* the slider sets box->first */
    else
        box->first = first;
    return result;
}

/*
 * ListBoxPageScroll   [$34a28]
 * The page buttons of the scroll bar (gadgets 2 and 3 after the list).
 */
void ListBoxPageScroll(int16_t gadget)
{
    struct ListBox *box = CurrentListBox;
    int16_t page = box->lines - 1;

    switch (gadget - box->gadget) {
    case 2:
        ListBoxScrollTo(box->first - page, box->selected, 0, box);
        break;
    case 3:
        ListBoxScrollTo(box->first + page, box->selected, 0, box);
        break;
    }
}

/*
 * ListBoxClick   [$34a82]
 * A click selects the entry under the mouse; a second click on the
 * selected entry chooses it; dragging moves the selection.
 */
void ListBoxClick(int16_t gadget, int16_t y, int16_t x)
{
    struct ListBox *box = CurrentListBox;
    int16_t row, column;

    VirtualDistance(box->top + VIRTUAL_ORIGIN, box->left + VIRTUAL_ORIGIN, y, x, &row, &column);
    if (ListBoxSelect((row >> 2) + box->first, 1, box) == 1 && box->activate != NULL) {
        if ((int8_t)box->activate())        /* the original tests the low byte */
            GadgetMessage(gadget, GMSG_SET_FLAG + 4);
        return;
    }
    while (!GetMouseRelease(&y, &x)) {
        VirtualDistance(box->top + VIRTUAL_ORIGIN, box->left + VIRTUAL_ORIGIN, y, x, &row, &column);
        ListBoxSelect((row >> 2) + box->first, 0, box);
    }
}

/*
 * ListBoxKeys   [$34b54]
 * The keys of the list (the last key waiting is taken): up and down wrap
 * around, page up and down.  True when the key was used.
 */
int32_t ListBoxKeys(int16_t gadget, int16_t key)
{
    struct ListBox *box = CurrentListBox;
    int16_t step = box->lines - 1;
    int16_t k, first;

    while (KeyPressed()) {
        k = GetKey();
        if (k == KEY_SOUND)
            ToggleSound();
        else
            key = k;
    }
    switch (key) {
    case KEY_SOUND:
        ToggleSound();
        return 0;
    case KEY_UP_LEFT:
    case KEY_UP:
        first = box->first;
        if (ListBoxMove(-1, box) && first == 0)
            ListBoxMove(ListBoxCount(box) - 1, box);
        break;
    case KEY_DOWN:
    case KEY_DOWN_LEFT:
        if (ListBoxMove(1, box))
            ListBoxMove(-box->selected, box);
        break;
    case KEY_UP_RIGHT:                  /* keypad 9 (PgUp): a page up */
        if (box->selected == box->first)
            step = box->lines - 1;
        else
            step = box->selected - box->first;
        ListBoxMove(-step, box);
        break;
    case KEY_DOWN_RIGHT:                /* keypad 3 (PgDn): a page down */
        if (box->first + box->lines - 1 == box->selected)
            step = box->lines - 1;
        else
            step = box->first + box->lines - 1 - box->selected;
        ListBoxMove(step, box);
        break;
    default:
        return 0;
    }
    return 1;
}

/*
 * ListBoxScrollBar   [$34c80]
 * The parts of the slider: -2/2 a page, -1/1 a line.
 */
void ListBoxScrollBar(int16_t gadget, int16_t part)
{
    struct ListBox *box = CurrentListBox;
    int16_t page = box->lines - 1;

    switch (part) {
    case -2:
        ListBoxScrollTo(box->first - page, box->selected, 1, box);
        break;
    case -1:
        ListBoxScrollTo(box->first - 1, box->selected, 1, box);
        break;
    case 1:
        ListBoxScrollTo(box->first + 1, box->selected, 1, box);
        break;
    case 2:
        ListBoxScrollTo(box->first + page, box->selected, 1, box);
        break;
    default:
        ListBoxScrollTo(box->first, box->selected, 1, box);
        break;
    }
}

/*
 * ListBoxInit   [$34d44]
 * Makes box the current list box: its gadgets (the list, then page
 * buttons or a slider as long as the box) and the first drawing.
 */
void ListBoxInit(struct ListBox *box, int16_t keep_selection)
{
    int16_t top, left, lines, first, width, selected, count;

    CurrentListBox = box;
    top = box->top + VIRTUAL_ORIGIN;
    left = box->left + VIRTUAL_ORIGIN;
    lines = box->lines;
    first = box->first;
    width = box->width;
    selected = box->selected;
    count = ListBoxCount(box);
    AddUiGadget(G_AREA, top, left, lines * 4, width * 4, G_CALLBACK, VA_ADDR(ListBoxClick),
                G_KEY_HANDLER, VA_ADDR(ListBoxKeys), 0);
    left += width * 4;
    switch (box->scroll_bar) {
    case BAR_BUTTONS:
        AddUiGadget(G_BUTTON, top + 1, left, 0L, G_CALLBACK, VA_ADDR(ListBoxPageScroll),
                        G_IMAGE, 0xc, G_SET_FLAG(2),
                    G_BUTTON, top + lines * 4 - 4, left, 0L, G_CALLBACK,
                        VA_ADDR(ListBoxPageScroll), G_IMAGE, 0xe, G_SET_FLAG(2), 0);
        break;
    case BAR_SLIDER:
        /* three sizes of slider */
        if (lines < 7)
            AddUiGadget(G_CUSTOM, VA_ADDR(SliderHandler), G_POSITION, top + 5, left, G_HEIGHT, 0x10,
                        G_WIDTH, count - (lines - 1), G_VALUE, VA_ADDR(&box->first),
                        G_IMAGE, 0x416, G_CALLBACK, VA_ADDR(ListBoxScrollBar), 0);
        else if (lines >= 7 && lines <= 12)
            AddUiGadget(G_CUSTOM, VA_ADDR(SliderHandler), G_POSITION, top + 5, left, G_HEIGHT, 0x1a,
                        G_WIDTH, count - (lines - 1), G_VALUE, VA_ADDR(&box->first),
                        G_IMAGE, 0x415, G_CALLBACK, VA_ADDR(ListBoxScrollBar), 0);
        else if (lines > 12)
            AddUiGadget(G_CUSTOM, VA_ADDR(SliderHandler), G_POSITION, top + 5, left, G_HEIGHT, 0x37,
                        G_WIDTH, count - (lines - 1), G_VALUE, VA_ADDR(&box->first),
                        G_IMAGE, 0x414, G_CALLBACK, VA_ADDR(ListBoxScrollBar), 0);
        break;
    }
    ListBoxScrollTo(first, selected, (int8_t)keep_selection, box);
    ListBoxSelect(selected, (int8_t)keep_selection == 0, box);
}

/*
 * ListBoxSelect   [$34f52]
 * Highlights entry n.  For an entry shown: -1 when it is disabled, 1 when
 * it was selected already (without clicked nothing is redrawn then), 0
 * when the selection changed.  For an entry not shown the box scrolls and
 * the result is that of ListBoxScrollTo, where 1 means changed and 0
 * unchanged (sic).  A result of 0 calls the box's change callback.
 */
int16_t ListBoxSelect(int16_t n, int16_t clicked, struct ListBox *box)
{
    int16_t selected = box->selected;
    int16_t first = box->first;
    int16_t lines = box->lines;
    int16_t top = box->top + VIRTUAL_ORIGIN;
    int16_t left = box->left + VIRTUAL_ORIGIN;
    int16_t count, row, result;
    TextLine *line;
    uint8_t disabled;

    count = ListBoxCount(box);
    n = MaxWord(0, MinWord(count - 1, n));
    if (n < first) {
        result = ListBoxScrollTo(n, n, 0, box);
    } else if (first + lines <= n) {
        result = ListBoxScrollTo(n - lines + 1, n, 0, box);
    } else {
        line = box->get_entry(n, &disabled);
        if (disabled)
            return -1;
        result = n == selected;
        if (!(int8_t)clicked && result)
            return 1;
        if (selected >= first && selected - first < lines && selected < count) {
            row = (selected - first) * 4 + top;
            PrintAt(TEXT_POS(left), TEXT_POS(row), COLOUR_NORMAL, 0, FmtListText7,
                    box->get_entry(selected, &disabled)->text);
        }
        row = (n - first) * 4 + top;
        PrintAt(TEXT_POS(left), TEXT_POS(row), COLOUR_WHITE, 0, FmtListText8, line->text);
        box->selected = n;
    }
    if (result == 0 && box->on_change != NULL)
        box->on_change();
    return result;
}

/*
 * ListBoxMove   [$350ca]
 * Moves the selection by delta (clamped to the list); when that entry is
 * disabled it tries the one beyond it, then the one a step short of the
 * target.  True when the selection did not change.
 */
int8_t ListBoxMove(int16_t delta, struct ListBox *box)
{
    int16_t before = box->selected;
    int16_t target;

    target = MaxWord(0, MinWord(ListBoxCount(box) - 1, box->selected + delta));
    delta = target - box->selected;
    if (ListBoxSelect(box->selected + delta, 0, box) < 0) {
        if (delta > 0)
            delta++;
        else
            delta--;
        if (ListBoxSelect(box->selected + delta, 0, box) < 0) {
            if (delta > 0)
                delta -= 2;
            else
                delta += 2;
            ListBoxSelect(box->selected + delta, 0, box);
        }
    }
    return (int8_t)(before == box->selected);
}

/*
 * RequestSaveDisk   [$3516c]
 * Until the save disk is found (true) or the player gives up.
 */
int8_t RequestSaveDisk(void)
{
    uint8_t kind;

    for (;;) {
        if (ScanDiskDirFirst(0x53, 0, 0, 1, 0)) {
            while (ScanDirNextFiltered(&kind) != 0)
                ;
            return 1;
        }
        MenuInitEntries(1);
        ShowFrontScreen();
        if (ChooseMenu(MsgInsertSaveDisk, SaveDiskMenuText, 0, 0) == 1)
            return 0;
    }
}
