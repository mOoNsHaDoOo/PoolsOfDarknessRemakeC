/* ecl_menus.h - module m2e420 ($2E420-$2ED08): ECL commands APPROACH,
 * PICTURE, INPUT NUMBER, INPUT STRING, PRINT, RETURN, COMPARE AND, the IF
 * commands, NEW ECL, LOAD FILES, AND/OR, GETTABLE, SAVETABLE and the menus.
 * Hand-written interface of src/ecl_menus.c. */
#ifndef POD_ECL_MENUS_H
#define POD_ECL_MENUS_H

void EclApproach(void);
void ShowEventPicture(int16_t picture);
void EclPicture(void);
void EclInputNumber(void);
void EclInputString(void);
void EclPrint(void);
void EclReturn(void);
void EclCompareAnd(void);
void EclIf(void);
void EclNewEcl(void);
void EclLoadFiles(void);
void EclAndOr(void);
void EclGetTable(void);
void EclSaveTable(void);
void EclVerticalMenu(void);
void EclHorizontalMenu(int16_t show_prompt);

#endif
