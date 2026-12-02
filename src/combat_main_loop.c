/* combat_main_loop.c - module m137fa ($137FA-$13F6C) of the original
 * program.
 *
 * The rounds of a combat: each round the combatants are sorted by
 * initiative and take their turn, the party members through the combat
 * menu (or the computer, under automatic control).  The combat ends when
 * one side is gone, after the last round set by the scripts, or when the
 * player stops the demo.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char MsgDoesNotWork[];     /* $13F5A */

#define TURN_ORDER_SIZE  73             /* entries 1..72 are used */
#define TURN_ORDER_LAST  72
#define TURN_ORDER_SORTED 65            /* insertion looks at entries 1..64 */

extern struct Player *TurnOrder[TURN_ORDER_SIZE]; /* $75CFC combatants in order of initiative */
extern uint8_t TurnOrderIndex;            /* $75E20 entry of TurnOrder taking its turn */
extern uint8_t GameMode;                  /* $75B12 */
extern uint8_t SideCounts;                /* party members still fighting */
extern uint8_t EnemySideCount;            /* $75CF3 enemies still fighting */
extern uint8_t CombatRound;
extern uint8_t CombatEndRound;            /* round the scripts end the combat at */
extern uint8_t DemoMode;
extern uint8_t RedrawCombatPanel;
extern uint8_t UndeadMonsterCount;
extern uint8_t MagicOn;                   /* cheat key: spells without limits */
extern void (*ChooseSpellTargetsHook)(int16_t, int16_t, uint8_t *);  /* $75CF8 */
extern void ChooseCombatSpellTargets(int16_t, int16_t, uint8_t *);   /* $1980A */
extern struct StudyState StudyState;   /* $75B81 */
extern uint8_t CombatJustEnded;           /* $75E24 a combat has just ended */
extern uint8_t TurnIsVisible;             /* $75E25 the combatant taking his turn is seen by the party */
extern uint8_t *TextMagicOn;              /* $733F6 status: magic on */
extern uint8_t *TextMagicOff;             /* $733FA status: magic off */


/* events of TriggerEvent */
#define EVENT_TURN_START     7
#define EVENT_TURN_BEGUN     0xf
#define EVENT_NO_SPELL       0x15
#define EVENT_COMBAT_START   0x18

/* initiative of a delayed turn, and of a combatant who quick-ended it */
#define INITIATIVE_QUICK     0x14

/* SetCombatantFrame */
#define FRAME_ACTIVE         2
#define FRAME_DONE           3

/* entries of the combat menu (BuildCombatMenu) */
enum { CMB_MOVE, CMB_AIM, CMB_USE, CMB_CAST, CMB_TURN, CMB_GUARD, CMB_QUICK, CMB_DELAY,
       CMB_BANDAGE, CMB_VIEW, CMB_SPEED, CMB_END };

/* keys of the combat menu (with SpecialChoiceFlag) */
#define KEY_CTRL(c)      ((c) & 0x1f)
#define KEY_SPACE        ' '
#define KEY_BACKQUOTE    '`'

#define CLASS_CLERIC     0
#define CLASS_PALADIN    3

/*
 * BuildTurnOrder   [$137fa]
 * Inserts the party members in TurnOrder by initiative (higher first,
 * ties decided by a coin), shifting the following ones down.
 */
void BuildTurnOrder(void)
{
    struct Player *pl, *moved, *next;
    uint8_t pos, i;
    int8_t searching;
    int8_t mine, theirs;

    pl = PartyList;
    SetMem((uint8_t *)TurnOrder, sizeof(TurnOrder), 0);
    for (; pl != NULL; pl = pl->next) {
        pos = 1;
        searching = 1;
        mine = (int8_t)pl->turn->initiative;
        while (pos < TURN_ORDER_SORTED && searching) {
            if (TurnOrder[pos] != NULL)
                theirs = (int8_t)TurnOrder[pos]->turn->initiative;
            else
                theirs = -1;
            if (mine > theirs || (mine == theirs && RollDice(1, 2) == 1))
                searching = 0;
            else
                pos++;
        }
        moved = TurnOrder[pos];
        TurnOrder[pos] = pl;
        if (moved != NULL) {
            i = pos;
            searching = 1;
            while (i < TURN_ORDER_LAST && searching) {
                i++;
                next = TurnOrder[i];
                TurnOrder[i] = moved;
                moved = next;
                if (next == NULL)
                    searching = 0;
            }
        }
    }
}

/*
 * CombatMainLoop   [$138e2]
 * The whole combat; at the end a death of old age if a year passed, then
 * the cleanup.
 */
void CombatMainLoop(void)
{
    struct Player *pl;          /* its address goes to TriggerEvent */
    int8_t over;                  /* its address goes to EndCombatRound */
    int8_t aborted = 0;           /* demo stopped with Esc or ` */
    int8_t end_seen = 0;
    uint8_t key;

    GameMode = GM_COMBAT;
    ChooseSpellTargetsHook = ChooseCombatSpellTargets;
    SetCombatControl();
    StartCombat();
    over = 0;
    if (SideCounts == 0 || EnemySideCount == 0)
        over = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next)
        TriggerEvent(EVENT_COMBAT_START, (uint8_t *)&pl);

    while (!over) {
        CountCombatSides();
        for (pl = PartyList; pl != NULL; pl = pl->next)
            PrepareCombatTurn(pl);
        GameVars->surprised_sides = 0;
        BuildTurnOrder();
        pl = TurnOrder[1];
        TurnOrderIndex = 1;
        while (pl != NULL && !aborted && !over) {
            CombatantTurn(pl);
            TurnOrderIndex++;
            if (TurnOrderIndex > TURN_ORDER_LAST)
                pl = NULL;
            else
                pl = TurnOrder[TurnOrderIndex];
            CountCombatSides();
            if ((SideCounts == 0 || EnemySideCount == 0 || CombatRound >= CombatEndRound) &&
                !end_seen) {
                over = 1;
                end_seen = 1;
            }
            if (KeyPressed() && DemoMode) {
                key = (uint8_t)GetKey();
                if (key == KEY_CTRL('S'))
                    ToggleSound();
                if (key == KEY_CTRL('T'))
                    ToggleMusic();
                if (key == KEY_ESC || key == KEY_BACKQUOTE)
                    aborted = 1;
            }
        }
        EndCombatRound((uint8_t *)&over);
        if (aborted) {
            over = 1;
            SetDemoAborted(1);
        }
    }
    if (StudyState.year_passed)
        CheckOldAge();
    EndCombatCleanup();
    CombatJustEnded = 1;
}

/*
 * CombatantTurn   [$13a64]
 * The turn of one combatant: start-of-turn events, then the player's
 * menu or the automatic control, if he still has initiative.  The
 * original passes the address of the parameter to TriggerEvent and reads
 * the parameter again after each call.
 */
void CombatantTurn(struct Player *pl)
{
    int8_t x, y;

    pl->turn->attacks_received = 0;
    pl->turn->off_facing_sum = 0;
    pl->turn->guarding = 0;
    TriggerEvent(EVENT_TURN_START, (uint8_t *)&pl);
    if (pl->turn->initiative <= 0)
        return;
    if (pl->turn->initiative == INITIATIVE_QUICK)
        pl->turn->initiative = INITIATIVE_QUICK - 1;
    CurrentPlayer = pl;
    if (pl->combat_side == 0 || CombatantVisible(pl, 0))
        TurnIsVisible = 1;
    else
        TurnIsVisible = 0;
    SetCombatantFrame(pl, FRAME_ACTIVE, 1);
    RecalcStats(pl);
    RedrawCombatPanel = 1;
    ShowCombatantPanel(pl);
    TriggerEvent(EVENT_TURN_BEGUN, (uint8_t *)&pl);
    if (pl->turn->spell == 0)
        TriggerEvent(EVENT_NO_SPELL, (uint8_t *)&pl);
    if (pl->turn->initiative > 0) {
        if (pl->auto_control)
            FleeInPanic(pl);
        else
            PlayerCombatTurn(pl);
    }
    y = CombatantY(pl);
    x = CombatantX(pl);
    RedrawCombatCell(x, y);
}

/* delay: the combatant moves to the end of the turn order */
static void delay_turn(struct Player *pl)
{
    struct Player *next;

    pl->turn->initiative = 1;
    LoopCounter = TurnOrderIndex;
    next = TurnOrder[LoopCounter + 1];
    while (next != NULL && LoopCounter < TURN_ORDER_LAST) {
        TurnOrder[LoopCounter] = next;
        LoopCounter++;
        next = TurnOrder[LoopCounter + 1];
    }
    TurnOrder[LoopCounter] = pl;
    TurnOrderIndex--;
}

/* ctrl-A, ctrl-Q: every party member ends his turn the quick way */
static void all_quick(struct Player *pl)
{
    struct Player *member;

    TurnOrderIndex--;
    pl->turn->initiative = INITIATIVE_QUICK;
    for (member = PartyList; member != NULL; member = member->next)
        CombatQuick(member);
    ClearStatusLine();
    WaitMillis(200);
}

/*
 * PlayerCombatTurn   [$13b8e]
 * The combat menu of a party member, until his turn is over.  A spell
 * begun in an earlier round is cast first, and ends the turn.
 */
void PlayerCombatTurn(struct Player *pl)
{
    /* addresses passed to the actions and to BuildCombatMenu; in the
     * order of the original frame (the test writes a word at each) */
    struct {
        int8_t done;
        uint8_t choice;
    } menu;
    uint8_t spell;
    uint8_t aim_result[10];       /* output of AimCursor, not used */
    struct Player *member;

    if (!pl->active) {
        menu.done = ResetCombatTurn(pl);
        return;
    }
    if (pl->turn->spell > 0) {
        spell = pl->turn->spell;
        pl->turn->spell = 0;
        CastSpell(spell, 0, 1, (uint8_t *)&menu.done);
        menu.done = ResetCombatTurn(pl);
        return;
    }

    menu.done = 0;
    while (!menu.done) {
        MenuSelection = 1;
        BuildCombatMenu(pl, &menu.choice);
        if (!SpecialChoiceFlag) {
            switch (menu.choice) {
            case CMB_MOVE:
                CombatMove(pl, menu.choice, (uint8_t *)&menu.done);
                break;
            case CMB_AIM:
                AimCursor(pl, 0xff, 1, 0, 1, (int32_t)&menu.done, aim_result);
                break;
            case CMB_USE:
                MenuSelection = 2;
                DropItemToVault((int32_t)&menu.done);
                ComputeAttacksThisRound(pl);
                if (!menu.done)
                    CenterViewOnCursor();
                break;
            case CMB_CAST:
                BeginCasting(0, 0, (int32_t)&menu.done);
                break;
            case CMB_TURN:
                if (((uint8_t)ClassLevel(pl, CLASS_CLERIC) > 0 ||
                     (uint8_t)ClassLevel(pl, CLASS_PALADIN) > 2) &&
                    pl->turn->turned_undead < UndeadMonsterCount) {
                    TurnUndead(pl);
                    menu.done = ResetCombatTurn(pl);
                }
                break;
            case CMB_GUARD:
                menu.done = CombatGuard(pl);
                break;
            case CMB_QUICK:
                CombatQuick(pl);
                ClearStatusLine();
                FlushKeys();
                WaitMillis(200);
                menu.done = 1;
                FleeInPanic(pl);
                break;
            case CMB_DELAY:
                delay_turn(pl);
                menu.done = 1;
                break;
            case CMB_BANDAGE:
                menu.done = BandageDying(1);
                menu.done = ResetCombatTurn(pl);
                break;
            case CMB_VIEW:
                CharacterViewMenu((uint8_t *)&menu.done);
                ComputeAttacksThisRound(pl);
                if (!menu.done)
                    CenterViewOnCursor();
                break;
            case CMB_SPEED:
                CombatSpeedMenu();
                break;
            case CMB_END:
                menu.done = ResetCombatTurn(pl);
                break;
            }
        } else {
            switch (menu.choice) {
            case KEY_CTRL('A'):
            case KEY_CTRL('Q'):
                all_quick(pl);
                menu.done = 1;
                break;
            case KEY_CTRL('M'):
                MagicOn = !MagicOn;
                if (MagicOn)
                    ShowStatus((int32_t)TextMagicOn);
                else
                    ShowStatus((int32_t)TextMagicOff);
                break;
            case KEY_CTRL('X'):
                if (GodsIntervene()) {
                    SetCombatantFrame(pl, FRAME_DONE, 0);
                    menu.done = 1;
                } else {
                    ShowStatus((int32_t)MsgDoesNotWork);
                }
                break;
            case KEY_SPACE:
                /* the player takes back the members under automatic control */
                for (member = PartyList; member != NULL; member = member->next) {
                    if (member->control < 0x80)
                        member->auto_control = 0;
                }
                break;
            case KEYPAD(1): case KEYPAD(2): case KEYPAD(3): case KEYPAD(4):
            case KEYPAD(5): case KEYPAD(6): case KEYPAD(7): case KEYPAD(8):
                CombatMove(pl, menu.choice, (uint8_t *)&menu.done);
                break;
            }
        }
        if (!menu.done) {
            SetCombatantFrame(pl, FRAME_ACTIVE, 1);
            RedrawCombatPanel = 1;
            ShowCombatantPanel(pl);
        }
    }
}
