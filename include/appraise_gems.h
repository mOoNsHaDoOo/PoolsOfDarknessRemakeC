/* appraise_gems.h - module m3c0d2 ($3C0D2-$3C81C): what the treasure
 * holds, appraising gems and jewelry.
 * Hand-written interface of src/appraise_gems.c. */
#ifndef POD_APPRAISE_GEMS_H
#define POD_APPRAISE_GEMS_H

void TreasureAvailable(uint8_t *money, uint8_t *items);
void AppraiseGems(uint8_t *acted);    /* assembler (see the .c file) */

#endif
