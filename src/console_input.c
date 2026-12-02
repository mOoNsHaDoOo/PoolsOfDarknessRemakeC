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

/* mouse state kept by MouseButtonEvent (see slider.c) */
extern int16_t MouseX;                     /* $757A0 */
extern int16_t MouseY;                     /* $7579E */
extern int16_t LeftDownX, LeftDownY;       /* $7579A/C where the left button went down */
extern int16_t LeftUpX, LeftUpY;       /* $75792/4 where it came up */
extern int16_t RightDownX, RightDownY;       /* $75796/8 where the right button went down */
extern int16_t RightUpX, RightUpY;       /* $7578A/C where it came up */
extern int16_t LeftReleaseX, LeftReleaseY; /* $7578E/90 release of the click being read */
extern int16_t RightReleaseX, RightReleaseY;   /* $75786/8 */
extern uint8_t LeftClickTaken;            /* $75784 no left click pending */
extern uint8_t RightClickTaken;           /* $75783 */
extern uint8_t LeftButtonUp;              /* $75782 */
extern uint8_t RightButtonUp;             /* $75781 */
extern uint8_t LeftReleaseTaken;          /* $75780 release not come yet, or read */
extern uint8_t RightReleaseTaken;         /* $7577F */
extern uint8_t LastClickRight;            /* $75785 the click being read is a right one */
extern uint8_t ShiftHeld;                 /* $7577E */

/* the pointer */
extern struct PointerSprite *PointerImage;      /* $7577A */
extern struct PointerSprite *BlankPointerData;  /* $75776 an empty sprite */
extern int16_t PointerXOffset;             /* $75774 */
extern int16_t PointerYOffset;             /* $75772 */
extern int16_t PointerShowCount;           /* $77F8E shown when > 0 */
extern int32_t ScreenWindow0;              /* $77F36 */
extern int32_t ScreenWindow1;              /* $77F3E */
extern uint16_t DefaultPointer[32];             /* $73F64 the arrow pointer (16 lines, 2 planes) */

/* input.device */
extern struct PodIOStdReq *InputRequest;    /* $75764 */
extern uint8_t InputOpen;                 /* $73F62 */
extern struct PodInterrupt InputInterrupt;  /* $7574E the input handler */
#define IND_REMHANDLER         10
#define POINTER_SPRITE_SIZE  0x4c       /* bytes of a pointer sprite (chip memory) */

/* console.device */
extern struct PodIOStdReq *ConsoleRequest1;   /* $7574A reads the keys of window 1 */
extern struct PodIOStdReq *ConsoleRequest2;   /* $75746 reads the keys of window 0 */
extern uint8_t ConsoleChar1;                 /* $75744 character read by the first */
extern uint8_t ConsoleChar2;                 /* $75745 character read by the second */
extern uint8_t LastKeyChar;               /* $75743 */
extern uint8_t KeyAvailable;              /* $75742 LastKeyChar not read yet */
extern struct PodKeyMapEntry *KeypadKeyMap; /* $7573E the keymap changed for the keypad */
extern uint8_t SavedKeypadChars[10];             /* $75734 the keypad characters it replaced */
extern int8_t KeypadRawKeys[10];              /* $73FA4 raw key codes of the keypad 0..9 */

extern __far char StrConsoleDevice[];   /* $5A2B6 */
extern __far char StrCursorOff[];       /* $5A2C5 */
extern __far char StrConsoleDevice2[];  /* $5A2CA */
extern __far char StrCursorOff2[];      /* $5A2D9 */

#define CMD_READ                2
#define CD_ASKKEYMAP            9
#define CD_SETKEYMAP           10
#define WINDOW_SIZE          0x88       /* sizeof(struct Window): io_Length of the console */
#define MEMF_PUBLIC_CHIP_CLEAR  0x10003

/* the key codes GetKey returns besides ASCII */
#define KEY_UP          0x100
#define KEY_UP_RIGHT    0x101
#define KEY_RIGHT       0x102
#define KEY_DOWN_RIGHT  0x103
#define KEY_DOWN        0x104
#define KEY_DOWN_LEFT   0x105
#define KEY_LEFT        0x106
#define KEY_UP_LEFT     0x107
#define KEY_HOME        0x108           /* also cursor up */
#define KEY_CENTRE      0x109
#define KEY_DEL         0x10a
#define KEY_FUNCTION    0x110           /* + n: function key F(n+1) */

#define CSI             0x9b
#define DEL             0x7f

#define SET_POINTER(window, image, h, w) \
    SetPointer(window, (int32_t)(image), h, w, PointerXOffset, PointerYOffset)

/*
 * StartInput   [$59b56]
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
    DoIO((int32_t)InputRequest);
    CloseDevice((int32_t)InputRequest);
    DeletePort(InputRequest->reply_port);
    DeleteStdIO(InputRequest);
    FreeMem((int32_t)BlankPointerData, POINTER_SPRITE_SIZE);
    FreeMem((int32_t)PointerImage, POINTER_SPRITE_SIZE);
    InputOpen = 0;
}

/*
 * HidePointer   [$59bca]
 * Calls nest with ShowPointer: the blank pointer at the first.
 */
void HidePointer(void)
{
    if (--PointerShowCount == 0) {
        SetPointer(ScreenWindow0, (int32_t)BlankPointerData, 1, 1, 0, 0);
        SetPointer(ScreenWindow1, (int32_t)BlankPointerData, 1, 1, 0, 0);
    }
}

/*
 * HidePointerAlias   [$59c0a]
 */
void HidePointerAlias(void)
{
    HidePointer();
}

/*
 * ShowPointer   [$59c0e]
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
int16_t GetMouseClick(int16_t buttons, uint8_t *x, uint8_t *y)
{
    InputPollNop();
    if ((buttons & 1) && !LeftClickTaken) {
        if (LeftButtonUp) {
            LeftReleaseX = LeftUpX;
            LeftReleaseY = LeftUpY;
            LeftReleaseTaken = 0;
        } else {
            LeftReleaseTaken = 1;
        }
        *(int16_t *)x = LeftDownX;
        *(int16_t *)y = LeftDownY;
        LeftClickTaken = 1;
        LastClickRight = 0;
        return 1;
    }
    if ((buttons & 2) && !RightClickTaken) {
        if (RightButtonUp) {
            RightReleaseX = RightUpX;
            RightReleaseY = RightUpY;
            RightReleaseTaken = 0;
        } else {
            RightReleaseTaken = 1;
        }
        *(int16_t *)x = RightDownX;
        *(int16_t *)y = RightDownY;
        RightClickTaken = 1;
        LastClickRight = 1;
        return 2;
    }
    GetMousePos(x, y);
    return 0;
}

/*
 * GetMouseRelease   [$59d18]
 * Has the button of the last click been released?  Then where (and 1),
 * else the pointer position (and 0).
 */
int8_t GetMouseRelease(uint8_t *x, uint8_t *y)
{
    InputPollNop();
    if (!LastClickRight && !LeftReleaseTaken) {
        *(int16_t *)x = LeftReleaseX;
        *(int16_t *)y = LeftReleaseY;
        LeftReleaseTaken = 1;
        return 1;
    }
    if (LastClickRight && !RightReleaseTaken) {
        *(int16_t *)x = RightReleaseX;
        *(int16_t *)y = RightReleaseY;
        RightReleaseTaken = 1;
        return 1;
    }
    GetMousePos(x, y);
    return 0;
}

/*
 * GetMousePos   [$59d74]
 */
void GetMousePos(uint8_t *x, uint8_t *y)
{
    InputPollNop();
    *(int16_t *)y = MouseY;
    *(int16_t *)x = MouseX;
}

/*
 * MouseButtonHeld   [$59d8a]
 */
int16_t MouseButtonHeld(void)
{
    return (int8_t)(!LeftButtonUp || !RightButtonUp);
}

/*
 * MouseClickPending   [$59da0]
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
    uint16_t *data, *a, *b;
    int16_t x_offset, y_offset;
    int16_t i;

    if (image != NULL) {
        y_offset = -image->hot_y;
        x_offset = -image->hot_x;
        for (i = 0; i < 16; i++) {
            buffer[i][0] = image->plane0[i];
            buffer[i][1] = image->plane1[i];
        }
        data = &buffer[0][0];
    } else {
        data = DefaultPointer;
        x_offset = y_offset = 0;
    }
    if (y_offset == PointerYOffset && x_offset == PointerXOffset) {
        a = data;
        b = &PointerImage->lines[0][0];
        i = 16;
        while (--i >= 0 && *a++ == *b++)
            ;
        if (i == 0)
            return;
    }
    PointerYOffset = y_offset;
    PointerXOffset = x_offset;
    MoveMem((uint8_t *)data, (uint8_t *)PointerImage->lines, sizeof(PointerImage->lines));
    if (PointerShowCount > 0) {
        SET_POINTER(ScreenWindow0, PointerImage, 16, 16);
        SET_POINTER(ScreenWindow1, PointerImage, 16, 16);
    }
}

/*
 * ConsoleQueueRead   [$59ebe]
 * Starts the read of one character.
 */
void ConsoleQueueRead(uint8_t *request)
{
    struct PodIOStdReq *req = (struct PodIOStdReq *)request;

    req->command = CMD_READ;
    if (req == ConsoleRequest2)
        req->data = &ConsoleChar2;
    else
        req->data = &ConsoleChar1;
    req->io_length = 1;
    SendIO((int32_t)req);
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
    if (GetMsg((int32_t)ConsoleRequest1->reply_port)) {
        LastKeyChar = ConsoleChar1;
        KeyAvailable = 1;
        ConsoleQueueRead((uint8_t *)ConsoleRequest1);
        return 1;
    }
    if (GetMsg((int32_t)ConsoleRequest2->reply_port)) {
        LastKeyChar = ConsoleChar2;
        KeyAvailable = 1;
        ConsoleQueueRead((uint8_t *)ConsoleRequest2);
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
    case DEL:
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
            return KEY_HOME;
        case 'B':
            return KEY_DOWN;
        case 'C':
            return KEY_RIGHT;
        case 'D':
            return KEY_LEFT;
        case 'S':                       /* shift down */
            return KEY_DOWN;
        case 'T':                       /* shift up */
            return KEY_HOME;
        default:
            return 0;
        }
        break;
    default:
        /* the keypad gives the digits with the high bit set */
        if ((key & 0x80) && IsDigitChar(key & 0x7f)) {
            switch ((key & 0x7f) - '0') {
            case 0: return KEY_CENTRE;
            case 1: return KEY_DOWN_LEFT;
            case 2: return KEY_DOWN;
            case 3: return KEY_DOWN_RIGHT;
            case 4: return KEY_LEFT;
            case 5: return KEY_UP;
            case 6: return KEY_RIGHT;
            case 7: return KEY_UP_LEFT;
            case 8: return KEY_HOME;
            case 9: return KEY_UP_RIGHT;
            }
        }
        break;
    }
    return key;
}

/*
 * IsShiftHeld   [$5a10c]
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
    ConsoleRequest1 = CreateStdIO(port);
    ConsoleRequest1->data = (void *)ScreenWindow1;
    ConsoleRequest1->io_length = WINDOW_SIZE;
    OpenDevice((int32_t)StrConsoleDevice, 0, (int32_t)ConsoleRequest1, 0);
    ConsoleWrite((uint8_t *)ConsoleRequest1, (int32_t)StrCursorOff, 4);
    ConsoleRequest1->command = CD_ASKKEYMAP;
    ConsoleRequest1->data = &keymap;
    ConsoleRequest1->io_length = sizeof(keymap);
    DoIO((int32_t)ConsoleRequest1);
    KeypadKeyMap = (struct PodKeyMapEntry *)AllocMem(0x100, MEMF_PUBLIC_CHIP_CLEAR);
    MoveMem((uint8_t *)keymap.lo_map, (uint8_t *)KeypadKeyMap, 0x100);
    for (i = 0; i <= 9; i++) {
        /* the unshifted and shifted characters of keypad key i */
        entry = &KeypadKeyMap[KeypadRawKeys[i]];
        SavedKeypadChars[i] = entry->chars[3];
        entry->chars[3] = entry->chars[2] = 0xb0 + i;
    }
    keymap.lo_map = KeypadKeyMap;
    ConsoleRequest1->command = CD_SETKEYMAP;
    DoIO((int32_t)ConsoleRequest1);
    ConsoleQueueRead((uint8_t *)ConsoleRequest1);

    port = CreatePort(NULL, 0);
    ConsoleRequest2 = CreateStdIO(port);
    ConsoleRequest2->data = (void *)ScreenWindow0;
    ConsoleRequest2->io_length = WINDOW_SIZE;
    OpenDevice((int32_t)StrConsoleDevice2, 0, (int32_t)ConsoleRequest2, 0);
    ConsoleWrite((uint8_t *)ConsoleRequest2, (int32_t)StrCursorOff2, 4);
    ConsoleRequest2->command = CD_SETKEYMAP;
    ConsoleRequest2->data = &keymap;
    ConsoleRequest2->io_length = sizeof(keymap);
    DoIO((int32_t)ConsoleRequest2);
    ConsoleQueueRead((uint8_t *)ConsoleRequest2);

    while (KeyPressed())
        GetKey();
}
