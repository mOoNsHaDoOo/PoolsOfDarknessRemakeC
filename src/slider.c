/* slider.c - module m58d6a ($58D6A-$59B56) of the original program.
 *
 * Messages to a range of gadgets; the slider gadget (a bar with an arrow
 * at each end and a knob: *value goes from 0 to width - 1, Gadget.width
 * being the number of values and Gadget.height the length of the bar;
 * vertical, from the top down, or, with GADF_HORIZONTAL, horizontal); the
 * mouse buttons as the input handler sees them; the opening of
 * input.device with that handler.
 * Positions are (row, column) as in all the interface code: the gadget in
 * virtual coordinates, the mouse (y, x) in pixels.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_amiga.h"


/* the mouse state kept by MouseButtonEvent (positions as words) is
 * declared in pod_vars.h */

/* input.device */

extern __far char StrInputDevice[];     /* $59B48 */

#define IND_ADDHANDLER          9
#define INPUT_HANDLER_PRI       49      /* $31 (Intuition's handler has 50) */

#define IECLASS_RAWMOUSE  2
#define IEQUALIFIER_SHIFT 3             /* left or right shift */

#define KNOB_PICTURE  0x13
#define REPEAT_TICKS  7

#define HORIZONTAL(g)   ((g)->flags & GADF_HORIZONTAL)

/* a horizontal slider is drawn by a function that does nothing (the
 * original passes it the position and a picture) */
typedef void (*SliderPictureFn)(int16_t y, int16_t x, int16_t lib, int16_t picture, int16_t n);
#define DrawHorizontalSlider(y, x, lib, pic, n) \
    FUNCTION_AS(SliderPictureFn, SliderHookNop)(y, x, lib, pic, n)

/* the original sign-extends the byte result to a word and returns the
 * whole register: the high word is whatever the callee left there (sic) */
#define BYTE_RESULT(r)  ((int32_t)(((r) & 0xffff0000L) | (uint16_t)(int16_t)(int8_t)(r)))

/* SliderArrowRepeat and SliderDragKnob return a byte, but the original
 * keeps the whole D0 they leave: they are called as returning a long */
typedef int32_t (*ArrowRepeatD0)(Gadget *slider, int16_t y, int16_t x, int16_t picture,
                                 int16_t step);
typedef int32_t (*DragKnobD0)(Gadget *slider, int16_t grab_offset);
#define ARROW_REPEAT_D0  FUNCTION_AS(ArrowRepeatD0, SliderArrowRepeat)
#define DRAG_KNOB_D0     FUNCTION_AS(DragKnobD0, SliderDragKnob)

/*
 * GadgetBroadcast   [$58d6a]
 * Sends a message to the gadgets first..last.
 */
void GadgetBroadcast(int16_t first, int16_t last, int16_t message, int16_t arg1, int16_t arg2)
{
    if (!GadgetsActive)
        return;
    for (; first <= last; first++)
        GadgetTable[first].handler(&GadgetTable[first], message, arg1, arg2);
}

/*
 * GadgetQueryHandler   [$58dbc]
 * A flag (message GMSG_SET_FLAG + bit) or the width of a gadget (message
 * GMSG_WIDTH; a slider: its number of values).  For the width only the
 * low word is set: the high word is that of index * 32 (sic).
 * Never called by the game (docs/UNUSED.md).
 */
int32_t GadgetQueryHandler(int16_t index, int16_t message)
{
    switch (message) {
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16:
        return ((int8_t)GadgetTable[index].flags & (1 << (message - GMSG_SET_FLAG))) ? 1 : 0;
    case GMSG_WIDTH:
        return (int32_t)((((int32_t)index << 5) & 0xffff0000L) |
                         (uint16_t)GadgetTable[index].width);
    }
    return 0;
}

/*
 * SliderKnobPos   [$58e2e]
 * Screen position (pixels: the row, or the column when horizontal) of the
 * knob for a value.
 */
int16_t SliderKnobPos(Gadget *slider, int16_t value)
{
    int16_t start, other, end, unused;

    VirtualToPixel(slider->top, slider->left, &start, &other);
    if (HORIZONTAL(slider)) {
        VirtualOffsetToPixel(start, other, 0, slider->height + VIRTUAL_ORIGIN, &unused,
                  &end);
        start = other;
    } else {
        VirtualOffsetToPixel(start, other, slider->height + VIRTUAL_ORIGIN, 0, &end,
                  &unused);
    }
    if (slider->width > 1)
        return (int16_t)(start + (int32_t)value * (end - start) / (slider->width - 1));
    return start;
}

/*
 * SliderDrawKnob   [$58ef2]
 * Moves the knob from old_pos (< 0: not drawn) to new_pos: the bar is
 * redrawn under the old knob (clipped to it), then the knob is drawn.
 */
void SliderDrawKnob(Gadget *slider, int16_t old_pos, int16_t new_pos)
{
    int16_t y, x, unused, right;

    if (new_pos == old_pos)
        return;
    if (old_pos >= 0) {
        if (HORIZONTAL(slider)) {
            y = slider->top;
            x = old_pos;
            /* to the first pixel of a virtual unit of the screen mode */
            if (ScreenWidth() >= 640)
                x &= ~3;
            else if (ScreenWidth() >= 480)
                x -= x % 3;
            else
                x &= ~1;
            VirtualToPixel(0, slider->left + slider->height, &unused, &right);
            if (x >= right)
                VirtualOffsetToPixel(y, x, 0, VIRTUAL_ORIGIN - 1, &y, &x);
            DrawHorizontalSlider(y, x, 0, 0x2c, 2);
        } else {
            y = old_pos;
            VirtualOffsetToPixel(old_pos, VIRTUAL_ORIGIN, VIRTUAL_ORIGIN + 4, 0, &y, &x);
            SetClipRect(old_pos, VIRTUAL_ORIGIN, y, VIRTUAL_ORIGIN + 0xa0);
            DrawResourcePicture(slider->top, slider->left, (int16_t)slider->picture >> 10,
                                slider->picture & 0x3ff);
            ResetClipRect();
        }
    }
    if (HORIZONTAL(slider))
        DrawHorizontalSlider(slider->top, new_pos, 0, 0x23, 2);
    else
        DrawResourcePicture(new_pos, slider->left,
                            slider->picture ? (int16_t)slider->picture >> 10 : 0, KNOB_PICTURE);
}

/*
 * SliderUpdate   [$59060]
 * Keeps *value inside 0..width-1 and moves the knob if it changed from
 * old_value (< 0: the knob is not drawn yet).
 */
void SliderUpdate(Gadget *slider, int16_t old_value)
{
    int16_t value = *slider->value;
    int16_t new_pos, old_pos;

    if (value >= slider->width) {
        value = slider->width - 1;
        *slider->value = value;
    }
    if (value < 0) {
        value = 0;
        *slider->value = value;
    }
    if (value == old_value)
        return;
    new_pos = SliderKnobPos(slider, value);
    old_pos = old_value < 0 ? -1 : SliderKnobPos(slider, old_value);
    SliderDrawKnob(slider, old_pos, new_pos);
}

/*
 * SliderArrowRepeat   [$590c4]
 * Holding the button on an arrow (picture >= 0, drawn at (y, x)) or on the
 * bar beside the knob (picture < 0: y and x are then where that part of
 * the bar starts and ends along the slider): every 7 ticks
 * the owner moves the value by `step' and the knob follows.  Paging stops
 * at the knob.  Returns whether the button was released inside.
 */
int8_t SliderArrowRepeat(Gadget *slider, int16_t y, int16_t x, int16_t picture, int16_t step)
{
    int16_t value;
    int16_t mouse_y, mouse_x;
    int16_t top, left, bottom, right;
    int8_t inside, now;
    int32_t next;

    inside = 1;
    if (picture >= 0) {
        DrawResourcePicture(y, x, 0, picture + 1);
        ImageScreenRect(y, x, 0, picture, &top, &left, &bottom,
                        &right);
    } else if (HORIZONTAL(slider)) {
        VirtualToPixel(slider->top, y, &top, &left);
        VirtualToPixel(slider->top + 6, x, &bottom, &right);
    } else {
        VirtualToPixel(y, slider->left, &top, &left);
        VirtualToPixel(x, slider->left + 6, &bottom, &right);
    }
    next = GetTicks();
    mouse_y = top;
    mouse_x = left;
    do {
        now = top <= mouse_y && mouse_y < bottom && left <= mouse_x && mouse_x < right;
        if (inside != now) {
            inside = now;
            if (picture >= 0)
                DrawResourcePicture(y, x, 0, picture + (inside ? 1 : 0));
        }
        if (inside && GetTicks() >= next) {
            next = GetTicks() + REPEAT_TICKS;
            value = *slider->value;
            if (slider->callback)
                GADGET_CALLBACK2(slider, GADGET_INDEX(slider), step);
            SliderUpdate(slider, value);
            if (picture < 0) {
                /* the region ends at the knob now */
                value = SliderKnobPos(slider, *slider->value);
                if (HORIZONTAL(slider)) {
                    if (step < 0)
                        right = value;
                    else
                        VirtualOffsetToPixel(0, value, 0, VIRTUAL_ORIGIN + 4, &value,
                                  &left);
                } else {
                    if (step < 0)
                        bottom = value;
                    else
                        VirtualOffsetToPixel(value, 0, VIRTUAL_ORIGIN + 4, 0, &top,
                                  &value);
                }
            }
        }
    } while (!InputMouseRelease(&mouse_y, &mouse_x));
    if (inside && picture >= 0)
        DrawResourcePicture(y, x, 0, picture);
    return inside;
}

/*
 * SliderDragKnob   [$592cc]
 * Drags the knob (grab_offset: from the mouse to the knob) while the
 * button is held; outside a margin around the slider it jumps back.
 * Returns whether the value changed.
 */
int8_t SliderDragKnob(Gadget *slider, int16_t grab_offset)
{
    int16_t top, left, bottom, right;     /* where the mouse drags */
    int16_t min, max;                      /* range of the knob */
    int16_t unused;
    int16_t pos, drawn, start;
    int16_t mouse_y, mouse_x;
    int8_t released;

    if (HORIZONTAL(slider)) {
        VirtualToPixel(slider->top - 8, slider->left - 20, &top, &left);
        VirtualToPixel(slider->top + 14, slider->left + slider->height + 20, &bottom,
                       &right);
        VirtualToPixel(0, slider->left, &unused, &min);
        VirtualToPixel(0, slider->left + slider->height, &unused, &max);
        VirtualToPixel(slider->top, 0, &unused, &pos);
    } else {
        VirtualToPixel(slider->top - 20, slider->left - 6, &top, &left);
        VirtualToPixel(slider->top + slider->height + 20, slider->left + 10, &bottom,
                       &right);
        VirtualToPixel(slider->top, 0, &min, &unused);
        VirtualToPixel(slider->top + slider->height, 0, &max, &unused);
    }
    start = drawn = SliderKnobPos(slider, *slider->value);
    do {
        released = InputMouseRelease(&mouse_y, &mouse_x);
        if (mouse_y < top || mouse_y >= bottom || mouse_x < left || mouse_x >= right) {
            pos = start;
        } else {
            pos = HORIZONTAL(slider) ? mouse_x : mouse_y;
            pos = MaxWord(min, MinWord(max, pos + grab_offset));
        }
        if (pos != drawn) {
            SliderDrawKnob(slider, drawn, pos);
            drawn = pos;
        }
    } while (!released);
    if (pos == start)
        return 0;
    /* the value nearest to the knob position */
    *slider->value = ((int32_t)(pos - min) * (slider->width - 1)
                              + (int16_t)((max - min) >> 1)) / (max - min);
    if (slider->callback)
        GADGET_CALLBACK2(slider, GADGET_INDEX(slider), 0);
    drawn = SliderKnobPos(slider, *slider->value);
    if (drawn != pos)
        SliderDrawKnob(slider, pos, drawn);
    return 1;
}

/*
 * SliderHandler   [$5951a]
 * Handler of the slider gadgets.  GMSG_HOTKEY1 sets the value here (the
 * slider has no hotkey), GMSG_VALUE and GMSG_WIDTH move the knob.
 */
#ifdef POD_HOST
/* (host) it is called through GadgetHandler with the two words: on the
 * 68000 stack they are the long arg, high word first; on the host they
 * are two arguments of their own */
int32_t SliderHandler(Gadget *slider, int16_t message, int16_t high, int16_t low)
{
    int32_t arg = ((int32_t)high << 16) | (uint16_t)low;
#else
int32_t SliderHandler(Gadget *slider, int16_t message, int32_t arg)
{
#endif
    int16_t arg1 = (int16_t)(arg >> 16);
    int16_t arg2 = (int16_t)arg;
    int8_t horizontal;
    int16_t dy, dx;
    int16_t knob, start, end, unused;
    int16_t old;
    int32_t result;

    horizontal = HORIZONTAL(slider) ? 1 : 0;
    switch (message) {
    case GMSG_INIT:
        /* the value at most width (not width - 1, sic) */
        if (*slider->value < 0)
            *slider->value = 0;
        else if (*slider->value >= slider->width)
            *slider->value = slider->width;
        break;

    case GMSG_DRAW:
        slider->flags |= GADF_DRAWN;
        DrawResourcePicture(slider->top, slider->left, (int16_t)slider->picture >> 10,
                            slider->picture & 0x3ff);
        if (horizontal) {
            DrawResourcePicture(slider->top, slider->left - 6, 0, 0x17);
            DrawResourcePicture(slider->top, slider->left + slider->height + 2, 0, 0x15);
        } else {
            DrawResourcePicture(slider->top - 5, slider->left, 0, 0xc);
            DrawResourcePicture(slider->top + slider->height + 5, slider->left, 0, 0xe);
        }
        SliderUpdate(slider, -1);
        break;

    case GMSG_HIT:
        VirtualDistance(slider->top, slider->left, arg1, arg2, &dy, &dx);
        if (horizontal)
            return dy >= 0 && dy < 4 && dx >= -6 && dx < slider->height + 10;
        return dy >= -6 && dy < slider->height + 10 && dx >= 0 && dx < 4;

    case GMSG_TRACK:
        VirtualDistance(slider->top, slider->left, arg1, arg2, &dy, &dx);
        if (horizontal) {
            if (dx < 0) {
                result = ARROW_REPEAT_D0(slider, slider->top, slider->left - 6,
                                         0x17, -1);
                return BYTE_RESULT(result);
            }
            if (dx > slider->height + 4) {
                result = ARROW_REPEAT_D0(slider, slider->top,
                                         slider->left + slider->height + 2, 0x15, 1);
                return BYTE_RESULT(result);
            }
            knob = SliderKnobPos(slider, *slider->value);
            VirtualOffsetToPixel(0, knob, 0, VIRTUAL_ORIGIN + 4, &unused, &end);
            arg1 = arg2;
            start = slider->left;
        } else {
            if (dy < 0) {
                result = ARROW_REPEAT_D0(slider, slider->top - 5, slider->left,
                                         0xc, -1);
                return BYTE_RESULT(result);
            }
            if (dy > slider->height + 4) {
                result = ARROW_REPEAT_D0(slider, slider->top + slider->height + 5,
                                         slider->left, 0xe, 1);
                return BYTE_RESULT(result);
            }
            knob = SliderKnobPos(slider, *slider->value);
            VirtualOffsetToPixel(knob, 0, VIRTUAL_ORIGIN + 4, 0, &end, &unused);
            start = slider->top;
        }
        /* arg1: the mouse along the slider; before the knob, on it, after */
        if (arg1 < knob)
            result = ARROW_REPEAT_D0(slider, start, knob, -1, -2);
        else if (arg1 >= end)
            result = ARROW_REPEAT_D0(slider, end, start + slider->height + 4,
                                     -1, 2);
        else
            result = DRAG_KNOB_D0(slider, knob - arg1);
        return BYTE_RESULT(result);

    case GMSG_ACTIVATE:
    case GMSG_HOTKEY:
        break;

    case GMSG_HOTKEY1:                  /* set the value */
        old = *slider->value;
        if (arg1 != old) {
            *slider->value = arg1;
            SliderUpdate(slider, old);
        }
        break;

    case GMSG_VALUE:
        old = *slider->value;
        /* the address is the two words of the message */
        slider->value = LONG_TO_ADDR(int16_t *, arg);
        if (old != *slider->value)
            SliderUpdate(slider, old);
        break;

    case GMSG_WIDTH:
        if (arg1 < 0)
            arg1 = 0;
        if (slider->width != arg1) {
            old = SliderKnobPos(slider, *slider->value);
            slider->width = arg1;
            if (*slider->value >= arg1)
                *slider->value = arg1 - 1;
            SliderDrawKnob(slider, old, SliderKnobPos(slider, *slider->value));
        }
        break;

    default:
        return GadgetDefaultHandler(slider, message, arg);
    }
    return 0;
}

/*
 * MouseButtonEvent   [$5995a]
 * A mouse event from the input handler: a move event records the pointer
 * position (y, x), a button event records where the button went down or
 * up, taken from the last position recorded (not from y, x).  When the
 * release of a click being read has not come yet (Left/RightReleaseTaken),
 * it is filled in now.
 */
void MouseButtonEvent(int16_t code, int16_t y, int16_t x)
{
    switch (code) {
    case IECODE_LBUTTON:
        LeftDownX = MouseX;
        LeftDownY = MouseY;
        LeftClickTaken = 0;
        LeftButtonUp = 0;
        break;
    case IECODE_RBUTTON:
        RightDownX = MouseX;
        RightDownY = MouseY;
        RightClickTaken = 0;
        RightButtonUp = 0;
        break;
    case IECODE_LBUTTON | IECODE_UP_PREFIX:
        LeftUpX = MouseX;
        LeftUpY = MouseY;
        LeftButtonUp = 1;
        if (LeftReleaseTaken) {
            LeftReleaseX = MouseX;
            LeftReleaseY = MouseY;
            LeftReleaseTaken = 0;
        }
        break;
    case IECODE_RBUTTON | IECODE_UP_PREFIX:
        RightUpX = MouseX;
        RightUpY = MouseY;
        RightButtonUp = 1;
        if (RightReleaseTaken) {
            RightReleaseX = MouseX;
            RightReleaseY = MouseY;
            RightReleaseTaken = 0;
        }
        break;
    case IECODE_NOBUTTON:
        MouseX = x;
        MouseY = y;
        break;
    }
}

/*
 * InputHandler   [$59a14]
 * The input.device handler (called by InputHandlerEntry with the event
 * list): mouse events go to MouseButtonEvent (with the two words of the
 * event position in the order Y, X), the other events tell whether a
 * shift key is held.  The events are passed on.
 */
int32_t __saveds InputHandler(struct PodInputEvent *events)
{
    struct PodInputEvent *ev;

    for (ev = events; ev != NULL; ev = ev->next) {
        if (ev->class == IECLASS_RAWMOUSE)
            MouseButtonEvent(ev->code, ev->y, ev->x);
        else if (ev->qualifier & IEQUALIFIER_SHIFT)
            ShiftHeld = 1;
        else
            ShiftHeld = 0;
    }
    return ADDR_TO_LONG(events);
}

/*
 * InputPollNop   [$59a70]
 * Empty: called before the mouse state is read; the input handler keeps
 * it up to date.  (On the host the input handler runs only when the game
 * polls: here.)
 */
void InputPollNop(void)
{
#ifdef POD_HOST
    HostInputPoll();
#endif
}

/*
 * OpenInput   [$59a72]
 * Opens input.device and adds the input handler; allocates the pointer
 * sprites and hides the pointer; no clicks pending.
 */
void OpenInput(void)
{
    void *port;

    ShiftHeld = 0;
    port = CreatePort(NULL, 0);
    InputRequest = CreateStdIO(port);
    OpenDevice(StrInputDevice, 0, InputRequest, 0);
    InputInterrupt.data = NULL;
    InputInterrupt.code = (void *)InputHandlerEntry;
    InputInterrupt.pri = INPUT_HANDLER_PRI;
    InputRequest->command = IND_ADDHANDLER;
    InputRequest->data = &InputInterrupt;
    DoIO(InputRequest);
    PointerImage = AllocMem(POINTER_SPRITE_SIZE, MEMF_PUBLIC_CHIP_CLEAR);
    BlankPointerData = AllocMem(POINTER_SPRITE_SIZE, MEMF_PUBLIC_CHIP_CLEAR);
    SetPointerImage(NULL);
    PointerShowCount = 1;
    HidePointer();
    RightReleaseTaken = 1;
    LeftReleaseTaken = 1;
    LeftButtonUp = 1;
    RightButtonUp = 1;
    RightClickTaken = 1;
    LeftClickTaken = 1;
    LastClickRight = 0;
    InputOpen = 1;
}
