/* print_ability_score.c - module m312d2 ($312D2-$3149A) of the original program.
 *
 * One ability score on the character sheet (row 9 + ability): the current
 * value, the exceptional strength 18/xx, and a mark when the current
 * value differs from the base one (an effect changed it).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtLeadingZero[];     /* $3148E "0%s" */
extern __far char ExcStrength100[];     /* $31492 "00": 18/00 */
extern __far char FmtParentheses[];     /* $31495 "(%s)" */
extern __far char MarkChanged[];        /* $3149A "*" (in the next module) */
extern __far char MarkUnchanged[];      /* $3149C " " */

#define ABILITY_ROW 9                   /* screen row of the first ability score */

/*
 * PrintAbilityScore   [$312d2]
 * highlight: in white (15) instead of the normal colour (10).
 */
void PrintAbilityScore(int16_t ability, int16_t highlight)
{
    int8_t ab = (int8_t)ability;
    uint8_t colour = (uint8_t)highlight ? COLOUR_WHITE : COLOUR_NORMAL;
    uint8_t column = 5;
    struct AbilityScore *score;
    struct Player *pl;
    char text[41];

    ClearTextArea(column, ab + ABILITY_ROW, 11, ab + ABILITY_ROW);
    if (CurrentPlayer->ability[ab].current < 10)
        column++;                       /* one digit: right-aligned */
    PrintAt(column, ab + ABILITY_ROW, colour, 0, ByteToText(CurrentPlayer->ability[ab].current));

    pl = CurrentPlayer;
    if (ab == AB_STR && pl->ability[AB_STR].current == 18 && pl->exc_strength > 0) {
        strcpy(text, ByteToText(CurrentPlayer->exc_strength));
        if (CurrentPlayer->exc_strength < 10)
            strcpy(text, FormatText(FmtLeadingZero, text));
        if (CurrentPlayer->exc_strength == 100)
            strcpy(text, ExcStrength100);
        PrintAt(7, ABILITY_ROW, colour, 0, FormatText(FmtParentheses, text));
    }

    pl = CurrentPlayer;
    score = &pl->ability[ab];
    if (score->current == score->base &&
        (ab != AB_STR || pl->exc_strength_base == pl->exc_strength))
        PrintAt(12, ab + ABILITY_ROW, colour, 0, MarkUnchanged);
    else
        PrintAt(12, ab + ABILITY_ROW, colour, 0, MarkChanged);
}
