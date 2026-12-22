/* print_text_box.c - module m2cde2 ($2CDE2-$2D128) of the original program.
 *
 * Text printed in a box of text cells, word by word: a word that does not
 * fit goes to the next line, and when the box is full the player is asked
 * to press a button before the box is cleared for the rest.  The cursor
 * (TextColumn, TextRow) is kept between calls, so that texts follow each
 * other in the same box.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char FmtSpaces[];           /* $2D122 "%( %)": count spaces */

/* prints one character at the cursor and moves the cursor right */
static void put_char(uint8_t colour, uint8_t background, char ch)
{
    PrintCharAt(TextColumn, TextRow, colour, background, 1, ch);
    if (PrintSlowly)
        WaitMillis(GameVars->game_speed * 3);
    TextColumn++;
}

/*
 * PrintTextBox   [$2cde2]
 * Prints text in the box (left, top)-(right, bottom), going on from the
 * cursor when it is inside the box (from the top left corner after
 * clearing the box with clear).  The background is by default that of
 * the rows (lower window from row 23).
 * When the box is full the wait is skipped if only the last character of
 * the text is left (start < last instead of start <= last, sic): a final
 * word of one character after a line that ends at the right edge of the
 * last row is printed on the row below the box.  Champions and Death
 * Knights of Krynn compare with the length (word_wrap_text) and wait.
 * Unlike them, a word that fits but for its space is printed before the
 * line break (their test is never true).
 */
void PrintTextBox(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour,
                  int16_t background, int16_t clear, char *text)
{
    uint8_t x0 = (uint8_t)left, y0 = (uint8_t)top, x1 = (uint8_t)right, y1 = (uint8_t)bottom;
    uint8_t fg = (uint8_t)colour;
    uint8_t bg = (uint8_t)background;
    char *s = text;
    int16_t start, end, last;

    UpdateScreen();
    if (bg == 0)
        bg = (y0 >= MESSAGE_ROW) ? BACKGROUND_LOW : 0;
    /* sic: the bottom row is checked against the number of columns (as
     * in the Krynn games) */
    if (x0 >= TEXT_COLUMNS || y0 >= TEXT_ROWS || x1 >= TEXT_COLUMNS || y1 >= TEXT_COLUMNS)
        return;
    if (TextColumn < x0 || TextColumn > x1 || TextRow < y0 || TextRow > y1) {
        TextColumn = x0;
        TextRow = y0;
    }
    if ((int8_t)clear) {
        ClearTextArea(x0, y0, x1, y1);
        TextColumn = x0;
        TextRow = y0;
    }

    start = 0;
    last = StrLength(s) - 1;
    if (last < 0)
        return;
    do {
        /* the next word: leading punctuation, letters up to a space or a
         * punctuation mark, the punctuation after it */
        end = start;
        while (end < last && IsPunctuation(s[end]))
            end++;
        while (end < last && !IsPunctuation(s[end]) && s[end] != ' ')
            end++;
        if (s[end] != ' ') {
            while (end + 1 < last && IsPunctuation(s[end + 1]))
                end++;
        }

        if (TextColumn + (end - start) > x1) {
            /* a word that fits but for its space is printed first */
            if (TextColumn + (end - start) == x1 + 1 && s[end] == ' ') {
                end--;
                for (; start <= end; start++)
                    put_char(fg, bg, s[start]);
            }
            TextColumn = x0;
            TextRow++;
            while (start <= last && s[start] == ' ')
                start++;
#ifdef POD_FIX_BUGS
            /* fixed: also when one character is left, as in the Krynn games */
            if (TextRow > y1 && start <= last) {
#else
            if (TextRow > y1 && start < last) {
#endif
                /* the box is full: wait, clear it, go on at the top
                 * (only up to the end of the word measured: the rest of
                 * it is printed when it is measured again) */
                TextColumn = x0;
                TextRow = y0;
                ClearStatusLine();
                PressButtonToContinue();
                ClearTextArea(x0, y0, x1, y1);
                for (; start <= end; start++)
                    put_char(fg, bg, s[start]);
            }
        } else {
            for (; start <= end; start++)
                put_char(fg, bg, s[start]);
        }
    } while (start <= last);
    if (TextColumn > x1) {
        TextColumn = x0;
        TextRow++;
    }
}

/*
 * PrintSpacesAt   [$2d0e4]
 * count spaces in the colour (as background too): a bar.
 */
void PrintSpacesAt(int16_t column, int16_t row, int16_t colour, int16_t count)
{
    PrintAt((uint8_t)column, (uint8_t)row, (uint8_t)colour, (uint8_t)colour, FmtSpaces,
            (uint16_t)(uint8_t)count);
}
