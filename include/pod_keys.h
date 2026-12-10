/* pod_keys.h - key codes returned by the menus of the original program
 * (GetKey / WaitContinue / ChooseMenu): ASCII, plus $80 + n for the keys of
 * the numeric keypad used to move around. */
#ifndef POD_KEYS_H
#define POD_KEYS_H

#define KEY_BACKSPACE  0x08
#define KEY_RETURN     0x0d
#define KEY_SOUND      0x13           /* Ctrl-S: sound effects on/off */
#define KEY_MUSIC      0x14           /* Ctrl-T: music on/off */
#define KEY_ESC        0x1b
#define KEY_SPACE      0x20
#define KEY_BACKQUOTE  0x60           /* works as Esc */
#define ASCII_DEL      0x7f           /* from the console; GetKey gives KEY_DEL */
#define KEY_CTRL(c)    ((c) & 0x1f)   /* the code of Ctrl + letter */

#define KEYPAD(n)      (0x80 + (n))
#define KEY_NEXT2      KEYPAD(5)      /* also the next party member */
#define KEY_PREV2      KEYPAD(8)      /* also the previous party member */

/* GetKey: the cursor keys and the remapped numeric keypad give $100 + n,
 * n going clockwise from up-right (1) to up (8); the menus turn them into
 * KEYPAD(n) (WaitMenuChoice) */
#define KEY_CENTRE     0x100    /* keypad 5 */
#define KEY_UP_RIGHT   0x101    /* keypad 9 */
#define KEY_RIGHT      0x102    /* cursor right, keypad 6 */
#define KEY_DOWN_RIGHT 0x103    /* keypad 3 */
#define KEY_DOWN       0x104    /* cursor down, keypad 2 */
#define KEY_DOWN_LEFT  0x105    /* keypad 1 */
#define KEY_LEFT       0x106    /* cursor left, keypad 4 */
#define KEY_UP_LEFT    0x107    /* keypad 7 */
#define KEY_UP         0x108    /* cursor up, keypad 8 */
#define KEY_PAD_0      0x109    /* keypad 0 */
#define KEY_DEL        0x10a
#define KEY_FUNCTION   0x110    /* + n: function key F(n+1) */

/* menu keys that move to the next / previous entry of a list */
#define KEY_NEXT1      KEYPAD(4)        /* down */
#define KEY_PREV1      KEYPAD(7)        /* up-left */

#endif
