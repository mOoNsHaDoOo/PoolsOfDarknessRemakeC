/* format_strings.h - module m55b50 ($55B50-$56AE8): memory blocks,
 * characters, console, file slots, the formatter, file names, searches.
 * Hand-written interface of src/format_strings.c ($56924 is not a
 * function: the string "/", PathSeparator). */
#ifndef POD_FORMAT_STRINGS_H
#define POD_FORMAT_STRINGS_H

/* FileSeek: where the position counts from */
#define SEEK_FROM_START   0
#define SEEK_FROM_CURRENT 1
#define SEEK_FROM_END     2

/* output of FormatCore: one character a call */
typedef void (*FormatPutChar)(int16_t c);
/* a format letter added by the caller of FormatCore: gets the next word
 * argument, the width, the output and the argument and format pointers
 * (to move them on) */
typedef void (*FormatHandler)(int16_t value, int16_t width, FormatPutChar putc, uint8_t **argp,
                              char **fmt);

/* The arguments FormatCore reads: on the Amiga the bytes of the stack
 * after the format (words of 2 bytes, longs and pointers of 4), passed
 * as the address of the first one (`&fmt + 1', or a va_list, which is
 * that address).  The host build (docs/PORTING.md) has no such bytes: a
 * function that formats copies its `...' arguments into a FormatArgs,
 * one slot of the size of a pointer for each argument whatever its type
 * (on the 64-bit ABIs every integer or pointer argument takes one such
 * slot; a word or a long is read from the low bytes of its slot), and
 * FormatCore steps over the slots.  FORMAT_ARGS_SLOTS slots are copied
 * whatever the number of arguments (the slots past the last argument
 * hold whatever the stack of the caller holds, never read).
 * FORMAT_VA(packed, args) is the argument pointer of a va_list. */
#ifdef POD_HOST
#include <stdarg.h>
#define FORMAT_ARGS_SLOTS   32
#define FORMAT_WORD_SIZE    sizeof(intptr_t)
#define FORMAT_PTR_SIZE     sizeof(intptr_t)
#define FORMAT_MAX_HANDLERS 4       /* the letters of `extra' (PrintFormatted: 3) */
struct FormatArgs {
    intptr_t slot[FORMAT_ARGS_SLOTS];
};
uint8_t *FormatPackArgs(struct FormatArgs *packed, va_list args);
#define FORMAT_VA(packed, args)  FormatPackArgs(&(packed), args)
#else
#define FORMAT_WORD_SIZE    2
#define FORMAT_PTR_SIZE     4
#define FORMAT_VA(packed, args)  ((uint8_t *)(args))
#endif

/* a block of AllocBlock: the list link and the size, then the data */
struct AllocHeader {
    struct AllocHeader *next;  /* the block allocated before (AllocBlockList) */
    int32_t size;              /* bytes, with the header (for FreeMem) */
};

void *AllocBlockShort(int16_t size);
void *AllocBlock(int32_t size);
void FreeAllBlocks(void);
void ConsolePrintfPutChar(int16_t c);
void ConsolePrintf(char *fmt, ...);
void FormatToPutChar(int16_t c);
void FormatTo(char *dest, char *fmt, ...);
void DebugPrintf(char *fmt, ...);
int8_t IsLowerCase(int16_t c);
int8_t IsUpperCase(int16_t c);
int16_t IsLetter(int16_t c);
int8_t IsDigitChar(int16_t c);
int16_t ToUpperCase(int16_t c);
int16_t ToLowerCase(int16_t c);
void UpperCaseString(char *s);
void ConsolePutChar(int16_t c);
void PutChar(int16_t c);
int16_t FileOpenExisting(char *name);
int32_t GetFileHandle(int16_t slot);
int16_t FileWrite(int16_t slot, void *buffer, int16_t length);
void FileSeekRecord(int16_t slot, int16_t record);
int32_t FileSeek(int16_t slot, int32_t position, int16_t mode);
int32_t FileSize(int16_t slot);
int8_t IsPrefixNoCase(char *prefix, char *s);
int16_t ParseInt(char *s);
void ConsoleReadLine(char *buffer, int16_t size);
int16_t MinWord(int16_t a, int16_t b);
int16_t MaxWord(int16_t a, int16_t b);
int16_t Abs(int16_t a);
int16_t MinUWord(uint16_t a, uint16_t b);
int16_t MaxUWord(uint16_t a, uint16_t b);
int16_t CompareStrings(char *a, char *b);
int16_t FileRead(int16_t slot, void *buffer, int16_t length);
int32_t FileReadLong(int16_t slot, void *buffer, int32_t length);
int32_t FileClose(int16_t slot);
void ConsolePutString(char *s);
int16_t CharPosition(char *s, int16_t c);
void FormatDigits(uint16_t value, int16_t width, int16_t zero_pad, uint16_t base,
                  FormatPutChar putc);
void FormatLongDigits(int32_t value, int16_t width, int16_t zero_pad, uint16_t base,
                      FormatPutChar putc);
void FormatCore(char *fmt, uint8_t *args, FormatPutChar putc, char *extra, ...);
void SetFileExtension(char *name, char *ext, int16_t force);
void FilePartOf(char *path, char *dest);
void ExtensionOf(char *path, char *dest);
void BaseNameOf(char *path, char *dest);
void DirPartOf(char *path, char *dest);
void AppendPathPart(char *path, char *part);
void MakeDir(char *name);
char *FindCharPtr(char *s, int16_t c);
int16_t FindByteIndex(void *p, int16_t count, int16_t c);
int16_t FindByteBackward(uint8_t *p, int16_t count, int16_t c);
int16_t FindEitherByte(uint8_t *p, int16_t count, int16_t c1, int16_t c2);
int16_t FindWordIndex(int16_t *p, int16_t count, int16_t w);
int16_t StringsEqualNoCase(char *a, char *b);
int16_t StringAfterNoCase(char *a, char *b);
void OpenPrinter(void);

#endif
