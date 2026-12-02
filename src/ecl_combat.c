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

extern __far char MsgPartyKilled[];     /* $2F47C */

/* operands of the current command (index 1..) */
extern uint8_t EclOperandType[];        /* $76EAA */
extern uint8_t EclOperandLo[];          /* $76EEB */
extern uint8_t EclOperandHi[];          /* $76F2C */
#define OPERAND_VARIABLE   1

extern uint16_t EclPC;                  /* $76EA4 */
extern uint8_t EclOpcode;               /* $7759E */
extern uint8_t EclCompareFlags[6];      /* $772C0 =, <>, <, >, <=, >= */
#define CMP_EQUAL       0
#define CMP_NOT_EQUAL   1
#define OP_ON_GOTO      0x25            /* ON GOSUB is $26 */

extern uint8_t TextRow;                 /* $76AD4 */
extern uint8_t TextColumn;              /* $7759F */
extern uint8_t *TextPressToContinue;              /* $731BA the "press a button" text */
#define PressButtonText  TextPressToContinue

/* encounter and view state */
extern uint8_t MonstersLoaded;          /* $779CC */
extern int8_t PartyX, PartyY;           /* $75F20, $75F21 */
extern uint8_t PartyFacing;             /* $75F22 */
extern uint8_t GameMode;                /* $75B12 */
extern uint8_t PartyGone;               /* $75B43 no member is standing */
extern uint8_t AreaStyleBigPics[];      /* $71FA3 big picture of each area style */
extern uint8_t EncounterPicShown[2];            /* $772B8 */
extern uint8_t YesNoKeys;               /* $772B6 */
extern uint8_t EventPictureShown;               /* $77433 */
extern uint8_t PartyListHidden;               /* $77936 */
extern uint8_t MenuHasKeys;               /* $7695A */

/* treasure */
extern uint32_t PooledMoney[3];          /* $76C40 the three sums of TREASURE */
extern struct ItemRecord *ItemDataBlock; /* $76E96 item records of ITEM.DAT */
extern struct Item *TreasureItems;      /* $76C4C */
extern uint8_t ItemPool[];              /* $76AE0 */
#define NO_ITEM            0xff         /* empty record / TREASURE: a random scroll */

/* DAMAGE: bits of the first operand */
#define DMG_SAVE_KIND      0x0f         /* kind of saving throw */
#define DMG_FULL_ON_SAVE   0x10         /* see EclDamage */
#define DMG_NO_SAVE        0x20
#define DMG_ALL_MEMBERS    0x40
#define DMG_SAVING_THROW   0x80         /* clear: the low bits count attacks */
/* DAMAGE: bits of the fifth operand */
#define DMG_SAVE_TYPE      0x07
#define DMG_CURRENT_PLAYER 0x80

/* data without a name before (names given for this module) */
extern uint8_t PartyCheckFlag;          /* $77AE1 set to $FF by PARTY CHECK */
extern uint8_t PartyCheckFlag2;         /* $77AE2 cleared by PARTY CHECK */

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
    PartyCheckFlag = 0xff;
    PartyCheckFlag2 = 0;
}

/*
 * EclCombat   [$2edae]
 * COMBAT: fights the monsters loaded by LOAD MONSTER (the monsters cannot
 * be farther than the free steps ahead).  Without monsters the command
 * opens the vault or the temple when the script asked for it.  Then the
 * party is back in the area: the view is drawn again (not after a temple
 * outdoors).
 */
void EclCombat(void)
{
    uint8_t saved_7695a;
    int8_t redraw;
    uint16_t free_steps;

    PartyListHidden = 0;
    saved_7695a = MenuHasKeys;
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
    GameVars->flags &= 1;               /* only the search mode is kept */
    SetMem(EncounterPicShown, 2, 0);
    YesNoKeys = 0;
    if (redraw) {
        RedrawScreen();
        if (!GameVars->dungeon_area && !PartyGone && GameVars->full_frame == 1)
            DrawOverlandParty();
    }
    MenuHasKeys = saved_7695a;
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
 * $FF a random scroll) at the front of the treasure list.  The name of
 * the new item is left empty (zero) here.
 */
void EclTreasure(void)
{
    struct Item treasure;
    struct ItemRecord scroll;           /* follows treasure in the original frame */
    struct Item *rest;
    uint8_t count, i, id;

    EclReadOperands(4);
    PooledMoney[0] += (uint16_t)EclEvalOperand(1);
    PooledMoney[1] += (uint16_t)EclEvalOperand(2);
    PooledMoney[2] += (uint16_t)EclEvalOperand(3);
    count = (uint8_t)EclEvalOperand(4);
    EclPC--;                        /* read again with the items */
    EclReadOperands(count);
    for (i = 1; i <= count; i++) {
        id = (uint8_t)EclEvalOperand(i);
        if (id != NO_ITEM && ItemDataBlock[id].type == NO_ITEM)
            continue;
        if (id == NO_ITEM) {
            MakeRandomScroll((uint8_t *)&scroll);
            CopyBytes((struct Player *)&scroll, (struct Player *)&treasure.type,
                      sizeof(struct ItemRecord));
            treasure.contents = NULL;
        } else {
            CopyBytes((struct Player *)&ItemDataBlock[id], (struct Player *)&treasure.type,
                      sizeof(struct ItemRecord));
        }
        treasure.next = NULL;
        treasure.name[41] = '\0';
        rest = TreasureItems;
        PoolAlloc((uint8_t *)&TreasureItems, sizeof(struct Item), ItemPool);
        *TreasureItems = treasure;
        if (rest != NULL)
            TreasureItems->next = rest;
    }
}

/*
 * EclRob   [$2f0d6]
 * ROB all, money percent, item chance: the thieves take that percentage
 * of the money and items of the current character or of every member.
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
    SetMem(EclCompareFlags, 6, 0);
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
 * Saving throw against the damage of EclDamage: a failed throw (0) gives
 * half the damage, else the full damage only with DMG_FULL_ON_SAVE.
 */
static void damage_with_save(struct Player *pl, uint16_t damage, uint8_t flags, uint8_t save_type)
{
    if (!SavingThrow(pl, (int8_t)save_type, flags & DMG_SAVE_KIND))
        ShowDamage(damage >> 1, pl);
    else if (flags & DMG_FULL_ON_SAVE)
        ShowDamage(damage, pl);
}

/*
 * EclDamage   [$2f1d0]
 * DAMAGE flags, dice, sides, bonus, save: damage (dice d sides + bonus)
 * to the party.  Without DMG_SAVING_THROW the low bits of flags count
 * attacks against random members, each an attack roll (EclAttackHits with
 * the fifth operand) and a new damage roll.  With it: every member
 * (DMG_ALL_MEMBERS; no saving throw with DMG_NO_SAVE), the current
 * character (save & DMG_CURRENT_PLAYER: full damage when the throw fails,
 * half with DMG_FULL_ON_SAVE otherwise, the reverse of the other cases),
 * or one random member.  Then the party may be dead.
 */
void EclDamage(void)
{
    struct Player *saved_player = CurrentPlayer;
    struct Player *pl = PartyList;
    uint8_t flags, dice, sides, bonus, save;
    uint8_t all = 0;
    uint8_t full_on_save;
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
    full_on_save = flags & DMG_FULL_ON_SAVE;
    if (flags & DMG_ALL_MEMBERS)
        all = 1;
    else
        victim = (uint8_t)RollDice(1, GameVars->party_count);

    if (flags & DMG_SAVING_THROW) {
        save_kind = flags & DMG_SAVE_KIND;
        save_type = save & DMG_SAVE_TYPE;
        if (all) {
            for (; pl != NULL; pl = pl->next) {
                if (flags & DMG_NO_SAVE)
                    ShowDamage(damage, pl);
                else
                    damage_with_save(pl, damage, flags, save_type);
            }
        } else if (save & DMG_CURRENT_PLAYER) {
            if (save_type == 0 || !SavingThrow(CurrentPlayer, (int8_t)(save_type - 1), save_kind))
                ShowDamage(damage, CurrentPlayer);
            else if (full_on_save)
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
        PrintTextBox(1, 1, 38, 22, 10, 0, 1, (uint8_t *)MsgPartyKilled);
        WaitMillis(3000);
    }
    CurrentPlayer = saved_player;
    ShowMessageAndWait(15, 0, PressButtonText);
}
