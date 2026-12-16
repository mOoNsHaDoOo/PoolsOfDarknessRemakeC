/* slider.c - module m58d6a ($58D6A-$59B56) of the original program.
 *
 * Messages to a range of gadgets; the slider gadget (a bar with an arrow
 * at each end and a knob: *value goes from 0 to height - 1, horizontal or,
 * with GADF_VERTICAL, vertical); the mouse buttons as the input handler
 * sees them; the opening of input.device with that handler.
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

#define VERTICAL(g)   ((g)->flags & GADF_VERTICAL)

/* a vertical slider is drawn by a function that does nothing (the
 * original passes it the position and a picture) */
#define DrawVerticalSlider(x, y, lib, pic, n) \
    ((void (*)(int16_t, int16_t, int16_t, int16_t, int16_t))SliderHookNop)(x, y, lib, pic, n)

/* the original sign-extends the byte result to a word and returns the
 * whole register: the high word is whatever the callee left there (sic) */
#define BYTE_RESULT(r)  ((int32_t)(((r) & 0xffff0000L) | (uint16_t)(int16_t)(int8_t)(r)))

/* SliderArrowRepeat and SliderDragKnob return a byte, but the original
 * keeps the whole D0 they leave: they are called as returning a long */
typedef int32_t (*ArrowRepeatD0)(Gadget *slider, int16_t x, int16_t y, int16_t picture,
                                 int16_t step);
typedef int32_t (*DragKnobD0)(Gadget *slider, int16_t grab_offset);
#define ARROW_REPEAT_D0  ((ArrowRepeatD0)SliderArrowRepeat)
#define DRAG_KNOB_D0     ((DragKnobD0)SliderDragKnob)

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
 * A flag (message GMSG_SET_FLAG + bit) or the height of a gadget.  For the
 * height only the low word is set: the high word is that of index * 32
 * (sic).
 */
int32_t GadgetQueryHandler(int16_t index, int16_t message)
{
    switch (message) {
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16:
        return ((int8_t)GadgetTable[index].flags & (1 << (message - GMSG_SET_FLAG))) ? 1 : 0;
    case GMSG_HEIGHT:
        return (int32_t)((((int32_t)index << 5) & 0xffff0000L) | (uint16_t)GadgetTable[index].height);
    }
    return 0;
}

/*
 * SliderKnobPos   [$58e2e]
 * Screen position (x, or y when vertical) of the knob for a value.
 */
int16_t SliderKnobPos(Gadget *slider, int16_t value)
{
    int16_t start, other, end, unused;

    VirtualToPixel(slider->x, slider->y, &start, &other);
    if (VERTICAL(slider)) {
        VirtualOffsetToPixel(start, other, 0, slider->width + VIRTUAL_ORIGIN, &unused,
                  &end);
        start = other;
    } else {
        VirtualOffsetToPixel(start, other, slider->width + VIRTUAL_ORIGIN, 0, &end,
                  &unused);
    }
    if (slider->height > 1)
        return (int16_t)(start + (int32_t)value * (end - start) / (slider->height - 1));
    return start;
}

/*
 * SliderDrawKnob   [$58ef2]
 * Moves the knob from old_pos (< 0: not drawn) to new_pos: the bar is
 * redrawn under the old knob (clipped to it), then the knob is drawn.
 */
void SliderDrawKnob(Gadget *slider, int16_t old_pos, int16_t new_pos)
{
    int16_t x, y, unused, bottom;

    if (new_pos == old_pos)
        return;
    if (old_pos >= 0) {
        if (VERTICAL(slider)) {
            x = slider->x;
            y = old_pos;
            /* to the first line of a text row of the screen mode */
            if (ScreenWidth() >= 640)
                y &= ~3;
            else if (ScreenWidth() >= 480)
                y -= y % 3;
            else
                y &= ~1;
            VirtualToPixel(0, slider->y + slider->width, &unused, &bottom);
            if (y >= bottom)
                VirtualOffsetToPixel(x, y, 0, VIRTUAL_ORIGIN - 1, &x, &y);
            DrawVerticalSlider(x, y, 0, 0x2c, 2);
        } else {
            x = old_pos;
            VirtualOffsetToPixel(old_pos, VIRTUAL_ORIGIN, VIRTUAL_ORIGIN + 4, 0, &x, &y);
            SetClipRect(old_pos, VIRTUAL_ORIGIN, x, VIRTUAL_ORIGIN + 0xa0);
            DrawResourcePicture(slider->x, slider->y, (int16_t)slider->image >> 10,
                                slider->image & 0x3ff);
            ResetClipRect();
        }
    }
    if (VERTICAL(slider))
        DrawVerticalSlider(slider->x, new_pos, 0, 0x23, 2);
    else
        DrawResourcePicture(new_pos, slider->y,
                            slider->image ? (int16_t)slider->image >> 10 : 0, KNOB_PICTURE);
}

/*
 * SliderUpdate   [$59060]
 * Keeps *value inside 0..height-1 and moves the knob if it changed from
 * old_value (< 0: the knob is not drawn yet).
 */
void SliderUpdate(Gadget *slider, int16_t old_value)
{
    int16_t value = *slider->value;
    int16_t new_pos, old_pos;

    if (value >= slider->height) {
        value = slider->height - 1;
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
 * Holding the button on an arrow (picture >= 0, drawn at x, y) or on the
 * bar beside the knob (picture < 0: the bar from x to y): every 7 ticks
 * the owner moves the value by `step' and the knob follows.  Paging stops
 * at the knob.  Returns whether the button was released inside.
 */
int8_t SliderArrowRepeat(Gadget *slider, int16_t x, int16_t y, int16_t picture, int16_t step)
{
    int16_t value;
    int16_t mouse_x, mouse_y;
    int16_t left, top, right, bottom;
    int8_t inside, now;
    int32_t next;

    inside = 1;
    if (picture >= 0) {
        DrawResourcePicture(x, y, 0, picture + 1);
        ImageScreenRect(x, y, 0, picture, &left, &top, &right,
                        &bottom);
    } else if (VERTICAL(slider)) {
        VirtualToPixel(slider->x, x, &left, &top);
        VirtualToPixel(slider->x + 6, y, &right, &bottom);
    } else {
        VirtualToPixel(x, slider->y, &left, &top);
        VirtualToPixel(y, slider->y + 6, &right, &bottom);
    }
    next = GetTicks();
    mouse_x = left;
    mouse_y = top;
    do {
        now = left <= mouse_x && mouse_x < right && top <= mouse_y && mouse_y < bottom;
        if (inside != now) {
            inside = now;
            if (picture >= 0)
                DrawResourcePicture(x, y, 0, picture + (inside ? 1 : 0));
        }
        if (inside && GetTicks() >= next) {
            next = GetTicks() + REPEAT_TICKS;
            value = *slider->value;
            if (slider->callback)
                slider->callback(GADGET_INDEX(slider), step);
            SliderUpdate(slider, value);
            if (picture < 0) {
                /* the region ends at the knob now */
                value = SliderKnobPos(slider, *slider->value);
                if (VERTICAL(slider)) {
                    if (step < 0)
                        bottom = value;
                    else
                        VirtualOffsetToPixel(0, value, 0, VIRTUAL_ORIGIN + 4, &value,
                                  &top);
                } else {
                    if (step < 0)
                        right = value;
                    else
                        VirtualOffsetToPixel(value, 0, VIRTUAL_ORIGIN + 4, 0, &left,
                                  &value);
                }
            }
        }
    } while (!InputMouseRelease(&mouse_x, &mouse_y));
    if (inside && picture >= 0)
        DrawResourcePicture(x, y, 0, picture);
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
    int16_t left, top, right, bottom;     /* where the mouse drags */
    int16_t min, max;                      /* range of the knob */
    int16_t unused;
    int16_t pos, drawn, start;
    int16_t mouse_x, mouse_y;
    int8_t released;

    if (VERTICAL(slider)) {
        VirtualToPixel(slider->x - 8, slider->y - 20, &left, &top);
        VirtualToPixel(slider->x + 14, slider->y + slider->width + 20, &right,
                       &bottom);
        VirtualToPixel(0, slider->y, &unused, &min);
        VirtualToPixel(0, slider->y + slider->width, &unused, &max);
        VirtualToPixel(slider->x, 0, &unused, &pos);
    } else {
        VirtualToPixel(slider->x - 20, slider->y - 6, &left, &top);
        VirtualToPixel(slider->x + slider->width + 20, slider->y + 10, &right,
                       &bottom);
        VirtualToPixel(slider->x, 0, &min, &unused);
        VirtualToPixel(slider->x + slider->width, 0, &max, &unused);
    }
    start = drawn = SliderKnobPos(slider, *slider->value);
    do {
        released = InputMouseRelease(&mouse_x, &mouse_y);
        if (mouse_x < left || mouse_x >= right || mouse_y < top || mouse_y >= bottom) {
            pos = start;
        } else {
            pos = VERTICAL(slider) ? mouse_y : mouse_x;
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
    *slider->value = ((int32_t)(pos - min) * (slider->height - 1)
                              + (int16_t)((max - min) >> 1)) / (max - min);
    if (slider->callback)
        slider->callback(GADGET_INDEX(slider), 0);
    drawn = SliderKnobPos(slider, *slider->value);
    if (drawn != pos)
        SliderDrawKnob(slider, pos, drawn);
    return 1;
}

/*
 * SliderHandler   [$5951a]
 * Handler of the slider gadgets.  GMSG_HOTKEY1 sets the value here (the
 * slider has no hotkey), GMSG_VALUE and GMSG_HEIGHT move the knob.
 */
int32_t SliderHandler(Gadget *slider, int16_t message, int32_t arg)
{
    int16_t arg1 = (int16_t)(arg >> 16);
    int16_t arg2 = (int16_t)arg;
    int8_t vertical;
    int16_t dx, dy;
    int16_t knob, start, end, unused;
    int16_t old;
    int32_t result;

    vertical = VERTICAL(slider) ? 1 : 0;
    switch (message) {
    case GMSG_INIT:
        /* the value at most height (not height - 1, sic) */
        if (*slider->value < 0)
            *slider->value = 0;
        else if (*slider->value >= slider->height)
            *slider->value = slider->height;
        break;

    case GMSG_DRAW:
        slider->flags |= GADF_DRAWN;
        DrawResourcePicture(slider->x, slider->y, (int16_t)slider->image >> 10,
                            slider->image & 0x3ff);
        if (vertical) {
            DrawResourcePicture(slider->x, slider->y - 6, 0, 0x17);
            DrawResourcePicture(slider->x, slider->y + slider->width + 2, 0, 0x15);
        } else {
            DrawResourcePicture(slider->x - 5, slider->y, 0, 0xc);
            DrawResourcePicture(slider->x + slider->width + 5, slider->y, 0, 0xe);
        }
        SliderUpdate(slider, -1);
        break;

    case GMSG_HIT:
        VirtualDistance(slider->x, slider->y, arg1, arg2, &dx, &dy);
        if (vertical)
            return dx >= 0 && dx < 4 && dy >= -6 && dy < slider->width + 10;
        return dx >= -6 && dx < slider->width + 10 && dy >= 0 && dy < 4;

    case GMSG_TRACK:
        VirtualDistance(slider->x, slider->y, arg1, arg2, &dx, &dy);
        if (vertical) {
            if (dy < 0) {
                result = ARROW_REPEAT_D0(slider, slider->x, slider->y - 6,
                                         0x17, -1);
                return BYTE_RESULT(result);
            }
            if (dy > slider->width + 4) {
                result = ARROW_REPEAT_D0(slider, slider->x,
                                         slider->y + slider->width + 2, 0x15, 1);
                return BYTE_RESULT(result);
            }
            knob = SliderKnobPos(slider, *slider->value);
            VirtualOffsetToPixel(0, knob, 0, VIRTUAL_ORIGIN + 4, &unused, &end);
            arg1 = arg2;
            start = slider->y;
        } else {
            if (dx < 0) {
                result = ARROW_REPEAT_D0(slider, slider->x - 5, slider->y,
                                         0xc, -1);
                return BYTE_RESULT(result);
            }
            if (dx > slider->width + 4) {
                result = ARROW_REPEAT_D0(slider, slider->x + slider->width + 5,
                                         slider->y, 0xe, 1);
                return BYTE_RESULT(result);
            }
            knob = SliderKnobPos(slider, *slider->value);
            VirtualOffsetToPixel(knob, 0, VIRTUAL_ORIGIN + 4, 0, &end, &unused);
            start = slider->x;
        }
        /* arg1: the mouse along the slider; before the knob, on it, after */
        if (arg1 < knob)
            result = ARROW_REPEAT_D0(slider, start, knob, -1, -2);
        else if (arg1 >= end)
            result = ARROW_REPEAT_D0(slider, end, start + slider->width + 4,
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
        slider->value = (int16_t *)arg;    /* the address is the two words of the message */
        if (old != *slider->value)
            SliderUpdate(slider, old);
        break;

    case GMSG_HEIGHT:
        if (arg1 < 0)
            arg1 = 0;
        if (slider->height != arg1) {
            old = SliderKnobPos(slider, *slider->value);
            slider->height = arg1;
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
 * position (x, y), a button event records where the button went down or
 * up, taken from the last position recorded (not from x, y).  When the
 * release of a click being read has not come yet (Left/RightReleaseTaken),
 * it is filled in now.
 */
void MouseButtonEvent(int16_t code, int16_t x, int16_t y)
{
    switch (code) {
    case IECODE_LBUTTON:
        LeftDownY = MouseY;
        LeftDownX = MouseX;
        LeftClickTaken = 0;
        LeftButtonUp = 0;
        break;
    case IECODE_RBUTTON:
        RightDownY = MouseY;
        RightDownX = MouseX;
        RightClickTaken = 0;
        RightButtonUp = 0;
        break;
    case IECODE_LBUTTON | IECODE_UP_PREFIX:
        LeftUpY = MouseY;
        LeftUpX = MouseX;
        LeftButtonUp = 1;
        if (LeftReleaseTaken) {
            LeftReleaseY = MouseY;
            LeftReleaseX = MouseX;
            LeftReleaseTaken = 0;
        }
        break;
    case IECODE_RBUTTON | IECODE_UP_PREFIX:
        RightUpY = MouseY;
        RightUpX = MouseX;
        RightButtonUp = 1;
        if (RightReleaseTaken) {
            RightReleaseY = MouseY;
            RightReleaseX = MouseX;
            RightReleaseTaken = 0;
        }
        break;
    case IECODE_NOBUTTON:
        MouseY = y;
        MouseX = x;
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
    return (int32_t)events;
}

/*
 * InputPollNop   [$59a70]
 * Empty: called before the mouse state is read; the input handler keeps
 * it up to date.
 */
void InputPollNop(void)
{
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
