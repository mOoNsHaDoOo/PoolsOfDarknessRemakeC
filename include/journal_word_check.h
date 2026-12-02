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

/* marks set while the check runs (DATA $77924, cleared at the start) */
struct JournalAnswers {
    uint8_t unused;               /* +$00: only cleared */
    uint8_t asking;               /* +$01: a question was chosen */
    uint8_t answered;             /* +$02: the player typed an answer */
    uint8_t checking;             /* +$03: the tries are over */
    uint8_t checked;              /* +$04: the answer was compared */
};

int8_t JournalWordCheck(void);

#endif
