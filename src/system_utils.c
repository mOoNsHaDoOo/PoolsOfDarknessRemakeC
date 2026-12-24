/* system_utils.c - module m4e220 ($4E220-$4E67C) of the original program.
 *
 * Start and end of the program (all subsystems opened and closed in
 * order), waiting for input or for a number of timer ticks, the beep, the
 * direction between two points, the random number generator, and text
 * printed in pixels (the formatted print used by the error box and by the
 * debugging screens).
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"
#include "pod_vars.h"

#define TICKS_PER_UNIT   7        /* WaitTicks / WaitInputOrTicks units */
#define KEY_ERROR_QUIT   'q'      /* in the error box: quit the game */

/* the error box: the last text line of the screen, pixels 192-199, the
 * whole width (virtual coordinates) */
#define ERROR_TOP        0x1fa0
#define ERROR_LEFT       0x1f40
#define ERROR_BOTTOM     0x1fa4
#define ERROR_RIGHT      0x1fe0

/* the text cursor of the pixel print */
extern int16_t  PrintColour;               /* $75034 ink | paper << 4, flags in the high byte */
extern uint8_t PrintFlags;                 /* $75032 high byte of PrintColour */
extern int16_t  PrintX;                    /* $75036 pixel column */
extern int16_t  PrintY;                    /* $75038 pixel row */

extern __far char PrintFmtCommands[];   /* $4E588 the format commands: row, column, colour */
extern __far char FmtNested2[];          /* $4E5B4 "%r": a format and its arguments */
extern __far char FmtError[];           /* $4E672 */

/*
 * InitSystem   [$4e220]
 * Opens everything the game needs: display, music, input, timer, console,
 * the random seed, the text colour, the memory blocks of the resources
 * (sizes in the arguments), the libraries of the data files and the tile
 * library.  The original also passes 'argc' and 'argv' to the first three,
 * which do not read them.
 */
void InitSystem(int16_t argc, char **argv, int16_t near_blocks, int16_t far_blocks)
{
    ResumeDisplay();
    InitMusic();
    StartInput();
    OpenTimer();
    OpenConsole();
    SeedRandom();
    SetTextColour(COLOUR_WHITE);
    InitBlockMemory(near_blocks, far_blocks);
    InitLibrarySignatures();
    InitTileLibrary();
}

/*
 * ShutdownSystem   [$4e276]
 * Closes everything InitSystem opened, roughly in the reverse order.
 */
void ShutdownSystem(void)
{
    CloseTileLibrary();
    CloseLibrarySignatures();
    FreeBlockMemory();
    CloseConsole();
    ShutdownRandom();
    CloseTimer();
    CloseInput();
    CloseMusic();
    SuspendDisplay();
}

/*
 * InputPending   [$4e29c]
 * A key, a mouse click or the joystick button is waiting.
 */
int8_t InputPending(void)
{
    if (InputKeyPressed() || InputClickPending() || InputJoyButton())
        return 1;
    return 0;
}

/*
 * FlushInput   [$4e2be]
 * Throws away the keys, the mouse clicks and the joystick button pressed.
 */
void FlushInput(void)
{
    int16_t x, y;

    while (InputKeyPressed())
        InputGetKey();
    while (InputMouseClick(7, &y, &x) != 0)
        ;
    InputJoyButton();
}

/*
 * WaitForInput   [$4e2f2]
 * Waits for a key, a click or the button, playing the music meanwhile.
 */
void WaitForInput(void)
{
    FlushInput();
    while (!InputPending())
        UpdateMusic();
    FlushInput();
}

/*
 * WaitInputOrTicks   [$4e304]
 * Waits for input or for units * 7 timer ticks (0: no time limit).
 * Never called by the game (docs/UNUSED.md).
 */
void WaitInputOrTicks(int16_t units)
{
    int16_t ticks = units * TICKS_PER_UNIT;
    int32_t start = GetTicks();

    while (!InputPending()) {
        if (ticks != 0 && GetTicks() >= start + ticks)
            break;
        if (MusicVoicesActive())
            UpdateMusic();
    }
}

/*
 * WaitTicks   [$4e340]
 * Waits units * 7 timer ticks, then throws away the input.
 */
void WaitTicks(int16_t units)
{
    int32_t end = GetTicks();

    end += (int16_t)(units * TICKS_PER_UNIT);
    while (GetTicks() < end) {
        if (MusicVoicesActive())
            UpdateMusic();
    }
    FlushInput();
}

/*
 * Beep   [$4e376]
 * A short tone on channel 2, the music paused meanwhile.
 */
void Beep(void)
{
    int32_t start = GetTicks();

    SetMusicEnabled(0);
    SoundTone(2, 301, 0x7f);
    while (GetTicks() < start + 5)
        UpdateMusic();
    SoundTone(2, 0, 0);
    while (GetTicks() < start + 6)
        UpdateMusic();
    SetMusicEnabled(1);
}

/*
 * DirectionFromDelta   [$4e3da]
 * Direction (1..8) of the point (x2, y2) seen from (x1, y1); -1 when they
 * are the same point.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t DirectionFromDelta(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    if (x2 < x1) {
        if (y2 < y1)
            return 7;
        if (y2 > y1)
            return 1;
        return 8;
    }
    if (x2 > x1) {
        if (y2 < y1)
            return 5;
        if (y2 > y1)
            return 3;
        return 4;
    }
    if (y2 < y1)
        return 6;
    if (y2 > y1)
        return 2;
    return -1;
}

/*
 * SeedRandom   [$4e436]
 * Seeds the random generator from the timer.
 */
void SeedRandom(void)
{
    RandomSeed = TimerSeed();
}

/*
 * ShutdownRandom   [$4e440]
 * Empty: the counterpart of SeedRandom (just before it), called by
 * ShutdownSystem; the random generator has nothing to release.
 */
void ShutdownRandom(void)
{
}

/*
 * RandomBelow   [$4e442]
 * A random number from 0 to n - 1 (linear congruential generator, 30
 * bits used); 0 when n < 2.
 */
int16_t RandomBelow(int16_t n)
{
    int32_t range;

    if (n <= 1)
        return 0;
    range = ((int32_t)n + 0x3fffffff) / n;
    RandomSeed = RandomSeed * 0x6d25 + 1;
    return (int16_t)((RandomSeed & 0x3fffffff) / range);
}

/*
 * FillScreenColour   [$4e494]
 * Fills the whole screen with a colour.
 */
void FillScreenColour(int16_t colour)
{
    int16_t width, height;

    width = ScreenWidth();
    height = ScreenHeight();
    FillRect(0, 0, height, width, colour);
}

/*
 * SetPrintColours   [$4e4b2]
 * Ink and paper of the pixel print.
 * Never called by the game (docs/UNUSED.md).
 */
void SetPrintColours(int16_t ink, int16_t paper)
{
    PrintColour = ink + (paper << 4);
    PrintFlags = 0;
}

/*
 * SetTextColour   [$4e4c6]
 * Colour of the pixel print: ink | paper << 4, flags in the high byte
 * (also kept in PrintFlags).
 */
void SetTextColour(int16_t colour)
{
    PrintColour = colour;
    PrintFlags = (uint8_t)(colour >> 8);
}

/*
 * SetTextPos   [$4e4e0]
 * Moves the pixel print to a position in virtual coordinates (y, x: the
 * row first).
 */
void SetTextPos(int16_t y, int16_t x)
{
    VirtualToPixel(y, x, &PrintY, &PrintX);
}

/*
 * PrintFmtSetRow   [$4e4fa]
 * Format command of PrintFormatted: sets only the row, given by the number
 * of the command (the second argument, see FormatCore); the first, the
 * argument word, is only scratch for the column VirtualToPixel returns.
 */
void PrintFmtSetRow(int16_t scratch, int16_t row)
{
    VirtualToPixel(row, scratch, &PrintY, &scratch);
}

/*
 * PrintFmtSetColumn   [$4e514]
 * Format command of PrintFormatted: sets only the column, given by the
 * number of the command (the second argument); the first is scratch.
 */
void PrintFmtSetColumn(int16_t scratch, int16_t column)
{
    VirtualToPixel(scratch, column, &scratch, &PrintX);
}

/*
 * PrintFmtSetColour   [$4e52e]
 * Format command of PrintFormatted: the colour is the second argument.
 */
void PrintFmtSetColour(int16_t unused, int16_t colour)
{
    SetTextColour(colour);
}

/*
 * PrintFmtPutChar   [$4e538]
 * Output of PrintFormatted: draws a character and moves right by its
 * width.  The original also passes the paper colour as a fifth argument,
 * which PlotPixel does not read.
 */
void PrintFmtPutChar(int16_t c)
{
    PrintX += PlotPixel(PrintY, PrintX, (int8_t)c, PrintColour);
}

/*
 * PrintFormatted   [$4e562]
 * printf-like print in pixels at the text cursor.
 */
void PrintFormatted(char *format, ...)
{
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);
    FormatCore(format, FORMAT_VA(packed, args), PrintFmtPutChar,
               PrintFmtCommands, PrintFmtSetRow, PrintFmtSetColumn, PrintFmtSetColour);
}

/*
 * PrintAtColour   [$4e58c]
 * Formatted print in a colour at a position (virtual coordinates, the row
 * y first).
 */
void PrintAtColour(int16_t y, int16_t x, int16_t colour, char *format, ...)
{
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);
    SetTextColour(colour);
    SetTextPos(y, x);
    PrintFormatted(FmtNested2, format, FORMAT_VA(packed, args));
}

/*
 * ShowError   [$4e5b8]
 * Shows an error message on the last line of the screen and waits for
 * input; the key q (lower case only) quits the game.
 */
void ShowError(char *format, ...)
{
    int8_t on_visible;
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);

    on_visible = DrawingOnVisible();
    SelectDrawBuffer(1);
    FillRect(ERROR_TOP, ERROR_LEFT, ERROR_BOTTOM, ERROR_RIGHT, COLOUR_WHITE);
    SetTextColour(COLOUR_BLACK_ON_WHITE);
    SetTextPos(ERROR_TOP, ERROR_LEFT);
    PrintFormatted(FmtError, format, FORMAT_VA(packed, args));
    ErrorBuzz();
    FlushInput();
    while (!InputPending())
        ;
    if (KeyPressed() && GetKey() == KEY_ERROR_QUIT) {
        ShutdownSystem();
        RunExitHandlers(1);
    }
    FlushInput();
    SetTextColour(COLOUR_WHITE);
    FillRect(ERROR_TOP, ERROR_LEFT, ERROR_BOTTOM, ERROR_RIGHT, 0);
    SelectDrawBuffer(on_visible);
}
