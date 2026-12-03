/* journal_word_check.h - module m3ef4a ($3EF4A-$3F1C6): the journal word
 * check at start-up (copy protection, neutralised).
 * Hand-written interface of src/journal_word_check.c. */
#ifndef POD_JOURNAL_WORD_CHECK_H
#define POD_JOURNAL_WORD_CHECK_H

/* a question of the journal check (DATA $7236A, 21 entries of $14 bytes) */
struct JournalQuestion {
    uint8_t *hint;                /* +$00: scrambled text shown under the question */
    uint8_t page;                 /* +$04: page of the journal */
    uint8_t word_number[3];       /* +$05: number of the word on the page ($FF: none) */
    uint8_t *word[3];             /* +$08: the scrambled words */
};

int8_t JournalWordCheck(void);

#endif
