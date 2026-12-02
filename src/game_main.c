/* game_main.c - module m273d8 ($273D8-$27722) of the original program.
 *
 * The main function of the game: start-up, the title menu (play, demo,
 * quit), the adventure loop with the loading of saved games, the demo,
 * shut-down.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t GameMode;          /* $75B12 GM_* */
extern uint8_t DemoMode;          /* $75E23 the demo is playing */
extern int32_t  MenuTimeout;       /* $7791E a menu answers by itself after this time */
extern uint8_t MenuTimeoutKey;    /* $77922 ... with this answer */
extern uint8_t CheatCode[];       /* $76E52 */
extern uint8_t SkyColour;         /* $7792C colours of the 3D view (SetSkyGround) */
extern uint8_t  SkyLowColour;  /* $7792B second colour of the sky */
extern uint8_t HorizonColour;     /* $7792A */
extern uint8_t GroundColour;      /* $77929 */
extern uint8_t  GameStarted;  /* $7791D a real game (not the demo) was started */
extern uint8_t  SkipLoadMenu;  /* $77923 skip the load menu (never set) */
extern uint8_t  JournalAnswers[];  /* $77924 [1..3] answers of the journal word check */
extern uint8_t *TitleMenuText;  /* $734DA entries of the title menu */
extern __far char DiskNamePod1[];       /* $2770C name of the game disk */
extern __far char ArgNoIntro[];         /* $27710 argument that skips the intro */
extern __far char DiskNamePod2[];       /* $27715 */
extern __far char DiskNamePod3[];       /* $27719 */
extern __far char DiskNamePod4[];       /* $2771D */

enum { TITLE_PLAY, TITLE_DEMO, TITLE_QUIT };

#define GROUP_GAME_DISK     0x33
#define MESSAGE_WINDOW_SIZE 0x1fa0
#define DEMO_GAME_SPEED     5
#define MUSIC_STOP          0xff

/* the view of the game: the overland picture or the 3D view with the party */
static void draw_game_screen(void)
{
    if (GameMode == GM_OVERLAND && GameVars->full_frame == 1) {
        DrawPictureFrame();
    } else {
        DrawExploreFrame();
        ShowPartyList(CurrentPlayer);
        ShowPositionLine();
    }
}

/* the adventure goes on until no saved game is to be loaded */
static void play(void)
{
    SetSkyGround(SkyColour, SkyLowColour, HorizonColour, GroundColour);
    AdventureLoop();
    while (IsLoadGameRequested()) {
        SetLoadGameRequested(0);
        PlaySound(MUSIC_STOP);
        LoadGameMenu(1);
        draw_game_screen();
        SetSkyGround(SkyColour, SkyLowColour, HorizonColour, GroundColour);
        AdventureLoop();
    }
}

/*
 * GameMain   [$273d8]
 * The intro plays unless the second argument is the one that skips it.
 * A real game starts with the load menu and, unless the third argument
 * is the cheat code, the check of a word from the journal.  After the
 * demo (or when it is interrupted) the title menu comes back; it answers
 * by itself after a while (play the demo).
 */
void GameMain(int16_t argc, uint8_t *argv)
{
    int8_t choice;

    AllocGameMemory();
    SetColourMode(1);
    InitSystem(argc, argv, 0x96, 400);
    SetProgramArgs(argc, (int32_t)argv);
    SetDiskPromptHook((int32_t)InsertDiskMessage, 1, (int32_t)DiskNamePod1, GROUP_GAME_DISK);
    InitGame();
    GameStarted = 0;
    PushMessageWindow(MESSAGE_WINDOW_SIZE, 0);
    if (CompareStrings((uint8_t *)GetProgramArg(2), (uint8_t *)ArgNoIntro) != 0)
        PlayTitleIntro();
    LoadFrame(0);
    PopMessageWindow();
    SetCurrentPicture(NULL);
    SetDiskPromptHook((int32_t)ShowDiskRequest, 1, (int32_t)DiskNamePod2, GROUP_GAME_DISK);
    ClearLoadedMonsters();

    MenuTimeout = 7000;
    MenuTimeoutKey = TITLE_DEMO;
    MenuInitEntries(2);
    ShowPointer();
    DrawPlainFrame();
    PrintTitleCredits();
    choice = ChooseMenu((int32_t)EmptyTextPtr, TitleMenuText, 0, 0);
    MenuTimeout = 0;
    MenuTimeoutKey = TITLE_DEMO;
    SkipLoadMenu = 0;
    if (choice == TITLE_DEMO)
        DemoMode = 1;

    while (choice != TITLE_QUIT) {
        if (choice == TITLE_PLAY)
            CheckSaveDisk();
        if (DemoMode)
            GameVars->game_speed = DEMO_GAME_SPEED;
        else
            GameStarted = 1;

        if (!DemoMode && !SkipLoadMenu) {
            PlaySound(MUSIC_STOP);
            LoadGameMenu(1);
            if (CompareStrings((uint8_t *)GetProgramArg(3), CheatCode) != 0 && !DemoMode) {
                if (!JournalWordCheck())
                    QuitGame();
                for (LoopCounter = 1; LoopCounter < 4; LoopCounter++) {
                    if (!JournalAnswers[LoopCounter])
                        QuitGame();
                }
            }
            draw_game_screen();
        }
        play();
        ResetGameState();

        if (DemoMode) {
            if (!IsDemoAborted()) {
                PushMessageWindow(MESSAGE_WINDOW_SIZE, 0);
                SetDiskPromptHook((int32_t)InsertDiskMessage, 1, (int32_t)DiskNamePod3, GROUP_GAME_DISK);
                PlayTitleIntro();
                LoadFrame(0);
                PopMessageWindow();
                SetDiskPromptHook((int32_t)ShowDiskRequest, 1, (int32_t)DiskNamePod4, GROUP_GAME_DISK);
            } else {
                LoadFrame(0);
            }
            FlushKeys();
            MenuTimeout = 1000;
            MenuTimeoutKey = TITLE_DEMO;
            DrawPlainFrame();
            PrintTitleCredits();
            MenuInitEntries(2);
            choice = ChooseMenu((int32_t)EmptyTextPtr, TitleMenuText, 0, 0);
            MenuTimeout = 0;
            MenuTimeoutKey = 0x1b;
            DemoMode = (choice == TITLE_DEMO);
        }
    }
    MainHookNop();
    UnloadMusicModule();
    ShutdownSystem();
    RunExitHandlers(0);
}
