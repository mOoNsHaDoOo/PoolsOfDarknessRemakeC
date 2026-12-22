/* adventure_loop.c - module m2fdfa ($2FDFA-$3060A) of the original program.
 *
 * The heart of the adventure: the ECL interpreter loop (RunEcl) and its
 * dispatcher, entering an area (the start, step and after-step scripts of
 * its program), and the main loop of the game in the areas: the explore
 * menu, one step, the scripts.  Also the ECL commands CONTINUE ($1D),
 * GET YES/NO ($22), FIND NPC ($37) and JOURNAL ENTRY.  The interpreter is
 * the one of Champions and Death Knights of Krynn (opcodes $00-$41 with
 * the same numbers; $1D, $22, $23, $2C, $3C as in Death Knights of
 * Krynn, $37 its own).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char EmptyPicName[];       /* $301E2 "" */
extern __far char EmptyChoiceTitle3[];  /* $3046E "" */
extern __far char FmtJournalEntry[];    /* $305E2 (%s: number of the entry) */
extern __far char EmptyChoiceTitle4[];  /* $30608 "" */

/* the interpreter */
extern uint8_t EclPrevOpcode;           /* $77A1F */

/* the entry points of the area program (EclEntryStart, EclEntryStep,
 * EclEntryAfterStep, ...) are set by EclStartArea */

/* EclArea */
#define ECL_AREA_DEMO    4              /* program of the demo */
#define ECL_AREA_START   16             /* program of a new game */

/*
 * EclDispatch   [$2fdfa]
 * Runs the handler of the current opcode (opcodes from $42 on do
 * nothing).
 */
void EclDispatch(void)
{
    switch (EclOpcode) {
    case 0x00: EclExit(); break;
    case 0x01: EclGoto(); break;
    case 0x02: EclGosub(); break;
    case 0x03: EclCompare(); break;
    case 0x04:                          /* ADD */
    case 0x05:                          /* SUBTRACT */
    case 0x06:                          /* DIVIDE */
    case 0x07: EclArithmetic(); break;  /* MULTIPLY */
    case 0x08: EclRandom(); break;
    case 0x09: EclSave(); break;
    case 0x0a: EclLoadCharacter(); break;
    case 0x0b: EclLoadMonster(); break;
    case 0x0c: EclSetupMonster(); break;
    case 0x0d: EclApproach(); break;
    case 0x0e: EclPicture(); break;
    case 0x0f: EclInputNumber(); break;
    case 0x10: EclInputString(); break;
    case 0x11:                          /* PRINT */
    case 0x12: EclPrint(); break;       /* PRINT CLEAR */
    case 0x13: EclReturn(); break;
    case 0x14: EclCompareAnd(); break;
    case 0x15: EclVerticalMenu(); break;
    case 0x16:                          /* IF =, <>, <, >, <=, >= */
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1a:
    case 0x1b: EclIf(); break;
    case 0x1c: EclClearMonsters(); break;
    case 0x1d: EclContinue(); break;
    case 0x1e: EclCheckParty(); break;
    case 0x1f: EclJournalEntry(); break;
    case 0x20: EclNewEcl(); break;
    case 0x21: EclLoadFiles(); break;
    case 0x22: EclGetYesNo(); break;
    case 0x23: EclEncounterExit(); break;
    case 0x24: EclCombat(); break;
    case 0x25:                          /* ON GOTO */
    case 0x26: EclOnGoto(); break;      /* ON GOSUB */
    case 0x27: EclTreasure(); break;
    case 0x28: EclRob(); break;
    case 0x29: EclEncounterMenu(); break;
    case 0x2a: EclGetTable(); break;
    case 0x2b: EclHorizontalMenu(0); break;
    case 0x2c: EclSound(); break;
    case 0x2d: EclCall(); break;
    case 0x2e: EclDamage(); break;
    case 0x2f:                          /* AND */
    case 0x30: EclAndOr(); break;       /* OR */
    case 0x31: EclHorizontalMenu(1); break;
    case 0x32: EclFindItem(); break;
    case 0x33: EclPrintReturn(); break;
    case 0x34: EclClock(); break;
    case 0x35: EclSaveTable(); break;
    case 0x36: EclAddNpc(); break;
    case 0x37: EclFindNpc(); break;
    case 0x38: EclProgram(); break;
    case 0x39: EclWho(); break;
    case 0x3a: EclDelay(); break;
    case 0x3b: EclSpell(); break;
    case 0x3c: EclShop(); break;
    case 0x3d: EclClearBox(); break;
    case 0x3e: EclDump(); break;
    case 0x3f: EclFindSpecial(); break;
    case 0x40: EclDestroyItems(); break;
    case 0x41: EclAddExperience(); break;
    }
}

/*
 * RunEcl   [$30060]
 * Runs the script from start_pc until it stops, the party is gone or the
 * demo is aborted.  Every eight commands (every command in the demo) a
 * key is read: Ctrl-S and Ctrl-T switch sound and music, Esc or '`' end
 * the demo.
 */
void RunEcl(int16_t start_pc)
{
    uint16_t commands = 0;
    uint8_t key;

    LoopCounter = 1;
    EclPC = start_pc;
    EclStop = 0;
    SetDemoAborted(0);
    while (!EclStop && !PartyGone && (!DemoMode || !IsDemoAborted() || LeaveAdventure)) {
        EclPrevOpcode = EclOpcode;
        EclOpcode = EclCode[EclPC];
        EclDispatch();
        if ((DemoMode || (++commands & 7) == 0) && KeyPressed()) {
            key = (uint8_t)GetKey();
            if (key == KEY_SOUND)
                ToggleSound();
            if (key == KEY_MUSIC)
                ToggleMusic();
            if (DemoMode && (key == KEY_ESC || key == KEY_BACKQUOTE))
                SetDemoAborted(1);
        }
    }
    EclStop = 0;
}

/*
 * EnterArea   [$30118]
 * After a NEW ECL: runs the start script of the new program, then (when
 * the script did not load yet another program) the step and after-step
 * scripts, until no new program is loaded.
 */
void EnterArea(void)
{
    do {
        UnloadPicFile();
        strcpy(CampPicFileName, EmptyPicName);
        SavedPicId = 0xff;
        EclNewProgram = 0;
        SquareFlagsHere = SquareFlags(PartyX, PartyY);
        GameVars->left_area = 0;
        SavedCurrentPlayer = CurrentPlayer;
        RunEcl(EclEntryStart);
        if (!EclNewProgram)
            GameVars->current_area = EclArea;
        if (EclNewProgram)
            continue;
        if (!(PrevGameMode == GM_EXPLORE && GameMode != GM_EXPLORE))
            RedrawView();
        EclNewProgram = 0;
        RunEcl(EclEntryStep);
        if (EclNewProgram)
            continue;
        RunEcl(EclEntryAfterStep);
        if (EclNewProgram)
            continue;
        CurrentPlayer = SavedCurrentPlayer;
        ShowPartyList(CurrentPlayer);
    } while (EclNewProgram);
    PrevGameMode = GameMode;
}

/* the explore menu; the highlighted entry is kept between calls */
static uint8_t explore_menu(uint8_t *highlight)
{
    uint8_t choice;

    MenuSelection = *highlight;
    choice = ExploreMenu();
    *highlight = MenuSelection;
    SavedCurrentPlayer = CurrentPlayer;
    return choice;
}

/* the adventure goes on: nobody left the game and the party lives */
#define PLAYING()   (!PartyGone && !LeaveAdventure)

/*
 * AdventureLoop   [$301e4]
 * Loads the program of the current area (the first area of a new game or
 * the demo) and plays: the explore menu, then a step forward with the
 * scripts before and after it.  Camping opens the camp menu, and the look
 * command (FLAG_LOOKING: GameVars->search_flags above 1) runs the
 * after-step script in search mode, both without moving.  The outer loop
 * would start again when LeaveAdventure is set, but nothing sets it: the
 * adventure ends when the party leaves the game (PartyGone: the party is
 * dead or removed, or a game is to be loaded from the party menu); its
 * members are then removed and the load menu follows if a game was asked
 * for.  In the demo the start script plays everything and the party is
 * removed at once.
 */
void AdventureLoop(void)
{
    struct Player *pl;
    uint8_t choice;
    uint8_t highlight;

    for (;;) {
        LeaveAdventure = 0;
        SavedCurrentPlayer = CurrentPlayer;
        ScreenRedrawn = 1;
        EclPlayerChanged = 0;
        GameMode = GM_EXPLORE;
        EclNewProgram = 0;
        SetLoadGameRequested(0);
        if (GameVars->current_area == 0) {
            if (DemoMode) {
                EclArea = ECL_AREA_DEMO;
            } else {
                EclArea = ECL_AREA_START;
                ShowPartyList(CurrentPlayer);
            }
        } else {
            EclArea = GameVars->current_area;
        }
        if (!GameVars->dungeon_area)
            GameMode = GM_OVERLAND;
        LoadEclProgram(EclArea);
        EclStartArea();
        RunEcl(EclEntryStart);
        if (DemoMode) {
            for (pl = PartyList; pl != NULL; ) {
                CurrentPlayer = pl;
                pl = pl->next;
                RemoveCurrentMember(1, 1);
            }
            return;
        }
        if (!EclNewProgram)
            GameVars->current_area = EclArea;
        else
            EnterArea();
        if (GameMode != GM_OVERLAND && GameJustLoaded) {
            if (ExploreFrameDirty == 1)
                RedrawScreen();
            ScreenRedrawn = 1;
            RedrawView();
        }
        GameJustLoaded = 0;
        MenuHasKeys = 0;

        highlight = 1;
        do {
            choice = explore_menu(&highlight);
            for (;;) {
                if (!EclNewProgram)
                    GameVars->current_area = EclArea;
                if (!((GameVars->search_flags > 1 || choice == EXPLORE_ENCAMP) && PLAYING()))
                    break;
                if (choice == EXPLORE_ENCAMP) {
                    EclCampMenu();
                } else {
                    /* search: the after-step script runs in search mode */
                    SavedGameFlags = GameVars->search_flags & FLAG_SEARCH;
                    GameVars->search_flags = FLAG_SEARCH;
                    ScreenRedrawn = 1;
                    RedrawView();
                    RunEcl(EclEntryAfterStep);
                    if (EclNewProgram)
                        EnterArea();
                    GameVars->search_flags = SavedGameFlags;
                }
                if (PLAYING())
                    choice = explore_menu(&highlight);
            }
            if (PLAYING())
                RunEcl(EclEntryStep);
            if (EclNewProgram) {
                EnterArea();
            } else if (PLAYING()) {
                GameVars->overland_prev_x = PartyX;
                GameVars->overland_prev_y = PartyY;
                DoMoveForward();
                RedrawView();
                PicCoversView = 0;
                RunEcl(EclEntryAfterStep);
                if (EclNewProgram)
                    EnterArea();
            }
        } while (PLAYING());

        if (PartyGone)
            break;
    }

    PartyGone = 0;
    for (pl = PartyList; pl != NULL; ) {
        CurrentPlayer = pl;
        pl = pl->next;
        RemoveCurrentMember(0, 1);
    }
    if (IsLoadGameRequested())
        LoadGameFromWhere();
}

/*
 * EclContinue   [$30436]
 * CONTINUE ($1D): only a choice to go on, on the status line (DOCONTINUE
 * of Death Knights of Krynn; PARTY STRENGTH in Champions of Krynn).
 */
void EclContinue(void)
{
    char choices[41];

    EclPC++;
    strcpy(choices, ContinueChoiceText);
    EclHorizontalChoice(EmptyChoiceTitle3, choices, 1, (int8_t)PicCoversView);
    ClearStatusLine();
}

/*
 * EclGetYesNo   [$30470]
 * GET YES/NO ($22): asks yes or no; "equal" for yes (DOGETY/N of Death
 * Knights of Krynn).  Only the first four comparison flags are cleared
 * (sic; Death Knights of Krynn clears all six): IF <= and IF >= after
 * it see the last COMPARE.  No script of the game tests them there.
 */
void EclGetYesNo(void)
{
    EclPC++;
    ClearMem(EclCompareFlags, 4);
    if (AskYesNo(EmptyTextPtr))
        EclCompareFlags[CMP_EQUAL] = 1;
    else
        EclCompareFlags[CMP_NOT_EQUAL] = 1;
    ClearStatusLine();
}

/*
 * EclFindNpc   [$304a8]
 * FIND NPC ($37) name, var: looks for the NPC with that name in the party
 * (the $37 of the Krynn games, LOAD PIECES, loads wall sets);
 * var gets his position ($80 added when he is not standing), $FF when he
 * is not there.  The variable is written with the type of the first
 * operand (sic).
 */
void EclFindNpc(void)
{
    char name[41];
    int16_t target;
    struct Player *pl;
    int8_t found = 0;
    uint8_t position = 0;

    EclReadOperands(2);
    strcpy(name, EclStringBuffer);
    target = MakeWord(EclOperandLo[2], EclOperandHi[2]);
    for (pl = PartyList; pl != NULL && !found; ) {
        if (StringsEqualNoCase(pl->name, name) && (pl->control & CONTROL_NPC)) {
            found = 1;
        } else {
            pl = pl->next;
            position++;
        }
    }
    if (!found)
        position = 0xff;
    else if (!pl->active)
        position |= 0x80;
    EclWriteVar(target, position, EclOperandType[1]);
}

/*
 * EclJournalEntry   [$30548]
 * JOURNAL ENTRY n: tells the number of the entry in the printed journal
 * and waits for the player to go on.
 */
void EclJournalEntry(void)
{
    int16_t entry;
    char text[41];

    EclReadOperands(1);
    entry = EclEvalOperand(1);
    TextRow = TEXT_BOX_TOP;
    TextColumn = TEXT_BOX_LEFT;
    strcpy(text, FormatText(FmtJournalEntry, ByteToText(entry)));
    PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                 COLOUR_NORMAL, 0, 1, text);
    strcpy(text, ContinueChoiceText);
    EclHorizontalChoice(EmptyChoiceTitle4, text, 1, (int8_t)PicCoversView);
    ClearStatusLine();
}
