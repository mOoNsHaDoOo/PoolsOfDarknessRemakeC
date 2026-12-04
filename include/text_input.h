/* text_input.h - module m2d128 ($2D128-$2D78A): line and number input,
 * status line messages, game speed delays, the word-wrapping text window.
 * Hand-written interface of src/text_input.c. */
#ifndef POD_TEXT_INPUT_H
#define POD_TEXT_INPUT_H

char *InputTextLine(char *prompt, int16_t text_colour, int16_t background, int16_t max_length);
int16_t InputNumberField(char *prompt, int16_t text_colour, int16_t background);
void ShowMessageLine(char *format, int16_t colour, int16_t background, ...);
void ShowMessageAndWait(int16_t colour, int16_t background, char *text);
void WaitShort(void);
void WaitGameSpeed(void);
int32_t GetTimeoutClock(void);
void FillScreenBlack(void);
void ClearTextArea(int16_t left, int16_t top, int16_t right, int16_t bottom);
void FillTextCellRect(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour);
void ClearTextWindow(void);
void SetTextWindow(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour);
void PrintWrapped(int16_t colour, char *text);
void PressButtonToContinue(void);
void ShowLoadingMessage(void);

#endif
