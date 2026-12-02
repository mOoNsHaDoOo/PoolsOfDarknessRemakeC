/* menu_choice.h - module m38cec ($38CEC-$39E18): waiting for the answer to
 * a menu (plain, map, combat, aim, member, modify screen, list menus).
 * Hand-written interface of src/menu_choice.c.  The menu functions take
 * the prompt, the text of the words with their hot keys, a byte "all
 * keys" (its address is passed on) and the picture to animate. */
#ifndef POD_MENU_CHOICE_H
#define POD_MENU_CHOICE_H

#include "pod_shared.h"

/* The two bytes of a word (high first): the menu functions pass on the
 * address of the low byte of their "all keys" argument. */
struct WordBytes {
    uint8_t high;
    uint8_t low;
};
union WordOrBytes {                   /* a word variable seen as its bytes */
    int16_t word;
    struct WordBytes bytes;
};


int16_t WaitMenuEvent(int16_t pic_id);
int8_t WaitMenuChoice(int16_t pic_id, uint8_t *words);
void SetMenuMode(int16_t mode);
int8_t ModifyMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id);
int32_t CombatMenuSpaceKey(int16_t gadget, int16_t key);
int8_t CombatMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id, int16_t cell_x, int16_t cell_y);
int8_t TargetMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id);
int8_t ChooseCharMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id);
int8_t WaitContinue(int32_t prompt, uint8_t *hotkeys, int16_t all_keys, int16_t pic_id);
int8_t ExploreMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id);
int8_t OverlandMenuChoice(int32_t prompt, int32_t hotkeys, int16_t all_keys, int16_t pic_id, int16_t square_x, int16_t square_y);
int8_t ChooseMenu(int32_t prompt, uint8_t *hotkeys, int16_t all_keys, int16_t pic_id);
int32_t ListMenuGetEntry(int16_t index, uint8_t *header);
int32_t ListMenuRefresh(void);
int8_t ListMenu(int32_t prompt, int32_t hotkeys, int16_t left, int16_t top, int16_t right, int16_t bottom,
              Player *list, int16_t unused_8, int16_t unused_9, uint8_t *redraw, uint8_t *position,
              uint8_t *chosen);
void SelectModifyField(int16_t field);

#endif
