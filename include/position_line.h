/* position_line.h - module m2aad2 ($2AAD2-$2AEF2): caster level, screen
 * redraw, position line.
 * Hand-written interface of src/position_line.c. */
#ifndef POD_POSITION_LINE_H
#define POD_POSITION_LINE_H

/* name of a facing (DirectionNames, $71BFA) */
struct DirectionName {
    char text[3];                       /* abbreviation, NUL-terminated */
};

int16_t SpellCasterLevel(int16_t spell, int16_t cap);
void RedrawScreen(void);
void ShowPositionLine(void);

#endif
