/* ecl_combat.c - module m2ed08 ($2ED08-$2F498) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands CLEAR MONSTERS, PARTY CHECK,
 * COMBAT (also the vault and the temple when no monster was loaded),
 * ON GOTO / ON GOSUB, TREASURE, ROB, FIND ITEM, DELAY and DAMAGE.
 *
 * Every command handler starts with EclReadOperands(n): operand i (1..n)
 * is then described by EclOperandType[i], EclOperandLo[i] and
 * EclOperandHi[i] (the address of a variable is MakeWord(lo, hi)).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgPartyKilled[];     /* $2F47C */

#define OP_ON_GOTO      0x25            /* ON GOSUB is $26 */

/* DAMAGE: bits of the first operand */
#define ECL_DMG_SAVE_KIND      0x0f         /* bonus to the saving throw (SavingThrow's third
                                               argument) */
#define ECL_DMG_HALF_ON_SAVE   0x10         /* half the damage on a successful saving throw
                                               (see damage_with_save) */
#define ECL_DMG_NO_SAVE        0x20
#define ECL_DMG_ALL_MEMBERS    0x40
#define ECL_DMG_SAVING_THROW   0x80         /* clear: the whole byte counts attacks */
/* DAMAGE: bits of the fifth operand */
#define ECL_DMG_SAVE_TYPE      0x07
#define ECL_DMG_CURRENT_PLAYER 0x80

/* flags written only by PARTY CHECK (EclCheckParty), never read */
extern uint8_t UnusedPartyCheckSet;     /* $77AE1 set to $FF by PARTY CHECK */
extern uint8_t UnusedPartyCheckClear;   /* $77AE2 cleared by PARTY CHECK */

/*
 * EclClearMonsters   [$2ed08]
 * CLEAR MONSTERS.
 */
void EclClearMonsters(void)
{
    EclPC++;
    ClearLoadedMonsters();
}

/*
 * EclCheckParty   [$2ed12]
 * PARTY CHECK: six operands are read and evaluated, the results are not
 * used (the check of the older games is gone); only two flags are set.
 */
void EclCheckParty(void)
{
    EclReadOperands(6);
    if (EclOperandType[1] == OPERAND_VARIABLE)
        MakeWord(EclOperandLo[1], EclOperandHi[1]);
    else
        EclEvalOperand(1);
    EclEvalOperand(2);
    MakeWord(EclOperandLo[3], EclOperandHi[3]);
    MakeWord(EclOperandLo[4], EclOperandHi[4]);
    MakeWord(EclOperandLo[5], EclOperandHi[5]);
    MakeWord(EclOperandLo[6], EclOperandHi[6]);
    UnusedPartyCheckSet = 0xff;
    UnusedPartyCheckClear = 0;
}

/*
 * EclCombat   [$2edae]
 * COMBAT: fights the monsters loaded by LOAD MONSTER, joined by a group
 * of the area-style monster (AddAreaMonsterGroup); the monsters cannot
 * be farther than the free steps ahead.  Without monsters the command
 * opens the vault or the temple when the script asked for it, else only
 * ends the combat (EndCombat: results and treasure).  Then the
 * party is back in the area: the view is drawn again (not after a temple
 * outdoors).
 */
void EclCombat(void)
{
    uint8_t saved_menu_has_keys;
    int8_t redraw;
    uint16_t free_steps;

    PartyListHidden = 0;
    saved_menu_has_keys = MenuHasKeys;
    MenuHasKeys = 0;
    EclPC++;
    redraw = 1;
    EventPictureShown = 1;
    if (!MonstersLoaded) {
        if (GameVars->building_is_vault == 1) {
            GameVars->building_is_vault = 0;
            VaultMenu();
        } else if (GameVars->building_is_temple == 1) {
            TempleMenu();
            GameVars->building_is_temple = 0;
            if (!GameVars->dungeon_area)
                redraw = 0;
        } else {
            EndCombat();
        }
    } else {
        UnloadPicFile();
        AddAreaMonsterGroup();
        free_steps = (uint8_t)FreeStepsInDirection(PartyX, PartyY, PartyFacing);
        if (GameVars->encounter_distance > free_steps)
            GameVars->encounter_distance = (uint8_t)free_steps;
        CombatMainLoop();
        EndCombat();
        if (!GameVars->dungeon_area)
            LoadBigPic(AreaStyleBigPics[GameVars->area_style]);
    }
    GameMode = GameVars->dungeon_area ? GM_EXPLORE : GM_OVERLAND;
    GameVars->search_flags &= FLAG_SEARCH;     /* only the search mode is kept */
    SetMem(EncounterPicShown, sizeof(EncounterPicShown), 0);
    PicCoversView = 0;
    if (redraw) {
        RedrawScreen();
        if (!GameVars->dungeon_area && !PartyGone && GameVars->full_frame == 1)
            DrawOverlandParty();
    }
    MenuHasKeys = saved_menu_has_keys;
}

/*
 * EclOnGoto   [$2eef8]
 * ON GOTO / ON GOSUB value, n, address 0 .. address n-1: jumps to (or
 * calls) the address chosen by value; nothing when value >= n.
 */
void EclOnGoto(void)
{
    int8_t done = 0;
    uint8_t value, count, i;

    EclReadOperands(2);
    value = (uint8_t)EclEvalOperand(1);
    count = (uint8_t)EclEvalOperand(2);
    EclPC--;                        /* read again with the addresses */
    EclReadOperands(count);
    for (i = 0; i < count && !done; ) {
        if (value != i) {
            i++;
            continue;
        }
        if (EclOpcode == OP_ON_GOTO)
            EclPC = MakeWord(EclOperandLo[i + 1], EclOperandHi[i + 1]);
        else
            EclPushReturn(i + 1);
        done = 1;
    }
}

/*
 * EclTreasure   [$2ef8a]
 * TREASURE a, b, c, n, item 1 .. item n: adds the three sums of money to
 * the treasure of the encounter and puts the items (records of ITEM.DAT,
 * $FF a random scroll) at the front of the treasure list.  Only the last
 * byte of the name (name[41]) is cleared here: the rest of the name, and
 * the contents link of an ITEM.DAT item (cleared only for a random
 * scroll), keep whatever the local record held.
 */
void EclTreasure(void)
{
    struct Item treasure;
    struct ItemRecord scroll;           /* follows treasure in the original frame */
    struct Item *rest;
    uint8_t count, i, id;

    EclReadOperands(4);
    PooledMoney[COIN_PLATINUM] += (uint16_t)EclEvalOperand(1);
    PooledMoney[COIN_GEMS] += (uint16_t)EclEvalOperand(2);
    PooledMoney[COIN_JEWELRY] += (uint16_t)EclEvalOperand(3);
    count = (uint8_t)EclEvalOperand(4);
    EclPC--;                        /* read again with the items */
    EclReadOperands(count);
    for (i = 1; i <= count; i++) {
        id = (uint8_t)EclEvalOperand(i);
        if (id != NO_ITEM && ItemDataBlock[id].type == NO_ITEM)
            continue;
        if (id == NO_ITEM) {
            MakeRandomScroll(&scroll);
            CopyBytes(&scroll, &treasure.type,
                      sizeof(struct ItemRecord));
            treasure.contents = NULL;
        } else {
            CopyBytes(&ItemDataBlock[id], &treasure.type,
                      sizeof(struct ItemRecord));
        }
        treasure.next = NULL;
        treasure.name[41] = '\0';
        rest = TreasureItems;
        PoolAlloc(&TreasureItems, sizeof(struct Item), &ItemPool);
        *TreasureItems = treasure;
        if (rest != NULL)
            TreasureItems->next = rest;
    }
}

/*
 * EclRob   [$2f0d6]
 * ROB all, money percent, item chance: the thieves take that percentage
 * of the money, and items with that chance (RobItems), of the current
 * character or of every member.
 */
void EclRob(void)
{
    uint8_t all, chance;
    int16_t keep;
    struct Player *pl;

    EclReadOperands(3);
    all = (uint8_t)EclEvalOperand(1);
    keep = 100 - (uint8_t)EclEvalOperand(2);
    chance = (uint8_t)EclEvalOperand(3);
    if (!all) {
        RobMoney(keep, CurrentPlayer);
        RobItems(chance, CurrentPlayer);
    } else {
        for (pl = PartyList; pl != NULL; pl = pl->next) {
            RobMoney(keep, pl);
            RobItems(chance, pl);
        }
    }
}

/*
 * EclFindItem   [$2f156]
 * FIND ITEM type: "equal" when a party member carries an item of that
 * type, else "not equal".
 */
void EclFindItem(void)
{
    int8_t found = 0;
    uint8_t type;
    struct Player *pl;
    struct Item *it;

    EclReadOperands(1);
    type = (uint8_t)EclEvalOperand(1);
    SetMem(EclCompareFlags, sizeof(EclCompareFlags), 0);
    EclCompareFlags[CMP_NOT_EQUAL] = 1;
    for (pl = PartyList; pl != NULL && !found; pl = pl->next) {
        for (it = pl->items; it != NULL && !found; it = it->next) {
            if (it->type == type) {
                EclCompareFlags[CMP_EQUAL] = 1;
                EclCompareFlags[CMP_NOT_EQUAL] = 0;
                found = 1;
            }
        }
    }
}

/*
 * EclDelay   [$2f1c0]
 * DELAY: 0.6 seconds.
 */
void EclDelay(void)
{
    EclPC++;
    WaitMillis(600);
}

/*
 * Saving throw against the damage of EclDamage (save_type as the type,
 * the low bits of flags as the bonus): a failed throw (0) gives half the
 * damage, else the full damage only with ECL_DMG_HALF_ON_SAVE (sic: the
 * reverse of the throw of the current character in EclDamage, which
 * gives the full damage on a failed throw and half of it on a successful
 * one with that flag; Champions and Death Knights of Krynn give the full
 * damage on a failed throw, and the full damage also on a successful one
 * with the flag).  Used for every member and for a random member: with
 * ECL_DMG_HALF_ON_SAVE who saves takes twice the damage of who fails.
 */
static void damage_with_save(struct Player *pl, uint16_t damage, uint8_t flags, uint8_t save_type)
{
#ifdef POD_FIX_BUGS
    /* fix: as for the current character, the full damage on a failed
       throw, half of it on a successful one with ECL_DMG_HALF_ON_SAVE */
    if (!SavingThrow(pl, (int8_t)save_type, flags & ECL_DMG_SAVE_KIND))
        ShowDamage(damage, pl);
    else if (flags & ECL_DMG_HALF_ON_SAVE)
        ShowDamage(damage >> 1, pl);
#else
    if (!SavingThrow(pl, (int8_t)save_type, flags & ECL_DMG_SAVE_KIND))
        ShowDamage(damage >> 1, pl);
    else if (flags & ECL_DMG_HALF_ON_SAVE)
        ShowDamage(damage, pl);
#endif
}

/*
 * EclDamage   [$2f1d0]
 * DAMAGE flags, dice, sides, bonus, save: damage (dice d sides + bonus)
 * to the party.  Without ECL_DMG_SAVING_THROW the flags byte itself (all
 * its bits, not only the low ones) counts attacks against random members, each an attack roll
 * (EclAttackHits with the fifth operand) and a new damage roll.  With it: every member
 * (ECL_DMG_ALL_MEMBERS; no saving throw with ECL_DMG_NO_SAVE), the current character (save &
 * ECL_DMG_CURRENT_PLAYER: save type 0 means no throw, else the type is save_type - 1; full damage
 * when the throw fails, half with ECL_DMG_HALF_ON_SAVE otherwise), or one random member (the
 * reverse, sic: see damage_with_save).  Then the party may be dead.
 * The same as the DAMAGE of Champions and Death Knights of Krynn, except
 * the half damage (there the flag gives the full damage on a successful
 * throw) and the bonus to the throw (there the low 5 bits of flags).
 */
void EclDamage(void)
{
    struct Player *saved_player = CurrentPlayer;
    struct Player *pl = PartyList;
    uint8_t flags, dice, sides, bonus, save;
    uint8_t all = 0;
    uint8_t half_on_save;
    uint8_t victim;               /* random member, from 1 */
    uint8_t save_kind, save_type, n, i;
    uint16_t damage;

    EclReadOperands(5);
    flags = (uint8_t)EclEvalOperand(1);
    dice = (uint8_t)EclEvalOperand(2);
    sides = (uint8_t)EclEvalOperand(3);
    bonus = (uint8_t)EclEvalOperand(4);
    save = (uint8_t)EclEvalOperand(5);
    damage = RollDice(dice, sides) + bonus;
    half_on_save = flags & ECL_DMG_HALF_ON_SAVE;
    if (flags & ECL_DMG_ALL_MEMBERS)
        all = 1;
    else
        victim = (uint8_t)RollDice(1, GameVars->party_count);

    if (flags & ECL_DMG_SAVING_THROW) {
        save_kind = flags & ECL_DMG_SAVE_KIND;
        save_type = save & ECL_DMG_SAVE_TYPE;
        if (all) {
            for (; pl != NULL; pl = pl->next) {
                if (flags & ECL_DMG_NO_SAVE)
                    ShowDamage(damage, pl);
                else
                    damage_with_save(pl, damage, flags, save_type);
            }
        } else if (save & ECL_DMG_CURRENT_PLAYER) {
            if (save_type == 0 || !SavingThrow(CurrentPlayer, (int8_t)(save_type - 1), save_kind))
                ShowDamage(damage, CurrentPlayer);
            else if (half_on_save)
                ShowDamage(damage >> 1, CurrentPlayer);
        } else {
            for (n = 2; n <= victim; n++)
                pl = pl->next;
            damage_with_save(pl, damage, flags, save_type);
        }
    } else {
        for (n = 1; n <= flags; n++) {
            pl = PartyList;
            victim = (uint8_t)RollDice(1, GameVars->party_count);
            for (i = 1; i < victim; i++)
                pl = pl->next;
            if (EclAttackHits(pl, save))
                ShowDamage(damage, pl);
            damage = RollDice(dice, sides) + bonus;
        }
    }

    PartyGone = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->active)
            PartyGone = 0;
    }
    if (PartyGone) {
        DrawPlainFrame();
        TextColumn = 2;
        TextRow = 2;
        PrintTextBox(1, 1, BOX_RIGHT, 22, COLOUR_NORMAL, 0, 1, MsgPartyKilled);
        WaitMillis(3000);
    }
    CurrentPlayer = saved_player;
    ShowMessageAndWait(COLOUR_WHITE, 0, PressButtonText);
}
