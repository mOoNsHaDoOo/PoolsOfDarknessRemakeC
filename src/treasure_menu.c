/* treasure_menu.c - module m3e76e ($3E76E-$3EECE) of the original program.
 *
 * After a combat: the treasure menu (View, Take, Pool, Share, Detect,
 * Exit), removing the monsters from the combatant list, and the end of
 * the combat as a whole.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in: reads a register (dos.h) */
extern long __builtin_getreg(int);
#define REG_D5  5

extern uint8_t GameMode;                /* $75B12 */
extern uint8_t PartyGone;               /* $75B43 */
extern uint8_t DemoMode;                /* $75E23 */
extern uint8_t TreasureHasMoney;        /* $779D3 */
extern uint8_t TreasureHasItems;        /* $77B23 */
extern struct Item *TreasureItems;      /* $76C4C */
extern int32_t  CombatExperience;       /* $77A0C */
extern uint8_t EclCompareFlags[4];      /* $772C0 flags the area script tests */
extern uint8_t TextColumn;              /* $7759F */
extern uint8_t TextRow;                 /* $76AD4 */
extern struct MemPool CombatTurnPool;   /* $75F30 pool of the CombatTurn blocks */
extern uint8_t CombatJustEnded;         /* a combat just ended */
extern uint8_t MonstersFought;          /* there were monsters in the fight */
extern uint8_t PartyFled;               /* the party fled */
extern char *MsgTreasureLeft;           /* "there is still treasure left." */
extern char *MsgGoBackForIt;            /* "do you want to go back and claim it?" */
extern uint8_t *TreasureMenuText;       /* menu: View Take Pool Share Detect Exit */
extern uint8_t *TextPressToContinue;        /* menu: press button or enter */
extern __far char MsgMonstersRejoice[]; /* $3EC10 */

#define GM_AFTER_COMBAT   6
#define SIDE_MONSTERS     1
#define MENU_MODE_TREASURE 12
#define SOUND_STOP        0xff
#define MEMORIZED_SIZE    0x8d
#define COMBAT_TURN_SIZE  0x1a          /* struct CombatTurn */

/* the detect spells usable on the treasure (spell numbers) */
#define SP_DETECT_MAGIC_CLERIC  5
#define SP_DETECT_MAGIC_MAGE    11
#define SP_DETECT_MAGIC_DRUID   77
#define SP_DETECT_SPELL_103     103

enum { TREASURE_VIEW, TREASURE_TAKE, TREASURE_POOL, TREASURE_SHARE, TREASURE_DETECT,
       TREASURE_EXIT };

#define IS_DETECT_SPELL(s) ((s) == SP_DETECT_MAGIC_CLERIC || (s) == SP_DETECT_MAGIC_MAGE || \
                            (s) == SP_DETECT_MAGIC_DRUID || (s) == SP_DETECT_SPELL_103)

/*
 * TreasureMenu   [$3e76e]
 * "Detect" is offered when there are items and the current character has
 * a detect spell memorized; "Exit" with treasure left asks first.  The
 * spell remembered for "Detect" is not reset between the rounds, and
 * before the first one found it is whatever the caller left in register
 * D5 (sic: the menu entry is then disabled, but the original does not
 * check the answer).  Kept by reading D5.
 */
void TreasureMenu(void)
{
    uint8_t detect_spell = (uint8_t)__builtin_getreg(REG_D5);  /* sic: undefined */
    uint8_t highlight, i, choice, count, entry, spell;
    uint8_t view_result;      /* output of CharacterViewMenu / CastSpell, not used */
    int8_t has_detect, done = 0;

    RedrawScreen();
    highlight = 1;
    do {
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        TreasureAvailable(&TreasureHasMoney, &TreasureHasItems);
        i = 0;
        has_detect = 0;
        if (TreasureHasItems) {
            for (; i <= MEMORIZED_SIZE - 1 && !has_detect; i++) {
                spell = CurrentPlayer->memorized[i];
                if (IS_DETECT_SPELL(spell) && CurrentPlayer->active) {
                    has_detect = 1;
                    detect_spell = CurrentPlayer->memorized[i];
                }
            }
        }
        count = 0;
        for (entry = 0; entry <= TREASURE_EXIT; entry++) {
            switch (entry) {
            case TREASURE_TAKE:
                if (TreasureHasMoney || TreasureHasItems)
                    MenuAddEntry(TREASURE_TAKE, &count);
                break;
            case TREASURE_SHARE:
                if (TreasureHasMoney)
                    MenuAddEntry(TREASURE_SHARE, &count);
                break;
            case TREASURE_DETECT:
                if (has_detect)
                    MenuAddEntry(TREASURE_DETECT, &count);
                break;
            default:
                MenuAddEntry(entry, &count);
                break;
            }
        }
        MenuSelection = highlight;
        SetMenuMode(MENU_MODE_TREASURE);
        choice = WaitContinue((int32_t)EmptyTextPtr, TreasureMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            switch (choice) {
            case 0x1b:
                choice = TREASURE_EXIT;
                break;
            case 0x84:
            case 0x88:
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
                choice = 0xff;
                break;
            }
        }
        if (TreasurePartyPicked()) {
            /* a click on the party list picked a member */
            SetTreasurePartyPick(0);
            continue;
        }
        switch (choice) {
        case TREASURE_VIEW:
            CharacterViewMenu(&view_result);
            break;
        case TREASURE_TAKE:
            TakeMenu(&TreasureHasMoney, &TreasureHasItems);
            break;
        case TREASURE_POOL:
            PoolPartyMoney();
            break;
        case TREASURE_SHARE:
            SharePooledMoney();
            break;
        case TREASURE_DETECT:
            CastSpell(detect_spell, 0, 0, &view_result);
            break;
        case TREASURE_EXIT:
            TreasureAvailable(&TreasureHasMoney, &TreasureHasItems);
            if (!TreasureHasMoney && !TreasureHasItems) {
                done = 1;
            } else {
                PrintTextBox(1, 0x11, 0x26, 0x16, 10, 0, 1, (uint8_t *)MsgTreasureLeft);
                PrintTextBox(1, 0x11, 0x26, 0x16, 4, 0, 0, (uint8_t *)MsgGoBackForIt);
                if (!AskYesNo((uint8_t *)EmptyTextPtr))
                    done = 1;
                else
                    ClearTextArea(1, 0x11, 0x26, 0x16);
            }
            break;
        }
    } while (!done);
    PlaySound(SOUND_STOP);
}

/*
 * RemoveCombatMonsters   [$3ea3a]
 * Removes the monsters (and anyone beyond the party) from the list,
 * counting the ones that fell; the members lose their combat blocks.
 */
void RemoveCombatMonsters(void)
{
    struct Player *pl, *next;

    GameVars->monsters_removed = 0;
    pl = PartyList;
    while (pl != NULL) {
        if (pl->turn->not_party == 1 || pl->combat_side == SIDE_MONSTERS) {
            MonstersFought = 1;
            if (!pl->active)
                GameVars->monsters_removed++;
            next = pl->next;
            CurrentPlayer = pl;
            RemoveCurrentMember(pl->turn->not_party == 1, 1);
            pl = next;
        } else {
            if (pl->turn != NULL) {
                PoolFree((int32_t)pl->turn, COMBAT_TURN_SIZE, &CombatTurnPool);
                pl->turn = NULL;
            }
            pl = pl->next;
        }
    }
    CurrentPlayer = PartyList;
}

/*
 * EndCombat   [$3ead2]
 * Outcome, removal of the monsters, results screen and treasure; if the
 * party fled the treasure is lost, if it was destroyed a last message.
 * The combat modifiers set by the area script are cleared.
 */
void EndCombat(void)
{
    struct Player *pl;
    struct Item *it, *item;

    GameVars->surprised_sides = 0;
    ClearMem((int32_t)EclCompareFlags, sizeof(EclCompareFlags));
    MonstersFought = 0;
    if (!DemoMode)
        CheckCombatOutcome();
    GameMode = GM_AFTER_COMBAT;
    RemoveCombatMonsters();
    if (DemoMode)
        return;

    EclCompareFlags[1] = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next)
        RecalcStats(pl);
    if (!PartyGone) {
        if (PartyFled) {
            for (it = TreasureItems; it != NULL; ) {
                item = it;
                it = it->next;
                FreeItem((uint8_t *)&item);
            }
            TreasureItems = NULL;
        } else {
            EclCompareFlags[0] = 1;         /* the script sees: the party won */
            EclCompareFlags[1] = 0;
        }
        if (!DemoMode) {
            ShowCombatResults(CombatExperience);
            if (TreasureHasMoney || TreasureHasItems)
                TreasureMenu();
        }
        FreeVaultItems();
    } else {
        DrawPlainFrame();
        TextColumn = 2;
        TextRow = 6;
        PrintTextBox(2, 5, 0x25, 0x16, 10, 0, 1, (uint8_t *)MsgMonstersRejoice);
        ShowMessageAndWait(10, 0, TextPressToContinue);
    }
    CombatJustEnded = 1;
    GameVars->monster_hit_bonus = 0;
    GameVars->party_hit_bonus = 0;
    GameVars->party_movement_bonus = 0;
    GameVars->no_monster_loot = 0;
    GameVars->combat_nonlethal = 0;
    GameVars->no_combat_xp = 0;
    ClearLoadedMonsters();
}
