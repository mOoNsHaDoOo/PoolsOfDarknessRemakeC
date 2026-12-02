/* ecl_add_experience.c - module m2fa9a ($2FA9A-$2FDFA) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands PROGRAM (load a game, the
 * finale, quit, camp), DUMP (the current member leaves), FIND SPECIAL,
 * DESTROY ITEMS and ADD EXPERIENCE.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgPartyGainsXp[];    /* $2FDA8 */
extern __far char FmtMemberGainsXp[];   /* $2FDD4 the same for one member (%s: name) */

extern uint16_t EclPC;                  /* $76EA4 */
extern uint8_t EclCompareFlags[6];      /* $772C0 =, <>, ... */
#define CMP_EQUAL       0
#define CMP_NOT_EQUAL   1
extern uint8_t EclPlayerChanged;        /* $74E18 */
extern struct Player *SavedCurrentPlayer; /* $74E14 */
extern uint8_t TextRow;                 /* $76AD4 */
extern uint8_t TextColumn;              /* $7759F */
extern uint8_t LoadedPicId;             /* $75B40 */
extern uint8_t MenuHasKeys;               /* $7695A */

/* PROGRAM n */
#define PROGRAM_LOAD_GAME   0
#define PROGRAM_FINALE      1
#define PROGRAM_QUIT        2
#define PROGRAM_CAMP        9

#define DESTROY_MAGIC_ONLY  0x80        /* DESTROY ITEMS: only items with a bonus */
#define DESTROY_TYPE        0x7f

/* data without a name before (names given for this module) */
extern uint8_t LeaveAdventure;          /* $77A00 the adventure loop must start again (a game was loaded) */

/*
 * EclProgram   [$2fa9a]
 * PROGRAM n: 0 the load game menu, 1 the finale, 2 quit, 9 the camp menu
 * (the script goes on after it, unless the party is on the overland map).
 */
void EclProgram(void)
{
    uint8_t saved_7695a;
    uint16_t saved_pc;

    saved_7695a = MenuHasKeys;
    MenuHasKeys = 0;
    if (EclPlayerChanged) {
        CurrentPlayer = SavedCurrentPlayer;
        EclPlayerChanged = 0;
    }
    EclReadOperands(1);
    switch ((uint8_t)EclEvalOperand(1)) {
    case PROGRAM_LOAD_GAME:
        LoadGameMenu(0);
        if (LoadedPicId != 9 && !GameVars->dungeon_area && GameVars->full_frame == 1 &&
            !LeaveAdventure) {
            RedrawScreen();
            DrawOverlandParty();
        }
        break;
    case PROGRAM_FINALE:
        PlayFinale();
        break;
    case PROGRAM_QUIT:
        QuitGame();
        break;
    case PROGRAM_CAMP:
        saved_pc = EclPC;
        EclCampMenu();
        EclPC = saved_pc;
        if (GameVars->full_frame == 1)
            EclExit();
        break;
    }
    MenuHasKeys = saved_7695a;
}

/*
 * EclDump   [$2fb4a]
 * DUMP: the current member leaves the party.
 */
void EclDump(void)
{
    EclPC++;
    RemoveCurrentMember(0, 1);
    SavedCurrentPlayer = CurrentPlayer;
    ShowPartyList(CurrentPlayer);
}

/*
 * EclFindSpecial   [$2fb6a]
 * FIND SPECIAL effect: "equal" when the current character has the effect.
 */
void EclFindSpecial(void)
{
    uint8_t effect;
    uint8_t found[4];

    SetMem(EclCompareFlags, 6, 0);
    EclReadOperands(1);
    effect = (uint8_t)EclEvalOperand(1);
    if (FindEffect(CurrentPlayer, effect, found))
        EclCompareFlags[CMP_EQUAL] = 1;
    else
        EclCompareFlags[CMP_NOT_EQUAL] = 1;
}

/*
 * EclDestroyItems   [$2fbc2]
 * DESTROY ITEMS type: every item of that type (bit 7: only magic ones)
 * carried by the party is unreadied and destroyed.
 */
void EclDestroyItems(void)
{
    uint8_t type, magic_only;
    struct Player *saved_player, *pl;
    struct Item *it, *next;
    int8_t destroyed;

    EclReadOperands(1);
    type = (uint8_t)EclEvalOperand(1);
    magic_only = type & DESTROY_MAGIC_ONLY;
    type &= DESTROY_TYPE;
    saved_player = CurrentPlayer;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        destroyed = 0;
        for (it = pl->items; it != NULL; it = next) {
            next = it->next;
            if (it->type != type || (magic_only && it->bonus == 0))
                continue;
            CurrentPlayer = pl;
            if (it->readied)
                ToggleReadyItem((struct Player *)it);
            DestroyItem(pl, (struct Player *)it);
            destroyed = 1;
        }
        if (destroyed)
            RecalcStats(pl);
    }
    CurrentPlayer = saved_player;
}

/* experience shared out among the classes of a character */
static void add_experience(struct Player *pl, int32_t amount)
{
    int8_t cls;
    uint8_t classes = 0;

    for (cls = 0; cls <= 6; cls++) {
        if (pl->level[cls] > 0)
            classes++;
    }
    pl->experience += amount / classes;
    pl->can_advance_level = CanAdvanceLevel(pl);
}

/*
 * EclAddExperience   [$2fc4a]
 * ADD EXPERIENCE all, amount: amount * 100 points to every standing
 * member (all) or to the current character, divided by the number of
 * classes of each.
 */
void EclAddExperience(void)
{
    int32_t amount;
    uint8_t all;
    struct Player *pl;

    EclReadOperands(2);
    amount = (int32_t)(uint16_t)EclEvalOperand(2) * 100;
    all = (uint8_t)EclEvalOperand(1);
    TextRow = 17;
    TextColumn = 1;
    if (all) {
        PrintTextBox(1, 17, 38, 22, 10, 0, 1, (uint8_t *)MsgPartyGainsXp);
        WaitShort();
        for (pl = PartyList; pl != NULL; pl = pl->next) {
            if (pl->active)
                add_experience(pl, amount);
        }
        ShowPartyList(CurrentPlayer);
    } else {
        pl = CurrentPlayer;
        if (pl->active) {
            PrintTextBox(1, 17, 38, 22, 10, 0, 1,
                         (uint8_t *)FormatText((int32_t)FmtMemberGainsXp, pl->name));
            WaitShort();
            add_experience(pl, amount);
        }
    }
}
