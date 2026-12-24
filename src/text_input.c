/* text_input.c - module m2d128 ($2D128-$2D78A) of the original program.
 *
 * Text and number input in a small framed box at the bottom of the
 * screen, the status line, the delays that follow the game speed, and the
 * "text window": a rectangle of text cells where long messages are word
 * wrapped and paged (the player presses a button when it is full).
 *
 * Text coordinates are cells of 8x8 pixels; the drawing functions take
 * "virtual" coordinates: 8000 + 4 * cell (8000 + 4 * cell + 4 is the far
 * edge of the cell).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"

/* strings of this module (code hunk) */
extern __far char FmtNested[];          /* $2D49A "%r": a format and its arguments */
extern __far char MsgLoading[];         /* $2D774 */

extern char InputLineBuffer[];          /* $74DEA the line typed by the player */

/* the text window used by PrintWrapped */
extern uint8_t TextWindowLeft;          /* $77AD0 */
extern uint8_t TextWindowTop;           /* $77ACF */
extern uint8_t TextWindowRight;         /* $77ACE */
extern uint8_t TextWindowBottom;        /* $77ACD */
extern uint8_t TextWindowColour;        /* $77ACC background colour */
extern uint8_t TextWindowHasText;       /* $77AD1 something printed since it was cleared */
extern uint8_t TextWindowRow;           /* $77AD2 row of the next line */

#define VIRT(cell)       ((cell) * 4 + 8000)     /* near edge of a text cell */
#define VIRT_END(cell)   ((cell) * 4 + 8004)     /* far edge */
#define INPUT_MAX_LENGTH     35
#define INPUT_BOX_WIDTH      38                  /* text cells */

/* data without a name before (names given for this module) */
extern uint16_t SpeedDelays[];          /* $721B8 delay in ms of each game speed */
extern uint8_t TextWindowColumn;        /* $77AD3 text window: column of the lines */

/*
 * Draws the input box: one line of INPUT_BOX_WIDTH cells near the bottom
 * of the screen, filled with the background colour and framed in black,
 * and makes it the message window.  (The original repeats this code in
 * both input functions.)
 */
static void open_input_box(uint8_t background)
{
    int16_t row, margin;           /* message row; left margin in cells */
    int16_t top, left;             /* pixel position of the line */
    int16_t bottom, right;
    int16_t width, unused;

    VirtualToPixel(0x1f9e, VIRT(0), &row, &margin);
    row++;
    margin = 1;
    VirtualToPixel(row, 0, &top, &width);
    VirtualToPixel(0x1fa2, VIRT(margin), &bottom, &left);
    bottom++;
    width = INPUT_BOX_WIDTH;
    VirtualToPixel(0, VIRT(margin + width), &unused, &right);

    FillRect(top - 2, left - 1, top - 1, right + 1, 0);        /* frame above */
    FillRect(top - 1, left, top, right, background);           /* the line */
    FillRect(top - 1, left - 1, bottom, left, 0);              /* left side */
    FillRect(top - 1, right, bottom, right + 1, 0);            /* right side */
    FillRect(bottom, left - 1, bottom + 1, right + 1, 0);      /* frame below */
    PushMessageWindow(row, 1);
}

/*
 * InputTextLine   [$2d128]
 * Lets the player type a line of at most max_length (35 at most)
 * characters after the prompt; returns the line, in upper case, in
 * InputLineBuffer; InputAccepted tells whether it was confirmed.  A
 * background of 0 means the default one; text in the background colour
 * is made visible with the default text colour.
 */
char *InputTextLine(char *prompt, int16_t text_colour, int16_t background, int16_t max_length)
{
    uint8_t colour = (uint8_t)text_colour;
    uint8_t back = (uint8_t)background;
    uint8_t length;

    if (back == 0)
        back = BACKGROUND_LOW;
    if (colour == back)
        colour = COLOUR_NORMAL;
    length = (uint8_t)MinWord(INPUT_MAX_LENGTH, (uint8_t)max_length);
    InputLineBuffer[1] = 0;
    InputLineBuffer[0] = 0;

    open_input_box(back);
    SetMessageColour(COLOUR_PAIR(colour, back));
    InputAccepted = InputString(prompt, InputLineBuffer, length,
                                COLOUR_PAIR(colour, back)) != 0;
    PopMessageWindow();
    UpperCaseString(InputLineBuffer);
    return InputLineBuffer;
}

/*
 * InputNumberField   [$2d2e0]
 * Asks for a number from 0 to 32767 in the input box, until one is
 * accepted.  The original calls InputNumber without its last argument
 * (the colour, also the first format argument of the prompt): that word
 * is whatever lies there on the stack, the high word of the caller's D2,
 * which is reproduced here.
 */
int16_t InputNumberField(char *prompt, int16_t text_colour, int16_t background)
{
#ifndef POD_FIX_BUGS
    int32_t callers_d2 = getreg(REG_D2);
#endif
    uint8_t colour = (uint8_t)text_colour;
    uint8_t back = (uint8_t)background;
    int16_t number;

    if (back == 0)
        back = BACKGROUND_LOW;
    if (colour == back)
        colour = COLOUR_NORMAL;

    open_input_box(back);
    SetMessageColour(COLOUR_PAIR(colour, back));
    do {
#ifdef POD_FIX_BUGS
        /* fixed: the colour pair is passed, as InputTextLine does */
        number = InputNumber(0, INT16_MAX, prompt, COLOUR_PAIR(colour, back));
#else
        number = InputNumber(0, INT16_MAX, prompt, (int16_t)(callers_d2 >> 16));
#endif
    } while (number < 0);
    PopMessageWindow();
    return number;
}

/*
 * ShowMessageLine   [$2d460]
 * Prints a formatted message on the status line, waits as long as the
 * game speed says and clears the line again.
 */
void ShowMessageLine(char *format, int16_t colour, int16_t background, ...)
{
    va_list arguments;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(arguments, background);
    ClearStatusLine();
    /* "%r": the format and a pointer to its arguments */
    PrintAt(0, STATUS_ROW, (uint8_t)colour, (uint8_t)background, FmtNested, format,
            FORMAT_VA(packed, arguments));
    va_end(arguments);
    UpdateScreen();
    WaitGameSpeed();
    ClearStatusLine();
}

/*
 * ShowMessageAndWait   [$2d49e]
 * Shows a message and waits for the player; the press-a-button text
 * itself is shown by WaitPressReturn.
 */
void ShowMessageAndWait(int16_t colour, int16_t background, char *text)
{
    uint8_t back = (uint8_t)background;

    if (StringsEqualNoCase(text, PressButtonText)) {
        WaitPressReturn();
        return;
    }
    if (back == 0)
        back = BACKGROUND_LOW;
    SetMessageColour(COLOUR_PAIR(colour, back));
    UpdateScreen();
    PrintMessageNoWait(text);
    WaitForInput();
}

/*
 * WaitShort   [$2d4f0]
 * Waits a tenth of a second per step of the game speed setting.
 */
void WaitShort(void)
{
    WaitMillis((uint8_t)GameVars->game_speed * 100);
}

/*
 * WaitGameSpeed   [$2d508]
 * Waits after a message, as long as the game speed table says.
 */
void WaitGameSpeed(void)
{
    WaitMillis(SpeedDelays[GameVars->game_speed]);
}

/*
 * GetTimeoutClock   [$2d524]
 * The tick counter converted to hundredths of a second (72 ticks = 1 s).
 */
int32_t GetTimeoutClock(void)
{
    return GetTicks() * 100 / 72;
}

/*
 * FillScreenBlack   [$2d53c]
 * Fills the whole screen with colour 0.
 * Never called by the game (docs/UNUSED.md).
 */
void FillScreenBlack(void)
{
    FillScreenColour(0);
}

/*
 * ClearTextArea   [$2d546]
 * Clears (to black) the text cells from (left, top) to (right, bottom).
 */
void ClearTextArea(int16_t left, int16_t top, int16_t right, int16_t bottom)
{
    FillRect(VIRT((int8_t)top), VIRT((int8_t)left), VIRT_END((int8_t)bottom),
             VIRT_END((int8_t)right), 0);
}

/*
 * FillTextCellRect   [$2d58a]
 * Fills the text cells from (left, top) to (right, bottom) with a colour.
 */
void FillTextCellRect(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour)
{
    FillRect(VIRT((int8_t)top), VIRT((int8_t)left), VIRT_END((int8_t)bottom),
             VIRT_END((int8_t)right), (int8_t)colour);
}

/*
 * ClearTextWindow   [$2d5d4]
 * Empties the text window: the next line goes to its top left corner.
 */
void ClearTextWindow(void)
{
    TextWindowColumn = TextWindowLeft;
    TextWindowRow = TextWindowTop;
    FillTextCellRect(TextWindowLeft, TextWindowTop, TextWindowRight, TextWindowBottom,
                     TextWindowColour);
    TextWindowHasText = 0;
}

/*
 * SetTextWindow   [$2d614]
 * Sets the text window (text cells left, top to right, bottom) and its
 * background colour, and clears it.
 * Never called by the game (docs/UNUSED.md).
 */
void SetTextWindow(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour)
{
    TextWindowLeft = (uint8_t)left;
    TextWindowTop = (uint8_t)top;
    TextWindowRight = (uint8_t)right;
    TextWindowBottom = (uint8_t)bottom;
    TextWindowColour = (uint8_t)colour;
    ClearTextWindow();
}

/*
 * PrintWrapped   [$2d636]
 * Prints a text in the text window.  A text wider than the window is
 * split at a space and the two halves are printed in turn; the original
 * looks for the space backwards from index Right - 1 (the absolute column,
 * not the width of the window).  When the window is full, the player is asked to press
 * a button and the window is cleared.
 * Never called by the game (docs/UNUSED.md).
 */
void PrintWrapped(int16_t colour, char *text)
{
    int16_t split;

    if (StrLength(text) > (int16_t)((uint16_t)TextWindowRight - (uint16_t)TextWindowLeft + 1)) {
        split = (uint16_t)TextWindowRight - 1;
        while (text[split] != ' ')
            split--;
        if (split < 0)
            split = (uint16_t)TextWindowRight - 1;
        PrintWrapped((uint8_t)colour, SubString(text, 0, split - 1));
        PrintWrapped((uint8_t)colour,
                     SubString(text, split + 1, StrLength(text) - split));
        return;
    }
    if (TextWindowRow > TextWindowTop && !TextWindowHasText) {
        ClearTextWindow();
    } else if (TextWindowRow > TextWindowBottom) {
        if (TextWindowHasText)
            PressButtonToContinue();
        ClearTextWindow();
    }
    PrintAt(TextWindowColumn, TextWindowRow, (uint8_t)colour, TextWindowColour, text);
    TextWindowHasText = 1;
    TextWindowRow++;
}

/*
 * PressButtonToContinue   [$2d730]
 * Throws away the keys typed ahead, then waits for the player with the
 * press-a-button prompt (WaitPressReturn).
 */
void PressButtonToContinue(void)
{
    FlushKeys();
    ShowMessageAndWait(COLOUR_BLACK, COLOUR_WHITE, PressButtonText);
}

/*
 * ShowLoadingMessage   [$2d746]
 * The loading message on the status line.
 * Never called by the game (docs/UNUSED.md).
 */
void ShowLoadingMessage(void)
{
    ClearTextArea(21, STATUS_ROW, 39, STATUS_ROW);
    PrintAt(0, STATUS_ROW, COLOUR_NORMAL, 0, MsgLoading);
}
