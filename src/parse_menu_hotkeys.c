/* parse_menu_hotkeys.c - module m21160 ($21160-$2121E) of the original
 * program.
 *
 * Menus of the ECL scripts: the text of a menu marks its hotkeys with '~'
 * before the letter.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char FmtAppendHotkey[];    /* $21218 "%s%c" */

#define HOTKEY_MARK  '~'

/*
 * ParseMenuHotkeys   [$21160]
 * Turns the upper-case letters of the menu text to lower case (digits
 * too move up by $20: the original adds $20 to both), removes every '~'
 * and collects the character after it into hotkeys; *count receives how
 * many there are.
 */
void ParseMenuHotkeys(uint8_t *text, uint8_t *hotkeys, int32_t count_ptr)
{
    uint8_t *count = (uint8_t *)count_ptr;
    uint8_t i;
    int8_t c;

    *hotkeys = '\0';
    *count = 0;
    for (i = 0; StrLength((int32_t)text) > i; i++) {
        c = (int8_t)text[i];
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            text[i] += 0x20;
        if (text[i] == HOTKEY_MARK) {
            DeleteChars(text, i + 1, 1);
            FormatTo((int32_t)hotkeys, (int32_t)FmtAppendHotkey, (int32_t)hotkeys, (int8_t)text[i]);
            (*count)++;
        }
    }
}
