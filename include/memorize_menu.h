/* memorize_menu.h - module m107a4 ($107A4-$10B10): the memorize menu of
 * the camp and the rest time it needs.
 * Hand-written interface of src/memorize_menu.c. */
#ifndef POD_MEMORIZE_MENU_H
#define POD_MEMORIZE_MENU_H

void ComputeRestTime(uint8_t *result);
void SortMemorizedSpells(void);
void MemorizeMenu(void);

#endif
