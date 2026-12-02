/* ecl_misc.c - module m2121e ($2121E-$2199C) of the original program.
 *
 * Helpers of the ECL interpreter: the horizontal and list menus of the
 * scripts, the flags set by COMPARE, the GOSUB return stack, one step
 * forward, the ROB command (money and items), skipping the command after a
 * false IF, the speed range of the party and the message of the DAMAGE
 * command.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern uint8_t *TextPressToContinue;                /* $731BA "press to continue" text */
extern uint8_t *ContinueChoiceText;                /* $731BE the same, as a menu entry */
extern uint8_t *SelectTitlePtr;           /* $734E2 title of the list menus */
extern uint8_t GameMode;                  /* $75B12 */
extern int8_t  PartyX;                    /* $75F20 */
extern int8_t  PartyY;                    /* $75F21 */
extern uint8_t PartyFacing;               /* $75F22 */
extern uint8_t WallAhead;                 /* $75F23 */
extern uint8_t SquareFlagsHere;           /* $75F24 */
extern uint8_t TextRow;                   /* $76AD4 */
extern uint16_t EclPC;                     /* $76EA4 */
extern uint8_t *EclCode;                  /* $76EA6 */
extern uint8_t EclOperandLo[];            /* $76EEB */
extern uint8_t EclOperandHi[];            /* $76F2C */
extern struct EclReturnNode *EclReturnStack; /* $772BC */
extern uint8_t EclCompareFlags[6];        /* $772C0: = <> < > <= >= of the last COMPARE */
extern uint8_t EclStackPool[];            /* $7743E: pool of the return stack nodes */
extern uint8_t PartyMovedFlag;            /* $7743B: the party moved or turned */
extern uint8_t EclOpcode;                 /* $7759E */
extern uint8_t TextColumn;                /* $7759F */

extern __far char FmtDies[];            /* $21962 */
extern __far char MsgDies[];            /* $21969 */
extern __far char FmtIsHit[];           /* $21971 */
extern __far char MsgIsHitFor[];        /* $2197C */
extern __far char MsgPointsOfDamage[];  /* $21989 */

/* EclCompareFlags */
enum { CMP_EQUAL, CMP_NOT_EQUAL, CMP_LESS, CMP_GREATER, CMP_LESS_EQUAL, CMP_GREATER_EQUAL };

/* facings (PartyFacing), and the size of an area */
#define FACING_NORTH    0
#define FACING_EAST     2
#define FACING_SOUTH    4
#define FACING_WEST     6
#define AREA_LAST       15

#define NO_CHOICE       0xff

/*
 * EclHorizontalChoice   [$2121e]
 * A menu of the scripts on one line: its entries are the hotkeys marked
 * in text.  A "press to continue" text only waits for a key.  Keys that
 * cycle the party member are handled here (in a dungeon), Esc ends the
 * menu (answer 0) only when allow_esc is set.
 */
int8_t EclHorizontalChoice(uint8_t *title, uint8_t *text, int16_t allow_esc, int16_t flags)
{
    int8_t press_return;
    uint8_t choice;
    uint8_t count;
    uint8_t hotkeys[41];

    press_return = StringsEqualNoCase(ContinueChoiceText, text) != 0;
    ParseMenuHotkeys(text, hotkeys, (int32_t)&count);
    if (press_return) {
        PressReturnMenu((int8_t)flags);
        return 0;
    }

    MenuInitEntries(count - 1);
    for (;;) {
        choice = ChooseMenu((int32_t)title, text, 1, (int8_t)flags);
        if (SpecialChoiceFlag && choice != KEY_ESC) {
            if (GameMode != GM_OVERLAND && GameVars->dungeon_area == 1) {
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
            }
            choice = NO_CHOICE;
        }
        if (choice < count)
            break;
        if (choice == KEY_ESC && SpecialChoiceFlag && (uint8_t)allow_esc)
            break;
    }
    if (choice == KEY_ESC)
        return 0;
    return (int8_t)choice;
}

/*
 * EclListMenu   [$21312]
 * A vertical menu of the scripts: a ListMenu with the "Select" title.
 * The hotkeys of text are parsed on a copy that is never used (the
 * original does the same).
 */
void EclListMenu(int32_t list, int32_t text, int16_t p3, int16_t p4, int16_t p5, int16_t p6,
                 Item *p7, int16_t p8, int32_t p9, int32_t p10, int32_t p11)
{
    uint8_t count;
    uint8_t copy[51];
    uint8_t hotkeys[41];

    strcpy((char *)copy, (char *)text);
    ParseMenuHotkeys(copy, hotkeys, (int32_t)&count);
    MenuInitEntries(0);
    ListMenu(list, (int32_t)SelectTitlePtr, (int8_t)p3, (int8_t)p4, (int8_t)p5, (int8_t)p6,
             (Player *)p7, (int8_t)p8, 0, (uint8_t *)p9, (uint8_t *)p10, (uint8_t *)p11);
}

/*
 * SetStringCompareFlags   [$21386]
 * COMPARE of two strings.  The flags after "not equal" are those of the
 * string helpers, whatever their names say.
 */
void SetStringCompareFlags(uint8_t *a, uint8_t *b)
{
    SetMem(EclCompareFlags, 6, 0);
    if (CompareStrings(a, b) == 0)
        EclCompareFlags[CMP_EQUAL] = 1;
    if (CompareStrings(a, b) != 0)
        EclCompareFlags[CMP_NOT_EQUAL] = 1;
    if (StringLess(a, b))
        EclCompareFlags[CMP_LESS] = 1;
    if (StringGreater(a, b))
        EclCompareFlags[CMP_GREATER] = 1;
    if (StringIsPrefix(a, b))
        EclCompareFlags[CMP_LESS_EQUAL] = 1;
    if (StringStartsWith(a, b))
        EclCompareFlags[CMP_GREATER_EQUAL] = 1;
}

/*
 * SetCompareFlags   [$21420]
 * COMPARE of two numbers (unsigned words).
 */
void SetCompareFlags(int16_t a, int16_t b)
{
    uint16_t x = a, y = b;

    SetMem(EclCompareFlags, 6, 0);
    if (x == y) EclCompareFlags[CMP_EQUAL] = 1;
    if (x != y) EclCompareFlags[CMP_NOT_EQUAL] = 1;
    if (x < y)  EclCompareFlags[CMP_LESS] = 1;
    if (x > y)  EclCompareFlags[CMP_GREATER] = 1;
    if (x <= y) EclCompareFlags[CMP_LESS_EQUAL] = 1;
    if (x >= y) EclCompareFlags[CMP_GREATER_EQUAL] = 1;
}

/*
 * EclPushReturn   [$2147e]
 * GOSUB: pushes the address of the next command on the return stack and
 * jumps to the address given by operand n.
 */
void EclPushReturn(int16_t n)
{
    struct EclReturnNode *below;

    if (EclReturnStack == NULL) {
        PoolAlloc((uint8_t *)&EclReturnStack, sizeof(struct EclReturnNode), EclStackPool);
        EclReturnStack->next = NULL;
    } else {
        below = EclReturnStack;
        PoolAlloc((uint8_t *)&EclReturnStack, sizeof(struct EclReturnNode), EclStackPool);
        EclReturnStack->next = below;
    }
    EclReturnStack->pc = EclPC;
    EclPC = MakeWord(EclOperandLo[(uint8_t)n], EclOperandHi[(uint8_t)n]);
}

/*
 * StepPosition   [$21502]
 * Moves the party one square forward, wrapping around the 16x16 area,
 * and reads the new square.
 */
void StepPosition(void)
{
    switch (PartyFacing) {
    case FACING_NORTH:
        if (PartyY > 0) PartyY--; else PartyY = AREA_LAST;
        break;
    case FACING_EAST:
        if (PartyX < AREA_LAST) PartyX++; else PartyX = 0;
        break;
    case FACING_SOUTH:
        if (PartyY < AREA_LAST) PartyY++; else PartyY = 0;
        break;
    case FACING_WEST:
        if (PartyX > 0) PartyX--; else PartyX = AREA_LAST;
        break;
    }
    SquareFlagsHere = SquareFlags(PartyX, PartyY);
    WallAhead = WallType(PartyX, PartyY, PartyFacing);
    PartyMovedFlag = 1;
}

/*
 * RobMoney   [$215bc]
 * The character keeps percent % of his platinum, gems and jewelry.
 */
void RobMoney(int16_t percent, Player *pl)
{
    pl->platinum = (int32_t)pl->platinum * percent / 100;
    pl->gems = (int32_t)pl->gems * percent / 100;
    pl->jewelry = (int32_t)pl->jewelry * percent / 100;
}

/*
 * RobItems   [$21616]
 * Every item is taken with the given chance in %; heavy items are safer:
 * -50 above weight 24, -90 above 255.  (The reduced chance stays for the
 * following items.)
 */
void RobItems(int16_t chance, Player *pl)
{
    uint8_t pct = (uint8_t)chance;
    uint8_t roll;
    struct Item *item, *next;

    for (item = pl->items; item != NULL; item = next) {
        if (item->weight > 0xff)
            pct = pct > 90 ? pct - 90 : 0;
        else if (item->weight > 24)
            pct = pct > 50 ? pct - 50 : 0;
        roll = (uint8_t)RollDice(1, 100);
        next = item->next;
        if (roll <= pct) {
            if (item->readied)
                ToggleReadyItem((Player *)item);
            DestroyItem(pl, (Player *)item);
        }
    }
}

/* reads n operands, then as many again as the n-th one says */
static void skip_with_list(int16_t n)
{
    EclReadOperands(n);
    EclPC--;
    EclReadOperands(EclEvalOperand(n));
}

/*
 * EclSkipCommand   [$216a0]
 * Skips the command at EclPC (the one after a false IF): reads its
 * operands as the command would (opcodes: docs/ECL.md, tools/ecldis.py).
 */
void EclSkipCommand(void)
{
    EclOpcode = EclCode[EclPC];
    switch (EclOpcode) {
    case 0x01: case 0x02: case 0x0a: case 0x0e: case 0x11: case 0x12:
    case 0x1f: case 0x20: case 0x2c: case 0x2d: case 0x32: case 0x38:
    case 0x39: case 0x3c: case 0x3f: case 0x40:
        EclReadOperands(1);
        break;
    case 0x03: case 0x08: case 0x09: case 0x0f: case 0x10: case 0x21:
    case 0x34: case 0x36: case 0x37: case 0x41:
        EclReadOperands(2);
        break;
    case 0x04: case 0x05: case 0x06: case 0x07: case 0x0b: case 0x28:
    case 0x2a: case 0x2f: case 0x30: case 0x35: case 0x3b:
        EclReadOperands(3);
        break;
    case 0x0c: case 0x14:
        EclReadOperands(4);
        break;
    case 0x2e:                          /* DAMAGE */
        EclReadOperands(5);
        break;
    case 0x1e:                          /* CHECK PARTY */
        EclReadOperands(6);
        break;
    case 0x25: case 0x26: case 0x2b: case 0x31:  /* ON GOTO/GOSUB, horizontal menus */
        skip_with_list(2);
        break;
    case 0x15:                          /* VERTICAL MENU */
        skip_with_list(3);
        break;
    case 0x27:                          /* TREASURE */
        skip_with_list(4);
        break;
    default:                            /* no operands */
        EclPC++;
        break;
    }
}

/*
 * PartySpeedRange   [$2181e]
 * Highest and lowest combat movement (halved) of the party members,
 * starting from the first member's current movement.
 */
void PartySpeedRange(uint8_t *fastest, int32_t slowest_ptr)
{
    uint8_t *slowest = (uint8_t *)slowest_ptr;
    struct Player *pl = PartyList;
    uint8_t speed;

    *fastest = pl->movement;
    *slowest = pl->movement;
    for (; pl != NULL; pl = pl->next) {
        speed = (uint8_t)ComputeMovement(pl) / 2;
        if (speed > *fastest)
            *fastest = speed;
        if (speed < *slowest)
            *slowest = speed;
    }
}

/*
 * ShowDamage   [$2186a]
 * The DAMAGE command: tells how much damage the character takes (or that
 * he dies, beyond 10 hit points below zero), waiting for a key when the
 * text window is full, then applies it.
 */
void ShowDamage(int16_t damage, Player *pl)
{
    int8_t scrolled;
    char number[4];
    char text[81];

    if (!pl->active)
        return;
    scrolled = 0;
    IntToText(damage, (int32_t)number);
    if ((uint16_t)(pl->hp + 10) < (uint16_t)damage)
        FormatTo((int32_t)text, (int32_t)FmtDies, (int32_t)pl->name, MsgDies);
    else
        strcpy(text, (char *)FormatText((int32_t)FmtIsHit, pl->name, MsgIsHitFor, number,
                                        MsgPointsOfDamage));
    if (TextRow > 22) {
        TextRow = 17;
        scrolled = 1;
        ShowMessageAndWait(15, 0, TextPressToContinue);
    }
    TextColumn = 38;
    PrintTextBox(1, 17, 38, 22, 15, 0, scrolled, (uint8_t *)text);
    UpdateDyingStatus(pl, damage);
    ClearTextArea(17, 1, 38, 15);
    ShowPartyList(CurrentPlayer);
}
