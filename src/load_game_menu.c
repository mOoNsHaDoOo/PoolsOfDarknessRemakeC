/* load_game_menu.c - module m27c40 ($27C40-$280E0) of the original program.
 *
 * The party menu (before the adventure, or when the party is lost):
 * create, delete, modify, train, change the class of, view, add and
 * remove characters; load and save games; begin; quit.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t GameMode;          /* $75B12 GM_* */
extern uint8_t PrevGameMode;      /* $7743C mode to go back to */
extern uint8_t DemoMode;          /* $75E23 the demo is playing */
extern uint8_t FreeTraining;      /* $76E8B training costs nothing */
extern uint8_t PartyGone;         /* $75B43 the adventure must stop (party removed, game to load) */
extern uint8_t GameJustLoaded;    /* $772D0 */
extern uint8_t LoadedPicId;       /* $75B40 picture loaded */
extern uint8_t  GameSaved;  /* $75B42 the game has been saved (no change since) */
extern uint8_t  RebuildPartyMenu;  /* $7792E the party menu must be rebuilt */
extern int16_t  PartyMenuUnusedA;  /* $74A24 set here, read nowhere */
extern int16_t  PartyMenuUnusedB;  /* $74A22 set here, read nowhere */
extern char *TextQuitGame;  /* $73322 "quit the game?" */
extern char *AskQuitNotSaved;  /* $73326 "not saved, quit?" */
/* the buttons enabled in the party menu (PartyMenuGadgets) */
extern uint8_t PartyMenuEnabled[PM_BUTTONS];  /* $73286 */
/* AskYesNo is called with a second argument its prototype leaves out */
typedef int8_t (*AskYesNoFn)(uint8_t *question, int16_t flag);
#define ASK_YES_NO(q, flag)  (((AskYesNoFn)AskYesNo)((uint8_t *)(q), (flag)))

extern __far char EmptyCharacterFile[]; /* $280C0 "" */
extern __far char MsgLoadNotSaved[];    /* $280C1 */


#define MAX_PLAYER_CHARACTERS 6
#define CONTROL_NPC         0x80
#define CYCLE_PREVIOUS      0x85
#define DISPLAY_PARTY_MENU  6
#define DUAL_CLASS_NONE     0x11        /* DualClassMenu: no change */
#define DUAL_CLASS_PALADIN  3
#define DUAL_CLASS_RANGER   4
#define EF_PALADIN_POWERS   8           /* effects that come with a class */
#define EF_RANGER_POWERS    0x69
#define PIC_NONE            9

/* the view of the game when the adventure goes on */
static void draw_game_screen(void)
{
    if (!GameJustLoaded && LoadedPicId != PIC_NONE) {
        if (GameMode == GM_OVERLAND && GameVars->full_frame == 1)
            DrawPictureFrame();
        else
            DrawExploreFrame();
        ShowPartyList(CurrentPlayer);
    } else {
        switch ((int8_t)GameMode) {
        case GM_PARTY_MENU:
        case GM_EXPLORE:
            DrawExploreFrame();
            ShowPartyList(CurrentPlayer);
            break;
        case GM_OVERLAND:
            DrawPictureFrame();
            break;
        }
    }
}

/* the effects a human gets with his new class */
static void change_class(void)
{
    int8_t new_class;
    struct Effect *found;

    new_class = DualClassMenu(CurrentPlayer);
    if (new_class != DUAL_CLASS_NONE) {
        if (FindEffect(CurrentPlayer, EF_PALADIN_POWERS, (uint8_t *)&found))
            RemoveEffect(CurrentPlayer, EF_PALADIN_POWERS, NULL);
        if (FindEffect(CurrentPlayer, EF_RANGER_POWERS, (uint8_t *)&found))
            RemoveEffect(CurrentPlayer, EF_RANGER_POWERS, NULL);
        switch (new_class) {
        case DUAL_CLASS_PALADIN:
            AddEffect(CurrentPlayer, EF_PALADIN_POWERS, 0, 0xff, 0);
            break;
        case DUAL_CLASS_RANGER:
            AddEffect(CurrentPlayer, EF_RANGER_POWERS, 0, 0xff, 0);
            break;
        }
    }
    GameSaved = 0;
    CyclePartyMember(CYCLE_PREVIOUS);
}

/*
 * LoadGameMenu   [$27c40]
 * in_game: called during the adventure (the party may be replaced at
 * once); otherwise loading a game stops the adventure (PartyGone).
 * Returns when the adventure begins (or goes on).
 * (After each choice the original also tests (choice == 0) == 10 to draw
 * the frame: never true.)
 */
void LoadGameMenu(int16_t in_game)
{
    int16_t choice;
    int16_t members;
    struct Player *pl;
    int16_t view_result;

    PartyMenuUnusedA = 10;
    PrevGameMode = GameMode;
    GameMode = GM_PARTY_MENU;
    RebuildPartyMenu = 1;
    choice = 1;
    PartyMenuUnusedB = 0;
    SwitchDisplayMode(DISPLAY_PARTY_MENU);

    for (;;) {
        SetDrawMode(1);
        if (choice < PM_BUTTONS)
            ShowGenFrame();
        else
            DrawOnFrontScreen(1);

        if (CurrentPlayer != NULL) {
            ShowPartyList(CurrentPlayer);
            PartyMenuEnabled[PM_DELETE] = 1;
            PartyMenuEnabled[PM_MODIFY] = 1;
            PartyMenuEnabled[PM_TRAIN] = (GameVars->training_allowed > 0 || FreeTraining);
            PartyMenuEnabled[PM_CHANGE_CLASS] = PartyMenuEnabled[PM_TRAIN];
            PartyMenuEnabled[PM_VIEW] = 1;
            PartyMenuEnabled[PM_ADD] = 1;
            members = 0;
            for (pl = PartyList; pl != NULL; pl = pl->next) {
                if (!(pl->control & CONTROL_NPC))
                    members++;
            }
            if (members >= MAX_PLAYER_CHARACTERS)
                PartyMenuEnabled[PM_ADD] = 0;
            PartyMenuEnabled[PM_REMOVE] = 1;
            PartyMenuEnabled[PM_LOAD] = 1;
            PartyMenuEnabled[PM_SAVE] = 1;
            PartyMenuEnabled[PM_BEGIN] = 1;
        } else {
            PartyMenuEnabled[PM_DELETE] = 1;
            PartyMenuEnabled[PM_MODIFY] = 0;
            PartyMenuEnabled[PM_TRAIN] = 0;
            PartyMenuEnabled[PM_CHANGE_CLASS] = 0;
            PartyMenuEnabled[PM_VIEW] = 0;
            PartyMenuEnabled[PM_ADD] = 1;
            PartyMenuEnabled[PM_REMOVE] = 0;
            PartyMenuEnabled[PM_LOAD] = 1;
            PartyMenuEnabled[PM_SAVE] = 0;
            PartyMenuEnabled[PM_BEGIN] = 0;
        }

        choice = PartyMenuGadgets();
        if (choice != PM_REMOVE && choice < PM_BUTTONS)
            DrawPlainFrame();
        if (choice == PM_DELETE)
            ShowPartyList(CurrentPlayer);

        switch ((uint16_t)choice) {
        case PM_CREATE:
            if (PartyMenuEnabled[PM_CREATE])
                CreateCharacter();
            break;
        case PM_DELETE:
            if (PartyMenuEnabled[PM_DELETE])
                DeleteCharacterMenu();
            break;
        case PM_MODIFY:
            if (PartyMenuEnabled[PM_MODIFY]) {
                ModifyCharacter();
                GameSaved = 0;
                CyclePartyMember(CYCLE_PREVIOUS);
            }
            break;
        case PM_TRAIN:
            if (PartyMenuEnabled[PM_TRAIN]) {
                TrainCharacter();
                GameSaved = 0;
                CyclePartyMember(CYCLE_PREVIOUS);
            }
            break;
        case PM_CHANGE_CLASS:
            if (PartyMenuEnabled[PM_CHANGE_CLASS])
                change_class();
            break;
        case PM_VIEW:
            if (PartyMenuEnabled[PM_VIEW])
                CharacterViewMenu((uint8_t *)&view_result);
            break;
        case PM_ADD:
            if (PartyMenuEnabled[PM_ADD]) {
                AddCharacterMenu();
                GameSaved = 0;
            }
            break;
        case PM_REMOVE:
            if (PartyMenuEnabled[PM_REMOVE] && CurrentPlayer != NULL) {
                if (!(CurrentPlayer->control & CONTROL_NPC)) {
                    SaveCharacter(CurrentPlayer, (int32_t)EmptyCharacterFile);
                    RemoveCurrentMember(0, 1);
                } else {
                    DrawPlainFrame();
                    AskAreYouSure();
                }
                if (CurrentPlayer == NULL) {
                    if ((uint8_t)in_game)
                        ResetGameState();
                    else
                        PartyGone = 1;
                }
                GameSaved = 0;
            }
            break;
        case PM_LOAD:
            if (!PartyMenuEnabled[PM_LOAD])
                break;
            if (CurrentPlayer != NULL && !GameSaved && !ASK_YES_NO(MsgLoadNotSaved, 1))
                break;
            if (!(uint8_t)in_game) {
                SetLoadGameRequested(1);
                PartyGone = 1;
                return;
            }
            while (CurrentPlayer != NULL)
                RemoveCurrentMember(0, 1);
            LoadGameFromWhere();
            if (CurrentPlayer == NULL) {
                ResetGameState();
                PrevGameMode = GameMode;
                GameMode = GM_PARTY_MENU;
            }
            break;
        case PM_SAVE:
            if (PartyMenuEnabled[PM_SAVE] && PartyList != NULL)
                ChooseSaveSlot();
            break;
        case PM_BEGIN:
            if (PartyMenuEnabled[PM_BEGIN] && (PartyList != NULL || DemoMode)) {
                GameMode = PrevGameMode;
                if (GameMode == GM_PARTY_MENU)
                    GameMode = GM_EXPLORE;
                draw_game_screen();
                ClearStatusLine();
                GameVars->training_allowed = 0;
                GameSaved = 0;
                return;
            }
            break;
        case PM_EXIT:
            if (PartyMenuEnabled[PM_EXIT] && ASK_YES_NO(TextQuitGame, 0)) {
                if (PartyList == NULL || GameSaved)
                    QuitGame();
                else if (!ASK_YES_NO(AskQuitNotSaved, 0))
                    ChooseSaveSlot();
                else
                    QuitGame();
            }
            break;
        }
    }
}
