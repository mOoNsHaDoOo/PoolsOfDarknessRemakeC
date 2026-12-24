/* menu_choice.h - module m38cec ($38CEC-$39E18): waiting for the answer to
 * a menu (plain, map, combat, aim, member, modify screen, list menus).
 * Hand-written interface of src/menu_choice.c.  The menu functions take
 * the prompt, the text of the words with their hot keys, a byte "all
 * keys" (its address is passed on) and the picture to animate. */
#ifndef POD_MENU_CHOICE_H
#define POD_MENU_CHOICE_H

#include "pod_shared.h"

/* answers of the two-entry menus (select or ok, then exit) */
#define ENTRY_SELECT     0      /* the first entry: select, ok */
#define ENTRY_EXIT       1      /* exit */
#define NO_CHOICE        0xff   /* no answer chosen */

/* MenuMode: which menu is waiting (SetMenuMode, set by the menu functions) */
#define MENU_MODE_EXPLORE     1
#define MENU_MODE_PLAIN       2
#define MENU_MODE_MAP         4     /* overland or combat map (a combatant moving): direction
                                       areas */
#define MENU_MODE_AIM         5     /* aiming / targeting on the combat map */
#define MENU_MODE_CHOOSE_CHAR 7     /* choosing a member (ChosenPlayer) */
#define MENU_MODE_UNUSED_8    8     /* never set (the modify menu sets 10) */
#define MENU_MODE_PARTY       9     /* the party menu */
#define MENU_MODE_MODIFY      10
#define MENU_MODE_STILL       11    /* combat menu of a combatant that cannot move any more */
#define MENU_MODE_TREASURE    12
#define MENU_MODE_PARTY_ORDER 13

/* The two bytes of a word (high first): the menu functions pass on the
 * address of the low byte of their "all keys" argument. */
#ifdef POD_HOST
struct WordBytes {                      /* (host: little-endian, the low byte first) */
    uint8_t low;
    uint8_t high;
};
#else
struct WordBytes {
    uint8_t high;
    uint8_t low;
};
#endif
union WordOrBytes {                   /* a word variable seen as its bytes */
    int16_t word;
    struct WordBytes bytes;
};


int16_t WaitMenuEvent(int16_t pic_id);
int8_t WaitMenuChoice(int16_t pic_id, char **words);
void SetMenuMode(int16_t mode);
int8_t ModifyMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id);
int32_t CombatMenuSpaceKey(int16_t gadget, int16_t key);
int8_t CombatMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id,
                        int16_t cell_y, int16_t cell_x);
int8_t TargetMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id);
int8_t ChooseCharMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id);
int8_t WaitContinue(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id);
int8_t ExploreMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id);
int8_t OverlandMenuChoice(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id,
                          int16_t square_y, int16_t square_x);
int8_t ChooseMenu(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id);
TextLine *ListMenuGetEntry(int16_t index, uint8_t *header);
int32_t ListMenuRefresh(void);
/* ListMenu also shows lists of items (ShopBuyMenu, TakeItemsMenu,
 * ItemsMenu): a struct Item starts like a struct TextLine, the name
 * as the text (its last byte, $29, is read as the header flag)
 * and the next one at $2A, so the callers cast the Item pointers. */
int8_t ListMenu(char *prompt, char *hotkeys, int16_t left, int16_t top, int16_t right,
                int16_t bottom, TextLine *list, int16_t unused_8, int16_t unused_9, uint8_t *redraw,
                int16_t *position, TextLine **chosen);
void SelectModifyField(int16_t field);

#endif
