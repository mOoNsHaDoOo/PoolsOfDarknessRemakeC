/* decode_journal_word.c - module m3eece ($3EECE-$3EF4A) of the original
 * program.
 *
 * The words of the journal check (copy protection at start-up) are kept
 * scrambled in the program: the characters are stored in reverse order,
 * each one shifted up by the length of the word.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char JournalEmptyText[];   /* $3EF44 "" */
extern __far char FmtJournalAddChar[];  /* $3EF45 "%s%c" */

/*
 * DecodeJournalWord   [$3eece]
 * Writes into dest the plain text of the scrambled word: the last
 * character first, each one shifted down by the length.  The word is
 * built with FormatText one character at a time (as the original does).
 */
void DecodeJournalWord(int32_t dest, uint8_t *scrambled)
{
    uint8_t length;
    uint8_t i;
    char word[41];

    length = (uint8_t)StrLength((int32_t)scrambled);
    strcpy(word, JournalEmptyText);
    for (i = length; i >= 1; i--) {
        strcpy(word, (char *)FormatText((int32_t)FmtJournalAddChar, (int32_t)word,
                                        (int16_t)((int8_t)scrambled[i - 1] - (int16_t)length)));
    }
    strcpy((char *)dest, word);
}
