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
#include "pod.h"
#include "pod_regs.h"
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

/* flags set by COMPARE, tested by IF =, IF <>, IF <, IF >, IF <=, IF >= */
#define OP_IF_EQUAL     0x16            /* first of the six IF opcodes */
#define OP_PRINT_CLEAR  0x11            /* despite the name, PRINT ($11): it continues the text;
                                           PRINT CLEAR ($12) starts again */
#define OP_AND          0x2f


/* pictures and the 3D view */

#define FIRST_BIG_PIC   0xf0            /* pictures from here on fill the view */

/* used only by this module */
extern uint8_t EventPicShown;           /* $772B9 an event picture is shown: the same byte as
                                           EncounterPicShown[1] (the two flags are one array in
                                           the Krynn games) */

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
        LoadSprite(EncounterSprite, EncounterPic, GameVars->encounter_distance, EncounterPicShown);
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
            (PicCoversView || EncounterSpriteLoaded)) {
            ViewRedrawFlag = 0;
            EventPictureShown = 1;
            ScreenRedrawn = 1;
            RedrawView();
            PicCoversView = 0;
            EncounterSpriteLoaded = 0;
        }
        EncounterPicShown[0] = 0;
        EventPicShown = 0;
        return;
    }
    EventPictureShown = 1;
    EventPicShown = 1;
    PicCoversView = 1;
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
        LoadPicFile(NamePic, pic, 0, &EventPicture);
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
    number = InputNumberField(EmptyPrompt, COLOUR_NORMAL, 0);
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
    strcpy(answer, InputTextLine(EmptyPrompt2, COLOUR_NORMAL, 0, 40));
    if (answer[0] == '\0')
        strcpy(answer, OneSpace);
    EclWriteStringVar(target, answer);
}

/*
 * EclPrint   [$2e620]
 * PRINT / PRINT CLEAR text or number in the text box, in the colour of
 * GameVars->print_colour (15 when set, else 10).
 */
void EclPrint(void)
{
    uint8_t colour = GameVars->print_colour ? COLOUR_WHITE : COLOUR_NORMAL;

    EclReadOperands(1);
    TextAreaClear = 0;
    PrintSlowly = 1;
    if (EclOperandType[1] < OPERAND_STRING)
        strcpy(EclStringBuffer, WordToText(EclEvalOperand(1)));
    if (EclOpcode == OP_PRINT_CLEAR) {
        PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM, colour, 0, 0,
                     EclStringBuffer);
    } else {
        TextRow = TEXT_BOX_TOP;
        TextColumn = TEXT_BOX_LEFT;
        PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM, colour, 0, 1,
                     EclStringBuffer);
    }
    PrintSlowly = 0;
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
    PoolFree(EclReturnStack, sizeof(struct EclReturn), &EclStackPool);
    EclReturnStack = next;
}

/*
 * EclCompareAnd   [$2e720]
 * COMPARE AND a, b, c, d: "equal" when a = b and c = d, else "not equal"
 * (string operands never compare equal: Death Knights of Krynn compares
 * the strings, Champions of Krynn their values).  Only the first four
 * comparison flags are cleared (sic; the Krynn games clear all six): IF
 * <= and IF >= after it see the last COMPARE.  No script of the game
 * uses strings here or tests those flags after it.
 */
void EclCompareAnd(void)
{
    int8_t first, second;
    int16_t a;

    ClearMem(EclCompareFlags, 4);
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
    SetMem(EncounterPicShown, sizeof(EncounterPicShown), 0);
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
    if (walls != 0xff && walls != (uint16_t)CurrentWallSet) {
        FreePicture(&BigPicture);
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
    TextLine *line, *first;
    uint8_t first_shown;
    int16_t choice;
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
    MenuAlloc(count, &line);
    first = line;
    TextColumn = TEXT_BOX_LEFT;
    TextRow = TEXT_BOX_TOP;
    PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                 COLOUR_NORMAL, 0, 1, text);
    for (; line != NULL; line = line->next) {
        var_type = EclOperandType[1];
        strcpy(line->text, EclStrings[i]);
        line->header = '\0';        /* byte $29: ends a 41-character text */
        i++;
    }
    line = first;
    choice = 0;
    EclListMenu(EmptyMenuTitle, EmptyMenuTitle2, TEXT_BOX_LEFT, TextRow + 1,
                BOX_RIGHT, TEXT_BOX_BOTTOM, line, 0, &first_shown, &choice,
                &first);
    EclWriteVar(target, choice, var_type);
    MenuFree(&line);
    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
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
        PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM, COLOUR_NORMAL, 0, 0,
                     MsgWhatDoYouDo);
    MenuSelection = 1;
    strcpy(choices, EmptyChoices);
    EclReadOperands(2);
    target = operand_address(1);
    var_type = EclOperandType[1];
    count = (uint8_t)EclEvalOperand(2);
    EclPC--;                        /* read again with the choices */
    EclReadOperands(count);
    for (i = 1; i <= count - 1; i++)
        strcpy(choices, FormatText(FmtChoiceNext, choices, EclStrings[i]));
    strcpy(choices, FormatText(FmtChoiceLast, choices, EclStrings[count]));
    choice = EclHorizontalChoice(EmptyChoiceTitle, choices, 0, (int8_t)PicCoversView);
    EclWriteVar(target, choice, var_type);
    ClearStatusLine();
}
