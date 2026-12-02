/* pic_file.c - module m3d4be ($3D4BE-$3DA24) of the original program.
 *
 * Small helpers (bytes of a word, random numbers, the program arguments,
 * the text formatter's output, comparisons of texts for the scripts,
 * delays) and the loading of a picture file (PIC, ...) for the events.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * GetProgramArg stays in assembler: when the argument is missing it returns
 * the address of an empty text in its own code, which cannot be the same
 * in a rebuilt program.
 */
#include <stdarg.h>
#include "pod.h"

/* SAS/C built-in: reads a register (dos.h) */
extern long __builtin_getreg(int);
#define REG_D5  5

extern char  *FormatTextPtr;            /* $74F94 where FormatText writes */
extern char   TextScratchBuffer[];      /* $74F9E output of FormatText */
extern uint16_t  ProgramArgCount;       /* $74F98 */
extern char **ProgramArgv;              /* $74F9A */
extern uint8_t *PicFilePicture;         /* $77436 picture loaded from the file */
extern char   LoadedPicFileName[];      /* $75B16 */
extern uint8_t  LoadedPicId;            /* $75B40 */
extern uint8_t  AnimLoopStart;          /* $77AB7 frame the animation loops back to */
extern uint8_t  PicLastFrame;           /* $77AB8 */
extern uint8_t  PicAnimFrame;           /* $77AB9 */
extern uint8_t  PicFileNumber;          /* number added to the file name */
extern uint8_t  PicAnimCounter;         /* animation counter */
extern __far char TextPic[];            /* $3D9F8 "PIC" */
extern __far char MsgLoadingPicture[];  /* $3D9FC */
extern __far char FmtPicFileName[];     /* $3DA12 "%s%s" */
extern __far char TextPic2[];           /* $3DA17 "PIC" */
extern __far char TextPic3[];           /* $3DA1B "PIC" */
extern __far char TextPic4[];           /* $3DA1F "PIC" */

#define NO_PICTURE     0xff             /* id: keep what is loaded */
#define PIC_GROUP      0x32
#define TICKS_PER_SEC  72               /* GetTicks() units per second */

/*
 * IsOdd   [$3d4be]
 */
int8_t IsOdd(int16_t value)
{
    return (int8_t)(value & 1);
}

/*
 * CopyBytes   [$3d4ca]
 */
void CopyBytes(void *from, void *to, int16_t length)
{
    MoveMem((uint8_t *)from, (uint8_t *)to, length);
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
 */
int8_t PollKey(void)
{
    UpdateScreen();
    return KeyPressed();
}

/*
 * HighByte   [$3d4f8]
 */
int8_t HighByte(int16_t value)
{
    return (int8_t)((value >> 8) & 0xff);
}

/*
 * LowByte   [$3d508]
 */
int8_t LowByte(int16_t value)
{
    return (int8_t)(value & 0xff);
}

/*
 * SetProgramArgs   [$3d516]
 */
void SetProgramArgs(int16_t count, int32_t argv)
{
    ProgramArgCount = count;
    ProgramArgv = (char **)argv;
}

/* GetProgramArg [$3d524] is in assembler (see above). */

/*
 * FormatTextPutChar   [$3d56a]
 * Output routine of FormatText for FormatCore.
 */
void FormatTextPutChar(int16_t c)
{
    *FormatTextPtr++ = (char)c;
}

/* FormatText [$3d578] stays in assembler: the test compares the stack word after the
 * arguments of the variadic FormatCore, which is the return address in
 * the original and a saved register in a C function
 * The C below is equivalent and documents it; enable it once the
 * test can compare it. */
#if 0
/*
 * FormatText (kept in assembler)   [$3d578]
 * printf into a scratch buffer, returned.
 */
int32_t FormatText(int32_t format, ...)
{
    va_list args;

    va_start(args, format);
    FormatTextPtr = TextScratchBuffer;
    FormatCore((uint8_t *)format, (int32_t)args, (uint8_t *)FormatTextPutChar, 0L);
    va_end(args);
    *FormatTextPtr = '\0';
    return (int32_t)TextScratchBuffer;
}
#endif

/* comparisons of texts made by the scripts; StrLength is called the same
 * number of times, in the same order, as in the original */

/*
 * StringGreater   [$3d5a4]
 * a > b in dictionary order (characters compared as signed bytes).
 */
int8_t StringGreater(uint8_t *a, uint8_t *b)
{
    int16_t len, i;
    int8_t decided, greater;

    if (StrLength((int32_t)a) < StrLength((int32_t)b))
        len = StrLength((int32_t)a);
    else
        len = StrLength((int32_t)b);
    if (len == 0) {
        decided = 1;
        greater = StrLength((int32_t)a) != 0;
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
        greater = StrLength((int32_t)a) > StrLength((int32_t)b);
    return greater;
}

/*
 * StringLess   [$3d650]
 * a < b in dictionary order.
 */
int8_t StringLess(uint8_t *a, uint8_t *b)
{
    int16_t len, i;
    int8_t decided, less;

    if (StrLength((int32_t)a) < StrLength((int32_t)b))
        len = StrLength((int32_t)a);
    else
        len = StrLength((int32_t)b);
    if (len == 0) {
        decided = 1;
        less = StrLength((int32_t)b) != 0;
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
        less = StrLength((int32_t)a) < StrLength((int32_t)b);
    return less;
}

/*
 * StringStartsWith   [$3d6fc]
 * text begins with start.  When text is the shorter one the original
 * leaves the length to compare unset and then tests it (register D5,
 * whatever the caller left there): if it happens to be 0 the answer is
 * true (sic).  Kept by reading D5.
 */
int8_t StringStartsWith(uint8_t *text, uint8_t *start)
{
    int16_t len = (int16_t)__builtin_getreg(REG_D5);     /* sic: undefined */
    int16_t i;
    int8_t decided, result;

    if (StrLength((int32_t)text) < StrLength((int32_t)start)) {
        decided = 1;
        result = 0;
    } else {
        len = StrLength((int32_t)start);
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
int8_t StringIsPrefix(uint8_t *start, uint8_t *text)
{
    int16_t len = (int16_t)__builtin_getreg(REG_D5);     /* sic: undefined */
    int16_t i;
    int8_t decided, result;

    if (StrLength((int32_t)text) < StrLength((int32_t)start)) {
        decided = 1;
        result = 0;
    } else {
        len = StrLength((int32_t)start);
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
 * Shows the picture loaded from the file: frame + 1 at the given cell,
 * over the backdrop (frame 1) when frame is not 0.
 */
void DrawPicFrame(int16_t x, int16_t y, int16_t draw, int16_t frame)
{
    if (PicFilePicture == NULL)
        return;
    if ((int8_t)draw) {
        DrawOnFrontScreen(1);
        if ((uint8_t)frame > 0)
            DrawPictureFrameAtCell(x, y, 1, PicFilePicture);
        DrawPictureFrameAtCell(x, y, (uint8_t)frame + 1, PicFilePicture);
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
void LoadPicFile(uint8_t *name, int16_t id, int16_t unused, struct PicInfo *info)
{
    uint8_t pic = (uint8_t)id;
    char number[2];

    SwitchDisplayMode(StringsEqualNoCase(name, (uint8_t *)TextPic) ? 2 : 0);
    if ((StringsEqualNoCase(name, (uint8_t *)LoadedPicFileName) && pic == LoadedPicId) ||
        pic == NO_PICTURE)
        return;

    ClearStatusLine();
    PrintAt(0, 0x18, 10, 0, (int32_t)MsgLoadingPicture);
    UnloadPicFile();
    strcpy(LoadedPicFileName, (char *)name);
    LoadedPicId = pic;
    IntToText(PicFileNumber, (int32_t)number);
    SetPictureGroup(PIC_GROUP);
    LoadPicture((uint8_t *)FormatText((int32_t)FmtPicFileName, name, number), pic, 0, 0,
                (uint8_t *)&info->picture);
    info->frames = PictureFrameCount(info->picture);
    if (StringsEqualNoCase(name, (uint8_t *)TextPic2)) {
        info->frames--;
        info->has_backdrop = 1;
    } else {
        info->has_backdrop = 0;
    }
    PicLastFrame = info->frames - 1;
    if (StringsEqualNoCase(name, (uint8_t *)TextPic3) && (pic == 0x2c || pic == 0x89))
        AnimLoopStart = 3;
    else if (StringsEqualNoCase(name, (uint8_t *)TextPic4) && pic == 0x8f)
        AnimLoopStart = 1;
    else
        AnimLoopStart = 0;
    PicAnimCounter = 0;
    PicAnimFrame = 0;
    FlushKeys();
    ClearStatusLine();
}
