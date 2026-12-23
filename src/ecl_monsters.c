/* ecl_monsters.c - module m2ddc0 ($2DDC0-$2E420) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands EXIT, GOTO, GOSUB, COMPARE,
 * the arithmetic (ADD, SUBTRACT, DIVIDE, MULTIPLY), RANDOM, SAVE, LOAD
 * CHARACTER, SETUP MONSTER and LOAD MONSTER; also the load saved game
 * request flag.
 *
 * Every command handler starts with EclReadOperands(n): operand i (1..n)
 * is then described by EclOperandType[i], EclOperandLo[i] and
 * EclOperandHi[i] (the address of a variable is MakeWord(lo, hi)), the
 * string operands by EclStrings[1], EclStrings[2], ...
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char NameCPic[];           /* $2E41A file of the monster combat icons */

extern uint8_t LoadGameRequested;       /* $74E12 */


/* encounters and monsters */

#define MAX_COMBATANTS_FIRST    0x30    /* LOAD MONSTER is ignored from here on */
#define MAX_MONSTER_COPIES      0x3f    /* no copies beyond this */

/* arithmetic opcodes */
#define OP_ADD          4
#define OP_SUBTRACT     5
#define OP_DIVIDE       6
#define OP_MULTIPLY     7

/*
 * SetLoadGameRequested   [$2ddc0]
 * Sets the flag that makes the adventure loop and the main loop load a
 * saved game once the current party has gone.
 */
void SetLoadGameRequested(int16_t requested)
{
    LoadGameRequested = (uint8_t)requested;
}

/*
 * IsLoadGameRequested   [$2ddc8]
 * True when a saved game is to be loaded (SetLoadGameRequested).
 */
int8_t IsLoadGameRequested(void)
{
    return (int8_t)LoadGameRequested;
}

/*
 * EclExit   [$2ddd0]
 * EXIT: stops the script, gives back the character the script selected
 * and empties the GOSUB stack.
 */
void EclExit(void)
{
    struct EclReturn *next;

    if (EclPlayerChanged) {
        CurrentPlayer = SavedCurrentPlayer;
        EclPlayerChanged = 0;
    }
    SetMem(EncounterPicShown, 2, 0);
    PicCoversView = 0;
    EclStop = 1;
    EclPC++;
    while (EclReturnStack != NULL) {
        next = EclReturnStack->next;
        PoolFree(EclReturnStack, sizeof(struct EclReturn), &EclStackPool);
        EclReturnStack = next;
    }
    TextRow = TEXT_BOX_TOP;
    TextColumn = TEXT_BOX_LEFT;
    TextBoxCleared = 0;
}

/*
 * EclGoto   [$2de40]
 * GOTO address.
 */
void EclGoto(void)
{
    EclReadOperands(1);
    EclPC = MakeWord(EclOperandLo[1], EclOperandHi[1]);
}

/*
 * EclGosub   [$2de64]
 * GOSUB address.
 */
void EclGosub(void)
{
    EclReadOperands(1);
    EclPushReturn(1);
}

/*
 * EclCompare   [$2de78]
 * COMPARE a, b: sets the flags tested by the IF commands; two strings
 * when either operand is a string.
 */
void EclCompare(void)
{
    int16_t a, b;

    EclReadOperands(2);
    if (EclOperandType[1] >= OPERAND_STRING || EclOperandType[2] >= OPERAND_STRING) {
        SetStringCompareFlags(EclStrings[1], EclStrings[2]);
    } else {
        a = EclEvalOperand(1);
        b = EclEvalOperand(2);
        SetCompareFlags(a, b);
    }
}

/*
 * EclArithmetic   [$2deca]
 * ADD a, b, var (a + b), SUBTRACT a, b, var (b - a), DIVIDE a, b, var
 * (a / b, remainder in GameVars->div_remainder), MULTIPLY a, b, var: all
 * unsigned 16 bit.  For any other opcode (never dispatched here) the
 * original writes the value left in D2 by its caller, reproduced here.
 * A division by 0 stops the machine with the 68000 exception (sic; the
 * same in Champions and Death Knights of Krynn): the scripts of the game
 * divide only by 2.  POD_FIX_BUGS gives 0 (remainder 0) for a division
 * by 0.
 */
void EclArithmetic(void)
{
    uint16_t result = (uint16_t)getreg(REG_D2);
    uint16_t a, b;
    int16_t target;

    EclReadOperands(3);
    a = EclEvalOperand(1);
    b = EclEvalOperand(2);
    target = MakeWord(EclOperandLo[3], EclOperandHi[3]);
    switch (EclOpcode) {
    case OP_ADD:
        result = a + b;
        break;
    case OP_SUBTRACT:
        result = b - a;
        break;
    case OP_DIVIDE:
#ifdef POD_FIX_BUGS
        if (b == 0) {
            result = 0;
            GameVars->div_remainder = 0;
            break;
        }
#endif
        result = a / b;
        GameVars->div_remainder = (uint8_t)(a % b);
        break;
    case OP_MULTIPLY:
        result = a * b;
        break;
    }
    EclWriteVar(target, result, EclOperandType[3]);
}

/*
 * EclRandom   [$2df98]
 * RANDOM n, var: a number from 0 to n (Random(n + 1); 255 stays 255).
 */
void EclRandom(void)
{
    uint8_t range;
    int16_t target;
    uint8_t number;

    EclReadOperands(2);
    range = (uint8_t)EclEvalOperand(1);
    if (range < 0xff)
        range++;
    target = MakeWord(EclOperandLo[2], EclOperandHi[2]);
    number = (uint8_t)Random(range);
    EclWriteVar(target, number, EclOperandType[2]);
}

/*
 * EclSave   [$2dff8]
 * SAVE value, var: stores a number or a string into a variable.
 */
void EclSave(void)
{
    int16_t target;
    int16_t value;

    EclReadOperands(2);
    target = MakeWord(EclOperandLo[2], EclOperandHi[2]);
    if (EclOperandType[1] < OPERAND_STRING) {
        value = EclEvalOperand(1);
        EclWriteVar(target, value, EclOperandType[2]);
    } else {
        EclWriteStringVar(target, EclStrings[1]);
    }
}

/*
 * EclLoadCharacter   [$2e054]
 * LOAD CHARACTER n: the n-th party member (from 0, bit 7 ignored) becomes
 * the current character until the script ends; NoSuchMember tells that
 * there is no such member.
 */
void EclLoadCharacter(void)
{
    uint8_t index, i = 0;
    struct Player *pl;

    EclPlayerChanged = 1;
    EclReadOperands(1);
    index = (uint8_t)EclEvalOperand(1) & 0x7f;
    pl = PartyList;
    if (index > 0) {
        while (i < index && pl != NULL) {
            pl = pl->next;
            i++;
        }
    }
    if (pl != NULL) {
        CurrentPlayer = pl;
        NoSuchMember = 0;
    } else {
        NoSuchMember = 1;
    }
}

/*
 * EclSetupMonster   [$2e0a8]
 * SETUP MONSTER sprite, distance, picture, directions: the monster seen
 * in the 3D view, at the given distance or closer when a wall is nearer;
 * the fourth operand goes to EnemyDirections.
 */
void EclSetupMonster(void)
{
    EclReadOperands(4);
    EncounterSprite = (uint8_t)EclEvalOperand(1);
    GameVars->encounter_distance_start = (uint8_t)EclEvalOperand(2);
    EncounterPic = (uint8_t)EclEvalOperand(3);
    EnemyDirections = (uint8_t)EclEvalOperand(4);
    GameVars->encounter_distance = FreeStepsInDirection(PartyX, PartyY, PartyFacing);
    if (GameVars->encounter_distance > GameVars->encounter_distance_start)
        GameVars->encounter_distance = GameVars->encounter_distance_start;
    LoadSprite(EncounterSprite, EncounterPic, GameVars->encounter_distance, EncounterPicShown);
}

/*
 * EclLoadMonster   [$2e156]
 * LOAD MONSTER id, count, icons: loads a monster, appends it and count - 1
 * copies of it (each with its own copy of the items and effects) to the
 * list of combatants after the party, all with the same combat icons.
 * On difficulty 1-5 the hit points of a hostile monster are scaled by
 * (difficulty + 1) / 4.  The Krynn games load monsters up to $3F; here
 * the command is ignored from $30 on (the copies still go up to $3F),
 * leaving room for the group EclCombat adds (AddAreaMonsterGroup).
 */
void EclLoadMonster(void)
{
    struct Player *saved_player;
    struct Player *monster;         /* loaded by LoadMonster */
    struct Item *proto_items;       /* its items and effects, to copy */
    struct Effect *proto_effects;
    struct Item *first_item;
    struct Effect *first_effect;
    struct Player *last, *copy;
    struct Item *rest_items;
    struct Effect *rest_effects;
    uint8_t id, count, icons, n;

    SwitchDisplayMode(4);
    saved_player = CurrentPlayer;
    n = 1;
    EclReadOperands(3);
    if (LoadedMonsterCount >= MAX_COMBATANTS_FIRST)
        return;

    copy = NULL;
    id = (uint8_t)EclEvalOperand(1);
    LoadMonster(id, &monster, &proto_items, &proto_effects);

    if (monster->combat_side == SIDE_MONSTERS && GameVars->difficulty > 0 &&
        GameVars->difficulty < 6) {
        monster->hp = (uint8_t)((int16_t)(monster->hp * (GameVars->difficulty + 1)) / 4);
        monster->hp_max = (uint8_t)((int16_t)(monster->hp_max * (GameVars->difficulty + 1)) / 4);
        if (monster->hp == 0 || monster->hp_max == 0) {
            monster->hp = 1;
            monster->hp_max = 1;
        }
    }
    if (monster->undead_type != 0)
        UndeadMonsterCount++;

    first_item = proto_items;
    first_effect = proto_effects;
    count = (uint8_t)EclEvalOperand(2);
    if (count == 0)
        count = 1;
    icons = (uint8_t)EclEvalOperand(3);

    last = PartyList;
    LoadCombatSprites(NameCPic, icons, NextMonsterIconSlot);
    monster->icon_slot = NextMonsterIconSlot;
    while (last->next)     /* a test of the pointer: with != NULL SAS/C reads it twice */
        last = last->next;
    last->next = monster;
    last = last->next;
    last->next = NULL;
    LoadedMonsterCount++;

    for (n++; n <= count && LoadedMonsterCount < MAX_MONSTER_COPIES; ) {
        PoolAlloc(&copy, sizeof(struct Player), &PlayerPool);
        last->next = copy;
        last = last->next;
        *last = *monster;
        last->next = NULL;
        last->effects = NULL;
        last->items = NULL;
        n++;
        LoadedMonsterCount++;

        /* items: each copy goes to the front of the list */
        for (; proto_items != NULL; proto_items = proto_items->next) {
            rest_items = last->items;
            PoolAlloc(&last->items, sizeof(struct Item), &ItemPool);
            *last->items = *proto_items;
            last->items->next = rest_items;
        }
        proto_items = first_item;

        for (; proto_effects != NULL; proto_effects = proto_effects->next) {
            rest_effects = last->effects;
            PoolAlloc(&last->effects, sizeof(struct Effect), &EffectPool);
            *last->effects = *proto_effects;
            last->effects->next = rest_effects;
        }
        proto_effects = first_effect;
    }
    NextMonsterIconSlot++;
    MonstersLoaded = 1;
    CurrentPlayer = saved_player;
}
