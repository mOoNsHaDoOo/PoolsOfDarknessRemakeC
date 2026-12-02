/* pic_file.h - module m3d4be ($3D4BE-$3DA24): small helpers, comparisons
 * of texts, delays, loading a picture file.
 * Hand-written interface of src/pic_file.c (GetProgramArg: assembler). */
#ifndef POD_PIC_FILE_H
#define POD_PIC_FILE_H

/* what LoadPicFile tells its caller about the picture */
struct PicInfo {
    uint8_t  frames;          /* +$00: frames of the animation */
    uint8_t  has_backdrop;    /* +$01: PIC files: frame 1 is the backdrop */
    uint8_t *picture;         /* +$02: the picture loaded */
};

int8_t IsOdd(int16_t value);
void CopyBytes(void *from, void *to, int16_t length);
int16_t Random(int16_t limit);
int8_t PollKey(void);
int8_t HighByte(int16_t value);
int8_t LowByte(int16_t value);
void SetProgramArgs(int16_t count, int32_t argv);
int32_t GetProgramArg(int16_t n);             /* assembler */
void FormatTextPutChar(int16_t c);
int32_t FormatText(int32_t format, ...);  /* assembler (see the .c file) */
int8_t StringGreater(uint8_t *a, uint8_t *b);
int8_t StringLess(uint8_t *a, uint8_t *b);
int8_t StringStartsWith(uint8_t *text, uint8_t *start);
int8_t StringIsPrefix(uint8_t *start, uint8_t *text);
void WaitMillis(int16_t ms);
void DrawPicFrame(int16_t x, int16_t y, int16_t draw, int16_t frame);
void LoadPicFile(uint8_t *name, int16_t id, int16_t unused, struct PicInfo *info);

#endif
