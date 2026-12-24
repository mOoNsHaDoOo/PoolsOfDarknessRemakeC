/* slider.h - module m58D6A ($58D6A-$59B56): messages to a range of
 * gadgets, the slider gadget, the mouse buttons seen by the input handler
 * and the opening of input.device.  Hand-written interface of
 * src/slider.c. */
#ifndef POD_SLIDER_H
#define POD_SLIDER_H

/* the parts of the exec and input.device structures used */
struct PodIOStdReq {                    /* struct IOStdReq */
#ifdef POD_HOST
    /* (host: the message node takes 24 bytes, its name being a pointer of
     * 8: the fields that follow are where they are in the other requests,
     * struct TimeRequest, IOStdRequest and PodIOAudio, so that host/ can
     * read any request through this one) */
    uint8_t node[24];
#else
    uint8_t node[14];
#endif
    void *reply_port;                   /* $0E */
    uint16_t length;
    void *device;
    void *unit;
    uint16_t command;                      /* $1C */
    uint8_t flags;
    int8_t error;
    uint32_t actual;
    uint32_t io_length;                    /* $24 */
    void *data;                         /* $28 */
    uint32_t offset;
};

struct PodInterrupt {                   /* struct Interrupt */
    int32_t succ, pred;
    uint8_t type;
    int8_t pri;                           /* $09 */
    char *name;
    void *data;                         /* $0E is_Data */
    void *code;                         /* $12 is_Code */
};

struct PodInputEvent {                  /* struct InputEvent */
    struct PodInputEvent *next;
    uint8_t class;                      /* $04 IECLASS_ */
    uint8_t subclass;
    uint16_t code;                      /* $06 */
    uint16_t qualifier;                 /* $08 */
    int16_t x;                          /* $0A */
    int16_t y;                          /* $0C */
    int32_t time[2];
};

void GadgetBroadcast(int16_t first, int16_t last, int16_t message, int16_t arg1, int16_t arg2);
int32_t GadgetQueryHandler(int16_t index, int16_t message);
int16_t SliderKnobPos(Gadget *slider, int16_t value);
void SliderDrawKnob(Gadget *slider, int16_t old_pos, int16_t new_pos);
void SliderUpdate(Gadget *slider, int16_t old_value);
int8_t SliderArrowRepeat(Gadget *slider, int16_t y, int16_t x, int16_t picture, int16_t step);
int8_t SliderDragKnob(Gadget *slider, int16_t grab_offset);
#ifdef POD_HOST
int32_t SliderHandler(Gadget *slider, int16_t message, int16_t high, int16_t low);
#else
int32_t SliderHandler(Gadget *slider, int16_t message, int32_t arg);
#endif
void MouseButtonEvent(int16_t code, int16_t y, int16_t x);
int32_t __saveds InputHandler(struct PodInputEvent *events);
void InputPollNop(void);
void OpenInput(void);

#endif
