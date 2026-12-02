/* ecl_monsters.c - module m2ddc0 ($2DDC0-$2E420) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands EXIT, GOTO, GOSUB, COMPARE,
 * the arithmetic (ADD, SUBTRACT, DIVIDE, MULTIPLY), RANDOM, SAVE, LOAD
 * CHARACTER, SETUP MONSTER and LOAD MONSTER; also the "load a saved game"
 * request flag.
 *
 * Every command handler starts with EclReadOperands(n): operand i (1..n)
 * is then described by EclOperandType[i], EclOperandLo[i] and
 * EclOperandHi[i] (the address of a variable is MakeWord(lo, hi)), the
 * string operands by EclStrings[1], EclStrings[2], ...
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <dos.h>
#include "pod.h"
#include "pod_vars.h"

extern __far char NameCPic[];           /* $2E41A file of the monster combat icons */

/* operands of the current command (index 1..) */
extern uint8_t EclOperandType[];        /* $76EAA operand kinds: 0 byte, 1/3 variable, 2 word, $80 string, $81 string variable */
extern uint8_t EclOperandLo[];          /* $76EEB */
extern uint8_t EclOperandHi[];          /* $76F2C */
extern char EclStrings[][40];           /* $76F6E string operands, from [1] */
#define OPERAND_STRING     0x80         /* types >= $80 are strings */

extern uint16_t EclPC;                  /* $76EA4 address of the next command */
extern uint8_t EclOpcode;               /* $7759E opcode of the current command */
extern uint8_t EclStop;                 /* $74E1A the program stops */
extern uint8_t EclPlayerChanged;        /* $74E18 LOAD CHARACTER changed CurrentPlayer */
extern struct Player *SavedCurrentPlayer; /* $74E14 CurrentPlayer before the script changed it */
extern uint8_t LoadGameRequested;       /* $74E12 */

/* GOSUB return stack: a list of 6-byte nodes from a pool */
struct EclReturn {
    uint16_t return_pc;
    struct EclReturn *next;
};
extern struct EclReturn *EclReturnStack; /* $772BC */
extern uint8_t EclStackPool[];          /* $7743E */

extern uint8_t TextRow;                 /* $76AD4 where EclPrint writes */
extern uint8_t TextColumn;              /* $7759F */
extern uint8_t EncounterPicShown[2];            /* $772B8 cleared at the end of a script */
extern uint8_t YesNoKeys;               /* $772B6 */

/* encounters and monsters */
extern uint8_t EncounterSprite;         /* $77A1D */
extern uint8_t EncounterPic;            /* $77A1C */
extern uint8_t EnemyDirections;               /* $768FC fourth operand of SETUP MONSTER */
extern int8_t PartyX, PartyY;           /* $75F20, $75F21 */
extern uint8_t PartyFacing;             /* $75F22 */
extern uint8_t LoadedMonsterCount;      /* $775A1 combatants beyond the party */
extern uint8_t NextMonsterIconSlot;     /* $772BA */
extern int8_t UndeadMonsterCount;       /* $75E27 */
extern uint8_t MonstersLoaded;          /* $779CC */
extern uint8_t PlayerPool[], ItemPool[], EffectPool[]; /* object pools */

#define MAX_COMBATANTS_FIRST    0x30    /* LOAD MONSTER is ignored from here on */
#define MAX_COMBATANTS          0x3f    /* no copies beyond this */
#define SIDE_MONSTERS           1

/* arithmetic opcodes */
#define OP_ADD          4
#define OP_SUBTRACT     5
#define OP_DIVIDE       6
#define OP_MULTIPLY     7

/* data without a name before (names given for this module) */
extern uint8_t NoSuchMember;            /* $77A02 LOAD CHARACTER: no member with that index */
extern uint8_t TextBoxCleared;          /* $77A08 set by CLEAR BOX, cleared by EXIT */

/*
 * SetLoadGameRequested   [$2ddc0]
 */
void SetLoadGameRequested(int16_t requested)
{
    LoadGameRequested = (uint8_t)requested;
}

/*
 * IsLoadGameRequested   [$2ddc8]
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
    YesNoKeys = 0;
    EclStop = 1;
    EclPC++;
    while (EclReturnStack != NULL) {
        next = EclReturnStack->next;
        PoolFree((int32_t)EclReturnStack, sizeof(struct EclReturn), EclStackPool);
        EclReturnStack = next;
    }
    TextRow = 17;
    TextColumn = 1;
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
        SetStringCompareFlags((uint8_t *)EclStrings[1], (uint8_t *)EclStrings[2]);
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
        EclWriteStringVar(target, (uint8_t *)EclStrings[1]);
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
 * SETUP MONSTER sprite, distance, picture, x: the monster seen in the 3D
 * view, at the given distance or closer when a wall is nearer.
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
 * (difficulty + 1) / 4.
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
    LoadMonster(id, (uint8_t *)&monster, (uint8_t *)&proto_items, (uint8_t *)&proto_effects);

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
    LoadCombatSprites((uint8_t *)NameCPic, icons, NextMonsterIconSlot);
    monster->icon_slot = NextMonsterIconSlot;
    while (last->next != NULL)
        last = last->next;
    last->next = monster;
    last = last->next;
    last->next = NULL;
    LoadedMonsterCount++;

    for (n++; n <= count && LoadedMonsterCount < MAX_COMBATANTS; ) {
        PoolAlloc((uint8_t *)&copy, sizeof(struct Player), PlayerPool);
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
            PoolAlloc((uint8_t *)&last->items, sizeof(struct Item), ItemPool);
            *last->items = *proto_items;
            last->items->next = rest_items;
        }
        proto_items = first_item;

        for (; proto_effects != NULL; proto_effects = proto_effects->next) {
            rest_effects = last->effects;
            PoolAlloc((uint8_t *)&last->effects, sizeof(struct Effect), EffectPool);
            *last->effects = *proto_effects;
            last->effects->next = rest_effects;
        }
        proto_effects = first_effect;
    }
    NextMonsterIconSlot++;
    MonstersLoaded = 1;
    CurrentPlayer = saved_player;
}
