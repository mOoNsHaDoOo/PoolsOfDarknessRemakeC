/* treasure_menu.c - module m3e76e ($3E76E-$3EECE) of the original program.
 *
 * After a combat: the treasure menu (View, Take, Pool, Share, Detect,
 * Exit), removing the monsters from the combatant list, and the end of
 * the combat as a whole.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"

extern char *MsgTreasureLeft;           /* message: some treasure was not taken */
extern char *MsgGoBackForIt;            /* question: return to the treasure or not */
extern char *TreasureMenuText;          /* the six entries of the treasure menu (TREASURE_*) */
extern __far char MsgMonstersRejoice[]; /* $3EC10 */

enum { TREASURE_VIEW, TREASURE_TAKE, TREASURE_POOL, TREASURE_SHARE, TREASURE_DETECT,
       TREASURE_EXIT };

/* the original counts energy drain ($67) among the detect spells */
#define IS_DETECT_SPELL(s) ((s) == SP_DETECT_MAGIC_CLERIC || (s) == SP_DETECT_MAGIC_MAGE || \
                            (s) == SP_DETECT_MAGIC_DRUID || (s) == SP_ENERGY_DRAIN)

/*
 * TreasureMenu   [$3e76e]
 * The detect entry is offered when there are items and the current character has
 * a detect spell memorized; exit with treasure left asks first.  The
 * spell remembered for detect is not reset between the rounds, and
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
        choice = WaitContinue(EmptyTextPtr, TreasureMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            switch (choice) {
            case KEY_ESC:
                choice = TREASURE_EXIT;
                break;
            case KEY_NEXT1:
            case KEY_PREV2:
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
                choice = NO_CHOICE;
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
#ifdef POD_FIX_BUGS
            /* fixed: only with a detect spell found in this round */
            if (has_detect)
                CastSpell(detect_spell, 0, 0, &view_result);
#else
            CastSpell(detect_spell, 0, 0, &view_result);
#endif
            break;
        case TREASURE_EXIT:
            TreasureAvailable(&TreasureHasMoney, &TreasureHasItems);
            if (!TreasureHasMoney && !TreasureHasItems) {
                done = 1;
            } else {
                PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                             COLOUR_NORMAL, 0, 1, MsgTreasureLeft);
                PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                             COLOUR_WARNING, 0, 0, MsgGoBackForIt);
                if (!AskYesNo(EmptyTextPtr))
                    done = 1;
                else
                    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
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
                PoolFree(pl->turn, sizeof(struct CombatTurn), &CombatTurnPool);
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
    ClearMem(EclCompareFlags, 4);   /* only 4 of the 6 flags (sic) */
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
                FreeItem(&item);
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
        PrintTextBox(2, 5, 0x25, 0x16, COLOUR_NORMAL, 0, 1, MsgMonstersRejoice);
        ShowMessageAndWait(COLOUR_NORMAL, 0, TextPressToContinue);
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
