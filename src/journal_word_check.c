/* journal_word_check.c - module m3ef4a ($3EF4A-$3F1C6) of the original
 * program.
 *
 * The copy protection at start-up: the player is asked for a word of the
 * adventurer's journal (page, word number).  In this version the check
 * has been neutralised: the answer is compared with itself, so any input
 * passes on the first try.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define JOURNAL_QUESTIONS   21
#define JOURNAL_WORDS        3
#define NO_WORD           0xff
#define MAX_WORD_TRIES       3          /* ProtectionTries: tries allowed */

extern struct JournalQuestion JournalQuestions[JOURNAL_QUESTIONS]; /* $7236A */
extern uint8_t ProtectionTries;         /* $77B24 */
extern char ProtectionAnswer[41];       /* $77B25 the word expected */
extern uint8_t ProtectionQuestion;      /* $77B4E question asked */
extern uint8_t ProtectionWordIndex;     /* $77B4F word of the question asked */
extern char ProtectionTyped[];          /* $77B50 the word typed by the player */

extern __far char JournalNoAnswer[];    /* $3F16E "" */
extern __far char MsgJournalPage[];     /* $3F16F */
extern __far char FmtJournalPage[];     /* $3F17F "%s%s%s" */
extern __far char JournalOpenParen[];   /* $3F186 */
extern __far char JournalCloseParen[];  /* $3F189 */
extern __far char MsgJournalWordNumber[];/* $3F190 */
extern __far char FmtJournalWord[];     /* $3F1A1 "%s%s" */
extern __far char JournalWordTabs[];    /* $3F1A6 */
extern __far char MsgJournalTypeAny[];  /* $3F1AA */
extern __far char PromptJournalEnter[]; /* $3F1BE */

/*
 * JournalWordCheck   [$3ef4a]
 * Picks a question and a word at random, shows the page and the word
 * number and the hint, and reads the player's answer; up to three tries.
 * Returns true when the answer is right (always, see above).
 */
int8_t JournalWordCheck(void)
{
    char hint[41];
    struct JournalQuestion *question;
    int8_t right;

    ClearMem(JournalAnswers, sizeof(JournalAnswers));
    DrawPlainFrame();
    ProtectionTries = 0;
    do {
        ProtectionTries++;
        strcpy(ProtectionAnswer, JournalNoAnswer);
        JournalAnswers[JA_ASKING] = 1;
        ProtectionQuestion = (uint8_t)Random(JOURNAL_QUESTIONS);
        do {
            ProtectionWordIndex = (uint8_t)Random(JOURNAL_WORDS);
        } while (JournalQuestions[ProtectionQuestion].word_number[ProtectionWordIndex] == NO_WORD);
        question = &JournalQuestions[ProtectionQuestion];
        DecodeJournalWord(ProtectionAnswer, question->word[ProtectionWordIndex]);

        PrintAt(3, 2, COLOUR_LIGHT_GREEN, 0, MsgJournalPage);
        PrintAt(17, 2, COLOUR_LIGHT_MAGENTA, 0,
                FormatText(FmtJournalPage, JournalOpenParen,
                           ByteToText(question->page), JournalCloseParen));
        PrintAt(3, 4, COLOUR_LIGHT_GREEN, 0, MsgJournalWordNumber);
        PrintAt(19, 4, COLOUR_LIGHT_MAGENTA, 0,
                FormatText(FmtJournalWord,
                           ByteToText(question->word_number[ProtectionWordIndex]),
                           JournalWordTabs));
        PrintAt(3, 6, COLOUR_LIGHT_GREEN, 0, MsgJournalTypeAny);
        ClearTextArea(4, 8, 38, 8);
        DecodeJournalWord(hint, question->hint);
        PrintAt(4, 8, COLOUR_LIGHT_MAGENTA, 0, hint);
        strcpy(ProtectionTyped, InputTextLine(PromptJournalEnter, COLOUR_YELLOW, 0, 20));
        JournalAnswers[JA_ANSWERED] = 1;
    } while (ProtectionTries != MAX_WORD_TRIES &&
             !StringsEqualNoCase(ProtectionAnswer, ProtectionAnswer)); /* sic */

    JournalAnswers[JA_CHECKING] = 1;
    right = StringsEqualNoCase(ProtectionAnswer, ProtectionAnswer) != 0;
    JournalAnswers[JA_CHECKED] = 1;
    return right;
}
