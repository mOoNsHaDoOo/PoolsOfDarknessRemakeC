/* adventure_loop.c - module m2fdfa ($2FDFA-$3060A) of the original program.
 *
 * The heart of the adventure: the ECL interpreter loop (RunEcl) and its
 * dispatcher, entering an area (the start, step and after-step scripts of
 * its program), and the main loop of the game in the areas: the explore
 * menu, one step, the scripts.  Also the ECL commands PARTY STRENGTH,
 * PARTY SURPRISE, LOAD PIECES (find an NPC by name) and JOURNAL ENTRY.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern __far char EmptyPicName[];       /* $301E2 "" */
extern __far char EmptyChoiceTitle3[];  /* $3046E "" */
extern __far char FmtJournalEntry[];    /* $305E2 (%s: number of the entry) */
extern __far char EmptyChoiceTitle4[];  /* $30608 "" */

/* operands of the current command (index 1..) */
extern uint8_t EclOperandType[];        /* $76EAA */
extern uint8_t EclOperandLo[];          /* $76EEB */
extern uint8_t EclOperandHi[];          /* $76F2C */
extern char EclStrings[][40];           /* $76F6E string operands, from [1] */
#define EclStringBuffer    EclStrings[1]

/* the interpreter */
extern uint8_t *EclCode;                /* $76EA6 program, minus $8000 */
extern uint16_t EclPC;                  /* $76EA4 */
extern uint8_t EclOpcode;               /* $7759E */
extern uint8_t EclPrevOpcode;           /* $77A1F */
extern uint8_t EclStop;                 /* $74E1A */
extern uint8_t EclNewProgram;           /* $74E19 a NEW ECL replaced the program */
extern uint8_t EclPlayerChanged;        /* $74E18 */
extern struct Player *SavedCurrentPlayer; /* $74E14 */
extern uint8_t EclArea;                 /* $77A0A */
extern uint8_t EclCompareFlags[6];      /* $772C0 =, <>, ... */
#define CMP_EQUAL       0
#define CMP_NOT_EQUAL   1

/* entry points of the area program (read by EclStartArea) */
extern uint16_t EclEntryStart;          /* $772CE entering the area */
extern uint16_t EclEntryStep;           /* $772C6 before a step */
extern uint16_t EclEntryAfterStep;      /* $772C8 after a step / a search */

/* game state */
extern uint8_t GameMode;                /* $75B12 */
extern uint8_t PrevGameMode;            /* $7743C */
extern uint8_t DemoMode;                /* $75E23 */
extern uint8_t PartyGone;               /* $75B43 */
extern uint8_t GameJustLoaded;          /* $772D0 */
extern uint8_t SavedGameFlags;          /* $77A09 GameVars->flags kept during a search */
extern int8_t PartyX, PartyY;           /* $75F20, $75F21 */
extern uint8_t SquareFlagsHere;         /* $75F24 */
extern uint8_t SavedPicIndex;           /* $75B41 */
extern char CampPicFileName[];                /* $75B2B name of a picture file */
extern uint8_t ScreenRedrawn;               /* $76EA2 */
extern uint8_t ExploreFrameDirty;               /* $779C0 */
extern uint8_t MenuHasKeys;               /* $7695A */
extern uint8_t YesNoKeys;               /* $772B6 */
extern uint8_t TextRow;                 /* $76AD4 */
extern uint8_t TextColumn;              /* $7759F */
extern char *ContinueChoiceText;                 /* $731BE text of the "continue" choice */

#define KEY_SOUND        0x13           /* Ctrl-S: sound on/off */
#define KEY_MUSIC        0x14           /* Ctrl-T: music on/off */
#define KEY_ABORT_DEMO   0x60           /* '`' */

#define EXPLORE_CAMP     4              /* answer of ExploreMenu */
#define FLAG_SEARCH      1              /* GameVars->flags: search mode */

#define AREA_DEMO        4              /* program of the demo */
#define AREA_START       16             /* program of a new game */

#define CONTROL_NPC      0x80

/* data without a name before (names given for this module) */
extern uint8_t LeaveAdventure;          /* $77A00 the adventure loop must start again (a game was loaded) */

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
    case 0x1d: EclPartyStrength(); break;
    case 0x1e: EclCheckParty(); break;
    case 0x1f: EclJournalEntry(); break;
    case 0x20: EclNewEcl(); break;
    case 0x21: EclLoadFiles(); break;
    case 0x22: EclPartySurprise(); break;
    case 0x23: EclSurprise(); break;
    case 0x24: EclCombat(); break;
    case 0x25:                          /* ON GOTO */
    case 0x26: EclOnGoto(); break;      /* ON GOSUB */
    case 0x27: EclTreasure(); break;
    case 0x28: EclRob(); break;
    case 0x29: EclEncounterMenu(); break;
    case 0x2a: EclGetTable(); break;
    case 0x2b: EclHorizontalMenu(0); break;
    case 0x2c: EclParlay(); break;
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
    case 0x37: EclLoadPieces(); break;
    case 0x38: EclProgram(); break;
    case 0x39: EclWho(); break;
    case 0x3a: EclDelay(); break;
    case 0x3b: EclSpell(); break;
    case 0x3c: EclProtection(); break;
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
            if (DemoMode && (key == KEY_ESC || key == KEY_ABORT_DEMO))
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
        SavedPicIndex = 0xff;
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
 * scripts before and after it.  Camping and searching (GameVars->flags
 * above 1) run the after-step script without moving.  When a game is
 * loaded (LeaveAdventure) the loop starts again; when the party is dead its
 * members are removed and the load menu may follow.  In the demo the
 * start script plays everything and the party is removed at once.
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
                EclArea = AREA_DEMO;
            } else {
                EclArea = AREA_START;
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
                if (!((GameVars->flags > 1 || choice == EXPLORE_CAMP) && PLAYING()))
                    break;
                if (choice == EXPLORE_CAMP) {
                    EclCampMenu();
                } else {
                    /* search: the after-step script runs in search mode */
                    SavedGameFlags = GameVars->flags & FLAG_SEARCH;
                    GameVars->flags = FLAG_SEARCH;
                    ScreenRedrawn = 1;
                    RedrawView();
                    RunEcl(EclEntryAfterStep);
                    if (EclNewProgram)
                        EnterArea();
                    GameVars->flags = SavedGameFlags;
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
                YesNoKeys = 0;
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
 * EclPartyStrength   [$30436]
 * PARTY STRENGTH: in this game only a "continue" choice on the status
 * line.
 */
void EclPartyStrength(void)
{
    char choices[41];

    EclPC++;
    strcpy(choices, ContinueChoiceText);
    EclHorizontalChoice((uint8_t *)EmptyChoiceTitle3, (uint8_t *)choices, 1, (int8_t)YesNoKeys);
    ClearStatusLine();
}

/*
 * EclPartySurprise   [$30470]
 * PARTY SURPRISE: asks yes or no; "equal" for yes.
 */
void EclPartySurprise(void)
{
    EclPC++;
    ClearMem((int32_t)EclCompareFlags, 4);
    if (AskYesNo((uint8_t *)EmptyTextPtr))
        EclCompareFlags[CMP_EQUAL] = 1;
    else
        EclCompareFlags[CMP_NOT_EQUAL] = 1;
    ClearStatusLine();
}

/*
 * EclLoadPieces   [$304a8]
 * (opcode $37) name, var: looks for the NPC with that name in the party;
 * var gets his position ($80 added when he is not standing), $FF when he
 * is not there.  The variable is written with the type of the first
 * operand (sic).
 */
void EclLoadPieces(void)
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
        if (StringsEqualNoCase((uint8_t *)pl->name, (uint8_t *)name) && (pl->control & CONTROL_NPC)) {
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
 * and waits for "continue".
 */
void EclJournalEntry(void)
{
    int16_t entry;
    char text[41];

    EclReadOperands(1);
    entry = EclEvalOperand(1);
    TextRow = 17;
    TextColumn = 1;
    strcpy(text, (char *)FormatText((int32_t)FmtJournalEntry, ByteToText(entry)));
    PrintTextBox(1, 17, 38, 22, 10, 0, 1, (uint8_t *)text);
    strcpy(text, ContinueChoiceText);
    EclHorizontalChoice((uint8_t *)EmptyChoiceTitle4, (uint8_t *)text, 1, (int8_t)YesNoKeys);
    ClearStatusLine();
}
