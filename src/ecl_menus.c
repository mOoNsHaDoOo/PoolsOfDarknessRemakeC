/* ecl_menus.c - module m2e420 ($2E420-$2ED08) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands APPROACH, PICTURE, INPUT
 * NUMBER, INPUT STRING, PRINT / PRINT CLEAR, RETURN, COMPARE AND, the six
 * IF commands, NEW ECL, LOAD FILES, AND / OR, GETTABLE, SAVETABLE and the
 * vertical and horizontal menus.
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

/* strings of this module (code hunk) */
extern __far char NamePic[];            /* $2E53C file of the event pictures */
extern __far char EmptyPrompt[];        /* $2E5A8 "" */
extern __far char EmptyPrompt2[];       /* $2E61C "" */
extern __far char OneSpace[];           /* $2E61D " " */
extern __far char EmptyMenuTitle[];     /* $2EBBE "" */
extern __far char EmptyMenuTitle2[];    /* $2EBBF "" */
extern __far char MsgWhatDoYouDo[];     /* $2ECE8 */
extern __far char EmptyChoices[];       /* $2ECF8 "" */
extern __far char FmtChoiceNext[];      /* $2ECF9 choices so far, '~', the next one, a space */
extern __far char FmtChoiceLast[];      /* $2ED00 the same for the last one */
extern __far char EmptyChoiceTitle[];   /* $2ED06 "" */

/* operands of the current command (index 1..) */
extern uint8_t EclOperandType[];        /* $76EAA */
extern uint8_t EclOperandLo[];          /* $76EEB */
extern uint8_t EclOperandHi[];          /* $76F2C */
extern char EclStrings[][40];           /* $76F6E string operands, from [1] */
#define EclStringBuffer    EclStrings[1]
#define OPERAND_STRING     0x80

extern uint16_t EclPC;                  /* $76EA4 */
extern uint8_t EclOpcode;               /* $7759E */
extern uint8_t EclStop;                 /* $74E1A */
extern uint8_t EclNewProgram;           /* $74E19 a NEW ECL replaced the program */
extern uint8_t EclArea;                 /* $77A0A area whose program is loaded */

/* flags set by COMPARE, tested by IF =, IF <>, IF <, IF >, IF <=, IF >= */
extern uint8_t EclCompareFlags[6];      /* $772C0 */
#define CMP_EQUAL       0
#define CMP_NOT_EQUAL   1
#define OP_IF_EQUAL     0x16            /* first of the six IF opcodes */
#define OP_PRINT_CLEAR  0x11            /* PRINT continues the text, PRINT CLEAR ($12) starts again */
#define OP_AND          0x2f

struct EclReturn {                      /* GOSUB return stack node */
    uint16_t return_pc;
    struct EclReturn *next;
};
extern struct EclReturn *EclReturnStack; /* $772BC */
extern uint8_t EclStackPool[];          /* $7743E */

extern uint8_t TextRow;                 /* $76AD4 */
extern uint8_t TextColumn;              /* $7759F */

/* pictures and the 3D view */
extern uint8_t EncounterSprite;         /* $77A1D */
extern uint8_t EncounterPic;            /* $77A1C */
extern uint8_t EncounterPicShown;               /* $772B8 a monster sprite is shown */
extern uint8_t YesNoKeys;               /* $772B6 a picture covers the view */
extern uint8_t EncounterSpriteLoaded;               /* $7743A */
extern uint8_t EventPictureShown;               /* $77433 */
extern uint8_t ScreenRedrawn;               /* $76EA2 */
extern uint8_t ViewRedrawFlag;               /* $76950 */
extern uint8_t PartyListHidden;               /* $77936 */
extern uint8_t ExploreFrameDirty;               /* $779C0 the explore frame must be drawn again */
extern uint8_t TextAreaClear;               /* $77A05 */
extern uint8_t CombatJustEnded;               /* $75E24 a script is printing */
extern uint8_t EventPicture[];          /* $77434 */
extern uint8_t *BigPicture;             /* $77A4A */
extern uint8_t BigPicId;                /* $76951 */
extern uint16_t CurrentWallSet;         /* $75F2C */
extern uint8_t GameMode;                /* $75B12 */
extern uint8_t PrevGameMode;            /* $7743C */

#define NO_PICTURE      0xff
#define FIRST_BIG_PIC   0xf0            /* pictures from here on fill the view */

/* the text box of the scripts: columns 1-38, rows 17-22 */
#define BOX_LEFT    1
#define BOX_TOP     17
#define BOX_RIGHT   38
#define BOX_BOTTOM  22

/* data without a name before (names given for this module) */
extern uint8_t EventPicShown;           /* $772B9 an event picture is shown */

/* the address of the variable given as operand n */
static int16_t operand_address(uint8_t n)
{
    return MakeWord(EclOperandLo[n], EclOperandHi[n]);
}

/*
 * EclApproach   [$2e420]
 * APPROACH: the monster in the view comes one step closer.
 */
void EclApproach(void)
{
    if (GameVars->encounter_distance > 0) {
        GameVars->encounter_distance--;
        LoadSprite(EncounterSprite, EncounterPic, GameVars->encounter_distance, &EncounterPicShown);
    }
    EclPC++;
}

/*
 * ShowEventPicture   [$2e46a]
 * Shows a picture in the view: below $F0 a small picture from PIC in a
 * frame, from $F0 a big picture over the whole view; $FF removes the
 * picture (the view is drawn again if it was covered).
 */
void ShowEventPicture(int16_t picture)
{
    uint8_t pic = (uint8_t)picture;

    GetTicks();
    if (pic == NO_PICTURE) {
        if ((PrevGameMode != GM_EXPLORE || GameMode == GM_EXPLORE) &&
            (YesNoKeys || EncounterSpriteLoaded)) {
            ViewRedrawFlag = 0;
            EventPictureShown = 1;
            ScreenRedrawn = 1;
            RedrawView();
            YesNoKeys = 0;
            EncounterSpriteLoaded = 0;
        }
        EncounterPicShown = 0;
        EventPicShown = 0;
        return;
    }
    EventPictureShown = 1;
    EventPicShown = 1;
    YesNoKeys = 1;
    if (pic >= FIRST_BIG_PIC) {
        LoadBigPic(pic);
        ShowBigPic();
        EventPictureShown = 1;
        if (GameMode == GM_OVERLAND)
            DrawOverlandParty();
        else
            PartyListHidden = 1;
        ScreenRedrawn = 0;
    } else {
        LoadPicFile((uint8_t *)NamePic, pic, 0, EventPicture);
        DrawPicFrame(3, 3, 1, 0);
        EventPictureShown = 1;
    }
}

/*
 * EclPicture   [$2e540]
 * PICTURE n.
 */
void EclPicture(void)
{
    EclReadOperands(1);
    ShowEventPicture(EclEvalOperand(1));
}

/*
 * EclInputNumber   [$2e55c]
 * INPUT NUMBER x, var.
 */
void EclInputNumber(void)
{
    int16_t target;
    int16_t number;

    EclReadOperands(2);
    target = operand_address(2);
    number = InputNumberField((uint8_t *)EmptyPrompt, 10, 0);
    EclWriteVar(target, number, EclOperandType[2]);
}

/*
 * EclInputString   [$2e5aa]
 * INPUT STRING x, var: an empty answer is stored as one space.
 */
void EclInputString(void)
{
    int16_t target;
    char answer[81];

    EclReadOperands(2);
    target = operand_address(2);
    strcpy(answer, (char *)InputTextLine((int32_t)EmptyPrompt2, 10, 0, 40));
    if (answer[0] == '\0')
        strcpy(answer, OneSpace);
    EclWriteStringVar(target, (uint8_t *)answer);
}

/*
 * EclPrint   [$2e620]
 * PRINT / PRINT CLEAR text or number in the text box, in the colour of
 * GameVars->print_colour (15 when set, else 10).
 */
void EclPrint(void)
{
    uint8_t colour = GameVars->print_colour ? 15 : 10;

    EclReadOperands(1);
    TextAreaClear = 0;
    CombatJustEnded = 1;
    if (EclOperandType[1] < OPERAND_STRING)
        strcpy(EclStringBuffer, (char *)WordToText(EclEvalOperand(1)));
    if (EclOpcode == OP_PRINT_CLEAR) {
        PrintTextBox(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, colour, 0, 0,
                     (uint8_t *)EclStringBuffer);
    } else {
        TextRow = BOX_TOP;
        TextColumn = BOX_LEFT;
        PrintTextBox(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, colour, 0, 1,
                     (uint8_t *)EclStringBuffer);
    }
    CombatJustEnded = 0;
}

/*
 * EclReturn   [$2e6de]
 * RETURN from a GOSUB; without a GOSUB it ends the script like EXIT.
 */
void EclReturn(void)
{
    struct EclReturn *next;

    EclPC++;
    if (EclReturnStack == NULL) {
        EclExit();
        return;
    }
    EclPC = EclReturnStack->return_pc;
    next = EclReturnStack->next;
    PoolFree((int32_t)EclReturnStack, sizeof(struct EclReturn), EclStackPool);
    EclReturnStack = next;
}

/*
 * EclCompareAnd   [$2e720]
 * COMPARE AND a, b, c, d: "equal" when a = b and c = d, else "not equal"
 * (string operands never compare equal).
 */
void EclCompareAnd(void)
{
    int8_t first, second;
    int16_t a;

    ClearMem((int32_t)EclCompareFlags, 4);
    EclReadOperands(4);
    if (EclOperandType[1] < OPERAND_STRING) {
        a = EclEvalOperand(1);
        first = a == EclEvalOperand(2);
    } else {
        first = 0;
    }
    if (EclOperandType[3] < OPERAND_STRING) {
        a = EclEvalOperand(3);
        second = a == EclEvalOperand(4);
    } else {
        second = 0;
    }
    if (first && second)
        EclCompareFlags[CMP_EQUAL] = 1;
    else
        EclCompareFlags[CMP_NOT_EQUAL] = 1;
}

/*
 * EclIf   [$2e7e6]
 * IF =, IF <>, IF <, IF >, IF <=, IF >=: the next command is skipped when
 * the last comparison did not set the flag of this IF.
 */
void EclIf(void)
{
    EclPC++;
    if (!EclCompareFlags[EclOpcode - OP_IF_EQUAL])
        EclSkipCommand();
}

/*
 * EclNewEcl   [$2e800]
 * NEW ECL area: loads and starts the program of another area.
 */
void EclNewEcl(void)
{
    uint8_t area;

    EclReadOperands(1);
    GameVars->current_area = EclArea;
    area = (uint8_t)EclEvalOperand(1);
    EclArea = area;
    LoadEclProgram(area);
    EclStartArea();
    EclStop = 1;
    EclNewProgram = 1;
    SetMem(&EncounterPicShown, 2, 0);
}

/*
 * EclLoadFiles   [$2e856]
 * LOAD FILES map, walls: loads the area map (below $7F, dungeons only)
 * and the wall set ($FF: keep the current one).
 */
void EclLoadFiles(void)
{
    uint8_t map, walls;

    EclReadOperands(2);
    map = (uint8_t)EclEvalOperand(1);
    walls = (uint8_t)EclEvalOperand(2);
    if (map < 0x7f && GameVars->dungeon_area) {
        GameVars->area_map_request = map;
        LoadAreaMap(map);
        GameVars->skip_next_step = 0;
    }
    if (walls != 0xff && walls != CurrentWallSet) {
        FreePicture((uint8_t *)&BigPicture);
        BigPicId = 0;
        LoadWallSet(walls, 0);
    }
    if (PrevGameMode == GM_OVERLAND && GameMode != GM_OVERLAND && ExploreFrameDirty) {
        DrawExploreFrame();
        ShowPartyList(CurrentPlayer);
        ShowPositionLine();
        ExploreFrameDirty = 0;
    }
}

/*
 * EclAndOr   [$2e900]
 * AND a, b, var / OR a, b, var (bytes); also sets the comparison flags
 * against 0.
 */
void EclAndOr(void)
{
    uint16_t a, b;
    int16_t target;
    uint8_t result;

    EclReadOperands(3);
    a = EclEvalOperand(1);
    b = EclEvalOperand(2);
    target = operand_address(3);
    if (EclOpcode == OP_AND)
        result = (uint8_t)(a & b);
    else
        result = (uint8_t)(a | b);
    SetCompareFlags(0, result);
    EclWriteVar(target, result, EclOperandType[3]);
}

/*
 * EclGetTable   [$2e990]
 * GETTABLE table, index, var: var = table[index].  The table is read
 * with the variable type of the third operand (sic).
 */
void EclGetTable(void)
{
    int16_t table, target, value;
    uint8_t index;

    EclReadOperands(3);
    table = operand_address(1);
    index = (uint8_t)EclEvalOperand(2);
    target = operand_address(3);
    value = EclReadVar(table + index, EclOperandType[3]);
    EclWriteVar(target, value, EclOperandType[3]);
}

/*
 * EclSaveTable   [$2ea04]
 * SAVETABLE value, table, index: table[index] = value, written with the
 * type of the first operand (sic).
 */
void EclSaveTable(void)
{
    int16_t value, table, index;

    EclReadOperands(3);
    value = EclEvalOperand(1);
    table = operand_address(2);
    index = EclEvalOperand(3);
    EclWriteVar(table + index, value, EclOperandType[1]);
}

/*
 * EclVerticalMenu   [$2ea6a]
 * VERTICAL MENU var, text, n, choice 1 .. choice n: prints the text and
 * lets the player choose one of the lines; var gets its index.  The type
 * of var is read while the choices are copied: with no choices the
 * original passes whatever its caller left in D3, reproduced here.
 */
void EclVerticalMenu(void)
{
    uint8_t var_type = (uint8_t)getreg(REG_D3);
    uint8_t i, count;
    int16_t target;
    struct Item *line, *first;      /* menu lines are allocated as items */
    uint8_t first_shown;
    uint16_t choice;
    char text[81];

    MenuSelection = 1;
    TextAreaClear = 0;
    first_shown = 1;
    i = 1;
    EclReadOperands(3);
    target = operand_address(1);
    strcpy(text, EclStringBuffer);
    count = (uint8_t)EclEvalOperand(3);
    EclPC--;                        /* read again with the choices */
    EclReadOperands(count);
    MenuAlloc(count, (uint8_t *)&line);
    first = line;
    TextColumn = BOX_LEFT;
    TextRow = BOX_TOP;
    PrintTextBox(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, 10, 0, 1, (uint8_t *)text);
    for (; line != NULL; line = line->next) {
        var_type = EclOperandType[1];
        strcpy(line->name, EclStrings[i]);
        line->name[41] = '\0';
        i++;
    }
    line = first;
    choice = 0;
    EclListMenu((int32_t)EmptyMenuTitle, (int32_t)EmptyMenuTitle2, BOX_LEFT, TextRow + 1,
                BOX_RIGHT, BOX_BOTTOM, line, 0, (int32_t)&first_shown, (int32_t)&choice,
                (int32_t)&first);
    EclWriteVar(target, choice, var_type);
    MenuFree((uint8_t *)&line);
    ClearTextArea(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM);
}

/*
 * EclHorizontalMenu   [$2ebc0]
 * HORIZONTAL MENU var, n, choice 1 .. choice n: the choices on the status
 * line, separated by '~'; var gets the index of the chosen one.  With
 * show_prompt the text box asks what the party does.
 */
void EclHorizontalMenu(int16_t show_prompt)
{
    int16_t target;
    uint8_t var_type, count, i, choice;
    char choices[81];

    if ((uint8_t)show_prompt)
        PrintTextBox(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, 10, 0, 0, (uint8_t *)MsgWhatDoYouDo);
    MenuSelection = 1;
    strcpy(choices, EmptyChoices);
    EclReadOperands(2);
    target = operand_address(1);
    var_type = EclOperandType[1];
    count = (uint8_t)EclEvalOperand(2);
    EclPC--;                        /* read again with the choices */
    EclReadOperands(count);
    for (i = 1; i <= count - 1; i++)
        strcpy(choices, (char *)FormatText((int32_t)FmtChoiceNext, choices, EclStrings[i]));
    strcpy(choices, (char *)FormatText((int32_t)FmtChoiceLast, choices, EclStrings[count]));
    choice = EclHorizontalChoice((uint8_t *)EmptyChoiceTitle, (uint8_t *)choices, 0, (int8_t)YesNoKeys);
    EclWriteVar(target, choice, var_type);
    ClearStatusLine();
}
