/* console_input.h - module m59B56 ($59B56-$5A2DA): mouse clicks and
 * pointer, keyboard through console.device.  Hand-written interface of
 * src/console_input.c. */
#ifndef POD_CONSOLE_INPUT_H
#define POD_CONSOLE_INPUT_H

/* the characters of a raw key in a keymap: chars[3] unshifted, [2] shifted */
struct PodKeyMapEntry {
    uint8_t chars[4];
};

struct PodKeyMap {                      /* struct KeyMap */
    uint8_t *lo_types;
    struct PodKeyMapEntry *lo_map;      /* $04 one entry per raw key */
    uint8_t *lo_capsable;
    uint8_t *lo_repeatable;
    uint8_t *hi_types;
    uint32_t *hi_map;
    uint8_t *hi_capsable;
    uint8_t *hi_repeatable;
};

/* sprite data of the pointer (PointerImage, BlankPointerData) */
struct PointerSprite {
    uint16_t control[2];                /* sprite position/control words (left 0) */
    uint16_t lines[16][2];              /* the two planes of each line */
    uint16_t end[4];                    /* end of the sprite data (left 0) */
};
#define POINTER_SPRITE_SIZE 0x4c        /* bytes of a pointer sprite (chip memory) */

/* GetMouseClick / InputMouseClick: the buttons looked at.  The mouse
 * positions are screen pixels, the row (y) first, then the column (x). */
#define MOUSE_LEFT       1
#define MOUSE_RIGHT      2
#define MOUSE_ANY        7

void StartInput(void);

void CloseInput(void);
void HidePointer(void);
void HidePointerAlias(void);
void ShowPointer(void);
void ClearMouseClicks(void);
int16_t GetMouseClick(int16_t buttons, int16_t *y, int16_t *x);
int8_t GetMouseRelease(int16_t *y, int16_t *x);
void GetMousePos(int16_t *y, int16_t *x);
int16_t MouseButtonHeld(void);
int8_t MouseClickPending(void);
void SetPointerImage(struct PointerPicture *image);
void ConsoleQueueRead(struct PodIOStdReq *req);
int8_t KeyPressed(void);
int16_t GetKey(void);
int16_t IsShiftHeld(void);
void OpenConsole(void);

#endif
