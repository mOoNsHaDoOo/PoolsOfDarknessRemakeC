/* gadget_handlers.c - module m574f8 ($574F8-$58756) of the original program.
 *
 * Sampled sounds played through audio.device on channels 0 and 1, and the
 * user interface gadgets of the dialogs: each gadget (GadgetTable, struct
 * Gadget) has a handler that receives messages (GMSG_ in
 * gadget_handlers.h) with up to two word arguments, read as one long by
 * the default handler.  The standard classes:
 *   1 push button        GadgetHandler1
 *   2 radio group head   GadgetHandler2 (followed by its buttons)
 *   3 radio button       GadgetHandler3
 *   4 check box          GadgetHandler4
 *   5 area               GadgetHandler5 (the owner tests the hits)
 *   6 label              GadgetHandler6
 *   7 hotkey only        GadgetHandler7
 * GadgetDefaultHandler implements the messages common to all classes.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_keys.h"

extern uint8_t SamplePlaying;             /* $73F44 a sample is being played */
extern uint8_t SampleLibrarySet;          /* $73F45 samples come from a library */
extern uint8_t SampleLibrary;             /* $75720 resource of that library */
extern uint8_t *SampleBuffer;             /* $75722 chip memory copy of the sample */

extern int32_t GadgetRepeatTicks;          /* $75726 next auto repeat of a held button */

extern __far char StrCharFormat[];      /* $580A6 */
extern __far char MsgGadgetNoMemory[];  /* $58756 */

#define SAMPLE_BUFFER_SIZE  0x3000
#define SAMPLE_VOLUME       0x2d
#define SAMPLE_CLOCK        3579545L    /* NTSC colour clock (also on PAL): period = clock / rate */
#define MEMF_CHIP_PUBLIC    3

#define DEFAULT_PICTURE     14          /* button picture when image is 0 */
#define COLOUR_GADGET_DISABLED  COLOUR_PAIR(COLOUR_DISABLED, 1)  /* disabled label of a gadget of
                                    colour 0; paper: pen 1 (a colour of the picture shown) */
#define LABEL_OFFSET        6           /* the label: right of the gadget picture (6 virtual
                                           units = 12 pixels) */

/* the two word arguments of a message as the long the default handler reads */
#define ARG(a1, a2)     (((int32_t)(a1) << 16) | (uint16_t)(a2))

/* picture library and number of Gadget.image (0: library 0, default) */
#define IMAGE_LIB(g)    ((g)->image ? (int16_t)(g)->image >> 10 : 0)
#define IMAGE_PIC(g, d) ((g)->image ? (g)->image & 0x3ff : (d))

/*
 * AllocSampleBuffer   [$574f8]
 * Allocates the chip memory buffer the samples are copied into before
 * they are played (no check of the result).
 */
void AllocSampleBuffer(void)
{
    SampleBuffer = AllocMem(SAMPLE_BUFFER_SIZE, MEMF_CHIP_PUBLIC);
}

/*
 * FreeSampleBuffer   [$5750c]
 * Waits for the sample being played, then frees the buffer.
 */
void FreeSampleBuffer(void)
{
    if (SamplePlaying) {
        WaitIO(AudioChannelRequests[0].request);
        WaitIO(AudioChannelRequests[1].request);
    }
    FreeMem(SampleBuffer, SAMPLE_BUFFER_SIZE);
}

/*
 * SetSampleLibrary   [$57534]
 * From now on sample numbers are entries of this resource library.
 */
void SetSampleLibrary(int16_t library)
{
    SampleLibrary = (uint8_t)library;
    SampleLibrarySet = 1;
}

/* the sample with this number */
static struct Sample *FindSample(int16_t sample)
{
    if (SampleLibrarySet)
        return (struct Sample *)GlibEntryAddr(ResourceAddr((int8_t)SampleLibrary), sample);
    return (struct Sample *)ResourceAddr(sample);
}

/*
 * PlaySampleAtRate   [$57542]
 * Plays a sample `times' times (stopping at a key or click) at another
 * rate: the rate stored in the sample is changed for the time being.
 */
void PlaySampleAtRate(int16_t sample, int16_t rate, int16_t times)
{
    struct Sample *s;
    uint16_t saved_rate;
    uint16_t new_rate;

    if (!SoundEnabled())
        return;
    s = FindSample(sample);
    MoveMem(s, &saved_rate, 2);
    new_rate = rate;
    MoveMem(&new_rate, s, 2);
    while (--times >= 0) {
        PlaySample(s);
        if (InputPending())
            break;
    }
    MoveMem(&saved_rate, s, 2);
}

/*
 * PlaySampleRepeat   [$575e0]
 * Plays a sample times * repeat times (stopping at a key or click).
 * Nothing calls it; the third and fourth word of the arguments are not
 * used.
 */
void PlaySampleRepeat(int16_t times, int16_t sample, int16_t unused1, int16_t unused2, int16_t repeat)
{
    struct Sample *s;
    int16_t count;

    if (!SoundEnabled())
        return;
    s = FindSample(sample);
    count = times * repeat;
    while (--count >= 0) {
        PlaySample(s);
        if (InputPending())
            break;
    }
}

/*
 * PlaySampleTimes   [$57648]
 * Plays a sample 'times' times while the sound is on; a key, a click or
 * the joystick button stops the repetitions.
 */
void PlaySampleTimes(int16_t times, void *sample)
{
    if (!SoundEnabled())
        return;
    while (--times >= 0) {
        PlaySample(sample);
        if (InputPending())
            break;
    }
}

/*
 * PlaySample   [$57678]
 * Copies the sample (at most the buffer size) to chip memory and plays it
 * once on channels 0 and 1, after the previous one has finished.
 */
void PlaySample(void *sample)
{
    struct Sample *s = sample;
    uint32_t rate;
    int32_t length;
    int32_t period;

    rate = s->rate;
    length = s->length;
    period = ((int32_t)rate / 2 + SAMPLE_CLOCK) / (int32_t)rate;    /* rounded */
    if (SamplePlaying) {
        WaitIO(AudioChannelRequests[0].request);
        WaitIO(AudioChannelRequests[1].request);
    }
    MoveMem(s->data, SampleBuffer, MinWord(SAMPLE_BUFFER_SIZE, (int16_t)length));
    StartAudioIO(AudioChannelRequests[0].request, SampleBuffer, length,
                 (int16_t)period, SAMPLE_VOLUME, 1);
    StartAudioIO(AudioChannelRequests[1].request, SampleBuffer, length,
                 (int16_t)period, SAMPLE_VOLUME, 1);
    SamplePlaying = 1;
}

/*
 * HotkeyMatches   [$57710]
 * Is key the hotkey of a gadget?  A control character stands for the
 * function key $100 + n, '#' for Esc (or `), '*' for any key, '@' for
 * Return; letters match in either case.
 */
int8_t HotkeyMatches(int16_t hotkey, int16_t key)
{
    int16_t lower_hotkey;

    if (hotkey == 0)
        return 0;
    if (hotkey < 0x20)
        return (int8_t)(hotkey + 0x100 == key);
    switch (hotkey) {
    case '#':
        return (int8_t)(key == '`' || key == KEY_ESC);
    case '*':
        return 1;
    case '@':
        return (int8_t)(key == '\r' || key == '\n');
    }
    lower_hotkey = ToLowerCase(hotkey);
    return (int8_t)(lower_hotkey == ToLowerCase(key));
}

/*
 * DrawGadgetFrame   [$577aa]
 * Draws a gadget made of a picture (picture + state: 0 normal, 1 on,
 * 2 disabled, 3 pressed, 4 pressed and on; Gadget.image, if set, gives the
 * library and the first picture) with its label to the right.
 */
void DrawGadgetFrame(Gadget *gadget, int16_t picture)
{
    int16_t state;
    int16_t colour;
    int16_t x, y;

    gadget->flags |= GADF_DRAWN;
    if (gadget->flags & GADF_HIDDEN)
        return;
    if (gadget->flags & GADF_DISABLED) {
        state = 2;
    } else {
        state = (gadget->flags & GADF_PRESSED) ? 3 : 0;
        if (gadget->flags & GADF_ON)
            state++;
    }
    if ((int16_t)gadget->image >= 0)
        DrawResourcePicture(gadget->x, gadget->y, IMAGE_LIB(gadget),
                            IMAGE_PIC(gadget, picture) + state);
    if (gadget->text == NULL)
        return;
    if (gadget->flags & GADF_DISABLED) {
        if (gadget->colour == 0)
            colour = COLOUR_GADGET_DISABLED;
        else if ((gadget->colour & 0xf0) == COLOUR_YELLOW << 4)
            colour = COLOUR_PAIR(COLOUR_DARK_CYAN, COLOUR_YELLOW);
        else
            colour = (gadget->colour & 0xf0) | COLOUR_DISABLED;
    } else {
        colour = gadget->colour ? gadget->colour : COLOUR_BLACK_ON_WHITE;
    }
    VirtualOffsetToPixel(gadget->x, gadget->y, 0, VIRTUAL_ORIGIN + LABEL_OFFSET, &x, &y);
    /* the original pushes the arguments of PrintAtColour over those of
     * VirtualOffsetToPixel, still on the stack: a '%' in the label would print them.
     * VirtualOffsetToPixel has turned its first two into the pixel position of the
     * gadget (x, y - 2 * LABEL_OFFSET); they are passed again so that the
     * stack is the same. */
    PrintAtColour(x, y, colour, gadget->text,
                  x, y - 2 * LABEL_OFFSET, 0, VIRTUAL_ORIGIN + LABEL_OFFSET, &x, &y);
}

/*
 * GadgetDefaultHandler   [$578c2]
 * The messages every class understands.  arg: the two words after the
 * message (the high word first).  Returns a word; declared long because
 * the handlers pass the whole register on (sic).
 */
int32_t GadgetDefaultHandler(Gadget *gadget, int16_t message, int32_t arg)
{
    int16_t arg1 = (int16_t)(arg >> 16);
    int16_t arg2 = (int16_t)arg;
    uint8_t old_flags;
    int8_t inside, now, released;
    int16_t x, y;

    switch (message) {
    case GMSG_DRAW:
        gadget->flags |= GADF_DRAWN;
        break;
    case GMSG_TRACK:
        /* show it pressed while the mouse is on it, until released */
        inside = 1;
        gadget->handler(gadget, GMSG_SET_FLAG + 3);
        gadget->handler(gadget, GMSG_DRAW);
        gadget->handler(gadget, GMSG_TICK);
        do {
            released = InputMouseRelease(&x, &y);
            now = (int16_t)gadget->handler(gadget, GMSG_HIT, x, y) != 0;
            if (inside != now) {
                inside = now;
                gadget->handler(gadget, inside ? GMSG_SET_FLAG + 3 : GMSG_CLEAR_FLAG + 3);
                gadget->handler(gadget, GMSG_DRAW);
            }
            if (inside && !released)
                gadget->handler(gadget, GMSG_TICK);
        } while (!released);
        gadget->handler(gadget, GMSG_CLEAR_FLAG + 3);
        return inside;
    case GMSG_ACTIVATE:
        if (gadget->callback)
            gadget->callback(GADGET_INDEX(gadget));
        break;
    case GMSG_HOTKEY:
        if (gadget->flags & (GADF_DISABLED | GADF_HIDDEN))
            return 0;
        if (HotkeyMatches((int8_t)gadget->hotkey, arg1)
            || HotkeyMatches((int8_t)gadget->hotkey2, arg1))
            return 1;
        return 0;
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16:
        old_flags = gadget->flags;
        gadget->flags |= 1 << (message - GMSG_SET_FLAG);
        if (gadget->flags != old_flags)
            gadget->flags &= ~GADF_DRAWN;
        break;
    case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e:
        old_flags = gadget->flags;
        gadget->flags &= ~(1 << (message - GMSG_CLEAR_FLAG));
        if (gadget->flags != old_flags)
            gadget->flags &= ~GADF_DRAWN;
        break;
    case GMSG_HOTKEY1:
        gadget->hotkey = (uint8_t)arg1;
        break;
    case GMSG_HOTKEY2:
        gadget->hotkey2 = (uint8_t)arg1;
        break;
    /* GMSG_CALLBACK, _VALUE, _TEXT and _HANDLER: the address is the two
     * words of the message (arg) */
    case GMSG_CALLBACK:
        gadget->callback = (GadgetCallback *)arg;
        break;
    case GMSG_VALUE:
        gadget->value = (int16_t *)arg;
        break;
    case GMSG_HEIGHT:
        gadget->height = arg1;
        break;
    case GMSG_IMAGE:
        if (gadget->image != arg1) {
            gadget->image = arg1;
            gadget->flags &= ~GADF_DRAWN;
        }
        break;
    case GMSG_COLOUR:
        if (gadget->colour != arg1) {
            gadget->colour = (uint8_t)arg1;
            gadget->flags &= ~GADF_DRAWN;
        }
        break;
    case GMSG_TEXT:
        if (gadget->text != (char *)arg) {
            gadget->text = (char *)arg;
            gadget->flags &= ~GADF_DRAWN;
        }
        break;
    case GMSG_POSITION:
        if (gadget->x != arg1 || gadget->y != arg2) {
            gadget->x = arg1;
            gadget->y = arg2;
            gadget->flags &= ~GADF_DRAWN;
        }
        break;
    case GMSG_POINTER:
        gadget->pointer_image = arg1;
        break;
    case GMSG_WIDTH:
        gadget->width = arg1;
        break;
    case GMSG_CLASS:
        gadget->handler = GadgetClasses[arg1 - 1];
        break;
    case GMSG_HANDLER:
        gadget->handler = (GadgetHandler *)arg;
        break;
    }
    return 0;
}

/*
 * GadgetHandler1   [$57bc6]
 * Push button.  Gadget.image: >= 0 a picture (library << 10 | number, 0:
 * the default button) with the label centred on it; < -1 a vertical bar
 * of `height' pieces (-image gives library and first picture); -1 only
 * the label.  With GADF_ON it repeats while held (GMSG_TICK every 12
 * ticks).
 */
int32_t GadgetHandler1(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    int16_t state;
    int16_t left, top, right, bottom;
    int16_t lib, first, piece;             /* the bar */
    int16_t length;
    int32_t result;

    switch (message) {
    case GMSG_DRAW:
        gadget->flags |= GADF_DRAWN;
        if (gadget->flags & GADF_HIDDEN)
            return 0;
        state = (gadget->flags & (GADF_DISABLED | GADF_PRESSED)) ? 1 : 0;
        if ((int16_t)gadget->image >= 0) {
            DrawResourcePicture(gadget->x, gadget->y, IMAGE_LIB(gadget),
                                IMAGE_PIC(gadget, DEFAULT_PICTURE) + state);
        } else if ((int16_t)gadget->image < -1) {
            /* a vertical bar: top, `height' middle pieces, bottom */
            first = -gadget->image;
            lib = first >> 10;
            first &= 0x3ff;
            if (state)
                state = 4;
            DrawResourcePicture(gadget->x, gadget->y, lib, first + state);
            for (piece = 0; piece < gadget->height; piece++)
                DrawResourcePicture(gadget->x, (piece << 2) + gadget->y, lib,
                                    first + state + (piece & 1) + 1);
            DrawResourcePicture(gadget->x, ((piece - 1) << 2) + gadget->y, lib,
                                first + state + 3);
            if (state)
                state = 1;
        }
        if (gadget->text == NULL)
            return 0;
        if ((gadget->flags & GADF_VERTICAL) || (int16_t)gadget->image < 0) {
            top = gadget->y;
        } else {
            /* centre the label on the picture */
            ImageScreenRect(gadget->x, gadget->y, IMAGE_LIB(gadget),
                            IMAGE_PIC(gadget, DEFAULT_PICTURE), &left,
                            &top, &right, &bottom);
            VirtualDistance(VIRTUAL_ORIGIN, VIRTUAL_ORIGIN, left, top, &left, &top);
            VirtualDistance(left + VIRTUAL_ORIGIN, top + VIRTUAL_ORIGIN, right, bottom,
                      &right, &bottom);
            length = strlen(gadget->text);
            VirtualOffsetToPixel(0, top + VIRTUAL_ORIGIN, 0, (bottom >> 1) + VIRTUAL_ORIGIN - length * 2,
                      &left, &top);
        }
        VirtualToPixel(gadget->x, top, &left, &top);
        if (gadget->flags & GADF_DISABLED) {
            if (gadget->colour == 0)
                bottom = COLOUR_GADGET_DISABLED;
            else if (gadget->width != 0)
                bottom = gadget->width;
            else if ((gadget->colour & 0xf0) == COLOUR_YELLOW << 4)
                bottom = COLOUR_PAIR(COLOUR_DARK_CYAN, COLOUR_YELLOW);
            else
                bottom = (gadget->colour & 0xf0) | COLOUR_DISABLED;
        } else {
            bottom = gadget->colour ? gadget->colour : COLOUR_BLACK_ON_WHITE;
        }
        /* pressed: the label moves right (2 pixels on a tall screen) */
        if (state && ScreenHeight() >= 300)
            state = 2;
        PrintAtColour(left + state, top, bottom, gadget->text);
        if ((gadget->flags & GADF_UNDERLINE) && !(gadget->flags & GADF_DISABLED))
            PrintAtColour(left + state, top, (gadget->colour & 0xf0) | COLOUR_WARNING, StrCharFormat,
                          (int16_t)gadget->text[0]);
        return 0;

    case GMSG_HIT:
        if (gadget->flags & (GADF_DISABLED | GADF_HIDDEN))
            return 0;
        if ((int16_t)gadget->image >= 0) {
            ImageScreenRect(gadget->x, gadget->y, IMAGE_LIB(gadget),
                            IMAGE_PIC(gadget, DEFAULT_PICTURE), &left,
                            &top, &right, &bottom);
        } else if ((int16_t)gadget->image == -1) {
            VirtualToPixel(gadget->x, gadget->y, &left, &top);
            VirtualOffsetToPixel(left, top, VIRTUAL_ORIGIN + 4,
                      strlen(gadget->text) * 4 + VIRTUAL_ORIGIN,
                      &right, &bottom);
        } else {
            VirtualToPixel(gadget->x - 1, gadget->y - 2, &left, &top);
            VirtualToPixel(gadget->x + 5, (gadget->height << 2) + gadget->y + 2,
                           &right, &bottom);
        }
        return left <= arg1 && arg1 < right && top <= arg2 && arg2 < bottom;

    case GMSG_TRACK:
        if (gadget->flags & GADF_ON)
            GadgetRepeatTicks = GetTicks();
        result = GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
        if ((int16_t)result == 0)
            GadgetRepeatTicks = 0;
        return result;

    case GMSG_ACTIVATE:
        if (GadgetRepeatTicks != 0) {
            /* it already acted while held */
            GadgetRepeatTicks = 0;
            return 0;
        }
        break;

    case GMSG_TICK:
        if (GadgetRepeatTicks != 0 && GetTicks() >= GadgetRepeatTicks) {
            GadgetRepeatTicks = GetTicks() + 12;
            if (gadget->callback)
                gadget->callback(GADGET_INDEX(gadget));
        }
        return 0;
    }
    return GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * GadgetHandler2   [$580aa]
 * Head of a group of radio buttons: the `width' gadgets after it are its
 * buttons, `height' is the one selected (1..width, 0 none), also kept in
 * *value.  Flag messages go to all the buttons.
 */
void GadgetHandler2(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    int16_t i;

    switch (message) {
    case GMSG_INIT:
        GadgetHandler2(gadget, GMSG_ACTIVATE, gadget->value ? *gadget->value : 1, 0);
        return;
    case GMSG_ACTIVATE:                 /* select button arg1 */
        if (arg1 != gadget->height) {
            if (gadget->height != 0)
                GadgetHandler3(gadget + gadget->height, GMSG_CLEAR_FLAG + 2, 0, 0);
            gadget->height = arg1;
            if (gadget->value)
                *gadget->value = arg1;
        }
        if (arg1 != 0)
            GadgetHandler3(gadget + arg1, GMSG_SET_FLAG + 2, 0, 0);
        if (gadget->callback)
            gadget->callback(GADGET_INDEX(gadget), arg1);
        return;
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16:
    case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e:
        for (i = 1; i <= gadget->width; i++)
            GadgetHandler3(gadget + i, message, 0, 0);
        break;
    }
    GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * GadgetHandler3   [$581e4]
 * Radio button: a picture with the label to its right; choosing it
 * selects it in its group (the class 2 gadget before it).
 */
int32_t GadgetHandler3(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    int16_t left, top, right, bottom;
    int16_t length;
    int16_t number;
    Gadget *head;

    switch (message) {
    case GMSG_DRAW:
        DrawGadgetFrame(gadget, 0x10);
        return 0;
    case GMSG_HIT:
        if (gadget->flags & (GADF_DISABLED | GADF_HIDDEN))
            return 0;
        if (gadget->image != 0) {
            ImageScreenRect(gadget->x, gadget->y, (int16_t)gadget->image >> 10,
                            gadget->image & 0x3ff, &left, &top,
                            &right, &bottom);
            if (left <= arg1 && arg1 < right && top <= arg2 && arg2 < bottom)
                return 1;
        }
        /* the picture and the label */
        VirtualToPixel(gadget->x, gadget->y, &left, &top);
        if (arg1 < left || arg2 < top)
            return 0;
        length = gadget->text ? strlen(gadget->text) : 0;
        VirtualOffsetToPixel(left, top, VIRTUAL_ORIGIN + 4,
                  ((length + gadget->width) << 2) + VIRTUAL_ORIGIN + 8, &left, &top);
        return arg1 < left && arg2 < top;
    case GMSG_ACTIVATE:
        number = 0;
        for (head = gadget; head->handler != GadgetClasses[1]; head--)
            number++;
        GadgetHandler2(head, GMSG_ACTIVATE, number, 0);
        if (gadget->callback)
            gadget->callback(GADGET_INDEX(gadget));
        return 0;
    }
    return GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * GadgetHandler4   [$5836e]
 * Check box: GADF_ON toggles, *value follows it.
 */
void GadgetHandler4(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    switch (message) {
    case GMSG_INIT:
        if (gadget->value)
            GadgetHandler4(gadget, *gadget->value ? GMSG_SET_FLAG + 2
                                                          : GMSG_CLEAR_FLAG + 2, 0, 0);
        return;
    case GMSG_DRAW:
        DrawGadgetFrame(gadget, 0x15);
        return;
    case GMSG_HIT:
        GadgetHandler3(gadget, GMSG_HIT, arg1, arg2);
        return;
    case GMSG_ACTIVATE:
        gadget->flags ^= GADF_ON;
        gadget->flags &= ~GADF_DRAWN;
        if (gadget->value)
            *gadget->value = (gadget->flags & GADF_ON) ? 1 : 0;
        if (gadget->callback)
            gadget->callback(GADGET_INDEX(gadget));
        return;
    case GMSG_SET_FLAG + 2:
        gadget->flags |= GADF_ON;
        gadget->flags &= ~GADF_DRAWN;
        if (gadget->value)
            *gadget->value = 1;
        return;
    case GMSG_CLEAR_FLAG + 2:
        gadget->flags &= ~(GADF_ON | GADF_DRAWN);
        if (gadget->value)
            *gadget->value = 0;
        return;
    }
    GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * GadgetHandler5   [$584a0]
 * An area of width x height cells.  With GADF_VERTICAL the owner decides:
 * the callback receives (-2, x, y) and returns the item there (or 0 for
 * none), (-3, item, highlighted) to show the item under the mouse while
 * it is tracked, (-4, item) when the button is released on it; otherwise
 * (index, x, y) when the area is chosen.
 */
int16_t GadgetHandler5(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    int16_t x, y;
    int16_t item, here;
    int8_t inside, now;

    switch (message) {
    case GMSG_HIT:
        if (gadget->flags & (GADF_DISABLED | GADF_HIDDEN))
            return 0;
        VirtualDistance(gadget->x, gadget->y, arg1, arg2, &x, &y);
        if (x >= 0 && x < gadget->width && y >= 0 && y < gadget->height) {
            if (!(gadget->flags & GADF_VERTICAL) || !gadget->callback
                || (int16_t)gadget->callback(-2, arg1, arg2) != 0)
                return 1;
        }
        return 0;
    case GMSG_TRACK:
        if (!(gadget->flags & GADF_VERTICAL))
            return 1;
        inside = 0;
        x = arg1;
        y = arg2;
        item = -1;
        do {
            if (gadget->callback) {
                here = (int16_t)gadget->callback(-2, x, y);
                if (item < 0)
                    item = here;
                now = here == item;
            } else {
                now = GadgetHandler5(gadget, GMSG_HIT, x, y) != 0;
            }
            if (inside != now) {
                if (gadget->callback)
                    gadget->callback(-3, item, (int16_t)inside);
                inside = now;
            }
        } while (!InputMouseRelease(&x, &y));
        if (inside && gadget->callback)
            gadget->callback(-4, item);
        return inside;
    case GMSG_ACTIVATE:
        if (gadget->callback)
            gadget->callback(GADGET_INDEX(gadget), arg1, arg2);
        return 0;
    }
    return (int16_t)GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * GadgetHandler6   [$58642]
 * Label: its text in its colour (`width' is passed to the format).
 */
int32_t GadgetHandler6(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    if (message == GMSG_DRAW) {
        gadget->flags |= GADF_DRAWN;
        if (gadget->flags & GADF_HIDDEN)
            return 0;
        PrintAtColour(gadget->x, gadget->y, gadget->colour ? gadget->colour : COLOUR_BLACK_ON_WHITE,
                      gadget->text, gadget->width);
        return 0;
    }
    return GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * GadgetHandler7   [$586be]
 * Hotkey only (nothing on screen): the callback receives (index, key) for
 * every key it is asked about.
 */
void GadgetHandler7(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2)
{
    if (message == GMSG_HOTKEY && gadget->callback
        && !(gadget->flags & (GADF_DISABLED | GADF_HIDDEN))) {
        gadget->callback(GADGET_INDEX(gadget), arg1);
        return;
    }
    if (message == GMSG_ACTIVATE)
        return;
    GadgetDefaultHandler(gadget, message, ARG(arg1, arg2));
}

/*
 * InitGadgets   [$5871c]
 * Allocates room for max_gadgets gadgets (at start-up).
 */
void InitGadgets(int16_t max_gadgets)
{
    MaxGadgets = max_gadgets;
    GadgetBuffer = (Gadget *)AllocBlockShort(MaxGadgets << 5);
    if (GadgetBuffer == NULL) {
        ConsolePrintf(MsgGadgetNoMemory);
        RunExitHandlers(1);
    }
    GadgetsDrawn = 0;
    GadgetsActive = 0;
    GadgetRepeatTicks = 0;
}
