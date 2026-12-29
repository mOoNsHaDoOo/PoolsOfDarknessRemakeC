/* devices.c - the I/O requests of exec and the devices the game opens, on
 * the host (docs/PORTING.md, phase 2):
 *
 *   timer.device     TR_GETSYSTIME from the SDL clock, TR_ADDREQUEST
 *                    completed when its time has passed
 *   input.device     IND_ADDHANDLER: the handler gets the events made from
 *                    the SDL events (host/events.c)
 *   console.device   CMD_READ gets the characters of the keys, converted
 *                    with the key map (CD_ASKKEYMAP gives a US map, the game
 *                    changes the keypad with CD_SETKEYMAP); CMD_WRITE is
 *                    thrown away
 *   gameport.device  the joystick of an SDL game controller (phase 7,
 *                    host/events.c): GPD_SETCTYPE, GPD_ASKCTYPE,
 *                    GPD_SETTRIGGER (with its timeout, phase 8),
 *                    GPD_ASKTRIGGER, GPD_READEVENT
 *                    completed with the next change of button or direction
 *   audio.device     channels are allocated; the writes are played by
 *                    Paula (host/audio.c, phase 4) and complete when their
 *                    samples have been played; ADCMD_PERVOL, CMD_FLUSH,
 *                    CMD_RESET, ADCMD_FINISH, CMD_READ
 *
 * On the Amiga every request starts with the same IORequest; on the host
 * each request structure of the game (struct TimeRequest, PodIOStdReq,
 * IOStdRequest, PodIOAudio) has its own layout (8-byte pointers, int32_t
 * nodes).  Each device has a base of its own, and the type of a request is
 * known from the device field: at the place of PodIOStdReq for input and
 * console, at the place of the others for timer, gameport and audio.
 *
 * A request that completes at once keeps IOF_QUICK and is not replied (if
 * the caller asked for quick I/O); one that has to wait loses IOF_QUICK
 * and is replied to its port when done (by HostDevicesPoll), as exec does.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "pod_amiga.h"

#define REQUEST_SIZE   0x100            /* any IORequest of the game fits */
#define BASE_SIZE      0x100

#define CMD_RESET      1
#define CMD_UPDATE     4
#define CMD_CLEAR      5
#define CMD_STOP       6
#define CMD_START      7
#define CMD_FLUSH      8

#define IOERR_OPENFAIL (-1)
#define IOERR_ABORTED  (-2)
#define IOERR_NOCMD    (-3)

#define TR_ADDREQUEST  9
#define TR_GETSYSTIME  10
#define TR_SETSYSTIME  11

#define IND_ADDHANDLER 9
#define IND_REMHANDLER 10
#define IND_WRITEEVENT 11

#define CD_ASKKEYMAP         9
#define CD_SETKEYMAP         10
#define CD_ASKDEFAULTKEYMAP  11
#define CD_SETDEFAULTKEYMAP  12

#define GPD_READEVENT  9
#define GPD_ASKCTYPE   10
#define GPD_SETCTYPE   11
#define GPD_ASKTRIGGER 12
#define GPD_SETTRIGGER 13
#define GPCT_ABSJOYSTICK  3
#define GPCT_RELJOYSTICK  2
#define GPTF_DOWNKEYS  1
#define GPTF_UPKEYS    2
#define IECLASS_RAWMOUSE  2
#define IECODE_LBUTTON    0x68
#define IECODE_UP_PREFIX  0x80
#define IECODE_NOBUTTON   0xff
#define JOY_QUEUE      16

#define ADCMD_FREE      9
#define ADCMD_FINISH    11
#define ADCMD_LOCK      13
#define ADCMD_PERVOL    12
#define ADCMD_ALLOCATE  32

#define IECLASS_RAWKEY  1
#define IEQUALIFIER_SHIFT     0x0003
#define IEQUALIFIER_CAPSLOCK  0x0004
#define IEQUALIFIER_CONTROL   0x0008
#define CSI             0x9b

#define NEVER           (~(uint64_t)0)

enum { DEV_NONE, DEV_TIMER, DEV_INPUT, DEV_CONSOLE, DEV_GAMEPORT, DEV_AUDIO, DEV_COUNT };

static const char *const device_names[DEV_COUNT] = {
    NULL, "timer.device", "input.device", "console.device", "gameport.device", "audio.device"
};

static void *bases[DEV_COUNT];

/* ---- the fields of a request, whatever its structure */

struct Req {
    int kind;
    void **reply_port;
    void **device;
    uint16_t *command;
    uint8_t *flags;
    int8_t *error;
};

static int kind_of(void *request)
{
    struct PodIOStdReq *std = request;
    struct TimeRequest *other = request;

    if (request == NULL)
        return DEV_NONE;
    if (std->device != NULL && std->device == bases[DEV_INPUT])
        return DEV_INPUT;
    if (std->device != NULL && std->device == bases[DEV_CONSOLE])
        return DEV_CONSOLE;
    if (other->device == NULL)
        return DEV_NONE;
    if (other->device == bases[DEV_TIMER])
        return DEV_TIMER;
    if (other->device == bases[DEV_GAMEPORT])
        return DEV_GAMEPORT;
    if (other->device == bases[DEV_AUDIO])
        return DEV_AUDIO;
    return DEV_NONE;
}

static void view_as(void *request, int kind, struct Req *r)
{
    struct PodIOStdReq *std = request;
    struct PodIOAudio *audio = request;
    struct TimeRequest *timer = request;
    struct IOStdRequest *game = request;

    r->kind = kind;
    switch (kind) {
    case DEV_INPUT:
    case DEV_CONSOLE:
        r->reply_port = &std->reply_port;
        r->device = &std->device;
        r->command = &std->command;
        r->flags = &std->flags;
        r->error = &std->error;
        break;
    case DEV_TIMER:
        r->reply_port = &timer->reply_port;
        r->device = &timer->device;
        r->command = &timer->command;
        r->flags = &timer->flags;
        r->error = &timer->error;
        break;
    case DEV_GAMEPORT:
        r->reply_port = &game->reply_port;
        r->device = &game->device;
        r->command = &game->command;
        r->flags = &game->flags;
        r->error = &game->error;
        break;
    default:                            /* DEV_AUDIO, and the requests of no device */
        r->reply_port = &audio->reply_port;
        r->device = &audio->device;
        r->command = &audio->command;
        r->flags = &audio->flags;
        r->error = &audio->error;
        break;
    }
}

static int view(void *request, struct Req *r)
{
    view_as(request, kind_of(request), r);
    return r->kind;
}

/* ReplyMsg: the only messages the game replies itself are the write
 * requests of the music driver (struct PodIOAudio) */
void *HostReplyPortOf(void *message)
{
    struct Req r;

    view(message, &r);
    return *r.reply_port;
}

/* ---- requests in progress */

struct Pending {
    void *request;
    int kind;
    uint64_t due;                       /* NEVER: until something ends it */
    int lock;                           /* audio: ADCMD_LOCK (else a write, in host/audio.c) */
};

static struct Pending *pending;
static int pending_count, pending_room;

static int find_pending(void *request)
{
    int i;

    for (i = 0; i < pending_count; i++)
        if (pending[i].request == request)
            return i;
    return -1;
}

static struct Pending *add_pending(void *request, int kind, uint64_t due)
{
    struct Pending *p;
    struct Req r;

    if (pending_count == pending_room) {
        pending_room = pending_room != 0 ? 2 * pending_room : 32;
        pending = realloc(pending, (size_t)pending_room * sizeof(*pending));
        if (pending == NULL)
            HostFatal("no memory for the I/O requests");
    }
    p = &pending[pending_count++];
    memset(p, 0, sizeof(*p));
    p->request = request;
    p->kind = kind;
    p->due = due;
    view_as(request, kind, &r);
    *r.flags &= ~IOF_QUICK;             /* it will be replied */
    return p;
}

/* ends a request in progress: the error, and the reply to its port */
static void complete(int index, int error, uint64_t now)
{
    struct Pending p = pending[index];
    struct Req r;

    memmove(&pending[index], &pending[index + 1],
            (size_t)(pending_count - index - 1) * sizeof(*pending));
    pending_count--;
    view_as(p.request, p.kind, &r);
    *r.error = (int8_t)error;
    if (p.kind == DEV_AUDIO && !p.lock)
        HostAudioRemove(p.request);     /* (AbortIO, CloseDevice: Paula lets it go) */
    HostPortPut(*r.reply_port, p.request);
}

/* forgets a request without replying it (CloseDevice) */
static void drop_pending(void *request)
{
    int i = find_pending(request);

    if (i >= 0) {
        memmove(&pending[i], &pending[i + 1], (size_t)(pending_count - i - 1) * sizeof(*pending));
        pending_count--;
    }
}

uint64_t HostDevicesNextDue(void)
{
    uint64_t due = HostAudioNextDue();
    int i;

    for (i = 0; i < pending_count; i++)
        if (pending[i].due < due)
            due = pending[i].due;
    return due;
}

/* ---- timer.device */

static int timer_begin(void *request, uint16_t command)
{
    struct TimeRequest *tr = request;
    uint64_t now, t;

    switch (command) {
    case TR_ADDREQUEST:
        t = (uint64_t)tr->seconds * 1000000 + tr->micros;
        add_pending(request, DEV_TIMER, HostMicros() + t);
        return 1;
    case TR_GETSYSTIME:
        HostPoll();                     /* the game's clock: busy waits read it */
        now = HostMicros();
        tr->seconds = HostEpochSeconds() + (uint32_t)(now / 1000000);
        tr->micros = (uint32_t)(now % 1000000);
        return 0;
    case TR_SETSYSTIME:
        return 0;
    default:
        return IOERR_NOCMD;
    }
}

/* ---- input.device */

#define MAX_HANDLERS 4

static struct PodInterrupt *handlers[MAX_HANDLERS];
static int handler_count;

static int input_begin(void *request, uint16_t command)
{
    struct PodIOStdReq *req = request;
    struct PodInterrupt *is = req->data;
    struct PodInputEvent *ev;
    int i;

    switch (command) {
    case IND_ADDHANDLER:
        if (handler_count == MAX_HANDLERS)
            return IOERR_NOCMD;
        for (i = handler_count; i > 0 && handlers[i - 1]->pri < is->pri; i--)
            handlers[i] = handlers[i - 1];
        handlers[i] = is;
        handler_count++;
        HOST_TRACE("input.device: handler %p added", (void *)is);
        return 0;
    case IND_REMHANDLER:
        for (i = 0; i < handler_count; i++)
            if (handlers[i] == is) {
                memmove(&handlers[i], &handlers[i + 1],
                        (size_t)(handler_count - i - 1) * sizeof(handlers[0]));
                handler_count--;
                break;
            }
        return 0;
    case IND_WRITEEVENT:
        ev = req->data;
        HostInputEvent(ev->class, ev->code, ev->qualifier, ev->x, ev->y);
        return 0;
    default:
        return 0;
    }
}

/* one event through the handlers, highest priority first (each gets the
 * list the previous one returned) */
void HostInputEvent(int ie_class, int code, int qualifier, int x, int y)
{
    static struct PodInputEvent event;
    struct PodInputEvent *list = &event;
    struct PodInterrupt *is;
    int i;

    memset(&event, 0, sizeof(event));
    event.class = (uint8_t)ie_class;
    event.code = (uint16_t)code;
    event.qualifier = (uint16_t)qualifier;
    event.x = (int16_t)x;
    event.y = (int16_t)y;
    event.time[0] = (int32_t)(HostMicros() / 1000000);
    event.time[1] = (int32_t)(HostMicros() % 1000000);
    for (i = 0; i < handler_count && list != NULL; i++) {
        is = handlers[i];
        list = LONG_TO_ADDR(struct PodInputEvent *,
                            ((int32_t (*)(struct PodInputEvent *, void *))(AnyFunction)is->code)
                            (list, is->data));
    }
}

/* ---- console.device */

#define CONSOLE_BUFFER 256

/* the key map of the console: a US keyboard (raw keys $00-$3F; the
 * others are converted in console_convert) */
static struct PodKeyMapEntry us_lo_map[0x40];
static uint8_t us_lo_types[0x40], us_lo_capsable[8], us_lo_repeatable[8];
static uint8_t us_hi_types[0x38], us_hi_capsable[7], us_hi_repeatable[7];
static uint32_t us_hi_map[0x38];
static struct PodKeyMap default_keymap, console_keymap;

static uint8_t console_chars[CONSOLE_BUFFER];
static int console_head, console_count;
static void *console_last_read;         /* the last read completed */

/* raw key, unshifted and shifted characters of the US map */
static const char us_keys[][3] = {
    { 0x00, '`', '~' }, { 0x01, '1', '!' }, { 0x02, '2', '@' }, { 0x03, '3', '#' },
    { 0x04, '4', '$' }, { 0x05, '5', '%' }, { 0x06, '6', '^' }, { 0x07, '7', '&' },
    { 0x08, '8', '*' }, { 0x09, '9', '(' }, { 0x0a, '0', ')' }, { 0x0b, '-', '_' },
    { 0x0c, '=', '+' }, { 0x0d, '\\', '|' }, { 0x0f, '0', '0' },
    { 0x10, 'q', 'Q' }, { 0x11, 'w', 'W' }, { 0x12, 'e', 'E' }, { 0x13, 'r', 'R' },
    { 0x14, 't', 'T' }, { 0x15, 'y', 'Y' }, { 0x16, 'u', 'U' }, { 0x17, 'i', 'I' },
    { 0x18, 'o', 'O' }, { 0x19, 'p', 'P' }, { 0x1a, '[', '{' }, { 0x1b, ']', '}' },
    { 0x1d, '1', '1' }, { 0x1e, '2', '2' }, { 0x1f, '3', '3' },
    { 0x20, 'a', 'A' }, { 0x21, 's', 'S' }, { 0x22, 'd', 'D' }, { 0x23, 'f', 'F' },
    { 0x24, 'g', 'G' }, { 0x25, 'h', 'H' }, { 0x26, 'j', 'J' }, { 0x27, 'k', 'K' },
    { 0x28, 'l', 'L' }, { 0x29, ';', ':' }, { 0x2a, '\'', '"' },
    { 0x2d, '4', '4' }, { 0x2e, '5', '5' }, { 0x2f, '6', '6' },
    { 0x31, 'z', 'Z' }, { 0x32, 'x', 'X' }, { 0x33, 'c', 'C' }, { 0x34, 'v', 'V' },
    { 0x35, 'b', 'B' }, { 0x36, 'n', 'N' }, { 0x37, 'm', 'M' }, { 0x38, ',', '<' },
    { 0x39, '.', '>' }, { 0x3a, '/', '?' }, { 0x3c, '.', '.' },
    { 0x3d, '7', '7' }, { 0x3e, '8', '8' }, { 0x3f, '9', '9' },
};

static void keymap_init(void)
{
    size_t i;
    struct PodKeyMapEntry *e;

    for (i = 0; i < sizeof(us_keys) / sizeof(us_keys[0]); i++) {
        e = &us_lo_map[(int)us_keys[i][0]];
        e->chars[3] = (uint8_t)us_keys[i][1];       /* unshifted (low byte) */
        e->chars[2] = (uint8_t)us_keys[i][2];       /* shifted */
        e->chars[1] = (uint8_t)us_keys[i][1];       /* alt */
        e->chars[0] = (uint8_t)us_keys[i][2];       /* shift alt */
        us_lo_types[(int)us_keys[i][0]] = 3;        /* KCF_SHIFT | KCF_ALT */
    }
    default_keymap.lo_types = us_lo_types;
    default_keymap.lo_map = us_lo_map;
    default_keymap.lo_capsable = us_lo_capsable;
    default_keymap.lo_repeatable = us_lo_repeatable;
    default_keymap.hi_types = us_hi_types;
    default_keymap.hi_map = us_hi_map;
    default_keymap.hi_capsable = us_hi_capsable;
    default_keymap.hi_repeatable = us_hi_repeatable;
    console_keymap = default_keymap;
}

static void console_put(const char *s, int n)
{
    int i;

    for (i = 0; i < n && console_count < CONSOLE_BUFFER; i++) {
        console_chars[(console_head + console_count) % CONSOLE_BUFFER] = (uint8_t)s[i];
        console_count++;
    }
}

/* the characters of a raw key (none for a release or a qualifier key) */
static int console_convert(int code, int qualifier, char *out)
{
    static const char *const hi_keys[0x20] = {
        " ", "\b", "\t", "\r", "\r", "\033", "\177", NULL,
        NULL, NULL, "-", NULL, NULL, NULL, NULL, NULL,
        NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
        NULL, NULL, "(", ")", "/", "*", "+", NULL,
    };
    int shift = (qualifier & IEQUALIFIER_SHIFT) != 0;
    struct PodKeyMapEntry *e;
    uint8_t c;

    if (code & 0x80)
        return 0;
    if (code < 0x40) {
        if (console_keymap.lo_map == NULL)
            return 0;
        e = &console_keymap.lo_map[code];
        if ((qualifier & IEQUALIFIER_CAPSLOCK) && e->chars[3] >= 'a' && e->chars[3] <= 'z')
            shift = 1;
        c = shift ? e->chars[2] : e->chars[3];
        if (c == 0)
            return 0;
        if ((qualifier & IEQUALIFIER_CONTROL) && (c & 0x40))
            c &= 0x1f;
        out[0] = (char)c;
        return 1;
    }
    out[0] = (char)CSI;
    switch (code) {
    case 0x4c:                          /* cursor up */
        out[1] = shift ? 'T' : 'A';
        return 2;
    case 0x4d:                          /* cursor down */
        out[1] = shift ? 'S' : 'B';
        return 2;
    case 0x4e:                          /* cursor right */
        if (shift) {
            memcpy(out + 1, " @", 2);
            return 3;
        }
        out[1] = 'C';
        return 2;
    case 0x4f:                          /* cursor left */
        if (shift) {
            memcpy(out + 1, " A", 2);
            return 3;
        }
        out[1] = 'D';
        return 2;
    case 0x5f:                          /* Help */
        memcpy(out + 1, "?~", 2);
        return 3;
    default:
        break;
    }
    if (code >= 0x50 && code <= 0x59) { /* F1-F10: CSI n ~, shifted CSI 1 n ~ */
        if (shift) {
            out[1] = '1';
            out[2] = (char)('0' + code - 0x50);
            out[3] = '~';
            return 4;
        }
        out[1] = (char)('0' + code - 0x50);
        out[2] = '~';
        return 3;
    }
    if (code < 0x60 && hi_keys[code - 0x40] != NULL) {
        out[0] = hi_keys[code - 0x40][0];
        return 1;
    }
    return 0;
}

static int console_open;

void HostConsoleRawKey(int code, int qualifier)
{
    char chars[8];
    int n;

    if (!console_open)
        return;
    n = console_convert(code, qualifier, chars);
    console_put(chars, n);
}

/* phase 7: the characters of a raw key with the key map, without typing
 * them (out: at least 8); the characters typed by the layout of the host
 * (host/events.c, the SDL text input) */
int HostConsoleConvert(int code, int qualifier, char *out)
{
    return console_convert(code, qualifier, out);
}

void HostConsoleChars(const char *chars, int n)
{
    if (console_open)
        console_put(chars, n);
}

/* gives the next character to a read waiting, unless the game has not
 * taken the last one yet (the order of the keys is kept across the two
 * consoles) */
static void console_deliver(uint64_t now)
{
    struct PodIOStdReq *req;
    uint8_t *data;
    int i;

    if (console_count == 0)
        return;
    if (console_last_read != NULL && HostMessageQueued(console_last_read))
        return;
    for (i = 0; i < pending_count; i++) {
        if (pending[i].kind != DEV_CONSOLE)
            continue;
        req = pending[i].request;
        data = req->data;
        data[0] = console_chars[console_head];
        console_head = (console_head + 1) % CONSOLE_BUFFER;
        console_count--;
        req->actual = 1;
        console_last_read = req;
        complete(i, 0, now);
        return;
    }
}

static int console_begin(void *request, uint16_t command)
{
    struct PodIOStdReq *req = request;

    switch (command) {
    case CMD_READ:
        req->actual = 0;
        add_pending(request, DEV_CONSOLE, NEVER);
        console_deliver(HostMicros());
        return 1;
    case CMD_WRITE:                     /* (only to hide the cursor) */
        req->actual = req->io_length;
        return 0;
    case CD_ASKKEYMAP:
    case CD_ASKDEFAULTKEYMAP:
        if (req->io_length < sizeof(struct PodKeyMap))
            return IOERR_NOCMD;
        *(struct PodKeyMap *)req->data = command == CD_ASKKEYMAP ? console_keymap
                                                                : default_keymap;
        return 0;
    case CD_SETKEYMAP:
    case CD_SETDEFAULTKEYMAP:
        if (req->io_length < sizeof(struct PodKeyMap))
            return IOERR_NOCMD;
        console_keymap = *(struct PodKeyMap *)req->data;
        return 0;
    case CMD_CLEAR:
        console_count = 0;
        return 0;
    default:
        return 0;
    }
}

/* ---- gameport.device (phase 7: the joystick of a game controller) */

static struct {
    uint8_t type;                       /* GPD_SETCTYPE */
    struct GamePortTrigger trigger;
    struct { uint16_t code; int16_t x, y; uint16_t frames; } queue[JOY_QUEUE];
    int count;
    int button, x, y;                   /* the state last reported */
    uint64_t last;                      /* the time of the last event (or setting) */
} gameport;

#define GAMEPORT_FRAME_MICROS 20000     /* the trigger counts PAL vertical blanks */

/* the game reads a joystick (host/events.c: the controller is the
 * joystick, not the mouse and the cursor keys) */
int HostGameportJoystickOpen(void)
{
    return gameport.type == GPCT_ABSJOYSTICK || gameport.type == GPCT_RELJOYSTICK;
}

/* an event for the reads: the change, and in the time stamp the vertical
 * blanks since the last event (the Amiga gives the delta time of a
 * gameport event in ie_TimeStamp.tv_secs, in frames) */
static void gameport_queue(uint16_t code, int x, int y, uint64_t now)
{
    uint64_t frames = (now - gameport.last) / GAMEPORT_FRAME_MICROS;

    gameport.last = now;
    if (gameport.count == JOY_QUEUE)
        return;
    gameport.queue[gameport.count].code = code;
    gameport.queue[gameport.count].x = (int16_t)x;
    gameport.queue[gameport.count].y = (int16_t)y;
    gameport.queue[gameport.count].frames = frames > 0xffff ? 0xffff : (uint16_t)frames;
    gameport.count++;
}

/* the trigger's timeout (GPD_SETTRIGGER, in vertical blanks; 0: none): a
 * read waiting that long with no change ends with an event that has no
 * change (IECODE_NOBUTTON, the direction held) and the timeout as its
 * time, as the Amiga reports the joystick at least that often */
static void gameport_timeout(uint64_t now)
{
    int i;

    if (gameport.trigger.timeout == 0 || gameport.count != 0 || !HostGameportJoystickOpen()
        || now - gameport.last < (uint64_t)gameport.trigger.timeout * GAMEPORT_FRAME_MICROS)
        return;
    for (i = 0; i < pending_count; i++)
        if (pending[i].kind == DEV_GAMEPORT)
            break;
    if (i == pending_count) {
        gameport.last = now;            /* (no read: the count starts again) */
        return;
    }
    HOST_TRACE("gameport: timeout (%u frames)", gameport.trigger.timeout);
    gameport_queue(IECODE_NOBUTTON, gameport.x, gameport.y,
                   gameport.last + (uint64_t)gameport.trigger.timeout * GAMEPORT_FRAME_MICROS);
}

static void gameport_deliver(uint64_t now)
{
    struct IOStdRequest *req;
    struct JoyEvent *ev;
    uint32_t secs;
    int i;

    gameport_timeout(now);
    if (gameport.count == 0)
        return;
    for (i = 0; i < pending_count; i++) {
        if (pending[i].kind != DEV_GAMEPORT)
            continue;
        req = pending[i].request;
        ev = req->data;
        if (ev != NULL && req->length >= sizeof(*ev)) {
            memset(ev, 0, sizeof(*ev));
            ev->event_class = IECLASS_RAWMOUSE;
            ev->code = gameport.queue[0].code;
            ev->x = gameport.queue[0].x;
            ev->y = gameport.queue[0].y;
            secs = gameport.queue[0].frames;
            memcpy(ev->time, &secs, sizeof(secs));      /* tv_secs, tv_micro 0 */
            req->actual = sizeof(*ev);
        }
        gameport.count--;
        memmove(&gameport.queue[0], &gameport.queue[1],
                (size_t)gameport.count * sizeof(gameport.queue[0]));
        complete(i, 0, now);
        return;
    }
}

/* the button and the direction (-1, 0, 1) of the joystick now: an event
 * for the reads if the trigger asks for this change */
void HostGameportJoystick(int button, int x, int y)
{
    uint16_t code = IECODE_NOBUTTON;
    int report = 0;

    if (!HostGameportJoystickOpen())
        return;
    if (button != gameport.button) {
        code = button ? IECODE_LBUTTON : IECODE_LBUTTON | IECODE_UP_PREFIX;
        report = (gameport.trigger.keys & (button ? GPTF_DOWNKEYS : GPTF_UPKEYS)) != 0;
    }
    if ((x != gameport.x && gameport.trigger.x_delta != 0)
        || (y != gameport.y && gameport.trigger.y_delta != 0))
        report = 1;
    gameport.button = button;
    gameport.x = x;
    gameport.y = y;
    HOST_TRACE("gameport: button %d, direction %d,%d%s", button, x, y,
               report ? "" : " (no trigger)");
    if (!report)
        return;
    gameport_queue(code, x, y, HostMicros());
    gameport_deliver(HostMicros());
}

static int gameport_begin(void *request, uint16_t command)
{
    struct IOStdRequest *req = request;

    switch (command) {
    case GPD_READEVENT:
        add_pending(request, DEV_GAMEPORT, NEVER);      /* until the joystick changes */
        gameport_deliver(HostMicros());
        return 1;
    case GPD_ASKCTYPE:
        if (req->data != NULL)
            *(uint8_t *)req->data = gameport.type;
        return 0;
    case GPD_SETCTYPE:
        if (req->data != NULL)
            gameport.type = *(uint8_t *)req->data;
        gameport.count = 0;
        gameport.button = gameport.x = gameport.y = 0;
        gameport.last = HostMicros();
        HOST_TRACE("gameport: controller type %d", gameport.type);
        return 0;
    case GPD_ASKTRIGGER:
        if (req->data != NULL && req->length >= sizeof(gameport.trigger))
            *(struct GamePortTrigger *)req->data = gameport.trigger;
        return 0;
    case GPD_SETTRIGGER:
        if (req->data != NULL && req->length >= sizeof(gameport.trigger))
            gameport.trigger = *(struct GamePortTrigger *)req->data;
        gameport.last = HostMicros();
        return 0;
    case CMD_CLEAR:
        gameport.count = 0;
        gameport.last = HostMicros();
        return 0;
    default:
        return 0;
    }
}

/* ---- audio.device */

static uint16_t next_alloc_key = 1;

static int audio_channel(int32_t unit)
{
    int ch;

    for (ch = 0; ch < 4; ch++)
        if (unit & (1 << ch))
            return ch;
    return 0;
}

static void audio_allocate(struct PodIOAudio *req)
{
    uint8_t *map = req->data;

    req->alloc_key = next_alloc_key++;
    if (next_alloc_key == 0)
        next_alloc_key = 1;
    req->unit = req->data_length > 0 && map != NULL ? map[0] : 0x0f;
}

/* host/audio.c: a write ended (played, flushed, finished) */
void HostAudioDone(void *request, int error)
{
    int i = find_pending(request);

    if (i >= 0)
        complete(i, error, HostMicros());
}

static int audio_begin(void *request, uint16_t command)
{
    struct PodIOAudio *req = request;
    struct Pending *p;

    switch (command) {
    case CMD_WRITE:
        /* replied by HostAudioDone, even when it ends at once */
        add_pending(request, DEV_AUDIO, NEVER);
        HostAudioWrite(request, audio_channel(req->unit));
        return 1;
    case CMD_READ:                      /* the write playing on the channel */
        req->data = HostAudioPlaying(audio_channel(req->unit));
        return 0;
    case ADCMD_PERVOL:
        HostAudioPerVol((int)req->unit, req->period, req->volume);
        return 0;
    case CMD_FLUSH:
    case CMD_RESET:
        HostAudioFlush((int)req->unit);
        return 0;
    case ADCMD_FINISH:
        HostAudioFinish((int)req->unit);
        return 0;
    case ADCMD_ALLOCATE:
        audio_allocate(req);
        return 0;
    case ADCMD_LOCK:
        p = add_pending(request, DEV_AUDIO, NEVER);     /* until the channels are freed */
        p->lock = 1;
        return 1;
    default:                            /* FREE, SETPREC, STOP, START, ... */
        return 0;
    }
}

/* ---- exec: devices and I/O requests */

void HostDevicesInit(void)
{
    int k;
    struct SndDeviceBase *base;

    for (k = 1; k < DEV_COUNT; k++) {
        base = HostAlloc(BASE_SIZE);
        base->version = 34;             /* 1.3 (the music driver tests audio < V36/V37) */
        bases[k] = base;
    }
    keymap_init();
}

void *CreateExtIO(void *port, int32_t size)
{
    struct PodIOStdReq *req = HostAlloc(size > REQUEST_SIZE ? (size_t)size : REQUEST_SIZE);

    req->reply_port = port;
    HOST_TRACE("CreateExtIO(%p, %ld) = %p", port, (long)size, (void *)req);
    return req;
}

void *CreateStdIO(void *port)
{
    return CreateExtIO(port, REQUEST_SIZE);
}

void DeleteExtIO(void *io)
{
    HOST_TRACE("DeleteExtIO(%p)", io);
    drop_pending(io);
    HostMessageRemove(io);
    HostFree(io);
}

void DeleteStdIO(void *io)
{
    DeleteExtIO(io);
}

int32_t OpenDevice(char *devName, int32_t unit, void *ioRequest, int32_t flags)
{
    struct Req r;
    struct IOStdRequest *game = ioRequest;
    struct PodIOStdReq *std = ioRequest;
    int kind;

    for (kind = DEV_COUNT - 1; kind > DEV_NONE; kind--)
        if (strcmp(devName, device_names[kind]) == 0)
            break;
    view_as(ioRequest, kind, &r);
    HOST_TRACE("OpenDevice(\"%s\", %ld, %p, %ld) = %d", devName, (long)unit, ioRequest,
               (long)flags, kind != DEV_NONE ? 0 : IOERR_OPENFAIL);
    if (kind == DEV_NONE) {
        *r.error = IOERR_OPENFAIL;
        return IOERR_OPENFAIL;
    }
    /* CreateStdIO put the port where a PodIOStdReq has it */
    if (kind == DEV_GAMEPORT && game->reply_port == NULL)
        game->reply_port = std->reply_port;
    *r.device = bases[kind];
    *r.error = 0;
    if (kind == DEV_AUDIO && ((struct PodIOAudio *)ioRequest)->data_length > 0)
        audio_allocate(ioRequest);
    if (kind == DEV_CONSOLE)
        console_open++;
    return 0;
}

void CloseDevice(void *ioRequest)
{
    struct Req r;
    uint16_t key;
    int i;

    HOST_TRACE("CloseDevice(%p)", ioRequest);
    switch (view(ioRequest, &r)) {
    case DEV_CONSOLE:
        if (console_open > 0 && --console_open == 0)
            console_count = 0;
        break;
    case DEV_AUDIO:
        /* the channels of this allocation are freed: its writes and locks end */
        key = ((struct PodIOAudio *)ioRequest)->alloc_key;
        for (i = pending_count - 1; i >= 0; i--)
            if (pending[i].kind == DEV_AUDIO
                && ((struct PodIOAudio *)pending[i].request)->alloc_key == key) {
                complete(i, IOERR_ABORTED, HostMicros());
                i = pending_count;
            }
        break;
    default:
        break;
    }
    drop_pending(ioRequest);
}

static void begin_io(void *request, const char *how)
{
    struct Req r;
    int result;

    if (request == NULL) {              /* (an Amiga would crash: nothing to do) */
        HOST_TRACE("%s(NULL)", how);
        return;
    }
    view(request, &r);
    *r.error = 0;
    switch (r.kind) {
    case DEV_TIMER:
        result = timer_begin(request, *r.command);
        break;
    case DEV_INPUT:
        result = input_begin(request, *r.command);
        break;
    case DEV_CONSOLE:
        result = console_begin(request, *r.command);
        break;
    case DEV_GAMEPORT:
        result = gameport_begin(request, *r.command);
        break;
    case DEV_AUDIO:
        result = audio_begin(request, *r.command);
        break;
    default:
        HOST_TRACE("%s(%p): the request has no device", how, request);
        result = IOERR_NOCMD;
        break;
    }
    if (r.kind != DEV_TIMER)            /* (the music task: 100 a second) */
        HOST_TRACE("%s(%p): %s command %u%s", how, request,
                   r.kind != DEV_NONE ? device_names[r.kind] : "?", *r.command,
                   result == 1 ? " in progress" : "");
    if (result == 1)
        return;                         /* in progress */
    *r.error = (int8_t)result;
    if (!(*r.flags & IOF_QUICK))
        HostPortPut(*r.reply_port, request);
}

static int not_pending(void *request)
{
    return find_pending(request) < 0;
}

int32_t WaitIO(void *ioRequest)
{
    struct Req r;

    view(ioRequest, &r);
    if (find_pending(ioRequest) >= 0)
        HostBlock(not_pending, ioRequest);
    HostMessageRemove(ioRequest);
    return *r.error;
}

int32_t DoIO(void *ioRequest)
{
    struct Req r;

    view(ioRequest, &r);
    *r.flags = IOF_QUICK;
    begin_io(ioRequest, "DoIO");
    return WaitIO(ioRequest);
}

void SendIO(void *ioRequest)
{
    struct Req r;

    view(ioRequest, &r);
    *r.flags = 0;
    begin_io(ioRequest, "SendIO");
}

int32_t CheckIO(void *ioRequest)
{
    return find_pending(ioRequest) >= 0 ? 0 : ADDR_TO_LONG(ioRequest);
}

void AbortIO(void *ioRequest)
{
    int i = find_pending(ioRequest);

    HOST_TRACE("AbortIO(%p)%s", ioRequest, i >= 0 ? "" : ": not in progress");
    if (i >= 0)
        complete(i, IOERR_ABORTED, HostMicros());
}

/* BeginIO through the device of the request (runtime_lib.c) and through
 * the device base the music driver keeps (sound_driver.c, sound_voices.c) */
void DevBeginIO(void *request)
{
    begin_io(request, "BeginIO");
}

void SndBeginIO(struct PodIOAudio *request)
{
    begin_io(request, "SndBeginIO");
}

/* main context: the sound up to now (host/audio.c, which ends the audio
 * writes played), the requests whose time has come, the keys for the
 * console reads */
void HostDevicesPoll(uint64_t now)
{
    int i;

    HostAudioUpdate(now);
    for (i = 0; i < pending_count; i++)
        if (pending[i].due <= now) {
            complete(i, 0, now);
            i = -1;                     /* the list changed */
        }
    console_deliver(now);
    gameport_deliver(now);
}
