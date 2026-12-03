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

extern Gadget *GadgetTable;             /* $77F8A */
extern uint8_t GadgetsActive;             /* $7572B */

/* mouse state kept by MouseButtonEvent (positions as words) */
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
extern uint8_t LeftReleaseTaken;          /* $75780 release of the left click not come yet / read */
extern uint8_t RightReleaseTaken;         /* $7577F */
extern uint8_t LastClickRight;            /* $75785 */
extern uint8_t ShiftHeld;                 /* $7577E */

/* input.device */
extern struct PodIOStdReq *InputRequest;    /* $75764 */
extern struct PodInterrupt InputInterrupt;   /* $7574E the input handler */
extern struct PointerSprite *PointerImage;      /* $7577A sprite data of the pointer */
extern struct PointerSprite *BlankPointerData;  /* $75776 an empty sprite */
extern int16_t PointerShowCount;           /* $77F8E */
extern uint8_t InputOpen;                 /* $73F62 */

extern __far char StrInputDevice[];     /* $59B48 */

#define IND_ADDHANDLER          9
#define INPUT_HANDLER_PRI       49      /* $31 (Intuition's handler has 50) */
#define MEMF_PUBLIC_CHIP_CLEAR  0x10003
#define POINTER_SIZE            0x4c

#define IECLASS_RAWMOUSE  2
#define IEQUALIFIER_SHIFT 3             /* left or right shift */

/* mouse codes */
#define LEFT_DOWN     0x68
#define RIGHT_DOWN    0x69
#define LEFT_UP       0xe8
#define RIGHT_UP      0xe9
#define MOUSE_MOVE    0xff

#define VIRTUAL_REL   8000              /* see GadgetHandler1 */
#define KNOB_PICTURE  0x13
#define REPEAT_TICKS  7

#define CALLBACK(g)   (*(CODE *)(g)->callback)
#define VERTICAL(g)   ((g)->flags & GADF_VERTICAL)

/* a vertical slider is drawn by a function that does nothing (the
 * original passes it the position and a picture) */
#define DrawVerticalSlider(x, y, lib, pic, n) \
    ((void (*)(int16_t, int16_t, int16_t, int16_t, int16_t))SliderHookNop)(x, y, lib, pic, n)

/* the original sign-extends the byte result to a word and returns the
 * whole register: the high word is whatever the callee left there (sic) */
#define BYTE_RESULT(r)  ((int32_t)(((r) & 0xffff0000L) | (uint16_t)(int16_t)(int8_t)(r)))

/*
 * GadgetBroadcast   [$58d6a]
 * Sends a message to the gadgets first..last.
 */
void GadgetBroadcast(int16_t first, int16_t last, int16_t message, int16_t arg1, int16_t arg2)
{
    if (!GadgetsActive)
        return;
    for (; first <= last; first++)
        (*(CODE *)GadgetTable[first].handler)(&GadgetTable[first], message, arg1, arg2);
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

    VirtualToPixel(slider->x, slider->y, (uint8_t *)&start, (uint8_t *)&other);
    if (VERTICAL(slider)) {
        VirtualOffsetToPixel(start, other, 0, slider->width + VIRTUAL_REL, (uint8_t *)&unused,
                  (uint8_t *)&end);
        start = other;
    } else {
        VirtualOffsetToPixel(start, other, slider->width + VIRTUAL_REL, 0, (uint8_t *)&end,
                  (uint8_t *)&unused);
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
            VirtualToPixel(0, slider->y + slider->width, (uint8_t *)&unused, (uint8_t *)&bottom);
            if (y >= bottom)
                VirtualOffsetToPixel(x, y, 0, VIRTUAL_REL - 1, (uint8_t *)&x, (uint8_t *)&y);
            DrawVerticalSlider(x, y, 0, 0x2c, 2);
        } else {
            x = old_pos;
            VirtualOffsetToPixel(old_pos, VIRTUAL_REL, VIRTUAL_REL + 4, 0, (uint8_t *)&x, (uint8_t *)&y);
            SetClipRect(old_pos, VIRTUAL_REL, x, VIRTUAL_REL + 0xa0);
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
    int16_t value = *(int16_t *)slider->value;
    int16_t new_pos, old_pos;

    if (value >= slider->height) {
        value = slider->height - 1;
        *(int16_t *)slider->value = value;
    }
    if (value < 0) {
        value = 0;
        *(int16_t *)slider->value = value;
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
        ImageScreenRect(x, y, 0, picture, (uint8_t *)&left, (uint8_t *)&top, (int32_t)&right,
                        (int32_t)&bottom);
    } else if (VERTICAL(slider)) {
        VirtualToPixel(slider->x, x, (uint8_t *)&left, (uint8_t *)&top);
        VirtualToPixel(slider->x + 6, y, (uint8_t *)&right, (uint8_t *)&bottom);
    } else {
        VirtualToPixel(x, slider->y, (uint8_t *)&left, (uint8_t *)&top);
        VirtualToPixel(y, slider->y + 6, (uint8_t *)&right, (uint8_t *)&bottom);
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
            value = *(int16_t *)slider->value;
            if (slider->callback)
                CALLBACK(slider)(GADGET_INDEX(slider), step);
            SliderUpdate(slider, value);
            if (picture < 0) {
                /* the region ends at the knob now */
                value = SliderKnobPos(slider, *(int16_t *)slider->value);
                if (VERTICAL(slider)) {
                    if (step < 0)
                        bottom = value;
                    else
                        VirtualOffsetToPixel(0, value, 0, VIRTUAL_REL + 4, (uint8_t *)&value,
                                  (uint8_t *)&top);
                } else {
                    if (step < 0)
                        right = value;
                    else
                        VirtualOffsetToPixel(value, 0, VIRTUAL_REL + 4, 0, (uint8_t *)&left,
                                  (uint8_t *)&value);
                }
            }
        }
    } while (!InputMouseRelease((int32_t)&mouse_x, (int32_t)&mouse_y));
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
        VirtualToPixel(slider->x - 8, slider->y - 20, (uint8_t *)&left, (uint8_t *)&top);
        VirtualToPixel(slider->x + 14, slider->y + slider->width + 20, (uint8_t *)&right,
                       (uint8_t *)&bottom);
        VirtualToPixel(0, slider->y, (uint8_t *)&unused, (uint8_t *)&min);
        VirtualToPixel(0, slider->y + slider->width, (uint8_t *)&unused, (uint8_t *)&max);
        VirtualToPixel(slider->x, 0, (uint8_t *)&unused, (uint8_t *)&pos);
    } else {
        VirtualToPixel(slider->x - 20, slider->y - 6, (uint8_t *)&left, (uint8_t *)&top);
        VirtualToPixel(slider->x + slider->width + 20, slider->y + 10, (uint8_t *)&right,
                       (uint8_t *)&bottom);
        VirtualToPixel(slider->x, 0, (uint8_t *)&min, (uint8_t *)&unused);
        VirtualToPixel(slider->x + slider->width, 0, (uint8_t *)&max, (uint8_t *)&unused);
    }
    start = drawn = SliderKnobPos(slider, *(int16_t *)slider->value);
    do {
        released = InputMouseRelease((int32_t)&mouse_x, (int32_t)&mouse_y);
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
    *(int16_t *)slider->value = ((int32_t)(pos - min) * (slider->height - 1)
                              + (int16_t)((max - min) >> 1)) / (max - min);
    if (slider->callback)
        CALLBACK(slider)(GADGET_INDEX(slider), 0);
    drawn = SliderKnobPos(slider, *(int16_t *)slider->value);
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
        if (*(int16_t *)slider->value < 0)
            *(int16_t *)slider->value = 0;
        else if (*(int16_t *)slider->value >= slider->height)
            *(int16_t *)slider->value = slider->height;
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
        VirtualDistance(slider->x, slider->y, arg1, arg2, (uint8_t *)&dx, (uint8_t *)&dy);
        if (vertical)
            return dx >= 0 && dx < 4 && dy >= -6 && dy < slider->width + 10;
        return dx >= -6 && dx < slider->width + 10 && dy >= 0 && dy < 4;

    case GMSG_TRACK:
        VirtualDistance(slider->x, slider->y, arg1, arg2, (uint8_t *)&dx, (uint8_t *)&dy);
        if (vertical) {
            if (dy < 0) {
                result = (*(CODE *)SliderArrowRepeat)(slider, slider->x, slider->y - 6,
                                                      0x17, -1);
                return BYTE_RESULT(result);
            }
            if (dy > slider->width + 4) {
                result = (*(CODE *)SliderArrowRepeat)(slider, slider->x,
                                                      slider->y + slider->width + 2, 0x15, 1);
                return BYTE_RESULT(result);
            }
            knob = SliderKnobPos(slider, *(int16_t *)slider->value);
            VirtualOffsetToPixel(0, knob, 0, VIRTUAL_REL + 4, (uint8_t *)&unused, (uint8_t *)&end);
            arg1 = arg2;
            start = slider->y;
        } else {
            if (dx < 0) {
                result = (*(CODE *)SliderArrowRepeat)(slider, slider->x - 5, slider->y,
                                                      0xc, -1);
                return BYTE_RESULT(result);
            }
            if (dx > slider->width + 4) {
                result = (*(CODE *)SliderArrowRepeat)(slider, slider->x + slider->width + 5,
                                                      slider->y, 0xe, 1);
                return BYTE_RESULT(result);
            }
            knob = SliderKnobPos(slider, *(int16_t *)slider->value);
            VirtualOffsetToPixel(knob, 0, VIRTUAL_REL + 4, 0, (uint8_t *)&end, (uint8_t *)&unused);
            start = slider->x;
        }
        /* arg1: the mouse along the slider; before the knob, on it, after */
        if (arg1 < knob)
            result = (*(CODE *)SliderArrowRepeat)(slider, start, knob, -1, -2);
        else if (arg1 >= end)
            result = (*(CODE *)SliderArrowRepeat)(slider, end, start + slider->width + 4,
                                                  -1, 2);
        else
            result = (*(CODE *)SliderDragKnob)(slider, knob - arg1);
        return BYTE_RESULT(result);

    case GMSG_ACTIVATE:
    case GMSG_HOTKEY:
        break;

    case GMSG_HOTKEY1:                  /* set the value */
        old = *(int16_t *)slider->value;
        if (arg1 != old) {
            *(int16_t *)slider->value = arg1;
            SliderUpdate(slider, old);
        }
        break;

    case GMSG_VALUE:
        old = *(int16_t *)slider->value;
        slider->value = arg;
        if (old != *(int16_t *)slider->value)
            SliderUpdate(slider, old);
        break;

    case GMSG_HEIGHT:
        if (arg1 < 0)
            arg1 = 0;
        if (slider->height != arg1) {
            old = SliderKnobPos(slider, *(int16_t *)slider->value);
            slider->height = arg1;
            if (*(int16_t *)slider->value >= arg1)
                *(int16_t *)slider->value = arg1 - 1;
            SliderDrawKnob(slider, old, SliderKnobPos(slider, *(int16_t *)slider->value));
        }
        break;

    default:
        return GadgetDefaultHandler(slider, message, arg);
    }
    return 0;
}

/*
 * MouseButtonEvent   [$5995a]
 * A mouse event from the input handler: where each button went down and
 * up, the pointer position.  When the release of a click being read has
 * not come yet (Left/RightReleaseTaken), it is filled in now.
 */
void MouseButtonEvent(int16_t code, int16_t x, int16_t y)
{
    switch (code) {
    case LEFT_DOWN:
        LeftDownY = MouseY;
        LeftDownX = MouseX;
        LeftClickTaken = 0;
        LeftButtonUp = 0;
        break;
    case RIGHT_DOWN:
        RightDownY = MouseY;
        RightDownX = MouseX;
        RightClickTaken = 0;
        RightButtonUp = 0;
        break;
    case LEFT_UP:
        LeftUpY = MouseY;
        LeftUpX = MouseX;
        LeftButtonUp = 1;
        if (LeftReleaseTaken) {
            LeftReleaseY = MouseY;
            LeftReleaseX = MouseX;
            LeftReleaseTaken = 0;
        }
        break;
    case RIGHT_UP:
        RightUpY = MouseY;
        RightUpX = MouseX;
        RightButtonUp = 1;
        if (RightReleaseTaken) {
            RightReleaseY = MouseY;
            RightReleaseX = MouseX;
            RightReleaseTaken = 0;
        }
        break;
    case MOUSE_MOVE:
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
    OpenDevice((int32_t)StrInputDevice, 0, (int32_t)InputRequest, 0);
    InputInterrupt.data = NULL;
    InputInterrupt.code = (void *)InputHandlerEntry;
    InputInterrupt.pri = INPUT_HANDLER_PRI;
    InputRequest->command = IND_ADDHANDLER;
    InputRequest->data = &InputInterrupt;
    DoIO((int32_t)InputRequest);
    PointerImage = (struct PointerSprite *)AllocMem(POINTER_SIZE, MEMF_PUBLIC_CHIP_CLEAR);
    BlankPointerData = (struct PointerSprite *)AllocMem(POINTER_SIZE, MEMF_PUBLIC_CHIP_CLEAR);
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
