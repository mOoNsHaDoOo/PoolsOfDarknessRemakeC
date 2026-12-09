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
#define KEY_CTRL(c)    ((c) & 0x1f)   /* the code of Ctrl + letter */

#define KEYPAD(n)      (0x80 + (n))
#define KEY_NEXT2      KEYPAD(5)      /* also the next party member */
#define KEY_PREV2      KEYPAD(8)      /* also the previous party member */

#endif
