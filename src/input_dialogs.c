/* input_dialogs.c - module m4e6aa ($4E6AA-$4F1BC) of the original program.
 *
 * The message line at the bottom of the screen: a stack of message
 * windows (position and colours), messages printed there, the text and
 * number entry with a blinking cursor, the yes/no question answered with a
 * key or a click.  Also the second random generator, the palette fade and
 * the start, stop and tick of the music player.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"
#include "pod_regs.h"
#include "pod_keys.h"

#define MAX_WINDOW_DEPTH  4
#define MESSAGE_RIGHT     0x1fe0    /* right edge of the message line */
#define MESSAGE_CENTRE    0x1f90    /* centre of the message line */
#define MESSAGE_HEIGHT    0x1f44

#define KEY_LF            10
#define DEFAULT_MARK      1         /* byte after the NUL of a preset answer */

/* note codes of the songs (NoteDuration) */
#define WHOLE_NOTE        0x6900
#define NOTE_DOTTED       0x08
#define NOTE_TUPLET       0x30

#define INK(colours)      ((colours) & 0x0f)
#define PAPER(colours)    (((colours) >> 4) & 0x0f)
#define NARROW_FONT       0x0200    /* colours bit: characters 2 units wide */

/* message windows: [MessageWindowDepth] is the current one */
extern int16_t  MessageWindowDepth;        /* $7385C */
extern int16_t  MessageWindowY[5];         /* $73860 row (virtual coordinates) */
extern int16_t  MessageWindowX[5];         /* $7386A first column * 4 */
extern int16_t  MessageWindowColours[5];   /* $73874 ink | paper << 4 */
extern uint8_t MessageBeepFlag;           /* $7387E PrintMessageWait beeps first */

#define WIN_Y        MessageWindowY[MessageWindowDepth]
#define WIN_X        MessageWindowX[MessageWindowDepth]
#define WIN_COLOURS  MessageWindowColours[MessageWindowDepth]

/* random generators */
extern int32_t  AltRandomSeed;             /* $7503A */

extern __far char FmtString2[];          /* $4EA82 "%s" */
extern __far char FmtStringSpace[];     /* $4EA85 "%s " */
extern __far char FmtSpaces2[];          /* $4EA89 "%* " */
extern __far char TextSpace[];          /* $4EA8D " " */
extern __far char FmtSpaces22[];         /* $4EA8F "%* " */
extern __far char FmtStringSpace2[];    /* $4EA93 "%s " */
extern __far char FmtNumberPrompt[];    /* $4EB40 "%r" */
extern __far char FmtMessage[];         /* $4ED08 "%r" */
extern __far char MsgNoMemoryMLoad[];   /* $4F19E */

/*
 * InputString   [$4e6aa]
 * Line entry in the message window: the prompt (if any), then the text
 * typed into 'buffer' (at most 'max_len' characters) with a blinking
 * cursor.  Without a prompt the text starts 'x_offset' units to the right.
 * A buffer holding a string followed by a byte 1 is a preset answer: it is
 * shown, Return accepts it, any other key replaces it.  Returns 1 with
 * Return (not on an empty line), 0 with Esc.
 */
int8_t InputString(char *prompt, char *buffer, int16_t max_len, int16_t x_offset)
{
    int8_t preset;
    char *end;                /* end of the text typed */
    int16_t length;            /* characters typed (-1: preset shown) */
    uint8_t ink, paper, cursor_colour;
    int16_t char_width, text_x, key;
    int16_t bottom, right, mouse_y;
    int32_t now;
    int8_t editing;
    int8_t accepted;

    HidePointer();
    preset = (*buffer != 0 && buffer[(int16_t)strlen(buffer) + 1] == DEFAULT_MARK);
    end = buffer;
    length = 0;
    SelectDrawBuffer(1);
    ink = INK(WIN_COLOURS);
    paper = PAPER(WIN_COLOURS);
    char_width = (WIN_COLOURS & NARROW_FONT) ? 2 : 4;
    VirtualOffsetToPixel(WIN_Y, MESSAGE_RIGHT - WIN_X, MESSAGE_HEIGHT, 0,
              &bottom, &right);
    if (prompt != NULL) {
        FillRect(WIN_Y, WIN_X + VIRTUAL_ORIGIN, bottom, right, (int8_t)paper);
        PrintAtColour(WIN_Y, WIN_X + VIRTUAL_ORIGIN, WIN_COLOURS, FmtString2, prompt);
    }
    text_x = WIN_X + char_width + VIRTUAL_ORIGIN;
    if (prompt != NULL)
        text_x += (int16_t)strlen(prompt) * char_width;
    else
        text_x += x_offset;
    if (preset) {
        PrintAtColour(WIN_Y, text_x, WIN_COLOURS, FmtStringSpace, buffer);
        length = -1;
    } else {
        *end = 0;
    }

    editing = 1;
    do {
        /* the cursor blinks every 32 ticks */
        now = GetTicks();
        if ((now & 0x1f) == 0) {
            cursor_colour = (now & 0x20) ? ink : paper;
            FillRect(WIN_Y, length * char_width + text_x, bottom,
                     length * char_width + text_x + char_width, (int8_t)cursor_colour);
        }
        /* a click only beeps (the original reuses 'right' for its column) */
        if (GetMouseClick(MOUSE_ANY, &mouse_y, &right) != 0)
            Beep();
        if (!KeyPressed())
            continue;
        key = GetKey();
        switch (key) {
        case KEY_ESC:
        case KEY_BACKQUOTE:
            ShowPointer();
            accepted = 0;
            editing = 0;
            break;
        case KEY_LF:
        case KEY_RETURN:
            if (preset) {
                length = strlen(buffer);
                preset = 0;
            }
            if (length != 0) {
                ShowPointer();
                editing = 0;
                accepted = 1;
            } else {
                Beep();
            }
            break;
        case KEY_BACKSPACE:
        case KEY_LEFT:              /* cursor left erases too */
            if (preset) {
                /* erase the preset answer */
                PrintAtColour(WIN_Y, text_x - char_width, WIN_COLOURS, FmtSpaces2,
                              (int16_t)strlen(buffer) + 1);
                *end = 0;
                length = 0;
                preset = 0;
            }
            if (length > 0) {
                PrintAtColour(WIN_Y, length * char_width + text_x, WIN_COLOURS, TextSpace);
                length--;
                *--end = 0;
            }
            break;
        default:
            if (key < ' ' || key > '~' || length >= max_len) {
                Beep();
                break;
            }
            if (preset) {
                PrintAtColour(WIN_Y, text_x - char_width, WIN_COLOURS, FmtSpaces22,
                              (int16_t)strlen(buffer) + 1);
                length = 0;
                preset = 0;
            }
            *end++ = (char)key;
            *end = 0;
            length++;
            break;
        }
        PrintAtColour(WIN_Y, text_x, WIN_COLOURS, FmtStringSpace2, buffer);
    } while (editing);
    return accepted;
}

/*
 * InputNumber   [$4ea98]
 * A number from 'min' to 'max' typed in the message window (Beep and
 * again when outside); returns min - 1 when cancelled.  'prompt' is a
 * format with its arguments after it; without a prompt the first of them
 * is the offset of the entry (see InputString).
 */
int16_t InputNumber(int16_t min, int16_t max, char *prompt, int16_t first_arg)
{
    char typed[8];
    char prompt_text[80];
    int16_t digits, rest, value;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    /* room for the digits of max, and a sign */
    digits = (min < 0) ? 2 : 1;
    for (rest = -Abs(max); rest <= -10; rest /= 10)
        digits++;
#ifdef POD_HOST
    /* (host: the parameters are not the bytes FormatCore reads; the
     * argument in the first of its slots) */
    SetMem(&packed, sizeof(packed), 0);
    packed.slot[0] = first_arg;
    if (prompt != NULL)
        FormatTo(prompt_text, FmtNumberPrompt, prompt, (uint8_t *)packed.slot);
#else
    if (prompt != NULL)
        FormatTo(prompt_text, FmtNumberPrompt, prompt, &first_arg);
#endif
    for (;;) {
        typed[0] = 0;
        if (!InputString(prompt != NULL ? prompt_text : NULL, typed, digits, first_arg))
            return min - 1;
        value = ParseInt(typed);
        if (value >= min && value <= max)
            return value;
        Beep();
    }
}

/*
 * SetAltRandomSeed   [$4eb44]
 * Seeds the second generator: the 15 bits of 'seed' twice.
 * Never called by the game (docs/UNUSED.md).
 */
void SetAltRandomSeed(int16_t seed)
{
    AltRandomSeed = (uint16_t)(seed & 0x7fff);
    AltRandomSeed |= AltRandomSeed << 15;
}

/*
 * AltRandomBelow   [$4eb62]
 * RandomBelow with the second generator.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t AltRandomBelow(int16_t n)
{
    int32_t saved = RandomSeed;
    int16_t value;

    RandomSeed = AltRandomSeed;
    value = RandomBelow(n);
    AltRandomSeed = RandomSeed;
    RandomSeed = saved;
    return value;
}

/*
 * SetWaitPointer   [$4eb8e]
 * Mouse pointer shown while a message waits (frame + 1 outside the
 * window, for MessageAskYesNo).
 * Never called by the game (docs/UNUSED.md).
 */
void SetWaitPointer(int16_t image, int16_t frame)
{
    WaitPointerImage = image;
    WaitPointerFrame = frame;
}

/*
 * PushMessageWindow   [$4eb9c]
 * A new message window at row y, column 'column' (white text); at most
 * MAX_WINDOW_DEPTH deep, the last one is reused.  Returns the offset of
 * its slot in the tables (no caller uses it).
 */
int32_t PushMessageWindow(int16_t y, int16_t column)
{
    if (MessageWindowDepth < MAX_WINDOW_DEPTH)
        MessageWindowDepth++;
    WIN_Y = y;
    WIN_X = column << 2;
    WIN_COLOURS = COLOUR_WHITE;
    return (int32_t)MessageWindowDepth * sizeof(int16_t);
}

/*
 * SetMessageColour   [$4ebe4]
 * Colours of the current message window; returns the offset of its slot
 * (no caller uses it).
 */
int32_t SetMessageColour(int16_t colours)
{
    WIN_COLOURS = colours;
    return (int32_t)MessageWindowDepth * sizeof(int16_t);
}

/*
 * SetMessageBeep   [$4ebf8]
 * PrintMessageWait beeps before waiting.
 */
void SetMessageBeep(int16_t on)
{
    MessageBeepFlag = (uint8_t)on;
}

/*
 * PopMessageWindow   [$4ec00]
 * Goes back to the previous message window (never below the first).
 */
void PopMessageWindow(void)
{
    if (MessageWindowDepth > 0)
        MessageWindowDepth--;
}

/*
 * PrintMessageV   [$4ec0c]
 * Clears the message window and prints the formatted message centred in
 * it, cut to the width of the window.  (The text is passed on as a
 * format: a '%' in it is read as a command.)  'args': the arguments on
 * the stack, as the bytes FormatCore reads (the callers pass a va_list).
 */
void PrintMessageV(char *format, uint8_t *args)
{
    char text[80];
    int16_t bottom, right;

    VirtualOffsetToPixel(WIN_Y, MESSAGE_RIGHT - WIN_X, MESSAGE_HEIGHT, 0,
              &bottom, &right);
    FillRect(WIN_Y, WIN_X + VIRTUAL_ORIGIN, bottom, right, PAPER(WIN_COLOURS));
    FormatTo(text, FmtMessage, format, args);
    text[TEXT_COLUMNS - (WIN_X >> 1)] = 0;
    PrintAtColour(WIN_Y, MESSAGE_CENTRE - (int16_t)strlen(text) * 2, WIN_COLOURS,
                  text);
}

/*
 * PrintMessage   [$4ed0c]
 * printf-like: prints the formatted message in the current message
 * window (PrintMessageV).
 * Never called by the game (docs/UNUSED.md).
 */
void PrintMessage(char *format, ...)
{
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);
    PrintMessageV(format, FORMAT_VA(packed, args));
}

/*
 * PrintMessageNoWait   [$4ed1c]
 * The message on the visible screen.
 */
void PrintMessageNoWait(char *format, ...)
{
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);
    SelectDrawBuffer(1);
    PrintMessageV(format, FORMAT_VA(packed, args));
}

/*
 * PrintMessageWait   [$4ed36]
 * The message on the visible screen, then waits for a key or a click
 * (with the wait pointer, and a beep if SetMessageBeep asked for it).
 * Never called by the game (docs/UNUSED.md).
 */
void PrintMessageWait(char *format, ...)
{
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);
    SelectDrawBuffer(1);
    PrintMessageV(format, FORMAT_VA(packed, args));
    if (MessageBeepFlag)
        Beep();
    if (WaitPointerImage >= 0)
        SetPointerFromImage(WaitPointerImage, WaitPointerFrame + 1);
    WaitForInput();
    if (WaitPointerImage >= 0)
        SetPointerFromImage(WaitPointerImage, WaitPointerFrame);
}

/*
 * MessageAskYesNo   [$4ed8a]
 * Prints the question (if any) and waits for Y (1), N or Esc (0), or a
 * click: 1 inside the message window, 0 outside.  The wait pointer shows
 * which answer a click gives.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t MessageAskYesNo(char *format, ...)
{
    int16_t row, column;
    int16_t key;
    int8_t clicked, inside;
    int8_t answer;
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);

    SelectDrawBuffer(1);
    if (format != NULL)
        PrintMessageV(format, FORMAT_VA(packed, args));
    Beep();
    FlushInput();
    for (;;) {
        if (KeyPressed()) {
            key = GetKey();
            key = ToLowerCase(key);
            if (key == KEY_ESC || key == KEY_BACKQUOTE || key == 'n') {
                answer = 0;
                break;
            }
            if (key == 'y') {
                answer = 1;
                break;
            }
            Beep();
        }
        clicked = (int8_t)GetMouseClick(MOUSE_ANY, &row, &column);
        /* the pointer position in characters of the message window */
        VirtualDistance(WIN_Y, WIN_X + VIRTUAL_ORIGIN, row, column, &row, &column);
        inside = (row >= 0 && row < 4 && column >= 0 && column < 0xa0 - WIN_X);
        if (clicked) {
            answer = inside;
            break;
        }
        if (WaitPointerImage >= 0)
            SetPointerFromImage(WaitPointerImage, WaitPointerFrame + (inside ? 0 : 1));
    }
    if (WaitPointerImage >= 0)
        SetPointerFromImage(WaitPointerImage, WaitPointerFrame);
    return answer;
}

/*
 * FadePalette   [$4eece]
 * Fades the palette from 'from' to 'to' (RGB bytes; NULL is black) in
 * 'steps' steps, one per timer tick; a step is skipped when late.
 */
void FadePalette(uint8_t *from, uint8_t *to, int16_t steps)
{
    uint8_t *out;
    uint8_t palette[768];
    uint8_t *from_rgb, *to_rgb;
    int16_t bits, entries, i, step, tick;
    int16_t from_level, to_level;

    if (PlaneCount() > 1)
        bits = PlaneCount();
    else
        bits = 1 << (3 - PixelByteShift());
    entries = (1 << bits) * 3;
    tick = (int16_t)GetTicks();
    for (step = 0; step <= steps; step++) {
        from_rgb = from;
        to_rgb = to;
        out = palette;
        for (i = 0; i < entries; i++) {
            from_level = (from_rgb != NULL) ? *from_rgb++ : 0;
            to_level = (to_rgb != NULL) ? *to_rgb++ : 0;
            *out++ = (uint8_t)((int16_t)((to_level - from_level) * step) / steps + from_level);
        }
        SetPalette(palette);
        while (GetTicks() <= tick)
            ;
        tick++;
        if (GetTicks() > tick && step < steps - 1)
            step++;
    }
}

/*
 * InitMusic   [$4ef9e]
 * Opens the sound (InitSound), clears the music voices, no song, music
 * on and no tick hook.
 */
void InitMusic(void)
{
    int16_t voice_no;

    InitSound();
    voice_no = 0;
    do {
        MusicVoices[voice_no].next_time = 0;
        voice_no++;
    } while (voice_no < MUSIC_VOICES);
    CurrentSong = -1;
    MusicEnabled = 1;
    MusicTickHook = 0;
}

/*
 * CloseMusic   [$4efd4]
 * Stops the music and closes the sound (CloseSound).
 */
void CloseMusic(void)
{
    StopMusic();
    CloseSound();
}

/*
 * StopMusic   [$4efdc]
 * No song: all voices off.
 */
void StopMusic(void)
{
    int16_t voice_no;

    CurrentSong = -1;
    voice_no = 0;
    do {
        MusicVoices[voice_no].next_time = 0;
        voice_no++;
    } while (voice_no < MUSIC_VOICES);
    SoundStopAll();
}

/*
 * MusicVoicesActive   [$4f008]
 * Number of voices playing.
 */
int8_t MusicVoicesActive(void)
{
    int16_t voice_no;
    int8_t active = 0;

    for (voice_no = 0; voice_no < MUSIC_VOICES; voice_no++)
        if (MusicVoices[voice_no].next_time != 0)
            active++;
    return active;
}

/*
 * SetMusicEnabled   [$4f036]
 * Turns the music on or off; off silences every channel.  Turning it on
 * with more than one voice playing calls MusicHookNop, which does
 * nothing (a hook of the PC version).
 */
void SetMusicEnabled(int16_t on)
{
    MusicEnabled = (uint8_t)on;
    if (!(int8_t)on)
        SoundStopAll();
    else if (MusicVoicesActive() > 1)
        MusicHookNop();
}

/*
 * UpdateMusic   [$4f05e]
 * Plays the music up to now (called while waiting).
 */
void UpdateMusic(void)
{
    CallMusicHook(GetMusicTicks());
}

/*
 * CallMusicHook   [$4f06a]
 * Calls MusicTickHook, if set, with the current time in music ticks.
 */
void CallMusicHook(int32_t now)
{
    if (MusicTickHook != NULL)
        MusicTickHook(now);
}

/*
 * SongTimeToTicks   [$4f07e]
 * Converts the tempo of a song into timer ticks.
 */
int16_t SongTimeToTicks(int16_t tempo)
{
    int16_t base = GetAudioTimeBase() * 2;

    return (int16_t)((int32_t)((uint32_t)(uint16_t)tempo * 105) / base);
}

/*
 * NoteDuration   [$4f0a6]
 * The length of a note from its code: a whole note ($6900) halved by the
 * value of bits 0-2; bit 3 adds half of it (dotted note); bits 4-5 give
 * k = 2, 4 or 6 and the length becomes k/(k+1) of itself (tuplets).
 * The original computes a word in D0: the high word of the result is
 * what the caller had there, or 0 after a dotted note (sic: getreg).
 */
int32_t NoteDuration(int16_t code)
{
    uint32_t high = (uint32_t)getreg(REG_D0) & 0xffff0000UL;
    uint16_t length = (uint16_t)(WHOLE_NOTE >> (code & 7));
    uint16_t k;

    if (code & NOTE_DOTTED) {
        length = (uint16_t)((length >> 1) * 3);
        high = 0;
    }
    if (code & NOTE_TUPLET) {
        k = (uint16_t)((code & NOTE_TUPLET) >> 3);
        length = (uint16_t)(length / (k + 1) * k);
    }
    return (int32_t)(high | length);
}

/*
 * ReadMusicFile   [$4f100]
 * LoadFromDisk callback of the song library: header, song offsets, then
 * the songs into MusicBuffer (allocated the first time).  Returns 1 when
 * everything was read.
 */
int32_t ReadMusicFile(int16_t file)
{
    FileRead(file, &SongLibrary, sizeof(SongLibrary));
    FileRead(file, SongOffsets, (SongLibrary.song_count + 1) * 2);
    if (MusicBuffer == NULL) {
        MusicBuffer = AllocBlockShort(BE16U(SongOffsets[SongLibrary.song_count]));
        if (MusicBuffer == NULL) {
            ShowError(MsgNoMemoryMLoad);
            return 0;
        }
    }
    /* (the offsets keep the big-endian order of the file: pod_endian.h) */
    return (int16_t)(FileRead(file, MusicBuffer, BE16U(SongOffsets[SongLibrary.song_count]))
                  == (int16_t)BE16U(SongOffsets[SongLibrary.song_count]));
}
