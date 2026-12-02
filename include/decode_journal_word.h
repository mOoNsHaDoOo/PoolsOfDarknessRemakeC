/* decode_journal_word.h - module m3eece ($3EECE-$3EF4A): unscrambles a word
 * of the journal check.
 * Hand-written interface of src/decode_journal_word.c. */
#ifndef POD_DECODE_JOURNAL_WORD_H
#define POD_DECODE_JOURNAL_WORD_H

void DecodeJournalWord(int32_t dest, uint8_t *scrambled);

#endif
