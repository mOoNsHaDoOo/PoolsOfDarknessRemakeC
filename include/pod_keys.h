/* pod_keys.h - key codes returned by the menus of the original program
 * (GetKey / WaitContinue / ChooseMenu): ASCII, plus $80 + n for the keys of
 * the numeric keypad used to move around. */
#ifndef POD_KEYS_H
#define POD_KEYS_H

#define KEY_ESC        0x1b
#define KEYPAD(n)      (0x80 + (n))

#endif
