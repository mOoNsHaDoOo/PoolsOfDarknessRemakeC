/* console_input.c - module m59b56 ($59B56-$5A2DA) of the original program.
 *
 * Input: mouse clicks as recorded by the input handler (slider.c), the
 * mouse pointer of the two game windows, and the keyboard read through
 * console.device (one request per window, the keypad remapped to give the
 * eight directions).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_amiga.h"
#include "pod_keys.h"

/* the mouse state (LeftClickTaken, LeftDownY, ...) is declared in
 * pod_vars.h and kept by MouseButtonEvent (see slider.c) */

/* the pointer */
extern int16_t PointerXOffset;             /* $75774 */
extern int16_t PointerYOffset;             /* $75772 */
extern uint16_t DefaultPointer[32];             /* $73F64 the arrow pointer (16 lines, 2 planes) */

/* input.device */
#define IND_REMHANDLER         10

/* console.device */
extern uint8_t ConsoleCharWin1;              /* $75744 character read by ConsoleRequestWin1 */
extern uint8_t ConsoleCharWin0;              /* $75745 character read by ConsoleRequestWin0 */
extern uint8_t LastKeyChar;               /* $75743 */
extern uint8_t KeyAvailable;              /* $75742 LastKeyChar not read yet */
extern uint8_t SavedKeypadChars[10];             /* $75734 the keypad characters it replaced */
extern int8_t KeypadRawKeys[10];              /* $73FA4 raw key codes of the keypad 0..9 */

/* one copy of each string for each console */
extern __far char StrConsoleDeviceWin1[];   /* $5A2B6 "console.device" */
extern __far char StrCursorOffWin1[];       /* $5A2C5 cursor off */
extern __far char StrConsoleDeviceWin0[];   /* $5A2CA "console.device" */
extern __far char StrCursorOffWin0[];       /* $5A2D9 cursor off */

#define CD_ASKKEYMAP            9
#define CD_SETKEYMAP           10
#define WINDOW_SIZE          0x88       /* sizeof(struct Window): io_Length of the console */

#define CSI             0x9b

#define SET_POINTER(window, image, h, w) \
    SetPointer(window, image, h, w, PointerXOffset, PointerYOffset)

/*
 * StartInput   [$59b56]
 * Opens the input (input.device and the input handler) unless it is
 * already open.
 */
void StartInput(void)
{
    if (!InputOpen)
        OpenInput();
}

/*
 * CloseInput   [$59b62]
 * Removes the input handler, closes input.device and frees the two
 * pointer sprites.
 */
void CloseInput(void)
{
    InputRequest->command = IND_REMHANDLER;
    InputRequest->data = &InputInterrupt;
    DoIO(InputRequest);
    CloseDevice(InputRequest);
    DeletePort(InputRequest->reply_port);
    DeleteStdIO(InputRequest);
    FreeMem(BlankPointerData, POINTER_SPRITE_SIZE);
    FreeMem(PointerImage, POINTER_SPRITE_SIZE);
    InputOpen = 0;
}

/*
 * HidePointer   [$59bca]
 * Calls nest with ShowPointer: the blank pointer at the first.
 */
void HidePointer(void)
{
    if (--PointerShowCount == 0) {
        SetPointer(ScreenWindow0, BlankPointerData, 1, 1, 0, 0);
        SetPointer(ScreenWindow1, BlankPointerData, 1, 1, 0, 0);
    }
}

/*
 * HidePointerAlias   [$59c0a]
 * Another entry of HidePointer.
 * Never called by the game (docs/UNUSED.md).
 */
void HidePointerAlias(void)
{
    HidePointer();
}

/*
 * ShowPointer   [$59c0e]
 * Undoes one HidePointer: when the count of the nested calls comes back to
 * 1 the game's pointer (16 x 16) is set in both windows.
 */
void ShowPointer(void)
{
    if (++PointerShowCount == 1) {
        SET_POINTER(ScreenWindow0, PointerImage, 16, 16);
        SET_POINTER(ScreenWindow1, PointerImage, 16, 16);
    }
}

/*
 * ClearMouseClicks   [$59c64]
 * Marks the last clicks of both buttons as read.
 * Never called by the game (docs/UNUSED.md).
 */
void ClearMouseClicks(void)
{
    RightClickTaken = 1;
    LeftClickTaken = 1;
}

/*
 * GetMouseClick   [$59c72]
 * A click not read yet of one of the buttons (1 left, 2 right): returns
 * the button and where it was pressed, 0 and the pointer position if
 * none.  The release of that click is made available to GetMouseRelease
 * now, or by the input handler when it comes.
 */
int16_t GetMouseClick(int16_t buttons, int16_t *y, int16_t *x)
{
    InputPollNop();
    if ((buttons & MOUSE_LEFT) && !LeftClickTaken) {
        if (LeftButtonUp) {
            LeftReleaseY = LeftUpY;
            LeftReleaseX = LeftUpX;
            LeftReleaseTaken = 0;
        } else {
            LeftReleaseTaken = 1;
        }
        *y = LeftDownY;
        *x = LeftDownX;
        LeftClickTaken = 1;
        LastClickRight = 0;
        return 1;
    }
    if ((buttons & MOUSE_RIGHT) && !RightClickTaken) {
        if (RightButtonUp) {
            RightReleaseY = RightUpY;
            RightReleaseX = RightUpX;
            RightReleaseTaken = 0;
        } else {
            RightReleaseTaken = 1;
        }
        *y = RightDownY;
        *x = RightDownX;
        RightClickTaken = 1;
        LastClickRight = 1;
        return 2;
    }
    GetMousePos(y, x);
    return 0;
}

/*
 * GetMouseRelease   [$59d18]
 * Has the button of the last click been released?  Then where (and 1),
 * else the pointer position (and 0).
 */
int8_t GetMouseRelease(int16_t *y, int16_t *x)
{
    InputPollNop();
    if (!LastClickRight && !LeftReleaseTaken) {
        *y = LeftReleaseY;
        *x = LeftReleaseX;
        LeftReleaseTaken = 1;
        return 1;
    }
    if (LastClickRight && !RightReleaseTaken) {
        *y = RightReleaseY;
        *x = RightReleaseX;
        RightReleaseTaken = 1;
        return 1;
    }
    GetMousePos(y, x);
    return 0;
}

/*
 * GetMousePos   [$59d74]
 * The pointer position (y, x: pixel row and column), as last recorded by
 * the input handler.
 */
void GetMousePos(int16_t *y, int16_t *x)
{
    InputPollNop();
    *x = MouseX;
    *y = MouseY;
}

/*
 * MouseButtonHeld   [$59d8a]
 * True while one of the mouse buttons is down.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t MouseButtonHeld(void)
{
    return (int8_t)(!LeftButtonUp || !RightButtonUp);
}

/*
 * MouseClickPending   [$59da0]
 * True when a click of either button has not been read yet.
 */
int8_t MouseClickPending(void)
{
    return (int8_t)(!LeftClickTaken || !RightClickTaken);
}

/*
 * SetPointerImage   [$59db6]
 * Sets the pointer from a picture (0: the arrow): the hot spot in its
 * first two bytes, the two planes of the 16 lines at $104 and $144.  Not
 * changed if it is the same; the test is wrong (sic): it compares 16 of
 * the 32 words and gives up the update only when the first difference is
 * in the last of them.
 */
void SetPointerImage(struct PointerPicture *image)
{
    uint16_t buffer[16][2];
    uint16_t *lines, *new_word, *old_word;
    int16_t x_offset, y_offset;
    int16_t i;

    if (image != NULL) {
        y_offset = -image->hot_y;
        x_offset = -image->hot_x;
        for (i = 0; i < 16; i++) {
            buffer[i][0] = image->planes[0][i];
            buffer[i][1] = image->planes[1][i];
        }
        lines = &buffer[0][0];
    } else {
        lines = DefaultPointer;
        x_offset = y_offset = 0;
    }
    if (y_offset == PointerYOffset && x_offset == PointerXOffset) {
        new_word = lines;
        old_word = &PointerImage->lines[0][0];
        i = 16;
        while (--i >= 0 && *new_word++ == *old_word++)
            ;
        if (i == 0)
            return;
    }
    PointerYOffset = y_offset;
    PointerXOffset = x_offset;
    MoveMem(lines, PointerImage->lines, sizeof(PointerImage->lines));
    if (PointerShowCount > 0) {
        SET_POINTER(ScreenWindow0, PointerImage, 16, 16);
        SET_POINTER(ScreenWindow1, PointerImage, 16, 16);
    }
}

/*
 * ConsoleQueueRead   [$59ebe]
 * Starts the read of one character.
 */
void ConsoleQueueRead(struct PodIOStdReq *req)
{

    req->command = CMD_READ;
    if (req == ConsoleRequestWin0)
        req->data = &ConsoleCharWin0;
    else
        req->data = &ConsoleCharWin1;
    req->io_length = 1;
    SendIO(req);
}

/*
 * KeyPressed   [$59efc]
 * Is a key waiting?  Takes a character read by either console (into
 * LastKeyChar) and starts the next read.
 */
int8_t KeyPressed(void)
{
    InputPollNop();
    if (KeyAvailable)
        return 1;
    if (GetMsg(ConsoleRequestWin1->reply_port)) {
        LastKeyChar = ConsoleCharWin1;
        KeyAvailable = 1;
        ConsoleQueueRead(ConsoleRequestWin1);
        return 1;
    }
    if (GetMsg(ConsoleRequestWin0->reply_port)) {
        LastKeyChar = ConsoleCharWin0;
        KeyAvailable = 1;
        ConsoleQueueRead(ConsoleRequestWin0);
        return 1;
    }
    return 0;
}

/*
 * GetKey   [$59f68]
 * Waits for a key: ASCII, or KEY_ codes for the cursor keys (CSI
 * sequences), the remapped keypad, Del and the function keys.
 */
int16_t GetKey(void)
{
    int16_t key;

    while (!KeyPressed())
        Wait(-1);
    key = (int8_t)LastKeyChar & 0xff;
    KeyAvailable = 0;
    switch (key) {
    case ASCII_DEL:
        return KEY_DEL;
    case CSI:
        key = GetKey();
        switch (key) {
        case ' ':                       /* shifted cursor keys */
            key = GetKey();
            switch (key) {
            case '@':
                return KEY_RIGHT;
            case 'A':
                return KEY_LEFT;
            }
            break;
        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
            /* function key: skip the rest of the sequence */
            key += KEY_FUNCTION - '0';
            while (KeyPressed() && GetKey() != '~')
                ;
            break;
        case 'A':
            return KEY_UP;
        case 'B':
            return KEY_DOWN;
        case 'C':
            return KEY_RIGHT;
        case 'D':
            return KEY_LEFT;
        case 'S':                       /* shift down */
            return KEY_DOWN;
        case 'T':                       /* shift up */
            return KEY_UP;
        default:
            return 0;
        }
        break;
    default:
        /* the keypad gives the digits with the high bit set */
        if ((key & 0x80) && IsDigitChar(key & 0x7f)) {
            switch ((key & 0x7f) - '0') {
            case 0: return KEY_PAD_0;
            case 1: return KEY_DOWN_LEFT;
            case 2: return KEY_DOWN;
            case 3: return KEY_DOWN_RIGHT;
            case 4: return KEY_LEFT;
            case 5: return KEY_CENTRE;
            case 6: return KEY_RIGHT;
            case 7: return KEY_UP_LEFT;
            case 8: return KEY_UP;
            case 9: return KEY_UP_RIGHT;
            }
        }
        break;
    }
    return key;
}

/*
 * IsShiftHeld   [$5a10c]
 * True while a shift key is held (as seen by the input handler).
 * Never called by the game (docs/UNUSED.md).
 */
int16_t IsShiftHeld(void)
{
    return (int8_t)ShiftHeld;
}

/*
 * OpenConsole   [$5a114]
 * Opens console.device on both windows (cursor hidden), gives the keypad
 * keys the characters '0'..'9' with the high bit set, starts the reads and
 * throws away the keys already typed.
 */
void OpenConsole(void)
{
    struct PodKeyMap keymap;
    void *port;
    struct PodKeyMapEntry *entry;
    int16_t i;

    port = CreatePort(NULL, 0);
    ConsoleRequestWin1 = CreateStdIO(port);
    ConsoleRequestWin1->data = ScreenWindow1;
    ConsoleRequestWin1->io_length = WINDOW_SIZE;
    OpenDevice(StrConsoleDeviceWin1, 0, ConsoleRequestWin1, 0);
    ConsoleWrite(ConsoleRequestWin1, StrCursorOffWin1, 4);
    ConsoleRequestWin1->command = CD_ASKKEYMAP;
    ConsoleRequestWin1->data = &keymap;
    ConsoleRequestWin1->io_length = sizeof(keymap);
    DoIO(ConsoleRequestWin1);
    KeypadKeyMap = AllocMem(0x100, MEMF_PUBLIC_CHIP_CLEAR);
    MoveMem(keymap.lo_map, KeypadKeyMap, 0x100);
    for (i = 0; i <= 9; i++) {
        /* the unshifted and shifted characters of keypad key i */
        entry = &KeypadKeyMap[KeypadRawKeys[i]];
        SavedKeypadChars[i] = entry->chars[3];
        entry->chars[3] = entry->chars[2] = 0xb0 + i;
    }
    keymap.lo_map = KeypadKeyMap;
    ConsoleRequestWin1->command = CD_SETKEYMAP;
    DoIO(ConsoleRequestWin1);
    ConsoleQueueRead(ConsoleRequestWin1);

    port = CreatePort(NULL, 0);
    ConsoleRequestWin0 = CreateStdIO(port);
    ConsoleRequestWin0->data = ScreenWindow0;
    ConsoleRequestWin0->io_length = WINDOW_SIZE;
    OpenDevice(StrConsoleDeviceWin0, 0, ConsoleRequestWin0, 0);
    ConsoleWrite(ConsoleRequestWin0, StrCursorOffWin0, 4);
    ConsoleRequestWin0->command = CD_SETKEYMAP;
    ConsoleRequestWin0->data = &keymap;
    ConsoleRequestWin0->io_length = sizeof(keymap);
    DoIO(ConsoleRequestWin0);
    ConsoleQueueRead(ConsoleRequestWin0);

    while (KeyPressed())
        GetKey();
}
