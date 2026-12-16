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
 * many there are.  The character after a '~' is skipped by the loop, so
 * the hotkeys keep their case.
 */
void ParseMenuHotkeys(char *text, char *hotkeys, uint8_t *count)
{
    uint8_t i;
    int8_t c;

    *hotkeys = '\0';
    *count = 0;
    for (i = 0; StrLength(text) > i; i++) {
        c = (int8_t)text[i];
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            text[i] += 0x20;
        if (text[i] == HOTKEY_MARK) {
            DeleteChars(text, i + 1, 1);
            FormatTo(hotkeys, FmtAppendHotkey, hotkeys, (int8_t)text[i]);
            (*count)++;
        }
    }
}
