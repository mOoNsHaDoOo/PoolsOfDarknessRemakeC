/* camp_options.c - module m1120a ($1120A-$11722) of the original program.
 *
 * Menus of the camp: magic (cast, memorize, scribe, effects, rest), party
 * order, difficulty level, game speed.  In every menu a key that cycles the
 * party member (SpecialChoiceFlag) moves the highlight in the party list.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"

extern __far char EmptyTitle[];          /* $11326 "" */
extern __far char FmtTwoStrings[];       /* $1171C "%s%s" */

/* entries of the camp magic menu */
enum { MAGIC_MENU_CAST, MAGIC_MENU_MEMORIZE, MAGIC_MENU_SCRIBE, MAGIC_MENU_EFFECTS,
       MAGIC_MENU_REST, MAGIC_MENU_EXIT };

/* highlight the next/previous party member after a cycling key */
static void cycle_member(uint8_t key)
{
    PrintPartyRow(CurrentPlayer, 0);
    CyclePartyMember(key);
    PrintPartyRow(CurrentPlayer, 1);
}

/*
 * CampMagicMenu   [$1120c]
 * Until the exit entry, Esc (when keys are allowed) or *done (set by the rest
 * menu, i.e. the party rested).  The rest entry is hidden when resting
 * here is sure to be interrupted every turn.
 */
void CampMagicMenu(uint8_t *done)
{
    uint8_t choice = 0xff;
    uint8_t highlight = 1;
    uint8_t entry;
    uint8_t count;

    while (!*done && choice != MAGIC_MENU_EXIT && !(SpecialChoiceFlag && choice == KEY_ESC)) {
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        count = 0;
        for (entry = 0; entry <= MAGIC_MENU_EXIT; entry++) {
            if (entry == MAGIC_MENU_REST && GameVars->rest_encounter_chance >= 100 &&
                GameVars->rest_encounter_period == 1)
                continue;
            MenuAddEntry(entry, &count);
        }
        MenuSelection = highlight;
        choice = WaitContinue(EmptyTitle, CampMagicMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            cycle_member(choice);
            continue;
        }
        switch (choice) {
        case MAGIC_MENU_CAST:     CampCastMenu(); break;
        case MAGIC_MENU_MEMORIZE: MemorizeMenu(); break;
        case MAGIC_MENU_SCRIBE:   ScribeMenu(); break;
        case MAGIC_MENU_EFFECTS:  ShowPartySpellEffects(); break;
        case MAGIC_MENU_REST:     ComputeRestTime(done); break;
        }
    }
}

/*
 * MoveMemberUp   [$11328]
 * Moves the current member one place up in the party list; the first
 * member goes to the end.
 */
void MoveMemberUp(void)
{
    struct Player *prev2 = NULL;    /* the one before prev */
    struct Player *prev = PartyList;
    struct Player *pl = PartyList;
    struct Player *after;

    if (PartyList == CurrentPlayer) {
        while (prev->next != NULL)          /* prev: the last member */
            prev = prev->next;
    } else {
        for (;;) {
            prev = pl;
            if (prev->next == CurrentPlayer)
                break;
            prev2 = prev;
            pl = prev->next;
        }
    }
    after = CurrentPlayer->next;
    if (PartyList == CurrentPlayer) {
        if (after != NULL)
            PartyList = after;
        prev->next = CurrentPlayer;
        CurrentPlayer->next = NULL;
    } else {
        prev->next = after;
        CurrentPlayer->next = prev;
        if (prev == PartyList || prev2 == NULL)
            PartyList = CurrentPlayer;
        else
            prev2->next = CurrentPlayer;
    }
}

/*
 * MoveMemberDown   [$11398]
 * Moves the current member one place down; the last one becomes first.
 */
void MoveMemberDown(void)
{
    struct Player *prev = PartyList;
    struct Player *after;

    if (PartyList != CurrentPlayer) {
        while (prev->next != CurrentPlayer)
            prev = prev->next;
    }
    after = CurrentPlayer->next;
    if (after == NULL) {
        CurrentPlayer->next = PartyList;
        PartyList = CurrentPlayer;
        prev->next = NULL;
    } else {
        CurrentPlayer->next = after->next;
        if (PartyList == CurrentPlayer)
            PartyList = after;
        if (prev != CurrentPlayer)
            prev->next = after;
        after->next = CurrentPlayer;
    }
}

/*
 * PartyOrderMenu   [$113f4]
 * The select entry picks the highlighted member (or drops it), then the keypad
 * moves it up or down the list; the exit entry or Esc leaves.
 */
void PartyOrderMenu(void)
{
    uint8_t choice = 0xff;
    uint8_t highlight = 1;

    SetPartyOrderMoving(0);
    while (choice != 2 && !(SpecialChoiceFlag && choice == KEY_ESC)) {
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        MenuEntries[0] = IsPartyOrderMoving() ? 1 : 0;
        MenuEntries[2] = 2;
        MenuSelection = highlight;
        choice = WaitContinue(PartyOrderTitle, PartyOrderMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            if (!IsPartyOrderMoving()) {
                cycle_member(choice);
            } else {
                switch (choice) {
                case KEYPAD(4): case KEYPAD(5): MoveMemberDown(); break;
                case KEYPAD(7): case KEYPAD(8): MoveMemberUp(); break;
                }
                ShowPartyList(CurrentPlayer);
            }
        } else if (choice < 2) {
            SetPartyOrderMoving(!IsPartyOrderMoving());
            if (IsPartyOrderMoving())
                PlayerMessage(CurrentPlayer, MsgHasBeenSelected, PANEL_MESSAGE_ROW, 0);
            else
                ClearMessageArea();
        }
    }
    SetPartyOrderMoving(0);
    PlayerChoiceMode = 0;
}

/*
 * DifficultyMenu   [$1153c]
 * Five levels, stored 1..5 in GameVars->difficulty.
 */
void DifficultyMenu(void)
{
    uint8_t level = GameVars->difficulty;
    uint8_t choice;

    MenuSelection = level;
    MenuInitEntries(4);
    choice = ChooseMenu(EmptyTextPtr, DifficultyMenuText, 0, 1);
    if (SpecialChoiceFlag)
        cycle_member(choice);
    else if (choice < 5)
        level = choice + 1;
    GameVars->difficulty = level;
}

/*
 * GameSpeedMenu   [$115b0]
 * Game speed 0 (fastest) .. 9 (slowest).
 */
void GameSpeedMenu(void)
{
    uint8_t choice;
    uint8_t highlight = 1;
    uint8_t count;

    do {
        PrintAt(1, 0x12, COLOUR_NORMAL, 0,
                FormatText(FmtTwoStrings, GameSpeedLabel, ByteToText(GameVars->game_speed)));
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        count = 0;
        if (GameVars->game_speed > 0)
            MenuAddEntry(SPEED_FASTER, &count);
        if (GameVars->game_speed < MAX_GAME_SPEED)
            MenuAddEntry(SPEED_SLOWER, &count);
        MenuAddEntry(SPEED_EXIT, &count);
        MenuSelection = highlight;
        choice = ChooseMenu(GameSpeedTitle, GameSpeedMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            switch (choice) {
            case KEY_ESC:   choice = SPEED_EXIT; break;
            case KEYPAD(4): if (GameVars->game_speed > 0) GameVars->game_speed--; break;
            case KEYPAD(8):
                if (GameVars->game_speed < MAX_GAME_SPEED) GameVars->game_speed++;
                break;
            }
        } else if (choice == SPEED_FASTER) {
            if (GameVars->game_speed > 0)
                GameVars->game_speed--;
        } else if (choice == SPEED_SLOWER) {
            if (GameVars->game_speed < MAX_GAME_SPEED)
                GameVars->game_speed++;
        }
    } while (choice != SPEED_EXIT);
    ClearMessageArea();
}
