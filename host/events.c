/* events.c - the clock, the vertical blank and the SDL events on the host
 * (docs/PORTING.md, phase 2).
 *
 * The time of the game is the SDL performance counter.  The vertical blank
 * comes 50 times a second (PAL); at each one HostPoll takes the SDL events
 * (keys and mouse become input events for the input handler and the
 * console, SDL_QUIT ends the game), runs the vertical blank servers (the
 * music driver) and redraws the window (HostDisplayPresent).  Then the I/O
 * requests whose time has come are completed and the tasks that can run
 * run.  HostPoll does all this only in the main context, when the game
 * polls or waits; nothing interrupts the game's code.
 *
 * POD_KEYS: scripted input, so that the game can be driven with the dummy
 * video driver.  A list of words separated by spaces, each one done after
 * the one before (100 ms later, or as a w word says):
 *
 *   a 1 / ?       a key that types this character (with shift if needed)
 *   space return enter esc bs del tab up down left right help
 *   f1 ... f10    kp0 ... kp9   kp.   kp-     a key by name
 *   S-x C-x A-x   the key x with shift, control or alt held
 *   t:text        the keys of each character of text
 *   w500          wait 500 ms before the next word
 *   wk            wait until the game looks for input, then 100 ms
 *   m160,100      move the mouse pointer to x 160, y 100 of the screen
 *   lc rc         click the left / right button where the pointer is
 *   ld lu rd ru   press / release the left / right button
 *   quit          the window is closed (SDL_QUIT)
 *   ws ws2000     wait until the frame has not changed for 2000 ms (1500 for ws;
 *                 at most 60 s), then 100 ms
 *   shot:NAME     the frame on the screen now is saved (HostDisplaySaveShot:
 *                 NAME.bmp in the folder of POD_SHOTS, or of POD_SHOTDIR)
 *
 * A key is held for 40 ms.  The words become SDL events (SDL_PushEvent)
 * that go the same way as the real ones; the mouse moves of the script are
 * in screen pixels (SDL "which" field SCRIPT_MOUSE), not in window pixels,
 * and its keys (windowID SCRIPT_MOUSE) are always read by position.
 *
 * Phase 7:
 * - The keys reach the input handler by position (the raw key of the
 *   Amiga key in the same place, a US keyboard), but the characters typed
 *   follow the layout of the user: the console gets the character of the
 *   SDL text input event of a key of the main block, not the one of the
 *   US keymap (an AZERTY "a" gives "a", not "q").  Ctrl (without AltGr), the
 *   keypad, the cursor and function keys and the script are read by
 *   position as before.  POD_KEYMAP=us: everything by position.
 * - Keys of the host, not given to the game: F11 and Alt+Enter full screen,
 *   PageUp / PageDown the volume, F12 mute (host/audio.c).
 * - The window minimized pauses the game (POD_PAUSE=0: it does not): the
 *   clock of the host stops, so the game sees no time pass.
 *   POD_FOCUS_MUTE=1: no sound while the window has not the focus.
 * - A game controller (SDL_GameController): the left stick (or the right)
 *   moves the pointer, A and B are the left and right mouse buttons, the
 *   d-pad the cursor keys, X and Start Return, Y and Back Esc.  When the
 *   game opens the joystick of gameport.device (it never does), the d-pad,
 *   the left stick and A are its joystick instead (host/devices.c).
 */
#include <SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "host.h"

#define VBLANK_MICROS   20000           /* PAL: 50 a second */
#define MAX_CATCH_UP    5               /* vertical blanks run at once after a stall */
#define IDLE_POLLS      2000            /* polls with nothing to do before a 1 ms sleep */
#define SCREEN_WIDTH    320
#define SCREEN_HEIGHT   200
#define SCRIPT_MOUSE    0x504f44u       /* "which" of the script's mouse events */
#define KEY_HOLD_MS     40
#define WORD_GAP_MS     100
#define MAX_STILL_WAIT  60000000u       /* "ws" waits at most 60 s */
#define TEXT_WAIT       100000u         /* a key waits so long for its text */
#define STATUS_MICROS   2000000u        /* the volume shown in the title */
#define PAD_REPEAT_US   400000u         /* the d-pad repeats after... */
#define PAD_RATE_US     100000u         /* ...every... */
#define STICK_DEAD      8000            /* of 32767 */
#define STICK_SPEED     6.0             /* pixels a vertical blank at full tilt */
#define MAX_PADS        4

#define INTB_VERTB      5
#define IECLASS_RAWKEY    1
#define IECLASS_RAWMOUSE  2
#define IECODE_UP_PREFIX  0x80
#define IECODE_LBUTTON    0x68
#define IECODE_RBUTTON    0x69
#define IECODE_NOBUTTON   0xff
#define IEQUALIFIER_LSHIFT    0x0001
#define IEQUALIFIER_RSHIFT    0x0002
#define IEQUALIFIER_CAPSLOCK  0x0004
#define IEQUALIFIER_CONTROL   0x0008
#define IEQUALIFIER_RALT      0x0020
#define IEQUALIFIER_NUMERICPAD 0x0100
#define IEQUALIFIER_REPEAT    0x0200
#define IEQUALIFIER_RBUTTON   0x2000
#define IEQUALIFIER_LEFTBUTTON 0x4000

static uint64_t counter_start, counter_rate;
static uint32_t epoch_seconds;
static uint64_t next_vblank;
static int polling;                     /* HostPoll is running (no nesting) */
static int quit_asked;
static int idle_polls;
static int input_looked_at;             /* for "wk" */
static int qualifier;                   /* of the keyboard and mouse buttons */
static int mouse_x, mouse_y;

/* phase 7: the characters of the layout (see above) */
static int text_mode = 1;               /* POD_KEYMAP=us: 0 */
static int text_owner;                  /* the last key down gives its text */
static int text_works;                  /* SDL has given text: no fallback */
static struct {
    int count;
    char chars[8];
    uint64_t due;
} text_wait;                            /* the US characters, until the text comes */
static int pause_minimized = 1;         /* POD_PAUSE */
static int focus_mute;                  /* POD_FOCUS_MUTE */
static uint64_t status_until;

/* ---- raw keys of the Amiga keyboard for the SDL scan codes */

struct KeyCode {
    SDL_Scancode scancode;
    uint8_t raw;
};

static const struct KeyCode raw_keys[] = {
    { SDL_SCANCODE_GRAVE, 0x00 }, { SDL_SCANCODE_1, 0x01 }, { SDL_SCANCODE_2, 0x02 },
    { SDL_SCANCODE_3, 0x03 }, { SDL_SCANCODE_4, 0x04 }, { SDL_SCANCODE_5, 0x05 },
    { SDL_SCANCODE_6, 0x06 }, { SDL_SCANCODE_7, 0x07 }, { SDL_SCANCODE_8, 0x08 },
    { SDL_SCANCODE_9, 0x09 }, { SDL_SCANCODE_0, 0x0a }, { SDL_SCANCODE_MINUS, 0x0b },
    { SDL_SCANCODE_EQUALS, 0x0c }, { SDL_SCANCODE_BACKSLASH, 0x0d }, { SDL_SCANCODE_KP_0, 0x0f },
    { SDL_SCANCODE_Q, 0x10 }, { SDL_SCANCODE_W, 0x11 }, { SDL_SCANCODE_E, 0x12 },
    { SDL_SCANCODE_R, 0x13 }, { SDL_SCANCODE_T, 0x14 }, { SDL_SCANCODE_Y, 0x15 },
    { SDL_SCANCODE_U, 0x16 }, { SDL_SCANCODE_I, 0x17 }, { SDL_SCANCODE_O, 0x18 },
    { SDL_SCANCODE_P, 0x19 }, { SDL_SCANCODE_LEFTBRACKET, 0x1a },
    { SDL_SCANCODE_RIGHTBRACKET, 0x1b }, { SDL_SCANCODE_KP_1, 0x1d }, { SDL_SCANCODE_KP_2, 0x1e },
    { SDL_SCANCODE_KP_3, 0x1f }, { SDL_SCANCODE_A, 0x20 }, { SDL_SCANCODE_S, 0x21 },
    { SDL_SCANCODE_D, 0x22 }, { SDL_SCANCODE_F, 0x23 }, { SDL_SCANCODE_G, 0x24 },
    { SDL_SCANCODE_H, 0x25 }, { SDL_SCANCODE_J, 0x26 }, { SDL_SCANCODE_K, 0x27 },
    { SDL_SCANCODE_L, 0x28 }, { SDL_SCANCODE_SEMICOLON, 0x29 },
    { SDL_SCANCODE_APOSTROPHE, 0x2a }, { SDL_SCANCODE_NONUSHASH, 0x2b },
    { SDL_SCANCODE_KP_4, 0x2d }, { SDL_SCANCODE_KP_5, 0x2e }, { SDL_SCANCODE_KP_6, 0x2f },
    { SDL_SCANCODE_NONUSBACKSLASH, 0x30 }, { SDL_SCANCODE_Z, 0x31 }, { SDL_SCANCODE_X, 0x32 },
    { SDL_SCANCODE_C, 0x33 }, { SDL_SCANCODE_V, 0x34 }, { SDL_SCANCODE_B, 0x35 },
    { SDL_SCANCODE_N, 0x36 }, { SDL_SCANCODE_M, 0x37 }, { SDL_SCANCODE_COMMA, 0x38 },
    { SDL_SCANCODE_PERIOD, 0x39 }, { SDL_SCANCODE_SLASH, 0x3a },
    { SDL_SCANCODE_KP_PERIOD, 0x3c }, { SDL_SCANCODE_KP_7, 0x3d }, { SDL_SCANCODE_KP_8, 0x3e },
    { SDL_SCANCODE_KP_9, 0x3f }, { SDL_SCANCODE_SPACE, 0x40 }, { SDL_SCANCODE_BACKSPACE, 0x41 },
    { SDL_SCANCODE_TAB, 0x42 }, { SDL_SCANCODE_KP_ENTER, 0x43 }, { SDL_SCANCODE_RETURN, 0x44 },
    { SDL_SCANCODE_ESCAPE, 0x45 }, { SDL_SCANCODE_DELETE, 0x46 },
    { SDL_SCANCODE_KP_MINUS, 0x4a }, { SDL_SCANCODE_UP, 0x4c }, { SDL_SCANCODE_DOWN, 0x4d },
    { SDL_SCANCODE_RIGHT, 0x4e }, { SDL_SCANCODE_LEFT, 0x4f }, { SDL_SCANCODE_F1, 0x50 },
    { SDL_SCANCODE_F2, 0x51 }, { SDL_SCANCODE_F3, 0x52 }, { SDL_SCANCODE_F4, 0x53 },
    { SDL_SCANCODE_F5, 0x54 }, { SDL_SCANCODE_F6, 0x55 }, { SDL_SCANCODE_F7, 0x56 },
    { SDL_SCANCODE_F8, 0x57 }, { SDL_SCANCODE_F9, 0x58 }, { SDL_SCANCODE_F10, 0x59 },
    { SDL_SCANCODE_NUMLOCKCLEAR, 0x5a }, { SDL_SCANCODE_KP_DIVIDE, 0x5c },
    { SDL_SCANCODE_KP_MULTIPLY, 0x5d }, { SDL_SCANCODE_KP_PLUS, 0x5e },
    { SDL_SCANCODE_HELP, 0x5f },
    { SDL_SCANCODE_LSHIFT, 0x60 }, { SDL_SCANCODE_RSHIFT, 0x61 },
    { SDL_SCANCODE_CAPSLOCK, 0x62 }, { SDL_SCANCODE_LCTRL, 0x63 }, { SDL_SCANCODE_RCTRL, 0x63 },
    { SDL_SCANCODE_LALT, 0x64 }, { SDL_SCANCODE_RALT, 0x65 }, { SDL_SCANCODE_LGUI, 0x66 },
    { SDL_SCANCODE_RGUI, 0x67 },
};

static int raw_key(SDL_Scancode scancode)
{
    size_t i;

    for (i = 0; i < sizeof(raw_keys) / sizeof(raw_keys[0]); i++)
        if (raw_keys[i].scancode == scancode)
            return raw_keys[i].raw;
    return -1;
}

/* ---- the clock */

void HostEventsInit(void);

uint64_t HostMicros(void)
{
    uint64_t t;

    if (counter_rate == 0)
        HostEventsInit();
    t = SDL_GetPerformanceCounter() - counter_start;
    return t / counter_rate * 1000000 + t % counter_rate * 1000000 / counter_rate;
}

uint32_t HostEpochSeconds(void)
{
    return epoch_seconds;
}

/* ---- POD_KEYS */

enum step_kind { STEP_EVENT, STEP_WAIT_INPUT, STEP_SHOT, STEP_WAIT_STILL };

struct Step {
    enum step_kind kind;
    uint32_t delay_ms;                  /* after the step before */
    SDL_Event event;
    char *name;                         /* STEP_SHOT: the file name */
    uint32_t still_ms;                  /* STEP_WAIT_STILL: how long unchanged */
};

static struct Step *steps;
static int step_count, step_room, step_next;
static uint64_t step_time;              /* when steps[step_next] is due */
static uint32_t pending_delay = 0;      /* the delay of the next step */

static struct Step *add_step(enum step_kind kind, uint32_t delay)
{
    struct Step *s;

    if (step_count == step_room) {
        step_room = step_room != 0 ? 2 * step_room : 64;
        steps = realloc(steps, (size_t)step_room * sizeof(*steps));
        if (steps == NULL)
            HostFatal("no memory for POD_KEYS");
    }
    s = &steps[step_count++];
    memset(s, 0, sizeof(*s));
    s->kind = kind;
    s->delay_ms = delay;
    return s;
}

static void add_key(SDL_Scancode scancode, int down, uint32_t delay)
{
    struct Step *s = add_step(STEP_EVENT, delay);

    s->event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    s->event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    s->event.key.keysym.scancode = scancode;
    s->event.key.windowID = SCRIPT_MOUSE;     /* read by position */
}

static void add_mouse(Uint32 type, int x, int y, int button, uint32_t delay)
{
    struct Step *s = add_step(STEP_EVENT, delay);

    s->event.type = type;
    if (type == SDL_MOUSEMOTION) {
        s->event.motion.which = SCRIPT_MOUSE;
        s->event.motion.x = x;
        s->event.motion.y = y;
    } else {
        s->event.button.which = SCRIPT_MOUSE;
        s->event.button.button = (Uint8)button;
        s->event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        s->event.button.x = -1;         /* where the pointer is */
        s->event.button.y = -1;
    }
}

/* a key pressed and released, with the qualifier keys around it */
static void add_press(SDL_Scancode scancode, const SDL_Scancode *mods, int mod_count)
{
    int i;

    for (i = 0; i < mod_count; i++) {
        add_key(mods[i], 1, pending_delay);
        pending_delay = 0;
    }
    add_key(scancode, 1, pending_delay);
    add_key(scancode, 0, KEY_HOLD_MS);
    for (i = mod_count - 1; i >= 0; i--)
        add_key(mods[i], 0, 0);
    pending_delay = WORD_GAP_MS;
}

/* the US key of a character: its scan code and whether shift is needed */
static int char_key(int c, SDL_Scancode *scancode, int *shift)
{
    static const char unshifted[] = "`1234567890-=\\qwertyuiop[]asdfghjkl;'zxcvbnm,./";
    static const char shifted[] = "~!@#$%^&*()_+|QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>?";
    static const SDL_Scancode codes[] = {
        SDL_SCANCODE_GRAVE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4,
        SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9,
        SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_BACKSLASH,
        SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T,
        SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P,
        SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_A, SDL_SCANCODE_S,
        SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J,
        SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE,
        SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B,
        SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD,
        SDL_SCANCODE_SLASH,
    };
    const char *p;

    if (c == 0)
        return 0;
    if ((p = strchr(unshifted, c)) != NULL) {
        *scancode = codes[p - unshifted];
        *shift = 0;
        return 1;
    }
    if ((p = strchr(shifted, c)) != NULL) {
        *scancode = codes[p - shifted];
        *shift = 1;
        return 1;
    }
    return 0;
}

static int named_key(const char *name, SDL_Scancode *scancode)
{
    static const struct { const char *name; SDL_Scancode scancode; } names[] = {
        { "space", SDL_SCANCODE_SPACE }, { "return", SDL_SCANCODE_RETURN },
        { "ret", SDL_SCANCODE_RETURN }, { "enter", SDL_SCANCODE_KP_ENTER },
        { "esc", SDL_SCANCODE_ESCAPE }, { "bs", SDL_SCANCODE_BACKSPACE },
        { "del", SDL_SCANCODE_DELETE }, { "tab", SDL_SCANCODE_TAB },
        { "up", SDL_SCANCODE_UP }, { "down", SDL_SCANCODE_DOWN },
        { "left", SDL_SCANCODE_LEFT }, { "right", SDL_SCANCODE_RIGHT },
        { "help", SDL_SCANCODE_HELP }, { "kp.", SDL_SCANCODE_KP_PERIOD },
        { "kp-", SDL_SCANCODE_KP_MINUS },
        { "kp0", SDL_SCANCODE_KP_0 }, { "kp1", SDL_SCANCODE_KP_1 }, { "kp2", SDL_SCANCODE_KP_2 },
        { "kp3", SDL_SCANCODE_KP_3 }, { "kp4", SDL_SCANCODE_KP_4 }, { "kp5", SDL_SCANCODE_KP_5 },
        { "kp6", SDL_SCANCODE_KP_6 }, { "kp7", SDL_SCANCODE_KP_7 }, { "kp8", SDL_SCANCODE_KP_8 },
        { "kp9", SDL_SCANCODE_KP_9 },
        { "f1", SDL_SCANCODE_F1 }, { "f2", SDL_SCANCODE_F2 }, { "f3", SDL_SCANCODE_F3 },
        { "f4", SDL_SCANCODE_F4 }, { "f5", SDL_SCANCODE_F5 }, { "f6", SDL_SCANCODE_F6 },
        { "f7", SDL_SCANCODE_F7 }, { "f8", SDL_SCANCODE_F8 }, { "f9", SDL_SCANCODE_F9 },
        { "f10", SDL_SCANCODE_F10 },
    };
    size_t i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (strcmp(name, names[i].name) == 0) {
            *scancode = names[i].scancode;
            return 1;
        }
    return 0;
}

static void parse_word(const char *word)
{
    struct Step *s;
    SDL_Scancode mods[4], scancode = SDL_SCANCODE_UNKNOWN;
    int mod_count = 0, shift = 0, x, y;
    const char *p;
    char *end;
    unsigned long ms;

    if (word[0] == 'w' && word[1] == 'k' && word[2] == '\0') {
        add_step(STEP_WAIT_INPUT, pending_delay);
        pending_delay = WORD_GAP_MS;
        return;
    }
    if (word[0] == 'w' && isdigit((unsigned char)word[1])) {
        ms = strtoul(word + 1, &end, 10);
        if (*end == '\0') {
            pending_delay = (uint32_t)ms;
            return;
        }
    }
    if (strncmp(word, "t:", 2) == 0) {
        for (p = word + 2; *p != '\0'; p++) {
            if (!char_key(*p, &scancode, &shift))
                HostFatal("POD_KEYS: no key for '%c' in %s", *p, word);
            mods[0] = SDL_SCANCODE_LSHIFT;
            add_press(scancode, mods, shift);
        }
        return;
    }
    if (word[0] == 'm' && sscanf(word + 1, "%d,%d", &x, &y) == 2) {
        add_mouse(SDL_MOUSEMOTION, x, y, 0, pending_delay);
        pending_delay = WORD_GAP_MS;
        return;
    }
    if (strlen(word) == 2 && (word[0] == 'l' || word[0] == 'r')
        && (word[1] == 'c' || word[1] == 'd' || word[1] == 'u')) {
        x = word[0] == 'l' ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
        if (word[1] != 'u') {
            add_mouse(SDL_MOUSEBUTTONDOWN, 0, 0, x, pending_delay);
            pending_delay = KEY_HOLD_MS;
        }
        if (word[1] != 'd') {
            add_mouse(SDL_MOUSEBUTTONUP, 0, 0, x, pending_delay);
        }
        pending_delay = WORD_GAP_MS;
        return;
    }
    if (word[0] == 'w' && word[1] == 's' && (word[2] == '\0' || isdigit((unsigned char)word[2]))) {
        s = add_step(STEP_WAIT_STILL, pending_delay);
        s->still_ms = word[2] != '\0' ? (uint32_t)strtoul(word + 2, NULL, 10) : 1500;
        pending_delay = WORD_GAP_MS;
        return;
    }
    if (strncmp(word, "shot:", 5) == 0 && word[5] != '\0') {
        s = add_step(STEP_SHOT, pending_delay);
        s->name = strdup(word + 5);
        if (s->name == NULL)
            HostFatal("no memory for POD_KEYS");
        pending_delay = 0;
        return;
    }
    if (strcmp(word, "quit") == 0) {
        add_step(STEP_EVENT, pending_delay)->event.type = SDL_QUIT;
        pending_delay = WORD_GAP_MS;
        return;
    }
    for (p = word; p[0] != '\0' && p[1] == '-' && p[2] != '\0' && mod_count < 3; p += 2) {
        if (p[0] == 'S')
            mods[mod_count++] = SDL_SCANCODE_LSHIFT;
        else if (p[0] == 'C')
            mods[mod_count++] = SDL_SCANCODE_LCTRL;
        else if (p[0] == 'A')
            mods[mod_count++] = SDL_SCANCODE_LALT;
        else
            break;
    }
    if (named_key(p, &scancode)) {
        add_press(scancode, mods, mod_count);
        return;
    }
    if (p[0] != '\0' && p[1] == '\0' && char_key(p[0], &scancode, &shift)) {
        if (shift)
            mods[mod_count++] = SDL_SCANCODE_LSHIFT;
        add_press(scancode, mods, mod_count);
        return;
    }
    HostFatal("POD_KEYS: unknown word \"%s\"", word);
}

static void parse_script(const char *script)
{
    char word[256];
    const char *p = script;
    size_t n;

    pending_delay = 0;
    for (;;) {
        while (*p == ' ' || *p == '\t' || *p == '\n')
            p++;
        if (*p == '\0')
            break;
        n = strcspn(p, " \t\n");
        if (n >= sizeof(word))
            HostFatal("POD_KEYS: word too long");
        memcpy(word, p, n);
        word[n] = '\0';
        parse_word(word);
        p += n;
    }
    step_next = 0;
    step_time = step_count > 0 ? (uint64_t)steps[0].delay_ms * 1000 : 0;
}

/* pushes the steps whose time has come into the SDL queue */
static void run_script(uint64_t now)
{
    struct Step *s;

    while (step_next < step_count && now >= step_time) {
        s = &steps[step_next];
        if (s->kind == STEP_WAIT_INPUT) {
            if (!input_looked_at)
                return;
        } else if (s->kind == STEP_WAIT_STILL) {
            if (HostDisplayStillMicros() < (uint64_t)s->still_ms * 1000
                && now < step_time + MAX_STILL_WAIT)
                return;
        } else if (s->kind == STEP_SHOT) {
            HostDisplaySaveShot(s->name);
        } else {
            SDL_PushEvent(&s->event);
        }
        step_next++;
        if (s->kind != STEP_SHOT)       /* a shot is not an input */
            input_looked_at = 0;
        if (step_next < step_count)
            step_time = now + (uint64_t)steps[step_next].delay_ms * 1000;
    }
}

/* ---- SDL events to input events */

static int qualifier_bit(int raw)
{
    static const int bits[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };

    return raw >= 0x60 && raw <= 0x67 ? bits[raw - 0x60] : 0;
}

static int is_keypad(int raw)
{
    return raw == 0x0f || raw == 0x3c || raw == 0x43 || raw == 0x4a
        || (raw >= 0x1d && raw <= 0x1f) || (raw >= 0x2d && raw <= 0x2f)
        || (raw >= 0x3d && raw <= 0x3f) || (raw >= 0x5a && raw <= 0x5e);
}

/* a raw key to the input handler and (pressed) to the console; chars:
 * whether the console gets its characters */
static void raw_key_event(int raw, int down, int repeat, int chars)
{
    int qual;

    if (raw == 0x62) {                  /* caps lock toggles */
        if (down && !repeat)
            qualifier ^= IEQUALIFIER_CAPSLOCK;
    } else if (qualifier_bit(raw) != 0) {
        if (down)
            qualifier |= qualifier_bit(raw);
        else
            qualifier &= ~qualifier_bit(raw);
    }
    qual = qualifier;
    if (is_keypad(raw))
        qual |= IEQUALIFIER_NUMERICPAD;
    if (repeat)
        qual |= IEQUALIFIER_REPEAT;
    HOST_TRACE("key: raw $%02x %s, qualifier $%04x", raw, down ? "down" : "up", qual);
    HostInputEvent(IECLASS_RAWKEY, down ? raw : raw | IECODE_UP_PREFIX, qual, 0, 0);
    if (down && chars)
        HostConsoleRawKey(raw, qual);
}

/* the US characters of a key that waits for its text, now */
static void text_wait_flush(void)
{
    if (text_wait.count > 0)
        HostConsoleChars(text_wait.chars, text_wait.count);
    text_wait.count = 0;
}

static void show_status(const char *text, int timed)
{
    HostDisplaySetStatus(text);
    status_until = timed ? HostMicros() + STATUS_MICROS : 0;
}

static void show_volume(int volume)
{
    char text[32];

    if (volume < 0) {
        show_status("muted", 0);
        return;
    }
    snprintf(text, sizeof(text), "volume %d%%", volume);
    show_status(text, 1);
}

/* the keys of the host (not for the game): 1 if taken */
static int host_key(const SDL_KeyboardEvent *key)
{
    SDL_Scancode sc = key->keysym.scancode;
    int down = key->type == SDL_KEYDOWN;

    if (key->windowID == SCRIPT_MOUSE)
        return 0;
    if (sc == SDL_SCANCODE_F11
        || (sc == SDL_SCANCODE_RETURN && (SDL_GetModState() & KMOD_ALT))) {
        if (down && !key->repeat)
            HostDisplayToggleFullscreen();
        return 1;
    }
    if (sc == SDL_SCANCODE_PAGEUP || sc == SDL_SCANCODE_PAGEDOWN) {
        if (down)
            show_volume(HostAudioChangeVolume(sc == SDL_SCANCODE_PAGEUP ? 10 : -10));
        return 1;
    }
    if (sc == SDL_SCANCODE_F12) {
        if (down && !key->repeat)
            show_volume(HostAudioToggleMute());
        return 1;
    }
    return 0;
}

static void key_event(const SDL_KeyboardEvent *key)
{
    int raw, down = key->type == SDL_KEYDOWN, chars = 1;

    if (host_key(key))
        return;
    raw = raw_key(key->keysym.scancode);
    if (key->windowID != SCRIPT_MOUSE && down) {
        /* a key of the main block gives the character of the layout (its
         * SDL_TEXTINPUT), unless Ctrl is held without AltGr */
        text_owner = text_mode && (raw < 0 || (raw < 0x40 && !is_keypad(raw)))
                     && (!(qualifier & IEQUALIFIER_CONTROL) || (qualifier & IEQUALIFIER_RALT));
        if (text_owner && raw >= 0) {
            chars = 0;
            text_wait_flush();
            if (!text_works) {          /* (until SDL has shown it gives text) */
                text_wait.count = HostConsoleConvert(raw, qualifier, text_wait.chars);
                text_wait.due = HostMicros() + TEXT_WAIT;
            }
        }
    } else if (key->windowID == SCRIPT_MOUSE && down) {
        text_owner = 0;
    }
    if (raw < 0)
        return;
    raw_key_event(raw, down, key->repeat, chars);
}

/* SDL_TEXTINPUT: the characters of the key the user pressed (only those
 * the console has: printable ASCII) */
static void text_event(const SDL_TextInputEvent *text)
{
    char chars[SDL_TEXTINPUTEVENT_TEXT_SIZE];
    int n = 0;
    const char *p;

    if (!text_mode || !text_owner)
        return;
    text_works = 1;
    text_wait.count = 0;
    for (p = text->text; *p != '\0'; p++)
        if (*p > ' ' && *p < 0x7f)
            chars[n++] = *p;
    HOST_TRACE("text: \"%s\", %d characters", text->text, n);
    if (n > 0)
        HostConsoleChars(chars, n);
}

/* the screen pixel of a window pixel (host/display.c: through the
 * scaling and the black bars) */
static void window_to_screen(Uint32 window_id, int wx, int wy, int *x, int *y)
{
    (void)window_id;
    HostDisplayWindowToScreen(wx, wy, x, y);
}

static void mouse_move(int x, int y)
{
    if (x < 0)
        x = 0;
    if (x >= SCREEN_WIDTH)
        x = SCREEN_WIDTH - 1;
    if (y < 0)
        y = 0;
    if (y >= SCREEN_HEIGHT)
        y = SCREEN_HEIGHT - 1;
    if (x == mouse_x && y == mouse_y)
        return;
    mouse_x = x;
    mouse_y = y;
    HostInputEvent(IECLASS_RAWMOUSE, IECODE_NOBUTTON, qualifier, x, y);
}

/* a mouse button (0 left, 1 right) where the pointer is */
static void button_event(int right, int down)
{
    int code = right ? IECODE_RBUTTON : IECODE_LBUTTON;
    int bit = right ? IEQUALIFIER_RBUTTON : IEQUALIFIER_LEFTBUTTON;

    if (down)
        qualifier |= bit;
    else
        qualifier &= ~bit;
    HOST_TRACE("mouse: button $%02x %s at %d,%d", code, down ? "down" : "up", mouse_x, mouse_y);
    HostInputEvent(IECLASS_RAWMOUSE, down ? code : code | IECODE_UP_PREFIX, qualifier,
                   mouse_x, mouse_y);
}

static void mouse_button(const SDL_MouseButtonEvent *button)
{
    int x, y;

    if (button->button != SDL_BUTTON_LEFT && button->button != SDL_BUTTON_RIGHT)
        return;
    if (button->which != SCRIPT_MOUSE) {
        window_to_screen(button->windowID, button->x, button->y, &x, &y);
        mouse_move(x, y);
    }
    button_event(button->button == SDL_BUTTON_RIGHT, button->type == SDL_MOUSEBUTTONDOWN);
}

/* ---- phase 7: the game controller */

static struct {
    SDL_GameController *open[MAX_PADS];
    int axis[SDL_CONTROLLER_AXIS_MAX];
    double fx, fy;                      /* the pointer, with its fractions */
    int dpad;                           /* the d-pad buttons held (bits 0-3) */
    int repeat_raw;                     /* the cursor key repeating, or -1 */
    uint64_t repeat_due;
    int joy_button, joy_x, joy_y;       /* what gameport.device was told */
} pad = { { NULL }, { 0 }, 0, 0, 0, -1, 0, 0, 0, 0 };

static void pad_added(int index)
{
    int i;

    for (i = 0; i < MAX_PADS && pad.open[i] != NULL; i++)
        ;
    if (i == MAX_PADS || !SDL_IsGameController(index))
        return;
    pad.open[i] = SDL_GameControllerOpen(index);
    HOST_TRACE("game controller %d: %s", index,
               pad.open[i] != NULL ? SDL_GameControllerName(pad.open[i]) : SDL_GetError());
}

static void pad_removed(SDL_JoystickID id)
{
    int i;

    for (i = 0; i < MAX_PADS; i++)
        if (pad.open[i] != NULL
            && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad.open[i])) == id) {
            SDL_GameControllerClose(pad.open[i]);
            pad.open[i] = NULL;
            HOST_TRACE("game controller removed");
        }
}

/* the joystick of gameport.device: the d-pad (or the left stick) and A */
static void pad_joystick(void)
{
    int x = 0, y = 0;

    if (pad.dpad & 1)
        y = -1;
    if (pad.dpad & 2)
        y = 1;
    if (pad.dpad & 4)
        x = -1;
    if (pad.dpad & 8)
        x = 1;
    if (x == 0 && y == 0) {
        if (pad.axis[SDL_CONTROLLER_AXIS_LEFTX] < -16000)
            x = -1;
        else if (pad.axis[SDL_CONTROLLER_AXIS_LEFTX] > 16000)
            x = 1;
        if (pad.axis[SDL_CONTROLLER_AXIS_LEFTY] < -16000)
            y = -1;
        else if (pad.axis[SDL_CONTROLLER_AXIS_LEFTY] > 16000)
            y = 1;
    }
    if (x != pad.joy_x || y != pad.joy_y) {
        pad.joy_x = x;
        pad.joy_y = y;
        HostGameportJoystick(pad.joy_button, x, y);
    }
}

static void pad_button(const SDL_ControllerButtonEvent *e)
{
    static const int dpad_raw[4] = { 0x4c, 0x4d, 0x4f, 0x4e };     /* up down left right */
    int down = e->state == SDL_PRESSED, bit, raw = -1;
    int joystick = HostGameportJoystickOpen();

    switch (e->button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP:
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
        bit = e->button - SDL_CONTROLLER_BUTTON_DPAD_UP;
        if (down)
            pad.dpad |= 1 << bit;
        else
            pad.dpad &= ~(1 << bit);
        if (joystick) {
            pad_joystick();
            return;
        }
        raw = dpad_raw[bit];
        if (down) {
            pad.repeat_raw = raw;
            pad.repeat_due = HostMicros() + PAD_REPEAT_US;
        } else if (pad.repeat_raw == raw) {
            pad.repeat_raw = -1;
        }
        break;
    case SDL_CONTROLLER_BUTTON_A:
        if (joystick) {
            pad.joy_button = down;
            HostGameportJoystick(down, pad.joy_x, pad.joy_y);
            return;
        }
        button_event(0, down);
        return;
    case SDL_CONTROLLER_BUTTON_B:
        button_event(1, down);
        return;
    case SDL_CONTROLLER_BUTTON_X:
    case SDL_CONTROLLER_BUTTON_START:
        raw = 0x44;                     /* Return */
        break;
    case SDL_CONTROLLER_BUTTON_Y:
    case SDL_CONTROLLER_BUTTON_BACK:
        raw = 0x45;                     /* Esc */
        break;
    default:
        return;
    }
    HOST_TRACE("game controller: button %d %s", e->button, down ? "down" : "up");
    raw_key_event(raw, down, 0, 1);
}

static void pad_axis(const SDL_ControllerAxisEvent *e)
{
    if (e->axis >= SDL_CONTROLLER_AXIS_MAX)
        return;
    pad.axis[e->axis] = e->value;
    if (HostGameportJoystickOpen()
        && (e->axis == SDL_CONTROLLER_AXIS_LEFTX || e->axis == SDL_CONTROLLER_AXIS_LEFTY))
        pad_joystick();
}

/* the speed of the pointer for a stick position, pixels a vertical blank */
static double stick_speed(int value)
{
    double v = value < 0 ? -(double)value : (double)value;

    if (v <= STICK_DEAD)
        return 0;
    v = (v - STICK_DEAD) / (32767.0 - STICK_DEAD);
    if (v > 1)
        v = 1;
    return (value < 0 ? -1 : 1) * v * v * STICK_SPEED;
}

/* at each vertical blank: the pointer moved by the sticks, the d-pad
 * repeated */
static void pad_tick(uint64_t now)
{
    int stick = HostGameportJoystickOpen() ? 1 : 0;     /* the left one is the joystick's */
    double dx = stick_speed(pad.axis[SDL_CONTROLLER_AXIS_RIGHTX]);
    double dy = stick_speed(pad.axis[SDL_CONTROLLER_AXIS_RIGHTY]);
    int x, y;

    if (!stick) {
        dx += stick_speed(pad.axis[SDL_CONTROLLER_AXIS_LEFTX]);
        dy += stick_speed(pad.axis[SDL_CONTROLLER_AXIS_LEFTY]);
    }
    if (dx != 0 || dy != 0) {
        if ((int)pad.fx != mouse_x || (int)pad.fy != mouse_y) {
            pad.fx = mouse_x + 0.5;     /* the mouse moved it meanwhile */
            pad.fy = mouse_y + 0.5;
        }
        pad.fx += dx;
        pad.fy += dy;
        if (pad.fx < 0)
            pad.fx = 0;
        if (pad.fx >= SCREEN_WIDTH)
            pad.fx = SCREEN_WIDTH - 0.5;
        if (pad.fy < 0)
            pad.fy = 0;
        if (pad.fy >= SCREEN_HEIGHT)
            pad.fy = SCREEN_HEIGHT - 0.5;
        x = (int)pad.fx;
        y = (int)pad.fy;
        if (x != mouse_x || y != mouse_y) {
            mouse_move(x, y);
            HostDisplayWarpPointer(x, y);
        }
    }
    if (pad.repeat_raw >= 0 && now >= pad.repeat_due) {
        raw_key_event(pad.repeat_raw, 1, 1, 1);
        pad.repeat_due = now + PAD_RATE_US;
    }
}

/* ---- phase 7: the window minimized (the game paused) and the focus */

static void pause_minimized_game(void)
{
    uint64_t start = SDL_GetPerformanceCounter();
    SDL_Event event;
    int done = 0;

    HOST_TRACE("window minimized: the game pauses");
    HostAudioPause(1);
    HostDisplayHidden(1);
    while (!done) {
        if (SDL_WaitEventTimeout(&event, 200) != 1)
            continue;
        if (event.type == SDL_QUIT) {
            quit_asked = 1;
            done = 1;
        } else if (event.type == SDL_WINDOWEVENT) {
            switch (event.window.event) {
            case SDL_WINDOWEVENT_RESTORED:
            case SDL_WINDOWEVENT_MAXIMIZED:
            case SDL_WINDOWEVENT_SHOWN:
            case SDL_WINDOWEVENT_FOCUS_GAINED:
                done = 1;
                break;
            default:
                break;
            }
        } else if (event.type == SDL_CONTROLLERDEVICEADDED) {
            pad_added(event.cdevice.which);
        } else if (event.type == SDL_CONTROLLERDEVICEREMOVED) {
            pad_removed(event.cdevice.which);
        }
    }
    /* the time of the pause did not happen for the game */
    counter_start += SDL_GetPerformanceCounter() - start;
    HostDisplayHidden(0);
    HostAudioPause(0);
    HOST_TRACE("window restored: the game goes on");
    HostDisplayResized();
}

static void window_event(const SDL_WindowEvent *e)
{
    switch (e->event) {
    case SDL_WINDOWEVENT_SIZE_CHANGED:
        HostDisplayResized();
        break;
    case SDL_WINDOWEVENT_MINIMIZED:
        if (pause_minimized)
            pause_minimized_game();
        else
            HostDisplayHidden(1);
        break;
    case SDL_WINDOWEVENT_RESTORED:
    case SDL_WINDOWEVENT_SHOWN:
        HostDisplayHidden(0);
        break;
    case SDL_WINDOWEVENT_FOCUS_LOST:
        if (focus_mute)
            HostAudioFocusMute(1);
        break;
    case SDL_WINDOWEVENT_FOCUS_GAINED:
        if (focus_mute)
            HostAudioFocusMute(0);
        break;
    default:
        break;
    }
}

static void pump_events(uint64_t now)
{
    SDL_Event event;
    int x, y;

    run_script(now);
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            HOST_TRACE("SDL_QUIT");
            quit_asked = 1;
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            key_event(&event.key);
            break;
        case SDL_MOUSEMOTION:
            if (event.motion.which == SCRIPT_MOUSE) {
                x = event.motion.x;
                y = event.motion.y;
            } else {
                window_to_screen(event.motion.windowID, event.motion.x, event.motion.y, &x, &y);
            }
            mouse_move(x, y);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            mouse_button(&event.button);
            break;
        case SDL_TEXTINPUT:
            text_event(&event.text);
            break;
        case SDL_WINDOWEVENT:
            window_event(&event.window);
            break;
        case SDL_CONTROLLERDEVICEADDED:
            pad_added(event.cdevice.which);
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            pad_removed(event.cdevice.which);
            break;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            pad_button(&event.cbutton);
            break;
        case SDL_CONTROLLERAXISMOTION:
            pad_axis(&event.caxis);
            break;
        default:
            break;
        }
    }
    if (text_wait.count > 0 && HostMicros() >= text_wait.due)
        text_wait_flush();              /* no text came: the US characters */
    pad_tick(now);
    if (status_until != 0 && now >= status_until) {
        status_until = 0;
        HostDisplaySetStatus(NULL);
    }
}

/* ---- the poll */

void HostEventsInit(void)
{
    const char *script;

    if (counter_rate != 0)
        return;
    if (SDL_InitSubSystem(SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0)
        HostFatal("SDL events: %s", SDL_GetError());
    /* (before the clock starts: it may take a while) */
    script = getenv("POD_JOYSTICK");
    if ((script == NULL || *script != '0') && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
        HOST_TRACE("SDL game controller: %s", SDL_GetError());
    counter_rate = SDL_GetPerformanceFrequency();
    counter_start = SDL_GetPerformanceCounter();
    epoch_seconds = (uint32_t)time(NULL);
    next_vblank = VBLANK_MICROS;
    script = getenv("POD_KEYS");
    if (script != NULL && *script != '\0')
        parse_script(script);
    script = getenv("POD_KEYMAP");
    text_mode = script == NULL || SDL_strcasecmp(script, "us") != 0;
    script = getenv("POD_PAUSE");
    pause_minimized = script == NULL || *script != '0';
    script = getenv("POD_FOCUS_MUTE");
    focus_mute = script != NULL && *script != '\0' && *script != '0';
}

/* one vertical blank */
static void vblank(uint64_t now)
{
    pump_events(now);
    HostRunIntServers(INTB_VERTB);
    HostDisplayPresent();
}

void HostPoll(void)
{
    uint64_t now;
    int n, busy = 0;

    if (polling || HostInTask())
        return;
    polling = 1;
    now = HostMicros();
    if (now >= next_vblank) {
        busy = 1;
        n = 0;
        while (now >= next_vblank && n++ < MAX_CATCH_UP) {
            vblank(now);
            next_vblank += VBLANK_MICROS;
        }
        if (now >= next_vblank)         /* too far behind: skip the rest */
            next_vblank = now - now % VBLANK_MICROS + VBLANK_MICROS;
    }
    if (HostDevicesNextDue() <= now)
        busy = 1;
    HostDevicesPoll(now);
    HostRunTasks();
    polling = 0;
    if (quit_asked) {
        quit_asked = 0;
        HostExitGame(0);
    }
    /* a busy wait of the game: give the CPU a rest now and then */
    if (busy)
        idle_polls = 0;
    else if (++idle_polls >= IDLE_POLLS) {
        idle_polls = 0;
        SDL_Delay(1);
    }
}

void HostInputPoll(void)
{
    input_looked_at = 1;
    HostPoll();
}

void HostNoteInputWait(void)
{
    input_looked_at = 1;
}

/* main context: sleeps until the next vertical blank or the next request
 * due, whichever comes first */
void HostSleep(void)
{
    uint64_t now = HostMicros();
    uint64_t due = next_vblank;
    uint64_t io = HostDevicesNextDue();

    if (io < due)
        due = io;
    if (due > now)
        SDL_Delay((Uint32)((due - now + 999) / 1000));
    idle_polls = 0;
}
