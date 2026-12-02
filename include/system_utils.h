/* system_utils.h - module m4e220 ($4E220-$4E67C): start and end of the
 * program, waiting for input and time, random numbers, pixel print.
 * Hand-written interface of src/system_utils.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_SYSTEM_UTILS_H
#define POD_SYSTEM_UTILS_H

void InitSystem(int16_t argc, uint8_t *argv, int16_t near_blocks, int16_t far_blocks);
void ShutdownSystem(void);
int8_t InputPending(void);
void FlushInput(void);
void WaitForInput(void);
void WaitInputOrTicks(int16_t units);
void WaitTicks(int16_t units);
void Beep(void);
int32_t DirectionFromDelta(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
void SeedRandom(void);
void ShutdownHookNop1(void);
int16_t RandomBelow(int16_t n);
void FillScreenColour(int16_t colour);
void SetPrintColours(int16_t ink, int16_t paper);
void SetTextColour(int16_t colour);
void SetTextPos(int16_t x, int16_t y);
void PrintFmtSetRow(int16_t row, int16_t column);
void PrintFmtSetColumn(int16_t column, int16_t row);
void PrintFmtSetColour(int16_t unused, int16_t colour);
void PrintFmtPutChar(int16_t c);
void PrintFormatted(int32_t format, ...);              /* format: char * */
void PrintAtColour(int16_t x, int16_t y, int16_t colour, int32_t format, ...);
void ShowError(int32_t format, ...);                   /* format: char * */

#endif
