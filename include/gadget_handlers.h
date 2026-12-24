/* gadget_handlers.h - module m574F8 ($574F8-$58756): sampled sounds and
 * the message handlers of the user interface gadgets (dialog items).
 * Hand-written interface of src/gadget_handlers.c. */
#ifndef POD_GADGET_HANDLERS_H
#define POD_GADGET_HANDLERS_H

/* a sampled sound (resource): rate, length, then the 8-bit samples */
/* (big-endian, as in the file; on the host the long is not aligned to 4
 * bytes, so it is kept as bytes there: SAMPLE_LENGTH reads it) */
#ifdef POD_HOST
struct Sample {
    uint16_t rate;
    uint8_t length[4];
    uint8_t data[1];
};
#define SAMPLE_LENGTH(s)  BE_GET32((s)->length)
#else
struct Sample {
    uint16_t rate;                         /* samples per second */
    uint32_t length;                       /* bytes of data */
    uint8_t data[1];                       /* signed 8-bit samples */
};
#define SAMPLE_LENGTH(s)  ((s)->length)
#endif

/* messages sent to the handler of a gadget: handler(gadget, message, ...) */
#define GMSG_INIT          0    /* the dialog starts */
#define GMSG_DRAW          1    /* draw it */
#define GMSG_HIT           2    /* (y, x) inside it? (pixels, row first) */
#define GMSG_TRACK         3    /* clicked at (y, x): follow the mouse until released */
#define GMSG_ACTIVATE      4    /* chosen: tell the owner (callback) */
#define GMSG_HOTKEY        5    /* (key) is its hotkey? */
#define GMSG_END           6    /* the dialog ends */
#define GMSG_TICK          7    /* button held down: auto repeat */
#define GMSG_SET_FLAG   0x10    /* + bit: set a flag (redraw if it changes) */
#define GMSG_CLEAR_FLAG 0x18    /* + bit: clear a flag */
#define GMSG_DISABLE    (GMSG_SET_FLAG + 0)     /* set GADF_DISABLED */
#define GMSG_ENABLE     (GMSG_CLEAR_FLAG + 0)   /* clear GADF_DISABLED */
#define GMSG_HOTKEY1    0x20    /* (key) */
#define GMSG_HOTKEY2    0x21
#define GMSG_CALLBACK   0x22    /* (function) */
#define GMSG_VALUE      0x23    /* (pointer) */
#define GMSG_WIDTH      0x24    /* Gadget.width */
#define GMSG_IMAGE      0x25
#define GMSG_COLOUR     0x26
#define GMSG_TEXT       0x27    /* (string) */
#define GMSG_POSITION   0x28    /* (top, left): virtual coordinates, row first */
#define GMSG_POINTER    0x29    /* mouse pointer image */
#define GMSG_HEIGHT     0x2A    /* Gadget.height */
#define GMSG_CLASS      0x2B    /* (class number): handler of a standard class */
#define GMSG_HANDLER    0x2C    /* (function) */

/* Gadget.flags */
#define GADF_DISABLED   0x01    /* drawn ghosted, not selectable */
#define GADF_HIDDEN     0x02    /* not drawn, not selectable */
#define GADF_ON         0x04    /* check box / radio button set; repeat button */
#define GADF_PRESSED    0x08    /* drawn pressed while the mouse tracks it */
#define GADF_EXIT       0x10    /* activating it ends the dialog */
#define GADF_UNDERLINE  0x20    /* first letter of the label in the hotkey colour */
#define GADF_HORIZONTAL 0x40    /* slider: horizontal (along the row); button: label
                                   not centred; underlined button (find_in_area.c):
                                   label in white, no hot-key letter; area: the
                                   owner tests the hits */
#define GADF_DRAWN      0x80    /* up to date on screen (cleared: redraw) */

/* index of a gadget in GadgetTable, the argument of the owner callbacks */
#ifdef POD_HOST
#define GADGET_INDEX(g)  ((int16_t)((g) - GadgetTable))   /* a Gadget is not 32 bytes */
#else
#define GADGET_INDEX(g)  ((int16_t)(((int32_t)(g) - (int32_t)GadgetTable) >> 5))
#endif

void AllocSampleBuffer(void);
void FreeSampleBuffer(void);
void SetSampleLibrary(int16_t library);
void PlaySampleAtRate(int16_t sample, int16_t rate, int16_t times);
void PlaySampleRepeat(int16_t times, int16_t sample, int16_t unused1, int16_t unused2,
                      int16_t repeat);
void PlaySampleTimes(int16_t times, void *sample);
void PlaySample(void *sample);
int8_t HotkeyMatches(int16_t hotkey, int16_t key);
void DrawGadgetFrame(Gadget *gadget, int16_t picture);
int32_t GadgetDefaultHandler(Gadget *gadget, int16_t message, int32_t arg);
int32_t ButtonGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
void RadioGroupGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
int32_t RadioButtonGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
void CheckBoxGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
int16_t AreaGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
int32_t LabelGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
void HotkeyGadgetHandler(Gadget *gadget, int16_t message, int16_t arg1, int16_t arg2);
void InitGadgets(int16_t max_gadgets);

#endif
