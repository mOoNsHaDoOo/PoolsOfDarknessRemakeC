/* pic_file.c - module m3d4be ($3D4BE-$3DA24) of the original program.
 *
 * Small helpers (bytes of a word, random numbers, the program arguments,
 * the text formatter's output, comparisons of texts for the scripts,
 * delays) and the loading of a picture file (PIC, ...) for the events.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"
#include "pod_regs.h"

extern char  *FormatTextPtr;            /* $74F94 where FormatText writes */
extern uint16_t  ProgramArgCount;       /* $74F98 */
extern char **ProgramArgv;              /* $74F9A */
extern __far char NoProgramArg[];       /* $3D568 empty text, after GetProgramArg */
extern uint8_t  PicAnimCounter;         /* animation counter */
extern __far char TextPic[];            /* $3D9F8 "PIC" */
extern __far char MsgLoadingPicture[];  /* $3D9FC */
extern __far char FmtPicFileName[];     /* $3DA12 "%s%s" */
extern __far char TextPic2[];           /* $3DA17 "PIC" */
extern __far char TextPic3[];           /* $3DA1B "PIC" */
extern __far char TextPic4[];           /* $3DA1F "PIC" */

/*
 * IsOdd   [$3d4be]
 * True when the value is odd.
 */
int8_t IsOdd(int16_t value)
{
    return (int8_t)(value & 1);
}

/*
 * CopyBytes   [$3d4ca]
 * Copies length bytes from 'from' to 'to' (MoveMem).
 */
void CopyBytes(void *from, void *to, int16_t length)
{
    MoveMem(from, to, length);
}

/*
 * Random   [$3d4e0]
 * A number from 0 to limit - 1.
 */
int16_t Random(int16_t limit)
{
    return RandomBelow(limit);
}

/*
 * PollKey   [$3d4ec]
 * Updates the screen, then true when a key is waiting.
 */
int8_t PollKey(void)
{
    UpdateScreen();
    return KeyPressed();
}

/*
 * HighByte   [$3d4f8]
 * The high byte of a word.
 */
int8_t HighByte(int16_t value)
{
    return (int8_t)((value >> 8) & 0xff);
}

/*
 * LowByte   [$3d508]
 * The low byte of a word.
 */
int8_t LowByte(int16_t value)
{
    return (int8_t)(value & 0xff);
}

/*
 * SetProgramArgs   [$3d516]
 * Keeps the program arguments (argc, argv) for GetProgramArg.
 */
void SetProgramArgs(int16_t count, char **argv)
{
    ProgramArgCount = count;
    ProgramArgv = argv;
}

/*
 * GetProgramArg   [$3d524]
 * The n-th argument of the program, or an empty text (the two zero bytes
 * after the function) when there is no such argument.
 */
char *GetProgramArg(int16_t n)
{
    if (ProgramArgv != NULL && n >= 0 && n < (int16_t)ProgramArgCount &&
        ProgramArgv[n] != NULL)
        return ProgramArgv[n];
    return NoProgramArg;
}

/*
 * FormatTextPutChar   [$3d56a]
 * Output routine of FormatText for FormatCore.
 */
void FormatTextPutChar(int16_t c)
{
    *FormatTextPtr++ = (char)c;
}

/*
 * FormatText   [$3d578]
 * printf into a scratch buffer, returned.
 */
char *FormatText(char *format, ...)
{
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif

    va_start(args, format);
    FormatTextPtr = TextScratchBuffer;
    FormatCore(format, FORMAT_VA(packed, args), FormatTextPutChar, NULL);
    va_end(args);
    *FormatTextPtr = '\0';
    return TextScratchBuffer;
}

/* comparisons of texts made by the scripts; StrLength is called the same
 * number of times, in the same order, as in the original */

/*
 * StringGreater   [$3d5a4]
 * a > b in dictionary order (characters compared as signed bytes).
 */
int8_t StringGreater(char *a, char *b)
{
    int16_t len, i;
    int8_t decided, greater;

    if (StrLength(a) < StrLength(b))
        len = StrLength(a);
    else
        len = StrLength(b);
    if (len == 0) {
        decided = 1;
        greater = StrLength(a) != 0;
    } else {
        decided = 0;
    }
    for (i = 0; !decided && i < len; i++) {
        if (a[i] != b[i]) {
            decided = 1;
            greater = (int8_t)a[i] > (int8_t)b[i];
        }
    }
    if (!decided)
        greater = StrLength(a) > StrLength(b);
    return greater;
}

/*
 * StringLess   [$3d650]
 * a < b in dictionary order.
 */
int8_t StringLess(char *a, char *b)
{
    int16_t len, i;
    int8_t decided, less;

    if (StrLength(a) < StrLength(b))
        len = StrLength(a);
    else
        len = StrLength(b);
    if (len == 0) {
        decided = 1;
        less = StrLength(b) != 0;
    } else {
        decided = 0;
    }
    for (i = 0; !decided && i < len; i++) {
        if (a[i] != b[i]) {
            decided = 1;
            less = (int8_t)a[i] < (int8_t)b[i];
        }
    }
    if (!decided)
        less = StrLength(a) < StrLength(b);
    return less;
}

/*
 * StringStartsWith   [$3d6fc]
 * text begins with start.  When text is the shorter one the original
 * leaves the length to compare unset and then tests it (register D5,
 * whatever the caller left there): if it happens to be 0 the answer is
 * true (sic).  Kept by reading D5.
 */
int8_t StringStartsWith(char *text, char *start)
{
    /* (host: a length other than 0, what the original nearly always finds
     * there: a shorter text is not a match) */
    int16_t len = (int16_t)GETREG_OR(REG_D5, 1);     /* sic: undefined */
    int16_t i;
    int8_t decided, result;

    if (StrLength(text) < StrLength(start)) {
        decided = 1;
        result = 0;
    } else {
        len = StrLength(start);
        decided = 0;
    }
    if (len == 0) {
        decided = 1;
        result = 1;
    }
    for (i = 0; !decided && i < len; i++) {
        if (text[i] != start[i]) {
            decided = 1;
            result = 0;
        }
    }
    if (!decided)
        result = 1;
    return result;
}

/*
 * StringIsPrefix   [$3d766]
 * start is the beginning of text (the same test with the arguments the
 * other way round, and the same slip).
 */
int8_t StringIsPrefix(char *start, char *text)
{
    int16_t len = (int16_t)GETREG_OR(REG_D5, 1);     /* sic: undefined (host: see above) */
    int16_t i;
    int8_t decided, result;

    if (StrLength(text) < StrLength(start)) {
        decided = 1;
        result = 0;
    } else {
        len = StrLength(start);
        decided = 0;
    }
    if (len == 0) {
        decided = 1;
        result = 1;
    }
    for (i = 0; !decided && i < len; i++) {
        if (start[i] != text[i]) {
            decided = 1;
            result = 0;
        }
    }
    if (!decided)
        result = 1;
    return result;
}

/*
 * WaitMillis   [$3d7d0]
 * Waits about ms milliseconds (the fraction of a tick is rounded at
 * random), playing the music meanwhile.
 */
void WaitMillis(int16_t ms)
{
    uint32_t ticks;
    int16_t fraction;

    if (ms == 0)
        return;
    UpdateScreen();
    ticks = (uint32_t)(uint16_t)ms * TICKS_PER_SEC;
    fraction = (int16_t)(ticks % 1000);
    ticks = ticks / 1000;
    if (RandomBelow(1000) < fraction)
        ticks++;
    ticks += GetTicks();
    while (GetTicks() < (int32_t)ticks)
        UpdateMusic();
}

/*
 * DrawPicFrame   [$3d83a]
 * Shows the picture loaded from the file: when draw is set, frame + 1 at
 * the given cell, over the backdrop (frame 1) when frame is not 0; then
 * it becomes the current picture and the screen is updated.
 */
void DrawPicFrame(int16_t column, int16_t row, int16_t draw, int16_t frame)
{
    if (PicFilePicture == NULL)
        return;
    if ((int8_t)draw) {
        DrawOnHiddenScreen(1);
        if ((uint8_t)frame > 0)
            DrawPictureFrameAtCell(column, row, 1, PicFilePicture);
        DrawPictureFrameAtCell(column, row, (uint8_t)frame + 1, PicFilePicture);
    }
    SetCurrentPicture(PicFilePicture);
    UpdateScreen();
}

/*
 * LoadPicFile   [$3d8a4]
 * Loads picture id of the file name (a number is added to the name),
 * unless it is already loaded or id is $FF; fills *info and sets up the
 * animation.  "PIC" files have the backdrop as first frame; three of
 * their pictures loop back to frame 3 or 1.
 */
void LoadPicFile(char *name, int16_t id, int16_t unused, struct PicInfo *info)
{
    uint8_t pic = (uint8_t)id;
    char number[2];

    SwitchDisplayMode(StringsEqualNoCase(name, TextPic) ? DM_PICTURE : DM_MAP);
    if ((StringsEqualNoCase(name, LoadedPicFileName) && pic == LoadedPicId) ||
        pic == NO_PICTURE)
        return;

    ClearStatusLine();
    PrintAt(0, STATUS_ROW, COLOUR_NORMAL, 0, MsgLoadingPicture);
    UnloadPicFile();
    strcpy(LoadedPicFileName, name);
    LoadedPicId = pic;
    IntToText(PicFileNumber, number);
    SetPictureGroup(DISK_2);
    LoadPicture(FormatText(FmtPicFileName, name, number), pic, 0, 0,
                &info->picture);
    info->frames = PictureFrameCount(info->picture);
    if (StringsEqualNoCase(name, TextPic2)) {
        info->frames--;
        info->has_backdrop = 1;
    } else {
        info->has_backdrop = 0;
    }
    PicLastFrame = info->frames - 1;
    if (StringsEqualNoCase(name, TextPic3) && (pic == 0x2c || pic == 0x89))
        AnimLoopStart = 3;
    else if (StringsEqualNoCase(name, TextPic4) && pic == 0x8f)
        AnimLoopStart = 1;
    else
        AnimLoopStart = 0;
    PicAnimCounter = 0;
    PicAnimFrame = 0;
    FlushKeys();
    ClearStatusLine();
}
