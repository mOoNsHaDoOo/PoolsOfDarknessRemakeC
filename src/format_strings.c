/* format_strings.c - module m55b50 ($55B50-$56AE8) of the original program.
 *
 * The small C library of the game: memory blocks freed together at the
 * end, character tests, console output and input, the file slots (DOS
 * handles in FileHandles), word minimum and maximum, the formatter used
 * by every message (FormatCore, a printf with extensions), file name
 * handling, byte searches, case-insensitive comparisons, the printer.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_amiga.h"
#include "pod_keys.h"
#include <stdarg.h>
#define MEMF_PUBLIC         1L
#define MEMF_LARGEST_PUBLIC 0x20001L
#define ALLOC_RESERVE       0x38    /* memory left free by AllocBlock */
#define RECORD_SHIFT        7       /* FileSeekRecord: records of 128 bytes */
#define DEBUG_LINE_SIZE     256

extern struct AllocHeader *AllocBlockList;      /* $73E4E */
extern char *FormatToPtr;                       /* $75706 */

/* $56924: "/", the path separator (data in the code hunk) */
extern __far char PathSeparator[];
extern __far char FmtRecursive2[];              /* $55C70 "%r" */
extern __far char PrinterDeviceName[];          /* $56AE8 */

/*
 * AllocBlockShort   [$55b54]
 * AllocBlock with a word size (sign extended: at most 32767 bytes).
 */
void *AllocBlockShort(int16_t size)
{
    return AllocBlock(size);
}

/*
 * AllocBlock   [$55b60]
 * Allocates size bytes, kept in a list for FreeAllBlocks; 0 if the
 * largest free block is not $38 bytes bigger.  (The result of AllocMem is
 * not checked.)
 */
void *AllocBlock(int32_t size)
{
    struct AllocHeader *block;

    if (AvailMem(MEMF_LARGEST_PUBLIC) < size + ALLOC_RESERVE)
        return NULL;
    block = AllocMem(size + sizeof(struct AllocHeader), MEMF_PUBLIC);
    block->next = AllocBlockList;
    block->size = size + sizeof(struct AllocHeader);
    AllocBlockList = block;
    return block + 1;
}

/*
 * FreeAllBlocks   [$55bb0]
 * Frees every block allocated by AllocBlock (at shutdown).
 */
void FreeAllBlocks(void)
{
    struct AllocHeader *next;

    while (AllocBlockList != NULL) {
        next = AllocBlockList->next;
        FreeMem(AllocBlockList, AllocBlockList->size);
        AllocBlockList = next;
    }
}

/*
 * ConsolePrintfPutChar   [$55bde]
 * Output function of the console printf: one character to the console.
 */
void ConsolePrintfPutChar(int16_t c)
{
    ConsolePutChar((int8_t)c);
}

/*
 * ConsolePrintf   [$55bee]
 * printf to the console (FormatCore).
 */
void ConsolePrintf(char *fmt, ...)
{
#ifdef POD_HOST
    struct FormatArgs packed;
    va_list args;

    va_start(args, fmt);
    FormatCore(fmt, FORMAT_VA(packed, args), ConsolePrintfPutChar, NULL);
    va_end(args);
#else
    FormatCore(fmt, (uint8_t *)(&fmt + 1), ConsolePrintfPutChar, NULL);
#endif
}

/*
 * FormatToPutChar   [$55c06]
 * Output function of FormatTo: stores the character at FormatToPtr and
 * advances it.
 */
void FormatToPutChar(int16_t c)
{
    *FormatToPtr++ = (char)c;
}

/* (a function of its own: FormatTo then needs no register of its own,
 * and its stack holds only the arguments, as in the original) */
static void start_output(char **dest)
{
    FormatToPtr = *dest;
}

/*
 * FormatTo   [$55c14]
 * sprintf: formats into dest and ends it with a 0.
 */
void FormatTo(char *dest, char *fmt, ...)
{
#ifdef POD_HOST
    struct FormatArgs packed;
    va_list args;

    va_start(args, fmt);
    start_output(&dest);
    FormatCore(fmt, FORMAT_VA(packed, args), FormatToPutChar, NULL);
    va_end(args);
#else
    start_output(&dest);
    FormatCore(fmt, (uint8_t *)(&fmt + 1), FormatToPutChar, NULL);
#endif
    *FormatToPtr = '\0';
}

/*
 * DebugPrintf   [$55c38]
 * Formats a line and writes it to the standard output.  Sic: the length
 * is pushed as a word where Write takes a long, so it gets the length in
 * the high word and the high word of the buffer address below it.
 * Never called by the game (docs/UNUSED.md).
 */
void DebugPrintf(char *fmt, ...)
{
    char line[DEBUG_LINE_SIZE];
    int16_t length;
#ifdef POD_HOST
    struct FormatArgs packed;
    va_list args;

    va_start(args, fmt);
    FormatTo(line, FmtRecursive2, fmt, FORMAT_VA(packed, args));
    va_end(args);
#else

    FormatTo(line, FmtRecursive2, fmt, (uint8_t *)(&fmt + 1));
#endif
    length = (int16_t)strlen(line);
    Write(Output(), line, ((int32_t)length << 16) | (ADDR_TO_ULONG(line) >> 16));
}

/*
 * IsLowerCase   [$55c74]
 * True for an ASCII lower case letter.
 */
int8_t IsLowerCase(int16_t c)
{
    return (int8_t)(c >= 'a' && c <= 'z');
}

/*
 * IsUpperCase   [$55c96]
 * True for an ASCII upper case letter.
 */
int8_t IsUpperCase(int16_t c)
{
    return (int8_t)(c >= 'A' && c <= 'Z');
}

/*
 * IsLetter   [$55cb8]
 * True for an ASCII letter.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t IsLetter(int16_t c)
{
    return IsLowerCase(c) || IsUpperCase(c);
}

/*
 * IsDigitChar   [$55ce2]
 * True for a decimal digit.
 */
int8_t IsDigitChar(int16_t c)
{
    return (int8_t)(c >= '0' && c <= '9');
}

/*
 * ToUpperCase   [$55d04]
 * The upper case of an ASCII letter; other characters unchanged.
 */
int16_t ToUpperCase(int16_t c)
{
    if (IsLowerCase(c))
        return c - ('a' - 'A');
    return c;
}

/*
 * ToLowerCase   [$55d28]
 * The lower case of an ASCII letter; other characters unchanged.
 */
int16_t ToLowerCase(int16_t c)
{
    if (IsUpperCase(c))
        return c + ('a' - 'A');
    return c;
}

/*
 * UpperCaseString   [$55d4c]
 * Turns the text to upper case in place.
 */
void UpperCaseString(char *s)
{
    for (; *s; s++)
        *s = (char)ToUpperCase(*s);
}

/*
 * ConsolePutChar   [$55d6e]
 * One character to the console (PutChar).
 */
void ConsolePutChar(int16_t c)
{
    PutChar((int8_t)c);
}

/*
 * PutChar   [$55d7c]
 * One character to the standard output.
 */
void PutChar(int16_t c)
{
    char ch = (char)c;

    Write(Output(), &ch, 1);
}

/*
 * FileOpenExisting   [$55d94]
 * Opens the existing file name (mode 1005, MODE_OLDFILE) in a free slot;
 * returns the slot, -1 on failure.
 */
int16_t FileOpenExisting(char *name)
{
    int16_t slot;
    int32_t handle;

    slot = FreeFileSlot();
    if (slot < 0)
        return -1;
    handle = Open(name, MODE_OLDFILE);
    if (handle == 0)
        return -1;
    FileHandles[slot] = handle;
    return slot;
}

/*
 * GetFileHandle   [$55dd0]
 * The AmigaDOS handle of a file slot (-1 when the slot is free).
 */
int32_t GetFileHandle(int16_t slot)
{
    return FileHandles[slot];
}

/*
 * FileWrite   [$55de2]
 * Writes length bytes to the file of the slot; the count written (-1 on
 * error), as a word.
 */
int16_t FileWrite(int16_t slot, void *buffer, int16_t length)
{
    return (int16_t)Write(FileHandles[slot], buffer, length);
}

/*
 * FileSeekRecord   [$55e06]
 * To the start of record number record (128 bytes each).
 * Never called by the game (docs/UNUSED.md).
 */
void FileSeekRecord(int16_t slot, int16_t record)
{
    Seek(FileHandles[slot], (int32_t)record << RECORD_SHIFT, OFFSET_BEGINNING);
}

/*
 * FileSeek   [$55e2e]
 * lseek: mode 0 from the start, 1 from the current position, 2 from the
 * end.  Returns the new position, -1 on error.
 */
int32_t FileSeek(int16_t slot, int32_t position, int16_t mode)
{
    int16_t dos_mode = mode;

    switch (mode) {
    case SEEK_FROM_START:
        dos_mode = OFFSET_BEGINNING;
        break;
    case SEEK_FROM_CURRENT:
        dos_mode = OFFSET_CURRENT;
        break;
    case SEEK_FROM_END:
        dos_mode = OFFSET_END;
        break;
    }
    if (Seek(FileHandles[slot], position, dos_mode) < 0)
        return -1;
    return Seek(FileHandles[slot], 0, OFFSET_CURRENT);
}

/*
 * FileSize   [$55e9c]
 * Size of the file (its position is kept).
 */
int32_t FileSize(int16_t slot)
{
    int32_t position;

    position = Seek(FileHandles[slot], 0, OFFSET_END);
    return Seek(FileHandles[slot], position, OFFSET_BEGINNING);
}

/*
 * IsPrefixNoCase   [$55ee0]
 * prefix starts s, ignoring case.
 */
int8_t IsPrefixNoCase(char *prefix, char *s)
{
    for (; *prefix; prefix++, s++) {
        if (!*s || ToLowerCase(*prefix) != ToLowerCase(*s))
            return 0;
    }
    return 1;
}

/*
 * ParseInt   [$55f26]
 * Decimal number with an optional minus sign (accumulated negative).
 */
int16_t ParseInt(char *s)
{
    int16_t value = 0;
    int8_t negative;

    if (*s == '-') {
        negative = 1;
        s++;
    } else {
        negative = 0;
    }
    while (IsDigitChar(*s))
        value = value * 10 - (*s++ - '0');
    return negative ? value : -value;
}

/*
 * ConsoleReadLine   [$55f74]
 * Reads a line from the keyboard with echo and backspace, at most size - 1
 * characters, ended by return.
 * Never called by the game (docs/UNUSED.md).
 */
void ConsoleReadLine(char *buffer, int16_t size)
{
    char *p = buffer;
    int16_t count = 0;
    char c;

    for (;;) {
        c = (char)GetKey();
        if (c == KEY_BACKSPACE) {
            if (p > buffer) {
                p--;
                count--;
                ConsolePutChar(KEY_BACKSPACE);
                ConsolePutChar(' ');
                ConsolePutChar(KEY_BACKSPACE);
            }
        } else if (c == '\r' || c == '\n') {
            *p = '\0';
            return;
        } else if (count < size - 1) {
            ConsolePutChar(c);
            *p++ = c;
            count++;
        }
    }
}

/*
 * MinWord   [$55fe2]
 * The smaller of two signed words.
 */
int16_t MinWord(int16_t a, int16_t b)
{
    return a <= b ? a : b;
}

/*
 * MaxWord   [$55ffe]
 * The larger of two signed words.
 */
int16_t MaxWord(int16_t a, int16_t b)
{
    return a >= b ? a : b;
}

/*
 * Abs   [$5601a]
 * The absolute value of a word.
 */
int16_t Abs(int16_t a)
{
    return a < 0 ? -a : a;
}

/*
 * MinUWord   [$56034]
 * The smaller of two unsigned words.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t MinUWord(uint16_t a, uint16_t b)
{
    return (int16_t)(a <= b ? a : b);
}

/*
 * MaxUWord   [$56050]
 * The larger of two unsigned words.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t MaxUWord(uint16_t a, uint16_t b)
{
    return (int16_t)(a >= b ? a : b);
}

/*
 * CompareStrings   [$5606c]
 * strcmp: -1, 0 or 1 (signed characters).
 */
int16_t CompareStrings(char *a, char *b)
{
    while (*a == *b && *a) {
        a++;
        b++;
    }
    if (*a < *b)
        return -1;
    if (*a > *b)
        return 1;
    return 0;
}

/*
 * FileRead   [$560a4]
 * Reads up to length bytes from the file of the slot; the count read (-1
 * on error), as a word.
 */
int16_t FileRead(int16_t slot, void *buffer, int16_t length)
{
    return (int16_t)Read(FileHandles[slot], buffer, length);
}

/*
 * FileReadLong   [$560c8]
 * FileRead with a long length and result.
 */
int32_t FileReadLong(int16_t slot, void *buffer, int32_t length)
{
    return Read(FileHandles[slot], buffer, length);
}

/*
 * FileClose   [$560ea]
 * Closes the file of the slot and frees the slot; always 0.
 */
int32_t FileClose(int16_t slot)
{
    Close(FileHandles[slot]);
    FileHandles[slot] = -1;
    return 0;
}

/*
 * ConsolePutString   [$56120]
 * Writes the text to the console, a character at a time.
 * Never called by the game (docs/UNUSED.md).
 */
void ConsolePutString(char *s)
{
    while (*s)
        ConsolePrintfPutChar(*s++);
}

/*
 * CharPosition   [$56140]
 * Position (from 1) of c in s, 0 if it is not there.
 */
int16_t CharPosition(char *s, int16_t c)
{
    int16_t position = 0;

    while (*s) {
        position++;
        if (*s++ == (char)c)
            return position;
    }
    return 0;
}

/* the digit of value 0-35 */
#define DIGIT(d)  ((d) + ((uint16_t)(d) > 9 ? 'A' - 10 : '0'))

/*
 * FormatDigits   [$56168]
 * Outputs value (unsigned) in base, right-aligned in width characters
 * (padded with zeros or spaces).
 */
void FormatDigits(uint16_t value, int16_t width, int16_t zero_pad, uint16_t base,
                  FormatPutChar putc)
{
    if (value >= base) {
        FormatDigits(value / base, width - 1, (int8_t)zero_pad, base, putc);
    } else {
        while (--width > 0)
            putc((int8_t)zero_pad ? '0' : ' ');
    }
    putc(DIGIT(value % base));
}

/*
 * FormatLongDigits   [$561e2]
 * The same for a long (a negative one prints as a single odd digit).
 */
void FormatLongDigits(int32_t value, int16_t width, int16_t zero_pad, uint16_t base,
                      FormatPutChar putc)
{
#ifdef POD_FIX_BUGS
    /* fixed: the value is unsigned, as in FormatDigits (%ld has
     * already printed the sign) */
    if ((uint32_t)base <= (uint32_t)value) {
        FormatLongDigits((int32_t)((uint32_t)value / base), width - 1, (int8_t)zero_pad, base,
                         putc);
    } else {
        while (--width > 0)
            putc((int8_t)zero_pad ? '0' : ' ');
    }
    putc(DIGIT((int16_t)((uint32_t)value % base)));
#else
    if ((int32_t)base <= value) {
        FormatLongDigits(value / (int32_t)base, width - 1, (int8_t)zero_pad, base, putc);
    } else {
        while (--width > 0)
            putc((int8_t)zero_pad ? '0' : ' ');
    }
    putc(DIGIT((int16_t)(value % (int32_t)base)));
#endif
}

#ifdef POD_HOST
/*
 * FormatPackArgs (host only, see format_strings.h): copies the arguments
 * of a va_list into the slots of packed; returns the first slot.
 */
uint8_t *FormatPackArgs(struct FormatArgs *packed, va_list args)
{
    int16_t i;

    for (i = 0; i < FORMAT_ARGS_SLOTS; i++)
        packed->slot[i] = va_arg(args, intptr_t);
    return (uint8_t *)packed->slot;
}

/* (host) the functions given after extra, one for each letter of it */
static FormatHandler *get_handlers(FormatHandler *handlers, char *extra, va_list more)
{
    int16_t i, count;

    count = extra != NULL ? (int16_t)strlen(extra) : 0;
    for (i = 0; i < FORMAT_MAX_HANDLERS; i++)
        handlers[i] = i < count ? va_arg(more, FormatHandler) : NULL;
    return handlers;
}
#endif

/* skips the format up to after "%" followed by end */
static void skip_to(char **fmt, char end)
{
    while (**fmt) {
        if (*(*fmt)++ == '%' && **fmt == end)
            break;
    }
    if (**fmt)
        (*fmt)++;
}

/*
 * FormatCore   [$56262]
 * The formatter.  Arguments are words, longs (%l...) and pointers.  A
 * conversion "%" [width] letter; the width (a leading 0: zero padding)
 * is also the operand n of the operators, which change the next word
 * argument before it is printed (it is not consumed by them):
 *   d u x X o   word: signed, unsigned, hex, octal (consumed)
 *   ld lu lx lo long (a negative %ld is negated in the argument list)
 *   s           string (NULL: nothing), padded with spaces
 *   c / w       the word as one or two characters, big / little endian
 *   r           a format and an argument pointer (recursively)
 *   + - * / # & | ^ < > \ ~   arithmetic with n (\ unsigned division,
 *               # remainder, ~ not); * with no width: width and n from
 *               the argument, the next argument is used
 *   =           the value becomes the width (%5=d prints 5)
 *   g           to argument number width
 *   ( ... %)    repeats the text argument times
 *   [ a %; b %; c %]  chooses the argument-th text (%: ends a choice)
 *   z           n zero bytes; other letters: the letter n times
 * extra: more letters, handled by the functions given after it.
 * (A width of 0 with / # \ divides by zero, a %: %; %] with no %[ before
 * it takes an unset argument pointer: no format of the game does either.)
 */
void FormatCore(char *fmt, uint8_t *args, FormatPutChar putc, char *extra, ...)
{
    va_list more;
    FormatHandler *handlers;    /* the functions after extra */
#ifdef POD_HOST
    FormatHandler host_handlers[FORMAT_MAX_HANDLERS];
#endif
    uint8_t *argp = args;
    int16_t repeat = 0;            /* %( count */
    char *repeat_start;         /* text repeated by %) */
    uint8_t *after_choice;        /* argument after a %[ */
    int32_t *long_arg;
    int16_t value, width, operand, handler, base;
    int8_t zero, c;

    va_start(more, extra);
#ifdef POD_HOST
    /* (the va_list of the host is no array of the arguments) */
    handlers = get_handlers(host_handlers, extra, more);
    va_end(more);
#else
    handlers = (FormatHandler *)more;
#endif
    for (;;) {
        c = *fmt++;
        if (c == '\0')
            return;
        if (c != '%') {
            putc(c);
            continue;
        }
        value = *(int16_t *)argp;
    next_char:
        c = *fmt++;
        if (c >= '0' && c <= '9') {
            zero = (c == '0');
            width = c - '0';
            while ((c = *fmt++) >= '0' && c <= '9')
                width = width * 10 + c - '0';
            operand = width;
        } else {
            width = 0;
            zero = 0;
            operand = 1;
        }
        if (extra != NULL && (handler = CharPosition(extra, c)) != 0) {
            handlers[handler - 1](value, width, putc, &argp, &fmt);
            continue;
        }
    dispatch:
        switch (c) {
        case 'd':
            if (value < 0) {
                putc('-');
                width--;
                value = -value;
            }
            /* fall through */
        case 'u':
            FormatDigits(value, width, zero, 10, putc);
            argp += FORMAT_WORD_SIZE;
            break;
        case 's':
            {
                char *s = *(char **)argp;

                argp += FORMAT_PTR_SIZE;
                if (s != NULL) {
                    while (*s) {
                        putc(*s++);
                        width--;
                    }
                }
                while (width-- > 0)
                    putc(' ');
            }
            break;
        case 'c':
            if (width > 1) {
                while (width > 2) {
                    putc(0);
                    width--;
                }
                putc(value >> 8);
            }
            putc(value);
            argp += FORMAT_WORD_SIZE;
            break;
        case 'w':
            while (width > 2) {
                putc(0);
                width--;
            }
            putc(value);
            putc(value >> 8);
            argp += FORMAT_WORD_SIZE;
            break;
        case 'X':
        case 'x':
            FormatDigits(value, width, zero, 16, putc);
            argp += FORMAT_WORD_SIZE;
            break;
        case 'o':
            FormatDigits(value, width, zero, 8, putc);
            argp += FORMAT_WORD_SIZE;
            break;
        case 'l':
            long_arg = (int32_t *)argp;
            base = 11;              /* odd: signed */
            switch (*fmt++) {
            case 'd':
                break;
            case 'o':
                base = 8;
                break;
            case 'u':
                base = 10;
                break;
            case 'x':
                base = 16;
                break;
            default:
                fmt--;
                break;
            }
            if ((base & 1) && *long_arg < 0) {
                putc('-');
                width--;
                *long_arg = -*long_arg;
            }
#ifdef POD_HOST
            /* (the long is in the low bytes of its slot) */
            FormatLongDigits(*long_arg, width, zero, base & ~1, putc);
            argp += FORMAT_PTR_SIZE;
#else
            FormatLongDigits(*long_arg++, width, zero, base & ~1, putc);
            argp = (uint8_t *)long_arg;
#endif
            break;
        case 'r':
            {
                char *sub_fmt = *(char **)argp;
                uint8_t *sub_args;

                argp += FORMAT_PTR_SIZE;
                sub_args = *(uint8_t **)argp;
                argp += FORMAT_PTR_SIZE;
#ifdef POD_HOST
                /* (all the functions: the original passes the first only,
                 * the others are read from its own stack frame) */
                FormatCore(sub_fmt, sub_args, putc, extra, handlers[0], handlers[1],
                           handlers[2], handlers[3]);
#else
                FormatCore(sub_fmt, sub_args, putc, extra, handlers[0]);
#endif
            }
            break;
        case '+':
            value += operand;
            goto next_char;
        case '-':
            value -= operand;
            goto next_char;
        case '*':
            if (width == 0) {
                operand = value;
                width = value;
                argp += FORMAT_WORD_SIZE;
                value = *(int16_t *)argp;
                c = *fmt++;
                goto dispatch;
            }
            value *= operand;
            goto next_char;
        case '/':
            value /= operand;
            goto next_char;
        case '#':
            value %= operand;
            goto next_char;
        case '\\':
            value = (uint16_t)value / (uint16_t)operand;
            goto next_char;
        case '&':
            value &= operand;
            goto next_char;
        case '|':
            value |= operand;
            goto next_char;
        case '^':
            value ^= operand;
            goto next_char;
        case '<':
            value <<= operand;
            goto next_char;
        case '>':
            value >>= operand;
            goto next_char;
        case '~':
            value = ~value;
            goto next_char;
        case '=':
            value = width;
            goto next_char;
        case 'g':
            argp = args + (int32_t)width * FORMAT_WORD_SIZE;
            break;
        case '(':
            repeat = value;
            repeat_start = fmt;
            argp += FORMAT_WORD_SIZE;
            if (repeat == 0)
                skip_to(&fmt, ')');
            break;
        case ')':
            if (--repeat > 0)
                fmt = repeat_start;
            break;
        case '[':
            after_choice = argp + FORMAT_WORD_SIZE;
            while (*fmt && value > 0) {
                if (*fmt++ != '%')
                    continue;
                c = *fmt++;
                if (c == ':')
                    break;
                if (c == ';') {
                    value--;
                } else if (c == ']') {
                    argp = after_choice;
                    break;
                }
            }
            break;
        case ':':
        case ';':
            skip_to(&fmt, ']');
            argp = after_choice;
            break;
        case ']':
            argp = after_choice;
            break;
        case '\0':
            fmt--;
            c = '%';
            while (--operand >= 0)
                putc(c);
            break;
        case 'z':
            c = 0;
            /* fall through */
        default:
            while (--operand >= 0)
                putc(c);
            break;
        }
    }
}

/*
 * SetFileExtension   [$56768]
 * Gives name the extension ext ("name.ext"): replaces an existing one
 * only if force is set.
 */
void SetFileExtension(char *name, char *ext, int16_t force)
{
    char *end = name + (int16_t)strlen(name);
    char *p = end;

    while (p > name && *p != '.' && *p != '/')
        p--;
    if (*p != '.')
        p = end;
    if ((int8_t)force || *p == '\0') {
        *p++ = '.';
        strcpy(p, ext);
    }
}

/*
 * FilePartOf   [$567bc]
 * The file name of path, without the directories.
 */
void FilePartOf(char *path, char *dest)
{
    char *p = path + (int16_t)strlen(path);

    while (p > path && *p != '/' && *p != ':')
        p--;
    if (*p == '/' || *p == ':')
        p++;
    strcpy(dest, p);
}

/*
 * ExtensionOf   [$56806]
 * The extension of path (without the dot), "" if none.
 */
void ExtensionOf(char *path, char *dest)
{
    char *p = path + (int16_t)strlen(path);

    while (p > path && *p != '/' && *p != ':' && *p != '.')
        p--;
    if (*p == '.')
        strcpy(dest, p + 1);
    else
        *dest = '\0';
}

/*
 * BaseNameOf   [$5685a]
 * The file name of path without the extension.
 * Never called by the game (docs/UNUSED.md).
 */
void BaseNameOf(char *path, char *dest)
{
    char *p;

    FilePartOf(path, dest);
    for (p = dest; *p && *p != '.'; p++)
        ;
    *p = '\0';
}

/*
 * DirPartOf   [$56886]
 * The directory part of path (the device keeps its colon).
 * Never called by the game (docs/UNUSED.md).
 */
void DirPartOf(char *path, char *dest)
{
    char *p;

    strcpy(dest, path);
    p = dest + (int16_t)strlen(dest);
    while (p > dest && *p != '/' && *p != ':')
        p--;
    if (*p == ':')
        p[1] = '\0';
    else if (p <= dest || *p == '/')
        *p = '\0';
}

/*
 * AppendPathPart   [$568da]
 * Adds a name to a path, with a "/" if needed.
 */
void AppendPathPart(char *path, char *part)
{
    char last;

    if (*path) {
        last = path[(int32_t)(int16_t)strlen(path) - 1];
        if (last != '/' && last != ':')
            StrCat(path, PathSeparator);
    }
    StrCat(path, part);
}

/*
 * MakeDir   [$56926]
 * Creates a directory.
 * Never called by the game (docs/UNUSED.md).
 */
void MakeDir(char *name)
{
    int32_t lock;

    lock = CreateDir(name);
    if (lock)
        UnLock(lock);
}

/*
 * FindCharPtr   [$56946]
 * strchr, but returns the end of s when c is not there.
 */
char *FindCharPtr(char *s, int16_t c)
{
    while (*s && *s != (char)c)
        s++;
    return s;
}

/*
 * FindByteIndex   [$56968]
 * Index of the first byte c in the count bytes at p, count if none.
 */
int16_t FindByteIndex(void *p, int16_t count, int16_t c)
{
    uint8_t *b = p;
    int16_t i;

    for (i = 0; i < count; i++) {
        if (*b++ == (uint8_t)c)
            break;
    }
    return i;
}

/*
 * FindByteBackward   [$56990]
 * The same going down from p; returns minus the distance.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t FindByteBackward(uint8_t *p, int16_t count, int16_t c)
{
    int16_t i;

    for (i = 0; i < count; i++) {
        if (*p-- == (uint8_t)c)
            break;
    }
    return -i;
}

/*
 * FindEitherByte   [$569ba]
 * Index of the first byte equal to c1 or c2.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t FindEitherByte(uint8_t *p, int16_t count, int16_t c1, int16_t c2)
{
    int16_t i;

    for (i = 0; i < count; i++) {
        if (*p == (uint8_t)c1)
            break;
        if (*p++ == (uint8_t)c2)
            break;
    }
    return i;
}

/*
 * FindWordIndex   [$569e6]
 * Index of the first word w in the count words at p.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t FindWordIndex(int16_t *p, int16_t count, int16_t w)
{
    int16_t i;

    for (i = 0; i < count; i++) {
        if (*p++ == w)
            break;
    }
    return i;
}

/*
 * StringsEqualNoCase   [$56a0e]
 * True when the two texts are equal, ignoring the case of the letters.
 */
int16_t StringsEqualNoCase(char *a, char *b)
{
    for (; *a; a++, b++) {
        if (*a != *b && ToLowerCase(*a) != ToLowerCase(*b))
            return 0;
    }
    return *b == '\0';
}

/*
 * StringAfterNoCase   [$56a60]
 * a sorts after b, ignoring case (1), otherwise 0.
 * Never called by the game (docs/UNUSED.md).
 */
int16_t StringAfterNoCase(char *a, char *b)
{
    int16_t la, lb;

    for (; *a; a++, b++) {
        if (*a != *b) {
            la = ToLowerCase(*a);
            lb = ToLowerCase(*b);
            if (la != lb) {
                la = ToLowerCase(*a);
                lb = ToLowerCase(*b);
                return la > lb;
            }
        }
    }
    return 0;
}

/*
 * OpenPrinter   [$56ace]
 * Opens the printer device for writing and sets PrinterReady (the result
 * of Open is not checked).
 * Never called by the game (docs/UNUSED.md).
 */
void OpenPrinter(void)
{
    PrinterHandle = Open(PrinterDeviceName, MODE_NEWFILE);
    PrinterReady = 1;
}
