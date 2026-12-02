/* input_amount.c - module m3b63e ($3B63E-$3B7FC) of the original program.
 *
 * Asks the player for a number of coins on the status line: digits are
 * text.typed after the prompt, Backspace deletes the last one, Return accepts
 * and Esc (or `) gives 0.  A number above the maximum is replaced by the
 * maximum itself.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_keys.h"

extern __far char FmtLongNumber[];      /* $3B7F4 "%l" */
extern __far char FmtAppendChar3[];      /* $3B7F7 "%s%c" */

#define KEY_BACKSPACE   8
#define KEY_RETURN      13
#define KEY_BACKQUOTE   '`'             /* works as Esc */
#define STATUS_ROW      0x18
#define COLOUR_INPUT    15

/*
 * InputAmount   [$3b63e]
 * Prints the prompt in the given colour on the status line and reads a
 * number between 0 and max.
 */
int16_t InputAmount(int32_t max, uint8_t *prompt, int16_t colour)
{
    struct {
        char typed[7];      /* the digits typed so far */
        char max_text[7];   /* the maximum as text (right after: as in the original) */
    } text;
    int32_t value;
    uint16_t digits_at;        /* output of the number parsers, not used */
    uint32_t amount;
    uint8_t prompt_len, cursor, key;

    ClearStatusLine();
    PrintAt(0, STATUS_ROW, (uint8_t)colour, 0, (int32_t)prompt);
    prompt_len = (uint8_t)strlen((char *)prompt);
    cursor = prompt_len;
    FormatTo((int32_t)text.max_text, (int32_t)FmtLongNumber, max);
    text.typed[0] = '\0';
    UpdateScreen();

    do {
        key = ReadGameKey();
        switch (key) {
        case KEY_BACKSPACE:
            if ((int16_t)strlen(text.typed) > 0) {
                strcpy(text.typed, (char *)SubString((int32_t)text.typed, 1, (int16_t)strlen(text.typed) - 1));
                cursor--;
                PrintSpacesAt(cursor, STATUS_ROW, 0, 1);
            }
            break;
        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
            FormatTo((int32_t)text.typed, (int32_t)FmtAppendChar3, (int32_t)text.typed, (uint16_t)key);
            ParseTrailingNumber(text.typed, &value, &digits_at);
            if (value > max) {
                strcpy(text.typed, text.max_text);
                cursor = prompt_len + (uint8_t)strlen(text.max_text);
            } else {
                cursor++;
            }
            PrintAt(prompt_len, STATUS_ROW, COLOUR_INPUT, 0, (int32_t)text.typed);
            break;
        }
    } while (key != KEY_RETURN && key != KEY_ESC && key != KEY_BACKQUOTE);

    ClearStatusLine();
    if (key == KEY_ESC || key == KEY_BACKQUOTE)
        amount = 0;
    else
        ParseTrailingNumberU(text.typed, &amount, &digits_at);
    return (int16_t)amount;
}
