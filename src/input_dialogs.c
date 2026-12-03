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
#include "pod_keys.h"

#define MAX_WINDOW_DEPTH  4
#define VIRTUAL_X0        8000      /* virtual coordinates: column 0 */
#define MESSAGE_RIGHT     0x1fe0    /* right edge of the message line */
#define MESSAGE_CENTRE    0x1f90    /* centre of the message line */
#define MESSAGE_HEIGHT    0x1f44
#define MESSAGE_COLUMNS   40
#define MOUSE_BUTTONS     7         /* GetMouseClick: any button */

#define KEY_BACKSPACE     8
#define KEY_LF            10
#define KEY_RETURN        13
#define KEY_BACKQUOTE     '`'       /* cancels, as Esc */
#define KEY_DELETE        0x106
#define DEFAULT_MARK      1         /* byte after the NUL of a preset answer */

/* note codes of the songs (NoteDuration) */
#define WHOLE_NOTE        0x6900
#define NOTE_DOTTED       0x08
#define NOTE_TUPLET       0x30

/* SAS/C built-in: the value a register holds at this point */
extern long __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D0 0

#define INK(colours)      ((colours) & 0x0f)
#define PAPER(colours)    (((colours) >> 4) & 0x0f)
#define NARROW_FONT       0x0200    /* colours bit: characters 2 units wide */

/* message windows: [MessageWindowDepth] is the current one */
extern int16_t  MessageWindowDepth;        /* $7385C */
extern int16_t  MessageWindowY[5];         /* $73860 row (virtual coordinates) */
extern int16_t  MessageWindowX[5];         /* $7386A first column * 4 */
extern int16_t  MessageWindowColours[5];   /* $73874 ink | paper << 4 */
extern uint8_t MessageBeepFlag;           /* $73880 */
extern int16_t  WaitPointerImage;          /* $7385E pointer shown while waiting (-1: none) */
extern int16_t  WaitPointerFrame;          /* $77D98 */

#define WIN_Y        MessageWindowY[MessageWindowDepth]
#define WIN_X        MessageWindowX[MessageWindowDepth]
#define WIN_COLOURS  MessageWindowColours[MessageWindowDepth]

/* random generators */
extern int32_t  RandomSeed;                /* $77D94 */
extern int32_t  AltRandomSeed;             /* $7503A */

/* music */
extern struct MusicVoice MusicVoices[MUSIC_VOICES];  /* $77D9A */
extern int16_t  CurrentSong;               /* $77DE0 (-1: none) */
extern uint8_t MusicEnabled;              /* $77DE2 */
extern void (*MusicTickHook)(int32_t now); /* $77DE4 */
extern struct SongLibraryHeader SongLibrary;    /* $75088 */
extern uint16_t SongOffsets[];             /* $7503E start of each song, end of the last */
extern uint8_t *MusicBuffer;              /* $75092 */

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
int8_t InputString(int32_t prompt, uint8_t *buffer, int16_t max_len, int16_t x_offset)
{
    int8_t preset;
    uint8_t *end;             /* end of the text typed */
    int16_t length;            /* characters typed (-1: preset shown) */
    uint8_t ink, paper, cursor_colour;
    int16_t char_width, text_x, key;
    int16_t bottom, right, mouse_x;
    int32_t now;
    int8_t editing;
    int8_t accepted;

    HidePointer();
    preset = (*buffer != 0 && buffer[(int16_t)strlen((char *)buffer) + 1] == DEFAULT_MARK);
    end = buffer;
    length = 0;
    SelectDrawBuffer(1);
    ink = INK(WIN_COLOURS);
    paper = PAPER(WIN_COLOURS);
    char_width = (WIN_COLOURS & NARROW_FONT) ? 2 : 4;
    VirtualOffsetToPixel(WIN_Y, MESSAGE_RIGHT - WIN_X, MESSAGE_HEIGHT, 0,
              (uint8_t *)&bottom, (uint8_t *)&right);
    if (prompt != 0) {
        FillRect(WIN_Y, WIN_X + VIRTUAL_X0, bottom, right, (int8_t)paper);
        PrintAtColour(WIN_Y, WIN_X + VIRTUAL_X0, WIN_COLOURS, (int32_t)FmtString2, prompt);
    }
    text_x = WIN_X + char_width + VIRTUAL_X0;
    if (prompt != 0)
        text_x += (int16_t)strlen((char *)prompt) * char_width;
    else
        text_x += x_offset;
    if (preset) {
        PrintAtColour(WIN_Y, text_x, WIN_COLOURS, (int32_t)FmtStringSpace, buffer);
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
        /* a click only beeps (the original reuses 'right' for it) */
        if (GetMouseClick(MOUSE_BUTTONS, (uint8_t *)&mouse_x, (uint8_t *)&right) != 0)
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
                length = strlen((char *)buffer);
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
        case KEY_DELETE:
            if (preset) {
                /* erase the preset answer */
                PrintAtColour(WIN_Y, text_x - char_width, WIN_COLOURS, (int32_t)FmtSpaces2,
                              (int16_t)strlen((char *)buffer) + 1);
                *end = 0;
                length = 0;
                preset = 0;
            }
            if (length > 0) {
                PrintAtColour(WIN_Y, length * char_width + text_x, WIN_COLOURS, (int32_t)TextSpace);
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
                PrintAtColour(WIN_Y, text_x - char_width, WIN_COLOURS, (int32_t)FmtSpaces22,
                              (int16_t)strlen((char *)buffer) + 1);
                length = 0;
                preset = 0;
            }
            *end++ = (uint8_t)key;
            *end = 0;
            length++;
            break;
        }
        PrintAtColour(WIN_Y, text_x, WIN_COLOURS, (int32_t)FmtStringSpace2, buffer);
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
int16_t InputNumber(int16_t min, int16_t max, uint8_t *prompt, int16_t first_arg)
{
    uint8_t typed[8];
    uint8_t prompt_text[80];
    int16_t digits, rest, value;

    /* room for the digits of max, and a sign */
    digits = (min < 0) ? 2 : 1;
    for (rest = -Abs(max); rest <= -10; rest /= 10)
        digits++;
    if (prompt != NULL)
        FormatTo((int32_t)prompt_text, (int32_t)FmtNumberPrompt, prompt, &first_arg);
    for (;;) {
        typed[0] = 0;
        if (!InputString(prompt != NULL ? (int32_t)prompt_text : 0, typed, digits, first_arg))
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
 */
void SetAltRandomSeed(int16_t seed)
{
    AltRandomSeed = (uint16_t)(seed & 0x7fff);
    AltRandomSeed |= AltRandomSeed << 15;
}

/*
 * AltRandomBelow   [$4eb62]
 * RandomBelow with the second generator.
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
    WIN_COLOURS = 0x0f;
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
 * format: a '%' in it is read as a command.)
 */
void PrintMessageV(int32_t format, int32_t args)
{
    uint8_t text[80];
    int16_t bottom, right;

    VirtualOffsetToPixel(WIN_Y, MESSAGE_RIGHT - WIN_X, MESSAGE_HEIGHT, 0,
              (uint8_t *)&bottom, (uint8_t *)&right);
    FillRect(WIN_Y, WIN_X + VIRTUAL_X0, bottom, right, PAPER(WIN_COLOURS));
    FormatTo((int32_t)text, (int32_t)FmtMessage, format, args);
    text[MESSAGE_COLUMNS - (WIN_X >> 1)] = 0;
    PrintAtColour(WIN_Y, MESSAGE_CENTRE - (int16_t)strlen((char *)text) * 2, WIN_COLOURS,
                  (int32_t)text);
}

/*
 * PrintMessage   [$4ed0c]
 */
void PrintMessage(int32_t format, ...)
{
    va_list args;

    va_start(args, format);
    PrintMessageV(format, (int32_t)args);
}

/*
 * PrintMessageNoWait   [$4ed1c]
 * The message on the visible screen.
 */
void PrintMessageNoWait(int32_t format, ...)
{
    va_list args;

    va_start(args, format);
    SelectDrawBuffer(1);
    PrintMessageV(format, (int32_t)args);
}

/*
 * PrintMessageWait   [$4ed36]
 * The message on the visible screen, then waits for a key or a click
 * (with the wait pointer, and a beep if SetMessageBeep asked for it).
 */
void PrintMessageWait(int32_t format, ...)
{
    va_list args;

    va_start(args, format);
    SelectDrawBuffer(1);
    PrintMessageV(format, (int32_t)args);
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
 */
int16_t MessageAskYesNo(uint8_t *format, ...)
{
    int16_t row, column;
    int16_t key;
    int8_t clicked, inside;
    int8_t answer;
    va_list args;

    va_start(args, format);

    SelectDrawBuffer(1);
    if (format != NULL)
        PrintMessageV((int32_t)format, (int32_t)args);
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
        clicked = (int8_t)GetMouseClick(MOUSE_BUTTONS, (uint8_t *)&row, (uint8_t *)&column);
        /* the pointer position in characters of the message window */
        VirtualDistance(WIN_Y, WIN_X + VIRTUAL_X0, row, column, (uint8_t *)&row, (uint8_t *)&column);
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
    uint8_t *a, *b;
    int16_t bits, entries, i, step, tick;
    int16_t va, vb;

    if (PlaneCount() > 1)
        bits = PlaneCount();
    else
        bits = 1 << (3 - PixelByteShift());
    entries = (1 << bits) * 3;
    tick = (int16_t)GetTicks();
    for (step = 0; step <= steps; step++) {
        a = from;
        b = to;
        out = palette;
        for (i = 0; i < entries; i++) {
            va = (a != NULL) ? *a++ : 0;
            vb = (b != NULL) ? *b++ : 0;
            *out++ = (uint8_t)((int16_t)((vb - va) * step) / steps + va);
        }
        SetPalette((int32_t)palette);
        while (GetTicks() <= tick)
            ;
        tick++;
        if (GetTicks() > tick && step < steps - 1)
            step++;
    }
}

/*
 * InitMusic   [$4ef9e]
 */
void InitMusic(void)
{
    int16_t v;

    InitSound();
    v = 0;
    do {
        MusicVoices[v].next_time = 0;
        v++;
    } while (v < MUSIC_VOICES);
    CurrentSong = -1;
    MusicEnabled = 1;
    MusicTickHook = NULL;
}

/*
 * CloseMusic   [$4efd4]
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
    int16_t v;

    CurrentSong = -1;
    v = 0;
    do {
        MusicVoices[v].next_time = 0;
        v++;
    } while (v < MUSIC_VOICES);
    SoundStopAll();
}

/*
 * MusicVoicesActive   [$4f008]
 * Number of voices playing.
 */
int8_t MusicVoicesActive(void)
{
    int16_t v;
    int8_t active = 0;

    for (v = 0; v < MUSIC_VOICES; v++)
        if (MusicVoices[v].next_time != 0)
            active++;
    return active;
}

/*
 * SetMusicEnabled   [$4f036]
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
    FileRead(file, (int32_t)&SongLibrary, sizeof(SongLibrary));
    FileRead(file, (int32_t)SongOffsets, (SongLibrary.song_count + 1) * 2);
    if (MusicBuffer == NULL) {
        MusicBuffer = (uint8_t *)AllocBlockShort(SongOffsets[SongLibrary.song_count]);
        if (MusicBuffer == NULL) {
            ShowError((int32_t)MsgNoMemoryMLoad);
            return 0;
        }
    }
    return (int16_t)(FileRead(file, (int32_t)MusicBuffer, SongOffsets[SongLibrary.song_count])
                  == (int16_t)SongOffsets[SongLibrary.song_count]);
}
